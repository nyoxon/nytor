/// @file search.c
///
/// @brief Implementation of editor actions

#include "editor/core/action.h"

/// --- MATCH AND FIND ---


// helper for editor_find_next_pattern_match
static int find_from_range(
	Editor* editor,
	Position start,
	Position end,
	const u32string* pattern,
	int select_if_find)
{
	size_t pattern_size = u32string_size(pattern);

	for (size_t i = start.y; i <= end.y; i++) {
		const u32string* line_text = file_get_line_text_const(
			&editor_get_actual_file(editor)->file, i);

		size_t pos = (i == start.y) ? start.x : 0;
		size_t until = u32string_size(line_text);

		if (i == end.y) {
			if (end.x == 0) {
				continue;
			}

			until = end.x;
		}

		ssize_t index;

		while ((index = u32string_find(
					line_text, pos, until, pattern)) >= 0)
		{
			size_t start = index;
			size_t end = start + pattern_size;
			size_t y = i;

			editor_cursor_move(editor, (Position){end, y});

			if (editor->debug_mode) {
				log_write(
					&editor->log,
					"editor_find_next_pattern_match: found at (%zu, "
					"%zu)",
					end,
					y);
			}

			if (select_if_find) {
				editor->selecting = 0;
				editor->sel.active = 1;

				editor->sel.start = (Position){start, y};

				editor->sel.end = (Position){end, y};
			}

			return 1;
		}
	}

	return 0;
}


/// @details
///
/// Returns immediately if the pattern is empty
///
/// Calls the private function @b find_from_range
int editor_find_next_pattern_match(
	Editor* editor,
	Position start,
	const u32string* pattern,
	int select_if_find)
{
	if (u32string_is_empty(pattern)) {
		return 0;
	}

	size_t lines =
		file_num_lines(&editor_get_actual_file(editor)->file);

	Position end = {
		file_size_line(
			&editor_get_actual_file(editor)->file, lines - 1),
		lines - 1};

	if (find_from_range(editor, start, end, pattern, select_if_find))
	{
		return 1;
	}

	if (start.y == 0) {
		return 0;
	}

	end = (Position){
		file_size_line(
			&editor_get_actual_file(editor)->file, start.y - 1),
		start.y - 1};

	if (find_from_range(
			editor, POS_ZERO, end, pattern, select_if_find))
	{
		return 1;
	}

	return 0;
}

int editor_find_next_pattern_within_selection(
	Editor* editor, const u32string* pattern, int select_if_find)
{
	if (!editor->sel.active) {
		return 0;
	}

	if (u32string_is_empty(pattern)) {
		return 0;
	}

	Position a, b;
	selection_normalize(&editor->sel, &a, &b);

	if (find_from_range(editor, a, b, pattern, select_if_find)) {
		return 1;
	}

	return 0;
}

static int is_open_delimiter(
	const struct pair* pairs,
	size_t pair_count,
	uint32_t c,
	char* close)
{
	for (size_t i = 0; i < pair_count; i++) {
		if (c == (unsigned char)pairs[i].open &&
			pairs[i].open != pairs[i].close)
		{
			if (close) {
				*close = pairs[i].close;
			}

			return 1;
		}
	}

	return 0;
}

static int is_close_delimiter(
	const struct pair* pairs,
	size_t pair_count,
	uint32_t c,
	char* open)
{
	for (size_t i = 0; i < pair_count; i++) {
		if (c == (unsigned char)pairs[i].close &&
			pairs[i].open != pairs[i].close)
		{
			if (open) {
				*open = pairs[i].open;
			}

			return 1;
		}
	}

	return 0;
}

static int must_ignore_token(
	const struct token* tokens,
	size_t ntokens,
	size_t x,
	size_t* token_begin,
	size_t* token_end)
{
	for (size_t i = 0; i < ntokens; i++) {
		const struct token* token = &tokens[i];

		if ((token->highlight == HL_STRING ||
			 token->highlight == HL_CHAR ||
			 token->highlight == HL_COMMENT) &&
			x >= token->begin && x <= token->end)
		{
			if (token_begin) {
				*token_begin = token->begin;
			}

			if (token_end) {
				*token_end = token->end;
			}

			return 1;
		}
	}

	return 0;
}

