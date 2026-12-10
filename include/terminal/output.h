#ifndef TERMINAL_OUTPUT_H
#define TERMINAL_OUTPUT_H

#include <stddef.h>
#include <stdint.h>

#include "terminal/style.h"
#include "util/types/u32string.h"

#define TERM_OUTPUT_BUF_SIZE 4096

typedef struct {
	char buf[TERM_OUTPUT_BUF_SIZE];
	size_t len;
} TermOutput;

void term_output_init(TermOutput* out);
void term_output_flush(TermOutput* out);
void term_output_write(TermOutput* out, const char* data, size_t len);
void term_output_puts(TermOutput* out, const char* str);
void term_output_repeat(TermOutput* out, char c, size_t count);
void term_output_printf(TermOutput* out, const char* fmt, ...)
	__attribute__((format(printf, 2, 3)));
void term_output_move_cursor(TermOutput* out, size_t x, size_t y);
void term_output_write_color(
	TermOutput* out, const struct style* style);
void term_output_reset_color(TermOutput* out);
void term_output_invert_color(TermOutput* out);
void term_output_u32_cp(TermOutput* out, uint32_t cp);
void term_output_u32_range(
	TermOutput* out, const u32string* string, size_t start, size_t n);
void term_output_hide_cursor(TermOutput* out);
void term_output_show_cursor(TermOutput* out);
void term_output_clear_line(TermOutput* out);

#endif
