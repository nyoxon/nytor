// #define _GNU_SOURCE
#include <wchar.h>

#include "util/types/cursor.h"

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

// Grapheme-lite helpers: intentionally small heuristic (no external Unicode
// library). The goal is to keep cursor/render/scroll consistent, not to fully
// implement UAX #29 or terminal-specific emoji rendering.
static int unicode_is_cluster_continuation(uint32_t cp)
{
	if ((cp >= 0x0300 && cp <= 0x036F) ||
		(cp >= 0x1AB0 && cp <= 0x1AFF) ||
		(cp >= 0x1DC0 && cp <= 0x1DFF) ||
		(cp >= 0x20D0 && cp <= 0x20FF) ||
		(cp >= 0xFE20 && cp <= 0xFE2F))
	{
		return 1; /* combining marks */
	}

	if ((cp >= 0xFE00 && cp <= 0xFE0F) ||
		(cp >= 0xE0100 && cp <= 0xE01EF))
	{
		return 1; /* variation selectors */
	}

	if (cp == 0x200D || cp == 0x200C) {
		return 1; /* ZWJ / ZWNJ */
	}

	if (cp >= 0x1F3FB && cp <= 0x1F3FF) {
		return 1; /* skin tone modifiers */
	}

	if (cp == 0x20E3) {
		return 1; /* combining enclosing keycap */
	}

	return 0;
}

static int unicode_cluster_forces_wide(uint32_t cp)
{
	return cp == 0xFE0F || cp == 0x200D;
}

size_t grapheme_next(const u32string* line, size_t index)
{
	size_t size = u32string_size(line);

	if (index >= size) {
		return size;
	}

	size_t i = index + 1;
	while (i < size &&
		   unicode_is_cluster_continuation(u32string_char(line, i)))
	{
		i++;
	}

	return i;
}

size_t grapheme_prev(const u32string* line, size_t index)
{
	size_t size = u32string_size(line);

	if (index == 0 || size == 0) {
		return 0;
	}

	if (index > size) {
		index = size;
	}

	size_t i = index - 1;
	while (i > 0 &&
		   unicode_is_cluster_continuation(u32string_char(line, i)))
	{
		i--;
	}

	return i;
}

static size_t unicode_width(uint32_t c)
{
	int w = wcwidth((wchar_t)c);

	if (w < 0) {
		return 1;
	}

	return (size_t)w;
}

size_t char_screen_width(uint32_t c, size_t screen_x, size_t tab_size)
{
	if (c == U'\t' && tab_size > 0) {
		return tab_size - (screen_x % tab_size);
	}

	// First, the value will be converted to uint8_t, and
	// then the byte will be printed in hexadecimal format.
	// width = 2 because an unsigned byte has a maximum value
	// of 255 (or BF em hex)
	if (!u32_is_printable(c)) {
		return 2;
	}

	return unicode_width(c);
}

size_t grapheme_cluster_width(
	const u32string* line,
	size_t index,
	size_t screen_x,
	size_t tab_size,
	size_t* out_len)
{
	size_t size = u32string_size(line);
	size_t len = 0;
	size_t width = 0;
	int force_wide = 0;

	if (index >= size) {
		if (out_len) {
			*out_len = 0;
		}
		return 0;
	}

	uint32_t c = u32string_char(line, index);
	width = char_screen_width(c, screen_x, tab_size);
	len = 1;

	for (size_t i = index + 1; i < size; i++) {
		uint32_t cont = u32string_char(line, i);

		if (!unicode_is_cluster_continuation(cont)) {
			break;
		}

		if (unicode_cluster_forces_wide(cont)) {
			force_wide = 1;
		}

		len++;
	}

	if (force_wide && width < 2) {
		width = 2;
	}

	if (out_len) {
		*out_len = len;
	}

	return width;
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
