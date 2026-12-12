#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "editor/render/render.h"
#include "window/render.h"
#include "terminal/style.h"
#include "terminal/output.h"
#include "util/unicode.h"

#define RENDER_BUFFER_SIZE 256

static const struct style INVALID_CHAR = {
	{.type = COLOR_ANSI, .ansi = BLUE},
	{.type = COLOR_ANSI, .ansi = RED},
	0};

static void write_spaces(TermOutput* out, size_t count)
{
	term_output_repeat(out, ' ', count);
}

static void
flush_u32_buffer(TermOutput* out, uint32_t* buffer, size_t* count)
{
	if (*count > 0) {
		for (size_t i = 0; i < *count; i++) {
			term_output_u32_cp(out, buffer[i]);
		}
		*count = 0;
	}
}

static void push_u32_buffer(
	TermOutput* out, uint32_t* buffer, size_t* count, uint32_t value)
{
	if (*count == RENDER_BUFFER_SIZE) {
		flush_u32_buffer(out, buffer, count);
	}

	buffer[(*count)++] = value;
}

static int is_selected(Selection* sel, Position pos)
{
	if (!sel->active) {
		return 0;
	}

	Position a = {0}, b = {0};
	selection_normalize(sel, &a, &b);

	if (pos.y < a.y || pos.y > b.y) {
		return 0;
	}

	if (a.y == b.y) {
		return pos.x >= a.x && pos.x < b.x;
	}

	if (pos.y == a.y) {
		return pos.x >= a.x;
	}

	if (pos.y == b.y) {
		return pos.x < b.x;
	}

	return 1;
}

static void index_line(
	TermOutput* out, size_t y, size_t line_count, struct style* style)
{
	int digits = 1;
	size_t tmp = line_count;

	while (tmp >= 10) {
		tmp /= 10;
		digits++;
	}

	char buf[32];
	int len = snprintf(buf, sizeof(buf), "%*zu", digits, y + 1);
	term_output_write_color(out, style);
	term_output_write(out, buf, (size_t)len);
	term_output_reset_color(out);
}

static int is_whitespace(uint32_t c)
{
	switch (c) {
	case U' ':
	case U'\t':
	case U'\r':
	case U'\v':
	case U'\f':
		return 1;
	default:
		return 0;
	}
}

static void apply_style(
	TermOutput* out, Editor* editor, enum highlight hl, int selected)
{
	term_output_reset_color(out);
	if (selected) {
		term_output_write_color(out, &editor->config.ui.selection);
		return;
	}
	struct style style = editor->config.theme[hl];
	term_output_write_color(out, &style);
}

static int
check_line_in_selection(size_t y, size_t start_y, size_t end_y)
{
	return (start_y <= y && y <= end_y) ||
		(end_y <= y && y <= start_y);
}


static void write_hex_byte(TermOutput* out, uint8_t x)
{
	static const char hex[] = "0123456789ABCDEF";
	char buf[2];
	buf[0] = hex[x >> 4];
	buf[1] = hex[x & 0x0F];
	term_output_write(out, buf, 2);
}


// renders the last line in the terminal
static void render_last_empty_line(
	TermOutput* out,
	Editor* editor,
	size_t screen_rows,
	size_t screen_cols)
{
	size_t last_line = screen_rows;
	term_output_write_color(out, &editor->config.ui.normal);
	size_t gutter = editor->tsize.cols - screen_cols;
	size_t remaining = screen_cols;
	remaining += gutter + 1;
	gutter = 0;
	term_output_move_cursor(out, gutter, last_line);
	write_spaces(out, remaining);
}


