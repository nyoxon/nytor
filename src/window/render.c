#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "window/render.h"

static void move_terminal_cursor(size_t x, size_t y);

static void write_spaces(size_t count)
{
	// a peculiar way to avoid having to deal with VLAs
	static const char spaces[] =
		"                        "
		"                                        ";

	while (count > 0) {
		size_t chunk =
			count < sizeof(spaces) - 1 ? count : sizeof(spaces) - 1;

		write(STDOUT_FILENO, spaces, chunk);
		count -= chunk;
	}
}

static void draw_border_line(
	const Window* w,
	const struct window_color* color,
	size_t y,
	uint32_t left_corner,
	uint32_t right_corner,
	const char* indicator)
{
	size_t width = window_width(w);
	size_t indicator_size = indicator ? strlen(indicator) : 0;

	size_t start =
		(indicator_size < width) ? (width - indicator_size) / 2 : 0;

	size_t i = 0;

	move_terminal_cursor(w->pos.x, y);
	write_color(&color->border);
	u32_print_cp(left_corner);

	while (i < width) {
		if (indicator_size > 0 && i == start) {
			size_t printed = indicator_size < width - i
				? indicator_size
				: width - i;

			write(STDOUT_FILENO, indicator, printed);
			i += printed;
		}

		else {
			u32_print_cp(HORIZONTAL);
			i++;
		}
	}

	u32_print_cp(right_corner);
}

static void draw_window_row(
	const Window* w,
	const struct window_color* color,
	size_t screen_y)
{
	size_t width = window_width(w);
	size_t row = w->view.row_offset + screen_y;
	size_t left = w->view.col_offset;
	size_t right = left + width;
	size_t rendered_cells = 0;

	move_terminal_cursor(w->pos.x, w->pos.y + screen_y + 1);
	write_color(&color->border);
	u32_print_cp(VERTICAL);

	if (row < w->content.size) {
		const u32string* text = vector_get_const(&w->content, row);
		size_t text_size = u32string_size(text);
		size_t text_x = 0;

		write_color(
			row == w->cursor.pos.y ? &color->current_line
								   : &color->text);

		for (size_t i = 0; i < text_size;) {
			size_t cluster_len = 0;
			size_t cell_width = grapheme_cluster_width(
				text, i, text_x, w->tab_size, &cluster_len);
			if (cluster_len == 0) {
				cluster_len = 1;
			}
			uint32_t c = u32string_char(text, i);
			size_t end = text_x + cell_width;

			if (cell_width == 0) {
				if (text_x >= left && text_x < right) {
					for (size_t k = 0; k < cluster_len; k++) {
						u32_print_cp(u32string_char(text, i + k));
					}
				}

				i += cluster_len;
				continue;
			}

			if (end <= left) {
				text_x = end;
				i += cluster_len;
				continue;
			}

			if (text_x >= right) {
				break;
			}

			size_t visible_start = text_x > left ? text_x : left;
			size_t visible_end = end < right ? end : right;
			size_t visible_width = visible_end - visible_start;

			int clipped = text_x < left || end > right;

			if (c == U'\t' || clipped || !u32_is_printable(c)) {
				write_spaces(visible_width);
				rendered_cells += visible_width;
			}
			else {
				for (size_t k = 0; k < cluster_len; k++) {
					u32_print_cp(u32string_char(text, i + k));
				}
				rendered_cells += visible_width;
			}

			text_x = end;
			i += cluster_len;
		}
	}

	else {
		write_color(&color->text);
	}

	if (rendered_cells < width) {
		write_spaces(width - rendered_cells);
	}

	reset_color();
	write_color(&color->border);
	u32_print_cp(VERTICAL);
}

int window_cursor_is_visible(const Window* w)
{
	if (!w || w->content.size == 0 || window_width(w) == 0 ||
		window_height(w) == 0 || w->cursor.pos.y >= w->content.size ||
		w->cursor.pos.y < w->view.row_offset ||
		w->cursor.pos.y - w->view.row_offset >= window_height(w))
	{
		return 0;
	}

	size_t x = window_cursor_screen_x(w);

	return x >= w->view.col_offset &&
		x - w->view.col_offset < window_width(w);
}

void window_draw(const Window* w, const struct window_color* color)
{
	size_t width = window_width(w);
	size_t height = window_height(w);

	if (width == 0 || height == 0 || w->tsize.cols < width + 2 ||
		w->tsize.rows < height + 2 ||
		w->pos.x > w->tsize.cols - width - 2 ||
		w->pos.y > w->tsize.rows - height - 2)
	{
		return;
	}

	char top_indicator[64];
	char bottom_indicator[64];
	const char* top = NULL;
	const char* bottom = NULL;

	if (w->view.row_offset > 0) {
		snprintf(
			top_indicator,
			sizeof(top_indicator),
			"+%zu",
			w->view.row_offset);

		top = top_indicator;
	}

	if (w->content.size > w->view.row_offset + height) {
		snprintf(
			bottom_indicator,
			sizeof(bottom_indicator),
			"+%zu",
			w->content.size - (w->view.row_offset + height));

		bottom = bottom_indicator;
	}

	draw_border_line(w, color, w->pos.y, UP_LEFT, UP_RIGHT, top);

	for (size_t y = 0; y < height; y++) {
		draw_window_row(w, color, y);
	}

	draw_border_line(
		w,
		color,
		w->pos.y + height + 1,
		DOWN_LEFT,
		DOWN_RIGHT,
		bottom);

	reset_color();
	window_move_screen_cursor(w);
}

void window_move_screen_cursor(const Window* w)
{
	if (!window_cursor_is_visible(w)) {
		return;
	}

	size_t x = window_cursor_screen_x(w) - w->view.col_offset;
	size_t y = w->cursor.pos.y - w->view.row_offset;
	move_terminal_cursor(w->pos.x + 1 + x, w->pos.y + 1 + y);
}

void window_clamp_cursor_to_view(Window* w)
{
	if (w->content.size == 0 || window_width(w) == 0) {
		return;
	}

	if (w->cursor.pos.y >= w->content.size) {
		w->cursor.pos.y = w->content.size - 1;
	}

	const u32string* line =
		vector_get_const(&w->content, w->cursor.pos.y);

	size_t cursor_x =
		file_to_screen_x(line, w->cursor.pos.x, w->tab_size);
	size_t left = w->view.col_offset;
	size_t width = window_width(w);

	if (cursor_x < left) {
		w->cursor.pos.x = screen_to_file_x(line, left, w->tab_size);
	}

	else if (cursor_x - left >= width) {
		w->cursor.pos.x =
			screen_to_file_x(line, left + width - 1, w->tab_size);
	}

	window_sync_cursor(w);
}

static void move_terminal_cursor(size_t x, size_t y)
{
	char buf[32];
	int len =
		snprintf(buf, sizeof(buf), "\033[%zu;%zuH", y + 1, x + 1);

	if (len > 0) {
		write(
			STDOUT_FILENO,
			buf,
			(size_t)len < sizeof(buf) ? (size_t)len : sizeof(buf));
	}
}
