// Plugin: gnu/make syntax highlighting lexer
// Author: nyoxon
// Based on:
// Created in version: 1.1
// Last revision in version: 1.1

// CURRENT STATE OF THIS PLUGIN:
// i haven't implemented this plugin with every
// possible Make language feature in mind, but rather
// focused on the simplest cases which are the ones
// i actually use

#include <stdlib.h>
#include <stddef.h>
#include <ctype.h>
#include <string.h>

#include "make_lexer.h"

int u32_isspace(uint32_t cp)
{
	if (cp > UINT8_MAX) {
		return 0;
	}

	return isspace((unsigned char)cp) != 0;
}

int u32_isalpha(uint32_t cp)
{
	if (cp > UINT8_MAX) {
		return 0;
	}

	return isalpha((unsigned char)cp) != 0;
}

int u32_isalnum(uint32_t cp)
{
	if (cp > UINT8_MAX) {
		return 0;
	}

	return isalnum((unsigned char)cp) != 0;
}


int is_make_word_char(uint32_t c)
{
	return (u32_isalnum(c) || c == U'_');
}

struct keyword {
	const char* name;
	uint8_t len;

	enum highlight hl;
};

struct operator
{
	const char* text;
	uint8_t len;
};

struct punctuation {
	unsigned char text;
};

static const char comment_fmt[] = "#";

static const char* extensions[] = {
	".mk",
};

static const char* reserved_filenames[] = {
	"makefile",
	"Makefile",
};

static const struct pair MAKE_PAIRS[] = {
	{'{', '}', 0, 1},
	{'(', ')', 0, 1},
	{'[', ']', 0, 1},
	{'"', '"', 0, 1},
	{':', ':', 1, 0},
	{'\'', '\'', 0, 1}};

static const struct keyword MAKE_KEYWORDS[] = {
	{"include", 7, HL_KEYWORD},
	{"ifdef", 5, HL_KEYWORD},
	{"ifndef", 6, HL_KEYWORD},
	{"endif", 5, HL_KEYWORD},
	{"ifeq", 4, HL_KEYWORD},
	{"ifneq", 5, HL_KEYWORD},
	{"else", 4, HL_KEYWORD},
	{"define", 6, HL_KEYWORD},
	{"endef", 5, HL_KEYWORD},
	{"override", 8, HL_KEYWORD},
	{"export", 7, HL_KEYWORD},
	{"unexport", 8, HL_KEYWORD},
	{"private", 7, HL_KEYWORD},
	{"vpath", 5, HL_KEYWORD},
};

static const struct operator MAKE_OPERATORS[] = {
	{":::=", 4},
	{"::=", 3},
	{":=", 2},
	{"!=", 2},
	{"+=", 2},
	{"?=", 2},
	{"$@", 2},
	{"$<", 2},
	{"$^", 2},
	{"$?", 2},
	{"$*", 2},
	{"$", 1},
	{"@", 1},
	{"=", 1}
};

static const struct punctuation MAKE_PUNCTUATIONS[] = {
	{'('},
	{')'},
	{'{'},
	{'}'},
	{'['},
	{']'},
	{';'},
	{':'},
	{'.'},
	{','},
	{'\''},
	{'\\'},
	{'"'}};

#define MAKE_KEYWORDS_COUNT ARRAY_SIZE(MAKE_KEYWORDS)
#define MAKE_OPERATORS_COUNT ARRAY_SIZE(MAKE_OPERATORS)
#define MAKE_PUNCTUATIONS_COUNT ARRAY_SIZE(MAKE_PUNCTUATIONS)


static int cmp_utf8_to_ascii(
	const uint32_t* line, size_t len, size_t pos, const char* word)
{
	size_t i = 0;

	while (word[i]) {
		if (pos + i >= len) {
			return 0;
		}

		if (line[pos + i] != (unsigned char)word[i]) {
			return 0;
		}

		i++;
	}

	return 1;
}

static int is_keyword(const uint32_t* word, size_t len, int* index)
{
	for (size_t i = 0; i < MAKE_KEYWORDS_COUNT; i++) {
		if (MAKE_KEYWORDS[i].len != len) {
			continue;
		}

		if (cmp_utf8_to_ascii(word, len, 0, MAKE_KEYWORDS[i].name)) {
			*index = i;
			return 1;
		}
	}

	return 0;
}

static int match_operator(
	const uint32_t* line, size_t len, size_t pos, size_t* op_len)
{
	for (size_t i = 0; i < MAKE_OPERATORS_COUNT; i++) {
		size_t n = MAKE_OPERATORS[i].len;

		if (pos + n <= len &&
			cmp_utf8_to_ascii(line, len, pos, MAKE_OPERATORS[i].text))
		{
			*op_len = n;
			return 1;
		}
	}

	return 0;
}

static int is_punctuation(uint32_t c)
{
	for (size_t i = 0; i < MAKE_PUNCTUATIONS_COUNT; i++) {
		if (c == MAKE_PUNCTUATIONS[i].text) {
			return 1;
		}
	}

	return 0;
}