// render the last lines in the terminal
static void render_last_lines(
	TermOutput* out,
	Editor* editor,
	size_t screen_rows,
	size_t screen_cols,
	size_t last_line)
{
	size_t first_empty_row = (last_line > editor->view.row_offset)
		? last_line - editor->view.row_offset
		: last_line + 1;

	if (first_empty_row <= screen_rows) {
		term_output_write_color(out, &editor->config.ui.normal);
		size_t gutter = editor->tsize.cols - screen_cols;
		size_t remaining = screen_cols;
		size_t remaining_lines = screen_rows - first_empty_row;
		remaining += gutter + 1;
		remaining_lines++;
		gutter = 0;
		for (size_t y = 0; y < remaining_lines; y++) {
			term_output_move_cursor(out, gutter, first_empty_row + y);
			write_spaces(out, remaining);
		}
	}
}

static void render_utf(
	TermOutput* out,
	Editor* editor,
	size_t screen_rows,
	size_t screen_cols)
{
	size_t last_line = 0;

	uint32_t u32buf[RENDER_BUFFER_SIZE];
	size_t codepoints = 0;

	EditorFile* ef_render = editor_get_actual_file(editor);
	int can_tokenize = 0;
	if (ef_render && ef_render->lexer && ef_render->tokenized &&
		!ef_render->file.has_dirty_line)
	{
		editor_file_prepare_tokenize_range(
			ef_render, editor->view.row_offset);
		can_tokenize = 1;
	}

	for (size_t y = 0; y < screen_rows; y++) {
		size_t file_row = y + editor->view.row_offset;
		last_line = file_row;
		int empty_selected_line = 0;

		// log_write(&editor->log, "%zu, %zu", y + 1, screen_rows);

		if (file_row >=
			file_num_lines(&editor_get_actual_file(editor)->file))
		{
			break;
		}

		if (y == editor->tsize.rows - 1) {
			last_line++;
		}

		const u32string* line = file_get_line_text(
			&editor_get_actual_file(editor)->file, file_row);

		size_t size = u32string_size(line);

		if (editor->config.line_numbers) {
			int background = (file_row == editor->cursor.pos.y);
			struct style style = (background)
				? editor->config.ui.line_number_current
				: editor->config.ui.line_number;


			term_output_reset_color(out);
			if (background &&
				editor_get_actual_file(editor)->file.dirty)
			{
				style.modifiers |= REVERSE;
			}

			index_line(
				out,
				file_row,
				file_num_lines(&editor_get_actual_file(editor)->file),
				&style);

			term_output_write_color(out, &editor->config.ui.normal);
			term_output_repeat(out, ' ', 1);
			term_output_reset_color(out);
		}


		// prints a ' ' in a selected empty line
		if (size == 0 && editor->sel.active &&
			check_line_in_selection(
				file_row, editor->sel.start.y, editor->sel.end.y))
		{
			empty_selected_line = 1;
			term_output_write_color(
				out, &editor->config.ui.selection);
			term_output_repeat(out, ' ', 1);
			term_output_reset_color(out);
		}

		EditorFile* ef = editor_get_actual_file(editor);
		struct token line_tokens[MAX_LINE_TOKENS];
		size_t line_ntokens = 0;
		int line_has_tokens = 0;
		if (can_tokenize && ef && ef->lexer &&
			!u32string_is_empty(line))
		{
			line_has_tokens = editor_file_tokenize_line_prepared(
				ef,
				file_row,
				line_tokens,
				MAX_LINE_TOKENS,
				&line_ntokens);
		}


		size_t current = 0;
		int current_selected = 0;
		enum highlight current_highlight = HL_NONE;

		size_t cursor_screen_x = 0;
		size_t screen_x = 0;

		for (size_t x = 0; x < size;) {
			UnicodeCluster cl;
			if (!unicode_cluster_at(
					line,
					x,
					cursor_screen_x,
					editor_get_actual_file(editor)->file.tab_size,
					&cl))
			{
				break;
			}
			uint32_t c = cl.cp;

			if (cursor_screen_x + cl.width <= editor->view.col_offset)
			{
				cursor_screen_x += cl.width;
				x += cl.len;
				continue;
			}

			if (cursor_screen_x >=
				editor->view.col_offset + screen_cols)
			{
				if (codepoints > 0) {
					flush_u32_buffer(out, u32buf, &codepoints);
					codepoints = 0;
				}
				break;
			}

			size_t right_edge = editor->view.col_offset + screen_cols;
			UnicodeClusterView v = unicode_cluster_view(
				cursor_screen_x,
				cl.width,
				editor->view.col_offset,
				right_edge);

			if (cl.width == 0) {
				if (v.clipped) {
					cursor_screen_x += cl.width;
					x += cl.len;
					continue;
				}
			}
			else if (v.visible == 0) {
				cursor_screen_x += cl.width;
				x += cl.len;
				continue;
			}

			enum highlight hl = HL_NONE;

			// checks if x is selected
			int selected =
				is_selected(&editor->sel, (Position){x, file_row});

			if (is_whitespace(c)) {
				hl = HL_WHITESPACE;
			}

			// checks if x is in a token
			else if (line_has_tokens && line_ntokens > 0) {
				struct token* token = &line_tokens[current];

				while (current + 1 < line_ntokens && x >= token->end)
				{
					current++;
					token = &line_tokens[current];
				}

				if (current < line_ntokens && x >= token->begin &&
					x < token->end)
				{
					hl = token->highlight;
				}
			}

			// apply_style is only called if
			// hl or selected changes (preservation)
			if (selected != current_selected ||
				hl != current_highlight ||
				!editor_get_actual_file(editor)->lexer)
			{
				flush_u32_buffer(out, u32buf, &codepoints);
				codepoints = 0;

				apply_style(out, editor, hl, selected);

				current_selected = selected;
				current_highlight = hl;
			}

			// substitutes ' ' by '.'
			if (c == U' ') {
				push_u32_buffer(
					out,
					u32buf,
					&codepoints,
					editor->config.show_tabs ? U'.' : U' ');
				screen_x += v.visible;
			}

			// print on screen
			else if (c == U'\t') {
				char to_print =
					(editor->config.show_tabs) ? '.' : ' ';

				for (size_t i = 0; i < v.visible; i++) {
					push_u32_buffer(
						out, u32buf, &codepoints, to_print);
				}
				screen_x += v.visible;
			}

			else if (!u32_is_printable(c)) {
				if (!v.clipped) {
					flush_u32_buffer(out, u32buf, &codepoints);
					codepoints = 0;

					if (!selected) {
						term_output_write_color(out, &INVALID_CHAR);
					}

					/* Non-printables are rendered as 2 hex digits (low byte). */
					write_hex_byte(out, (uint8_t)c);

					apply_style(
						out, editor, current_highlight, selected);
					screen_x += 2;
				}
				else {
					for (size_t i = 0; i < v.visible; i++) {
						push_u32_buffer(
							out, u32buf, &codepoints, U' ');
					}
					screen_x += v.visible;
				}
			}

			else {
				if (!v.clipped) {
					for (size_t j = 0; j < cl.len; j++) {
						push_u32_buffer(
							out,
							u32buf,
							&codepoints,
							u32string_char(line, x + j));
					}
				}
				else {
					for (size_t i = 0; i < v.visible; i++) {
						push_u32_buffer(
							out, u32buf, &codepoints, U' ');
					}
				}
				screen_x += v.visible;
			}

			if (x + cl.len >= size) {
				flush_u32_buffer(out, u32buf, &codepoints);
				codepoints = 0;
			}

			cursor_screen_x += cl.width;
			x += cl.len;
		}

		if (screen_x <= screen_cols) {
			term_output_write_color(out, &editor->config.ui.normal);
			size_t remaining = screen_cols - screen_x;
			remaining++;
			if (empty_selected_line && remaining > 0) {
				remaining--;
			}
			write_spaces(out, remaining);
			term_output_reset_color(out);
		}

		// codepoints = 0;
		term_output_write(out, "\n", 1);
	}

	render_last_lines(
		out, editor, screen_rows, screen_cols, last_line);
}

