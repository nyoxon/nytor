#include <assert.h>
#include <stdio.h>

#include "window/action.h"
#include "window/render.h"

void window_cursor_update(Window* w)
{
	if (w->content.size == 0) {
		w->cursor.pos = POS_ZERO;
		w->cursor.preferred_column = 0;
		w->view = (View){0};
		return;
	}

	size_t text_rows = window_height(w);
	size_t text_cols = window_width(w);
	if (w->cursor.pos.y >= w->content.size) {
		w->cursor.pos.y = w->content.size - 1;
	}
	const u32string* line =
		vector_get_const(&w->content, w->cursor.pos.y);
	if (w->cursor.pos.x > u32string_size(line)) {
		w->cursor.pos.x = u32string_size(line);
	}

	if (text_rows == 0 || text_cols == 0) {
		return;
	}
	if (w->cursor.pos.y < w->view.row_offset) {
		w->view.row_offset = w->cursor.pos.y;
	}
	else if (w->cursor.pos.y - w->view.row_offset >= text_rows) {
		w->view.row_offset = w->cursor.pos.y - text_rows + 1;
	}

	size_t cursor_x = window_cursor_screen_x(w);
	if (cursor_x < w->view.col_offset) {
		w->view.col_offset = cursor_x;
	}
	else if (cursor_x - w->view.col_offset >= text_cols) {
		w->view.col_offset = cursor_x - text_cols + 1;
	}

	window_sync_cursor(w);
}

void window_cursor_move(Window* w, Position pos)
{
	size_t lines = w->content.size;
	if (lines == 0) {
		return;
	}

	if (pos.y >= lines) {
		return;
	}

	const u32string* line = vector_get(&w->content, pos.y);
	size_t line_size = u32string_size(line);

	if (pos.x > line_size) {
		return;
	}

	w->cursor.pos = pos;
	window_cursor_update(w);
}

void window_move_cursor_right(Window* w)
{
	if (w->content.size == 0) {
		return;
	}
	const u32string* line =
		vector_get_const(&w->content, w->cursor.pos.y);

	if (w->cursor.pos.x > u32string_size(line)) {
		return;
	}

	w->cursor.pos.x++;
	window_cursor_update(w);
}

void window_move_cursor_left(Window* w)
{
	if (w->cursor.pos.x == 0) {
		return;
	}

	w->cursor.pos.x--;
	window_cursor_update(w);
}

void window_move_cursor_up(Window* w)
{
	if (w->content.size == 0) {
		return;
	}
	size_t y = (w->cursor.pos.y == 0) ? w->content.size - 1
									  : w->cursor.pos.y - 1;

	const u32string* text = vector_get_const(&w->content, y);

	size_t x = screen_to_file_x(
		text, w->cursor.preferred_column, w->tab_size);

	window_cursor_move(w, (Position){x, y});
}

void window_move_cursor_down(Window* w)
{
	if (w->content.size == 0) {
		return;
	}
	size_t y = (w->cursor.pos.y == w->content.size - 1)
		? 0
		: w->cursor.pos.y + 1;

	const u32string* text = vector_get_const(&w->content, y);

	size_t x = screen_to_file_x(
		text, w->cursor.preferred_column, w->tab_size);

	window_cursor_move(w, (Position){x, y});
}

void window_move_cursor_start_line(Window* window)
{
	if (window->cursor.pos.x == 0) {
		return;
	}

	window->cursor.pos.x = 0;
	window_cursor_update(window);
}

void window_move_cursor_end_line(Window* window)
{
	if (window->content.size == 0) {
		return;
	}
	const u32string* text =
		vector_get_const(&window->content, window->cursor.pos.y);

	if (window->cursor.pos.x == u32string_size(text)) {
		return;
	}

	window->cursor.pos.x = u32string_size(text);
	window_cursor_update(window);
}


void window_scroll_up(Window* w, int follow_scroll)
{
	size_t height = window_height(w);
	if (w->content.size == 0 || height == 0 ||
		w->view.row_offset == 0)
	{
		return;
	}

	w->view.row_offset--;

	if (follow_scroll &&
		w->cursor.pos.y > w->view.row_offset + height - 1)
	{
		w->cursor.pos.y--;
		w->cursor.pos.x = 0;
	}
}

void window_scroll_down(Window* w, int follow_scroll)
{
	size_t lines = w->content.size;
	size_t height = window_height(w);
	if (height == 0 || w->view.row_offset + height >= lines) {
		return;
	}

	w->view.row_offset++;

	if (follow_scroll && w->cursor.pos.y < w->view.row_offset) {
		w->cursor.pos.y++;
		w->cursor.pos.x = 0;
	}
}

void window_scroll_right(Window* window, int follow_scroll)
{
	if (window->content.size == 0 || window_width(window) == 0) {
		return;
	}
	const u32string* text =
		vector_get_const(&window->content, window->cursor.pos.y);

	if (window->view.col_offset >=
		file_to_screen_x(
			text, u32string_size(text), window->tab_size))
	{
		return;
	}

	window->view.col_offset++;

	if (follow_scroll) {
		window_clamp_cursor_to_view(window);
	}
}

void window_scroll_left(Window* w, int follow_scroll)
{
	if (w->view.col_offset == 0) {
		return;
	}

	w->view.col_offset--;

	if (follow_scroll) {
		window_clamp_cursor_to_view(w);
	}
}