static int is_number_start(const uint32_t* line, size_t i, size_t len)
{
	if (i >= len) {
		return 0;
	}

	if (isdigit((unsigned char)line[i])) {
		return 1;
	}

	return 0;
}


static void
consume_number(const uint32_t* line, size_t len, size_t* i)
{
	size_t pos = *i;

	// whole part
	while (pos < len && isdigit((unsigned char)line[pos])) {
		pos++;
	}

	*i = pos;
}

static size_t make_escape_length(const uint32_t* s, size_t len)
{
	if (len < 2 || *s != '\\') {
		return 0;
	}

	switch (s[1]) {
	case '\'':
	case '"':
	case '?':
	case '\\':
	case 'a':
	case 'b':
	case 'f':
	case 'n':
	case 't':
	case 'r':
	case 'v':
		return 2;
	}

	return 0;
}

struct make_lexer {
	struct lexer base;
	int comment_continuation;
	int in_define;
};

static void emit_token(
	struct token* tokens,
	size_t max_tokens,
	size_t* ntokens,
	enum highlight highlight,
	size_t begin,
	size_t end)
{
	if (*ntokens < max_tokens) {
		tokens[(*ntokens)++] = (struct token){highlight, begin, end};
	}
}

static int make_comment_is_escaped(const uint32_t* line, size_t pos)
{
	size_t backslashes = 0;
	while (pos > backslashes && line[pos - backslashes - 1] == U'\\')
	{
		backslashes++;
	}
	return (backslashes % 2) != 0;
}

static int make_line_continues(const uint32_t* line, size_t len)
{
	size_t backslashes = 0;
	while (len > backslashes && line[len - backslashes - 1] == U'\\')
	{
		backslashes++;
	}
	return (backslashes % 2) != 0;
}


static size_t make_tokenize_line(
	struct lexer* lexer,
	const uint32_t* line,
	size_t len,
	struct token* tokens,
	size_t max_tokens,
	enum lex_state state_in,
	enum lex_state* state_out)
{
	struct make_lexer* make = (struct make_lexer*)lexer;
	size_t ntokens = 0;
	size_t i = 0;

	int is_recipe = len > 0 && line[0] == U'\t';
	int first_token = !is_recipe && state_in != LEX_STATE_OTHER;
	int continues_comment =
		state_in == LEX_STATE_OTHER && make->comment_continuation;

	if (continues_comment && len > 0) {
		emit_token(tokens, max_tokens, &ntokens, HL_COMMENT, 0, len);
		make->comment_continuation = make_line_continues(line, len);
		if (state_out) {
			*state_out = make->comment_continuation
				? LEX_STATE_OTHER
				: LEX_STATE_NORMAL;
		}
		return ntokens;
	}

	if (make->in_define && len > 0) {
		size_t first = 0;
		while (first < len && u32_isspace(line[first])) {
			first++;
		}
		if (cmp_utf8_to_ascii(line, len, first, "endef") &&
			(first + 5 == len || u32_isspace(line[first + 5]) ||
			 line[first + 5] == U'#'))
		{
			emit_token(
				tokens,
				max_tokens,
				&ntokens,
				HL_KEYWORD,
				first,
				first + 5);
			make->in_define = 0;
		}
		else {
			emit_token(
				tokens, max_tokens, &ntokens, HL_NORMAL, 0, len);
		}
		if (state_out) {
			*state_out =
				make->in_define ? LEX_STATE_OTHER : LEX_STATE_NORMAL;
		}
		return ntokens;
	}