static void editor_move_screen_cursor(TermOutput* out, Editor* editor)
{
	size_t cursor_screen_x = editor_cursor_screen_x(editor);

	size_t gutter_width = (editor->config.line_numbers)
		? get_gutter_width(
			  file_num_lines(&editor_get_actual_file(editor)->file))
		: 0;

	Position screen_cursor;

	size_t x =
		cursor_screen_x + gutter_width - editor->view.col_offset;
	size_t y = editor->cursor.pos.y - editor->view.row_offset;

	screen_cursor = (Position){x, y};

	term_output_move_cursor(out, screen_cursor.x, screen_cursor.y);
}

static int cursor_is_visible(Editor* editor)
{
	const u32string* line = file_get_line_text(
		&editor_get_actual_file(editor)->file, editor->cursor.pos.y);

	size_t x = file_to_screen_x(
		line,
		editor->cursor.pos.x,
		editor_get_actual_file(editor)->file.tab_size);

	size_t gutter_width = (editor->config.line_numbers)
		? get_gutter_width(
			  file_num_lines(&editor_get_actual_file(editor)->file))
		: 0;

	size_t screen_rows = editor->tsize.rows;
	size_t screen_cols = editor->tsize.cols - gutter_width;

	return (
		editor->cursor.pos.y >= editor->view.row_offset &&
		editor->cursor.pos.y <
			screen_rows + editor->view.row_offset &&
		x >= editor->view.col_offset &&
		x < screen_cols + editor->view.col_offset);
}

