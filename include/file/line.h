#ifndef LINE_H
#define LINE_H

#include <stddef.h>
#include <stdint.h>

#include "plugins/language_syntax.h"
#include "util/types/u32string.h"
#include "util/types/vector.h"

#define MAX_LINE_TOKENS 256

typedef struct {
	u32string text; // there is only utf32 enconding for now

	enum lex_state state_in;  // state before
	enum lex_state state_out; // state after

	int dirty; // must necessarily be retokenized
} Line;

void line_init(Line* line);
void line_free(Line* line);

Line line_new(void);
Line line_with_text(u32string text);

size_t line_size(const Line* line);

/*
Tokenizes `line` and updates only its lex state (`state_out`) and dirty flag.
Tokens are not stored in Line; callers that need tokens should tokenize on
demand into a local buffer.
*/
void line_tokenize_state(Line* line, struct lexer* lexer);

void line_cloner(const void* src, void* dst);

#endif
