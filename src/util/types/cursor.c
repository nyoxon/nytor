#include "util/types/cursor.h"

#include "util/unicode.h"

// certains conditions must be satisfied for the program to work
// specifically, c != NULL.

// PRE: c != NULL for all the functions

void cursor_move_to(Cursor* c, size_t cx, size_t cy)
{
	c->pos.x = cx;
	c->pos.y = cy;
}

void cursor_move_left(Cursor* c)
{
	if (c->pos.x > 0) {
		c->pos.x--;
	}
}

void cursor_move_right(Cursor* c, size_t line_size)
{
	if (c->pos.x < line_size) {
		c->pos.x++;
	}
}

void cursor_move_up(Cursor* c)
{
	if (c->pos.y > 0) {
		c->pos.y--;
	}
}

void cursor_move_down(Cursor* c, size_t line_count)
{
	if (c->pos.y < line_count - 1) {
		c->pos.y++;
	}
}

void cursor_clamp(Cursor* c, size_t line_size, size_t line_count)
{
	if (line_count == 0) {
		c->pos.x = 0;
		c->pos.y = 0;
		return;
	}

	if (c->pos.y >= line_count) {
		c->pos.y = line_count - 1;
	}

	if (c->pos.x > line_size) {
		c->pos.x = line_size;
	}
}

void cursor_snap_to_grapheme(Cursor* c, const u32string* line)
{
	if (!c || !line) {
		return;
	}

	size_t size = u32string_size(line);
	if (c->pos.x > size) {
		c->pos.x = size;
	}

	if (c->pos.x == 0 || c->pos.x >= size) {
		return;
	}

	size_t i = 0;
	while (i < size) {
		size_t next = unicode_next_grapheme(line, i);

		if (next <= i || next > size) {
			c->pos.x = i;
			return;
		}

		if (c->pos.x == i) {
			return;
		}

		if (c->pos.x < next) {
			/* Inside a cluster: snap to cluster start. */
			c->pos.x = i;
			return;
		}

		i = next;
	}

	c->pos.x = size;
}

size_t grapheme_next(const u32string* line, size_t index)
{
	return unicode_next_grapheme(line, index);
}

size_t grapheme_prev(const u32string* line, size_t index)
{
	return unicode_prev_grapheme(line, index);
}

size_t char_screen_width(uint32_t c, size_t screen_x, size_t tab_size)
{
	return unicode_codepoint_width(c, screen_x, tab_size);
}

size_t grapheme_cluster_width(
	const u32string* line,
	size_t index,
	size_t screen_x,
	size_t tab_size,
	size_t* out_len)
{
	return unicode_cluster_width(
		line, index, screen_x, tab_size, out_len);
}

size_t file_to_screen_x(
	const u32string* line, size_t file_x, size_t tab_size)
{
	size_t screen_x = 0;
	size_t size = u32string_size(line);
	size_t end = file_x;

	if (end > size) {
		end = size;
	}

	for (size_t i = 0; i < end;) {
		size_t len = 0;
		size_t width =
			grapheme_cluster_width(line, i, screen_x, tab_size, &len);

		if (len == 0) {
			len = 1;
		}

		if (i + len > end) {
			/* Target is inside a cluster: stop at cluster start. */
			break;
		}

		screen_x += width;
		i += len;
	}

	return screen_x;
}

size_t screen_to_file_x(
	const u32string* line, size_t desired_screen_x, size_t tab_size)
{
	size_t screen_x = 0;
	size_t size = u32string_size(line);

	for (size_t i = 0; i < size;) {
		uint32_t c = u32string_char(line, i);
		size_t len = 0;
		size_t width =
			grapheme_cluster_width(line, i, screen_x, tab_size, &len);

		if (len == 0) {
			len = 1;
		}

		if (desired_screen_x < screen_x + width) {
			if (c == U'\t') {
				size_t middle = screen_x + width / 2;

				return desired_screen_x < middle ? i : i + len;
			}

			return i;
		}

		screen_x += width;
		i += len;
	}

	return size;
}
