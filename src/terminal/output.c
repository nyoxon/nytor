#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "terminal/output.h"
#include "util/unicode.h"

void term_output_init(TermOutput* out)
{
	out->len = 0;
}

void term_output_flush(TermOutput* out)
{
	if (out->len == 0) {
		return;
	}
	write(STDOUT_FILENO, out->buf, out->len);
	out->len = 0;
}

void term_output_write(TermOutput* out, const char* data, size_t len)
{
	while (len > 0) {
		size_t space = TERM_OUTPUT_BUF_SIZE - out->len;
		if (space == 0) {
			term_output_flush(out);
			space = TERM_OUTPUT_BUF_SIZE;
		}
		size_t chunk = len < space ? len : space;
		memcpy(out->buf + out->len, data, chunk);
		out->len += chunk;
		data += chunk;
		len -= chunk;
	}
}

void term_output_puts(TermOutput* out, const char* str)
{
	term_output_write(out, str, strlen(str));
}

void term_output_repeat(TermOutput* out, char c, size_t count)
{
	while (count > 0) {
		size_t space = TERM_OUTPUT_BUF_SIZE - out->len;
		if (space == 0) {
			term_output_flush(out);
			space = TERM_OUTPUT_BUF_SIZE;
		}
		size_t chunk = count < space ? count : space;
		memset(out->buf + out->len, c, chunk);
		out->len += chunk;
		count -= chunk;
	}
}

void term_output_printf(TermOutput* out, const char* fmt, ...)
{
	char tmp[128];
	va_list ap;
	va_start(ap, fmt);
	int n = vsnprintf(tmp, sizeof(tmp), fmt, ap);
	va_end(ap);
	if (n < 0) {
		return;
	}
	if ((size_t)n < sizeof(tmp)) {
		term_output_write(out, tmp, (size_t)n);
		return;
	}
	/* rare long formatted string */
	char* dyn = malloc((size_t)n + 1);
	if (!dyn) {
		return;
	}
	va_start(ap, fmt);
	vsnprintf(dyn, (size_t)n + 1, fmt, ap);
	va_end(ap);
	term_output_write(out, dyn, (size_t)n);
	free(dyn);
}

void term_output_move_cursor(TermOutput* out, size_t x, size_t y)
{
	term_output_printf(out, "\033[%zu;%zuH", y + 1, x + 1);
}

void term_output_write_color(
	TermOutput* out, const struct style* style)
{
	char buf[64];
	size_t n = style_format(buf, sizeof(buf), style);
	term_output_write(out, buf, n);
}

void term_output_reset_color(TermOutput* out)
{
	term_output_puts(out, "\033[0m");
}

void term_output_invert_color(TermOutput* out)
{
	term_output_puts(out, "\033[7m");
}

void term_output_u32_cp(TermOutput* out, uint32_t cp)
{
	char utf8[4];
	int len = u32_encode(cp, utf8);
	if (len > 0) {
		term_output_write(out, utf8, (size_t)len);
	}
}

void term_output_u32_range(
	TermOutput* out, const u32string* string, size_t start, size_t n)
{
	size_t size = u32string_size(string);
	if (start >= size || n == 0) {
		return;
	}
	if (n > size - start) {
		n = size - start;
	}
	for (size_t i = 0; i < n; i++) {
		term_output_u32_cp(out, u32string_char(string, start + i));
	}
}

void term_output_hide_cursor(TermOutput* out)
{
	term_output_puts(out, "\033[?25l");
}

void term_output_show_cursor(TermOutput* out)
{
	term_output_puts(out, "\033[?25h");
}

void term_output_clear_line(TermOutput* out)
{
	term_output_puts(out, "\x1b[K");
}
