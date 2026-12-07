#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <sys/param.h>
#include <assert.h>

#include "editor/render/render.h"
#include "window/render.h"
#include "terminal/style.h"

#define RENDER_BUFFER_SIZE 256

static const struct style INVALID_CHAR = {
	{.type = COLOR_ANSI, .ansi = BLUE},
	{.type = COLOR_ANSI, .ansi = RED},
	0};

static void move_terminal_cursor(size_t x, size_t y)
{
	char buf[32];
	int len =
		snprintf(buf, sizeof(buf), "\033[%zu;%zuH", y + 1, x + 1);
	write(STDOUT_FILENO, buf, len);
}

static void write_spaces(size_t count)
{
	char spaces[RENDER_BUFFER_SIZE];
	memset(spaces, ' ', sizeof(spaces));

	while (count > 0) {
		size_t chunk =
			count < sizeof(spaces) ? count : sizeof(spaces);
		write(STDOUT_FILENO, spaces, chunk);
		count -= chunk;
	}
}

static void flush_u32_buffer(uint32_t* buffer, size_t* count)
{
	if (*count > 0) {
		u32_print(buffer, *count);
		*count = 0;
	}
}

static void
push_u32_buffer(uint32_t* buffer, size_t* count, uint32_t value)
{
	if (*count == RENDER_BUFFER_SIZE) {
		flush_u32_buffer(buffer, count);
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

static void
index_line(size_t y, size_t line_count, struct style* style)
{
	int digits = 1;
	size_t tmp = line_count;

	while (tmp >= 10) {
		tmp /= 10;
		digits++;
	}

	char buf[32];
	int len = snprintf(buf, sizeof(buf), "%*zu", digits, y + 1);

	write_color(style);

	write(STDOUT_FILENO, buf, len);
	reset_color();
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

static void
apply_style(Editor* editor, enum highlight hl, int selected)
{
	reset_color();

	if (selected) {
		write_color(&editor->config.ui.selection);

		// if (editor_get_actual_file(editor)->lexer) {
		// } else {
		// 	invert_color();
		// }
		return;
	}

	struct style style = editor->config.theme[hl];
	write_color(&style);
}

static int
check_line_in_selection(size_t y, size_t start_y, size_t end_y)
{
	return (start_y <= y && y <= end_y) ||
		(end_y <= y && y <= start_y);
}


static void write_hex_byte(uint8_t x)
{
	static const char hex[] = "0123456789ABCDEF";

	char out[2];
	out[0] = hex[x >> 4];
	out[1] = hex[x & 0x0F];

	write(STDOUT_FILENO, out, 2);
}


// renders the last line in the terminal
static void render_last_empty_line(
	Editor* editor, size_t screen_rows, size_t screen_cols)
{
	size_t last_line = screen_rows;

	write_color(&editor->config.ui.normal);

	size_t gutter = editor->tsize.cols - screen_cols;

	size_t remaining = screen_cols;

	remaining += gutter + 1;
	gutter = 0;

	move_terminal_cursor(gutter, last_line);
	write_spaces(remaining);
}


// render the last lines in the terminal
static void render_last_lines(
	Editor* editor,
	size_t screen_rows,
	size_t screen_cols,
	size_t last_line)
{
	size_t first_empty_row = (last_line > editor->view.row_offset)
		? last_line - editor->view.row_offset
		: last_line + 1;

	if (first_empty_row <= screen_rows) {
		write_color(&editor->config.ui.normal);

		size_t gutter = editor->tsize.cols - screen_cols;

		size_t remaining = screen_cols;
		size_t remaining_lines = screen_rows - first_empty_row;

		remaining += gutter + 1;
		remaining_lines++;
		gutter = 0;

		for (size_t y = 0; y < remaining_lines; y++) {
			move_terminal_cursor(gutter, first_empty_row + y);
			write_spaces(remaining);
		}
	}
}

static void
render_utf(Editor* editor, size_t screen_rows, size_t screen_cols)
{
	size_t last_line = 0;

	uint32_t u32buf[RENDER_BUFFER_SIZE];
	size_t codepoints = 0;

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


			reset_color();

			if (background &&
				editor_get_actual_file(editor)->file.dirty)
			{
				style.modifiers |= REVERSE;
			}

			index_line(
				file_row,
				file_num_lines(&editor_get_actual_file(editor)->file),
				&style);

			write_color(&editor->config.ui.normal);

			write(STDOUT_FILENO, " ", 1);

			reset_color();
		}


		// prints a ' ' in a selected empty line
		if (size == 0 && editor->sel.active &&
			check_line_in_selection(
				file_row, editor->sel.start.y, editor->sel.end.y))
		{
			empty_selected_line = 1;
			write_color(&editor->config.ui.selection);
			write(STDOUT_FILENO, " ", 1);
			reset_color();
		}

		struct lexer* lexer = editor_get_actual_file(editor)->lexer;

		Vector* tokens = (lexer)
			? file_get_line_tokens(
				  &editor_get_actual_file(editor)->file, file_row)
			: NULL;


		size_t current = 0;
		int current_selected = 0;
		enum highlight current_highlight = HL_NONE;

		size_t cursor_screen_x = 0;
		size_t screen_x = 0;

		for (size_t x = 0; x < size;) {
			size_t cluster_len = 0;
			size_t width = grapheme_cluster_width(
				line,
				x,
				cursor_screen_x,
				editor_get_actual_file(editor)->file.tab_size,
				&cluster_len);
			if (cluster_len == 0) {
				cluster_len = 1;
			}
			uint32_t c = u32string_char(line, x);

			if (cursor_screen_x + width <= editor->view.col_offset) {
				cursor_screen_x += width;
				x += cluster_len;
				continue;
			}

			if (cursor_screen_x >=
				editor->view.col_offset + screen_cols)
			{
				if (codepoints > 0) {
					u32_print(u32buf, codepoints);
					codepoints = 0;
				}

				break;
			}

			size_t right_edge = editor->view.col_offset + screen_cols;

			if (width == 0) {
				if (cursor_screen_x < editor->view.col_offset ||
					cursor_screen_x >= right_edge)
				{
					cursor_screen_x += width;
					x += cluster_len;
					continue;
				}
			}

			size_t left_skip = 0;
			if (cursor_screen_x < editor->view.col_offset) {
				left_skip = editor->view.col_offset - cursor_screen_x;
			}

			size_t right_skip = 0;
			if (cursor_screen_x + width > right_edge) {
				right_skip = cursor_screen_x + width - right_edge;
			}

			size_t visible = 0;
			if (width == 0) {
				visible = 0;
			}
			else if (width > left_skip + right_skip) {
				visible = width - left_skip - right_skip;
			}

			if (width != 0 && visible == 0) {
				cursor_screen_x += width;
				x += cluster_len;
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
			else if (lexer && tokens && tokens->size > 0) {
				size_t ntokens = tokens->size;
				struct token* token = vector_get(tokens, current);

				while (current + 1 < ntokens && x >= token->end) {
					current++;
					token = vector_get(tokens, current);
				}

				if (current < ntokens && x >= token->begin &&
					x < token->end)
				{
					hl = token->highlight;
				}

				// log_write(
				// 	&editor->log, "%zu:%zu -> [%zu,%zu] %d",
				// 	y + 1, x,
				// 	token->begin,
				// 	token->end,
				// 	hl);
			}

			// apply_style is only called if
			// hl or selected changes (preservation)
			if (selected != current_selected ||
				hl != current_highlight ||
				!editor_get_actual_file(editor)->lexer)
			{
				u32_print(u32buf, codepoints);
				codepoints = 0;

				apply_style(editor, hl, selected);

				current_selected = selected;
				current_highlight = hl;
			}

			// substitutes ' ' by '.'
			if (c == U' ') {
				push_u32_buffer(
					u32buf,
					&codepoints,
					editor->config.show_tabs ? U'.' : U' ');
				screen_x += visible;
			}

			// print on screen
			else if (c == U'\t') {
				char to_print =
					(editor->config.show_tabs) ? '.' : ' ';

				for (size_t i = 0; i < visible; i++) {
					push_u32_buffer(u32buf, &codepoints, to_print);
				}
				screen_x += visible;
			}

			else if (!u32_is_printable(c)) {
				if (left_skip == 0 && right_skip == 0) {
					u32_print(u32buf, codepoints);
					codepoints = 0;

					if (!selected) {
						write_color(&INVALID_CHAR);
					}

					/* Non-printables are rendered as 2 hex digits (low byte). */
					write_hex_byte((uint8_t)c);

					apply_style(editor, current_highlight, selected);
					screen_x += 2;
				}
				else {
					for (size_t i = 0; i < visible; i++) {
						push_u32_buffer(u32buf, &codepoints, U' ');
					}
					screen_x += visible;
				}
			}

			else {
				if (left_skip == 0 && right_skip == 0) {
					for (size_t i = 0; i < cluster_len; i++) {
						push_u32_buffer(
							u32buf,
							&codepoints,
							u32string_char(line, x + i));
					}
				}
				else {
					for (size_t i = 0; i < visible; i++) {
						push_u32_buffer(u32buf, &codepoints, U' ');
					}
				}
				screen_x += visible;
			}

			if (x + cluster_len >= size) {
				u32_print(u32buf, codepoints);
				codepoints = 0;
			}

			cursor_screen_x += width;
			x += cluster_len;
		}

		if (screen_x <= screen_cols) {
			write_color(&editor->config.ui.normal);

			size_t remaining = screen_cols - screen_x;

			remaining++;

			// a ' ' has already been printed
			if (empty_selected_line && remaining > 0) {
				remaining--;
			}

			write_spaces(remaining);
		}

		// codepoints = 0;
		write(STDOUT_FILENO, "\n", 1);
	}

	render_last_lines(editor, screen_rows, screen_cols, last_line);
}

void editor_move_screen_cursor(Editor* editor)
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

	move_terminal_cursor(screen_cursor.x, screen_cursor.y);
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
	if (terminal_supports_xterm_extensions()) {
		write(
			STDOUT_FILENO,
			editor->config.ui.cursor_style,
			CURSOR_STYLE_SIZE);
	}

	write(STDOUT_FILENO, "\033[H", 3);

	size_t gutter_width = (editor->config.line_numbers)
		? get_gutter_width(
			  file_num_lines(&editor_get_actual_file(editor)->file))
		: 0;

	size_t screen_rows = editor->tsize.rows;
	size_t screen_cols = editor->tsize.cols - gutter_width;

	// write(STDOUT_FILENO, "\x1b]122\x07", strlen("\x1b]122\x07"));

	hide_cursor();

	if (!editor->has_window) {
		render_utf(editor, screen_rows, screen_cols);
		reset_color();
	}

	else {
		if (!editor->status_bar.active) {
			// necessary, because if the prompt
			// is not active, the prompt draw
			// will have cleared the last line,
			// and only render_utf would
			// render it again
			render_last_empty_line(editor, screen_rows, screen_cols);
		}

		window_draw(&editor->window, &editor->config.ui.window_color);
	}

	prompt_drawn(
		&editor->status_bar,
		&editor->config.ui.status_bar,
		&editor->tsize);

	if (!editor->has_window) {
		if (!editor->status_bar.active ||
			editor->status_bar.type != PT_INTERACTIVE)
		{
			editor_move_screen_cursor(editor);
		}
	}

	if (editor->config.cursor_follow_scroll ||
		cursor_is_visible(editor))
	{
		show_cursor();
	}

	if (editor->debug_mode) {
		log_write(&editor->log, "editor_render: SUCCESS");
	}
}