static int find_for_open_delimiter(
	Editor* editor, Position start, char open, char close)
{
	size_t depth = 1;
	int has_lexer = (editor_get_actual_file(editor)->lexer != NULL);

	for (size_t y = start.y + 1; y-- > 0;) {
		const u32string* line = file_get_line_text_const(
			&editor_get_actual_file(editor)->file, y);

		size_t size = u32string_size(line);

		if (size == 0) {
			continue;
		}

		struct token line_tokens[MAX_LINE_TOKENS];
		size_t line_ntokens = 0;
		int has_tokens = 0;
		if (has_lexer) {
			has_tokens = editor_file_tokenize_line(
				editor_get_actual_file(editor),
				y,
				line_tokens,
				MAX_LINE_TOKENS,
				&line_ntokens);
		}

		size_t x = (y == start.y)
			? (start.x == size) ? start.x : start.x + 1
			: size;

		for (; x-- > 0;) {
			size_t token_begin;

			if (has_tokens &&
				must_ignore_token(
					line_tokens, line_ntokens, x, &token_begin, NULL))
			{
				x = token_begin;
				continue;
			}

			uint32_t c = u32string_char(line, x);

			if (c == (unsigned char)open) {
				depth--;
			}

			else if (c == (unsigned char)close) {
				depth++;
			}

			if (depth == 0) {
				editor_cursor_move(editor, (Position){x + 1, y});

				if (editor->debug_mode) {
					log_write(
						&editor->log,
						"find_for_open_delimiter: found at "
						"(%zu, %zu)",
						x,
						y);
				}

				return 1;
			}
		}
	}

	return 0;
}

static int find_for_close_delimiter(
	Editor* editor, Position start, char open, char close)
{
	size_t depth = 1;
	size_t lines =
		file_num_lines(&editor_get_actual_file(editor)->file);
	int has_lexer = (editor_get_actual_file(editor)->lexer != NULL);

	for (size_t y = start.y; y < lines; y++) {
		struct token line_tokens[MAX_LINE_TOKENS];
		size_t line_ntokens = 0;
		int has_tokens = 0;
		if (has_lexer) {
			has_tokens = editor_file_tokenize_line(
				editor_get_actual_file(editor),
				y,
				line_tokens,
				MAX_LINE_TOKENS,
				&line_ntokens);
		}

		const u32string* line = file_get_line_text_const(
			&editor_get_actual_file(editor)->file, y);

		size_t size = u32string_size(line);

		if (size == 0) {
			continue;
		}

		size_t x = (y == start.y) ? start.x : 0;

		for (; x < size; x++) {
			size_t token_end;

			if (has_tokens &&
				must_ignore_token(
					line_tokens, line_ntokens, x, NULL, &token_end))
			{
				x = token_end;
				continue;
			}

			uint32_t c = u32string_char(line, x);


			if (c == (unsigned char)close) {
				depth--;
			}

			else if (c == (unsigned char)open) {
				depth++;
			}

			if (depth == 0) {
				editor_cursor_move(editor, (Position){x, y});

				if (editor->debug_mode) {
					log_write(
						&editor->log,
						"find_for_close_delimiter: found at "
						"(%zu, %zu)",
						x,
						y);
				}

				return 1;
			}
		}
	}

	return 0;
}

static int find_actual_block(
	Editor* editor,
	Position start,
	const struct pair* pairs,
	size_t pair_count,
	int pos_x_equals_size)
{
	size_t lines =
		file_num_lines(&editor_get_actual_file(editor)->file);

	char open = '\0', close = '\0';
	int has_lexer = (editor_get_actual_file(editor)->lexer != NULL);

	size_t depth = 1;

	for (size_t y = start.y + 1; y-- > 0;) {
		struct token line_tokens[MAX_LINE_TOKENS];
		size_t line_ntokens = 0;
		int has_tokens = 0;
		if (has_lexer) {
			has_tokens = editor_file_tokenize_line(
				editor_get_actual_file(editor),
				y,
				line_tokens,
				MAX_LINE_TOKENS,
				&line_ntokens);
		}

		const u32string* line = file_get_line_text_const(
			&editor_get_actual_file(editor)->file, y);

		size_t size = u32string_size(line);

		if (size == 0) {
			continue;
		}

		size_t x = (y == start.y) ? start.x + 1 : size;

		for (; x-- > 0;) {
			size_t token_begin;

			if (has_tokens &&
				must_ignore_token(
					line_tokens, line_ntokens, x, &token_begin, NULL))
			{
				x = token_begin;
				continue;
			}

			uint32_t c = u32string_char(line, x);

			if (is_open_delimiter(pairs, pair_count, c, &close)) {
				depth--;
			}

			else if (is_close_delimiter(pairs, pair_count, c, &open))
			{
				depth++;
			}

			if (depth == 0) {
				if (x == start.x && !pos_x_equals_size &&
					y == start.y)
				{
					depth++;
					continue;
				}

				open = c;

				size_t new_y = y;
				size_t new_x = x;

				if (x == size - 1 && y == lines - 1) {
					return 0;
				}

				if (x == size - 1 && y < lines - 1) {
					new_y = y + 1;
					new_x = 0;
				}

				else if (x < size - 1) {
					new_x = x + 1;
				}

				return find_for_close_delimiter(
					editor, (Position){new_x, new_y}, open, close);
			}
		}
	}

	return 0;
}

/// --- FIND BLOCK ---


