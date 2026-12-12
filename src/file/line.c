#include "file/line.h"

void line_init(Line* line)
{
	line->text = u32string_new();

	line->dirty = 1;

	line->state_in = LEX_STATE_NORMAL;
	line->state_out = LEX_STATE_NORMAL;
}

void line_free(Line* line)
{
	u32string_free(&line->text);

	line->dirty = 0;
	line->state_in = LEX_STATE_NORMAL;
	line->state_out = LEX_STATE_NORMAL;
}

Line line_new(void)
{
	Line line;
	line_init(&line);

	return line;
}

Line line_with_text(u32string text)
{
	Line line;
	line_init(&line);

	line.text = text;
	return line;
}

size_t line_size(const Line* line)
{
	return u32string_size(&line->text);
}

void line_tokenize_state(Line* line, struct lexer* lexer)
{
	struct token tokens[MAX_LINE_TOKENS];

	if (u32string_is_empty(&line->text)) {
		line->dirty = 0;
		return;
	}

	lexer->tokenize_line(
		lexer,
		u32string_into_ptr_const(&line->text),
		u32string_size(&line->text),
		tokens,
		MAX_LINE_TOKENS,
		line->state_in,
		&line->state_out);

	line->dirty = 0; // important
}


void line_clone(const Line* src, Line* dst)
{
	u32string_cloner(&src->text, &dst->text);

	dst->state_in = src->state_in;
	dst->state_out = src->state_out;

	dst->dirty = src->dirty;
}

void line_cloner(const void* src, void* dst)
{
	const Line* line1 = src;
	Line* line2 = dst;

	line_clone(line1, line2);
}