void editor_render(Editor* editor)
{
	TermOutput out;
	term_output_init(&out);

	if (terminal_supports_xterm_extensions()) {
		term_output_write(
			&out, editor->config.ui.cursor_style, CURSOR_STYLE_SIZE);
	}

	term_output_puts(&out, "\033[H");

	size_t gutter_width = (editor->config.line_numbers)
		? get_gutter_width(
			  file_num_lines(&editor_get_actual_file(editor)->file))
		: 0;

	size_t screen_rows = editor->tsize.rows;
	size_t screen_cols = editor->tsize.cols - gutter_width;

	term_output_hide_cursor(&out);

	if (!editor->has_window) {
		render_utf(&out, editor, screen_rows, screen_cols);
		term_output_reset_color(&out);
	}
	else {
		if (!editor->status_bar.active) {
			/* necessary, because if the prompt
			 * is not active, the prompt draw
			 * will have cleared the last line,
			 * and only render_utf would
			 * render it again */
			render_last_empty_line(
				&out, editor, screen_rows, screen_cols);
		}
		window_draw(
			&out, &editor->window, &editor->config.ui.window_color);
	}

	int interactive_prompt =
		(!editor->has_window && editor->status_bar.active &&
		 editor->status_bar.type == PT_INTERACTIVE);

	if (!editor->has_window && !interactive_prompt) {
		editor_move_screen_cursor(&out, editor);
	}

	if (!interactive_prompt &&
		(editor->config.cursor_follow_scroll ||
		 cursor_is_visible(editor)))
	{
		term_output_show_cursor(&out);
	}

	term_output_flush(&out);

	prompt_draw(
		&editor->status_bar,
		&editor->config.ui.status_bar,
		&editor->tsize);

	// PT_INFO prompt leaves the terminal cursor at the end of the prompt
	// line; restore it to the editor cursor position.
	if (!editor->has_window && editor->status_bar.active &&
		editor->status_bar.type != PT_INTERACTIVE)
	{
		TermOutput cursor_out;
		term_output_init(&cursor_out);
		editor_move_screen_cursor(&cursor_out, editor);
		term_output_flush(&cursor_out);
	}

	if (editor->debug_mode) {
		log_write(&editor->log, "editor_render: SUCCESS");
	}
}