/*

Will find, if it exists, the delimiters enclosing*
the cursor and move the cursor to:

1) The closing delimiter if the actual char is an
opening delimiter itself
2) The opening delimiter if the actual char is an
closing delimiter itself
3) The first closing delimiter found starting
from the cursor position

The cursor must not move if not inside a block.

* ENCLOSING is important because the cursor
must be inside the block for the block to be detected.
For example, assume the following text and that
'|' represents the current cursor position:

" main(|hello) "

after the function, the cursor must move to:

" main(hello|) "

but the cursor will not move to the previous position if
it is in this position:

"main|(hello)"

because the program will consider that the cursor is
outside the (hello) block.

-- EXPECTED BEHAVIOR -- :

Assume that '|' represents the current cursor position and the
following text inside a file:

"
int main(void) {|
	printf("it was really fun implementing this function :) \n");

	return 69;
}
"

the expected behavior is for the cursor to move to:

"
int main(void) {
	printf("it was really fun implementing this function :) \n");

	return 69;
|}
"

of if the cursor is at:

"
int main(void) {
	|printf("it was really fun implementing this function :) \n");

	return 69;
}
"

the behavior should also be:

"
int main(void) {
	printf("it was really fun implementing this function :) \n");

	return 69;
|}
"

however, if the cursor is at:

"
int main(void) {
	printf("it was really |fun implementing this function :) \n");

	return 69;
}
"

the behavior should be:

"
int main(void) {
	printf("it was really fun implementing this function :) \n"|);

	return 69;
}
"

and not:

"
int main(void) {
	printf("it was really fun implementing this function :|) \n");

	return 69;
}
"

Therefore, if a lexer exists, the function must skip
the search if the control indices fall within an
HL_STRING token, or similar token whose internal
delimiter should be ignored.

*/
int editor_find_actual_block(Editor* editor)
{
	if (!editor_get_actual_file(editor)->language ||
		!editor_get_actual_file(editor)->language->rules ||
		!editor_get_actual_file(editor)->language->rules->pairs)
	{
		return 0;
	}

	Position pos = editor->cursor.pos;

	uint32_t actual_char;

	int pos_x_equals_size = 0;

	{
		const u32string* line = file_get_line_text_const(
			&editor_get_actual_file(editor)->file, pos.y);

		size_t size = u32string_size(line);

		if (pos.x > size) {
			return 0;
		}

		if (pos.x == size && size > 0) {
			pos_x_equals_size = 1;
			pos.x = size - 1;
		}

		actual_char =
			(size == 0) ? '\0' : u32string_char(line, pos.x);
	}

	char complement = '\0';

	const struct pair* pairs =
		editor_get_actual_file(editor)->language->rules->pairs;

	size_t pair_count =
		editor_get_actual_file(editor)->language->rules->pair_count;

	if (is_close_delimiter(
			pairs, pair_count, actual_char, &complement) &&
		!pos_x_equals_size)
	{
		if (pos.x == 0) {
			if (pos.y == 0) {
				return 0;
			}

			else {
				pos.y--;
				pos.x = file_size_line(
					&editor_get_actual_file(editor)->file, pos.y);
			}
		}

		else {
			pos.x--;
		}

		return find_for_open_delimiter(
			editor, pos, complement, actual_char);
	}

	// will find the next closing delimiter
	else {
		return find_actual_block(
			editor, pos, pairs, pair_count, pos_x_equals_size);
	}
}


// -- MATCH --

void editor_match(Editor* editor)
{
	if (editor->sel.active) {
		if (editor->sel.start.y != editor->sel.end.y) {
			prompt_init(
				&editor->status_bar,
				PROMPT_MULTILINE_ON_MATCH,
				PT_INFO);

			return;
		}

		// start.y == end.y
		if (editor->sel.start.x == editor->sel.end.x) {
			prompt_init(
				&editor->status_bar, PROMPT_EMPTY_ON_MATCH, PT_INFO);

			return;
		}

		editor->selecting = 0;
		size_t start = (editor->sel.start.x < editor->sel.end.x)
			? editor->sel.start.x
			: editor->sel.end.x;

		size_t size = (start == editor->sel.start.x)
			? (editor->sel.end.x - editor->sel.start.x)
			: (editor->sel.start.x - editor->sel.end.x);

		if (size == 0) {
			return;
		}

		const u32string* line = file_get_line_text_const(
			&editor_get_actual_file(editor)->file,
			editor->sel.start.y);

		u32string pattern =
			u32string_slice(line, start, start + size);

		int found = editor_find_next_pattern_match(
			editor, editor->sel.end, &pattern, 1);

		if (!found) {
			prompt_init(
				&editor->status_bar, PROMPT_NOT_FOUND, PT_INFO);
		}

		u32string_free(&pattern);
	}

	else {
		editor_select_word(editor);
	}
}