	while (i < len && ntokens < max_tokens) {
		while (i < len && u32_isspace(line[i])) {
			i++;
		}

		if (i >= len) {
			break;
		}

		//   comment //
		if (line[i] == U'#' && !make_comment_is_escaped(line, i)) {
			emit_token(
				tokens, max_tokens, &ntokens, HL_COMMENT, i, len);
			make->comment_continuation =
				make_line_continues(line, len);
			if (state_out) {
				*state_out =
					(make->comment_continuation || make->in_define)
					? LEX_STATE_OTHER
					: LEX_STATE_NORMAL;
			}
			return ntokens;
		}

		// string
		if (line[i] == U'"' &&
			(i == 0 || (i > 0 && line[i - 1] != U'\\')))
		{
			tokens[ntokens++] =
				(struct token){HL_PUNCTUATION, i, i + 1};

			i++;
			size_t begin = i;

			while (i < len) {
				if (line[i] == U'\\') {
					size_t n = make_escape_length(line + i, len - i);

					// closes the prev string
					if (n != 0) {
						if (begin != i) {
							emit_token(
								tokens,
								max_tokens,
								&ntokens,
								HL_STRING,
								begin,
								i);
						}

						emit_token(
							tokens,
							max_tokens,
							&ntokens,
							HL_NUMBER,
							i,
							i + n);

						i += n;
						begin = i;
						continue;
					}

					i++;
					continue;
				}

				if (line[i] == U'"') {
					break;
				}

				i++;
			}

			if (begin != i) {
				emit_token(
					tokens,
					max_tokens,
					&ntokens,
					HL_STRING,
					begin,
					i);
			}

			if (i < len && line[i] == U'"') {
				emit_token(
					tokens,
					max_tokens,
					&ntokens,
					HL_PUNCTUATION,
					i,
					i + 1);

				i++;
			}

			first_token = 0;
			continue;
		}

		// char
		if (line[i] == U'\'') {
			tokens[ntokens++] =
				(struct token){HL_PUNCTUATION, i, i + 1};

			i++;
			size_t begin = i;

			while (i < len) {
				if (line[i] == U'\\') {
					size_t n = make_escape_length(line + i, len - i);

					// closes the prev char
					if (n != 0) {
						if (begin != i) {
							emit_token(
								tokens,
								max_tokens,
								&ntokens,
								HL_CHAR,
								begin,
								i);
						}

						emit_token(
							tokens,
							max_tokens,
							&ntokens,
							HL_NUMBER,
							i,
							i + n);

						i += n;
						begin = i;
						continue;
					}

					i++;
					continue;
				}

				if (line[i] == U'\'') {
					break;
				}

				i++;
			}

			if (begin != i) {
				emit_token(
					tokens, max_tokens, &ntokens, HL_CHAR, begin, i);
			}

			if (i < len && line[i] == U'\'') {
				emit_token(
					tokens,
					max_tokens,
					&ntokens,
					HL_PUNCTUATION,
					i,
					i + 1);

				i++;
			}

			first_token = 0;
			continue;
		}

		// digit/number
		if (is_number_start(line, i, len)) {
			size_t begin = i;

			consume_number(line, len, &i);

			tokens[ntokens++] = (struct token){HL_NUMBER, begin, i};

			first_token = 0;
			continue;
		}

		// identifier
		if (u32_isalpha(line[i]) || line[i] == U'_') {
			size_t begin = i;

			while (i < len && is_make_word_char(line[i])) {
				i++;
			}

			int index = -1;
			enum highlight hl;

			if (is_keyword(line + begin, i - begin, &index)) {
				hl = MAKE_KEYWORDS[index].hl;
				if (first_token && !is_recipe &&
					strcmp(MAKE_KEYWORDS[index].name, "define") == 0)
				{
					make->in_define = 1;
				}
			}

			else {
				hl = HL_NORMAL;

				size_t j = i;

				// function/label
				while (j < len && u32_isspace(line[j])) {
					j++;
				}

				if (first_token && j < len &&
					(line[j] == U':' || line[j] == U'='))
				{
					hl = HL_FUNCTION;
				}
			}

			tokens[ntokens++] = (struct token){hl, begin, i};

			first_token = 0;
			continue;
		}

		// operator
		size_t op_len;

		if (match_operator(line, len, i, &op_len)) {
			tokens[ntokens++] =
				(struct token){HL_OPERATOR, i, i + op_len};

			i += op_len;
			first_token = 0;

			continue;
		}


		// punctuation
		if (is_punctuation(line[i])) {
			tokens[ntokens++] = (struct token){
				HL_PUNCTUATION,
				i,
				i + 1,
			};

			i++;
			first_token = 0;

			continue;
		}

		// normal caractere
		tokens[ntokens++] = (struct token){HL_NORMAL, i, i + 1};

		first_token = 0;

		i++;
	}

	if (state_out) {
		*state_out =
			(make->in_define || make_line_continues(line, len))
			? LEX_STATE_OTHER
			: LEX_STATE_NORMAL;
	}
	if (!make_line_continues(line, len)) {
		make->comment_continuation = 0;
	}

	return ntokens;
}

static void make_reset(struct lexer* lexer)
{
	struct make_lexer* make = (struct make_lexer*)lexer;
	make->comment_continuation = 0;
	make->in_define = 0;
}

static void make_destroy(struct lexer* lexer)
{
	free(lexer);
}


struct lexer* make_create_lexer(void)
{
	struct make_lexer* make = calloc(1, sizeof(*make));
	if (!make) {
		return NULL;
	}

	make->base.tokenize_line = make_tokenize_line;
	make->base.destroy = make_destroy;
	make->base.reset = make_reset;

	return &make->base;
}

static const struct language_rules make_rules = {
	.pairs = MAKE_PAIRS,
	.pair_count = ARRAY_SIZE(MAKE_PAIRS),
	.comment_fmt = comment_fmt,
	.auto_indent = 1,
	.is_word_char = is_make_word_char};

static const struct language_plugin make_plugin = {
	.name = "make",
	.extensions = extensions,
	.extension_count = ARRAY_SIZE(extensions),
	.reserved_filenames = reserved_filenames,
	.reserved_filename_count = ARRAY_SIZE(reserved_filenames),
	.create_lexer = make_create_lexer,
	.rules = &make_rules};

const struct language_plugin* plugin_init(void)
{
	return &make_plugin;
}
