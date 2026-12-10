/// @file edit.c
///
/// @brief Implementation of editor actions

#include <assert.h>

#include "editor/core/action.h"

/// @brief Merge ou push a operation
///
/// First try to merge the operation with the one at
/// the top of stack; if thats not possible, perform
/// a push.
///
/// @param editor Pointer to a @b Editor
/// @param op Pointer to the @b Operation
/// @param is_word IsWordChar function
static void
try_merge_operation(Editor* editor, Operation* op, IsWordChar is_word)
{
	if (!op || !is_word) {
		return;
	}

	Operation* last =
		stack_peek(&editor_get_actual_file(editor)->undo);

	stack_clear(&editor_get_actual_file(editor)->redo);

	if (operation_can_merge(last, op, is_word)) {
		operation_merge(last, op);
	}

	else {
		stack_push(&editor_get_actual_file(editor)->undo, op);
	}
}


// --- INSERT ---

/// @details
///
/// This function does much more than simply add a character.
///
/// It should also create an operation and add it to the
/// undo/redo stack. In the process, it also needs
/// to check whether it's possible to merge the operation
/// with the one at the top of the stack.
int editor_insert_char(
	Editor* editor, uint32_t c, Result* result, int show_error)
{
	result_ok(result);

	if (editor_get_actual_file(editor)->readonly) {
		result_set_error(
			result,
			ERROR_FILE_READ_ONLY,
			"editor_insert_char: file is read-only");

		if (show_error && result) {
			prompt_init(
				&editor->status_bar, PROMPT_READONLY, PT_INFO);
		}

		return EIE_NOT_FATAL_ERROR;
	}

	Position cursor_remove = editor->cursor.pos;

	int ret = file_insert_char(
		&editor_get_actual_file(editor)->file, editor->cursor.pos, c);

	if (ret < 0) {
		result_set_error(
			result,
			ERROR_FILE_HANDLE,
			"editor_insert_char: failed to insert character");

		if (show_error && result) {
			prompt_init(
				&editor->status_bar, result_reason(result), PT_INFO);
		}

		return ret;
	}

	editor_selection_clear(editor);

	editor_move_cursor_right(editor);

	Position cursor_insert = editor->cursor.pos;
	Position start = cursor_remove;
	Position end = cursor_insert;
	u32string text = u32string_from_raw_copy(&c, 1);

	Operation op = operation_create_insert(
		start, end, cursor_remove, cursor_insert, text);

	try_merge_operation(editor, &op, editor_get_IsWordChar(editor));

	if (editor->debug_mode) {
		log_write(&editor->log, "editor_insert_char: SUCCESS");
	}

	return 0;
}


/// @details
///
/// If File::use_spaces is true, inserts File::tab_size spaces,
/// otherwise, add a single tab character.
int editor_insert_tab(Editor* editor, Result* result, int show_error)
{
	result_ok(result);

	if (editor_get_actual_file(editor)->readonly) {
		result_set_error(
			result,
			ERROR_FILE_READ_ONLY,
			"editor_insert_tab: file is read-only");

		if (show_error && result) {
			prompt_init(
				&editor->status_bar, PROMPT_READONLY, PT_INFO);
		}

		return EIE_NOT_FATAL_ERROR;
	}

	Position cursor_remove = editor->cursor.pos;

	u32string* line_text = file_get_line_text(
		&editor_get_actual_file(editor)->file, editor->cursor.pos.y);

	u32string text;
	size_t move;

	if (editor_get_actual_file(editor)->file.use_spaces) {
		text = u32string_new();

		size_t tab_size =
			editor_get_actual_file(editor)->file.tab_size;

		for (size_t i = 0; i < tab_size; i++) {
			u32string_push(&text, U' ');

			u32string_insert(
				line_text, U' ', i + editor->cursor.pos.x);
		}

		move = tab_size;
	}

	else {
		text = u32string_from("\t");

		u32string_insert(line_text, U'\t', editor->cursor.pos.x);

		move = 1;
	}

	editor_cursor_move(
		editor,
		(Position){editor->cursor.pos.x + move,
				   editor->cursor.pos.y});

	file_set_line_dirty(
		&editor_get_actual_file(editor)->file, editor->cursor.pos.y);

	file_set_has_dirty_line(&editor_get_actual_file(editor)->file);

	Position cursor_insert = editor->cursor.pos;
	Position start = cursor_remove;
	Position end = editor->cursor.pos;

	Operation op = operation_create_insert(
		start, end, cursor_remove, cursor_insert, text);

	stack_clear(&editor_get_actual_file(editor)->redo);
	stack_push(&editor_get_actual_file(editor)->undo, &op);

	editor_get_actual_file(editor)->file.dirty = 1;


	if (editor->debug_mode) {
		log_write(&editor->log, "editor_insert_tab: SUCCESS");
	}

	return EIE_OK;
}


// helper for editor_insert_newline
static int only_insert_a_newline(Editor* editor)
{
	/*
	asd| or as|d
	*/
	Position cursor_remove = editor->cursor.pos;

	int ret = file_insert_newline(
		&editor_get_actual_file(editor)->file,
		editor->cursor.pos,
		NULL);


	/*
	asd
	|

	or

	as
	|d
	*/

	if (ret < 0) {
		return ret;
	}

	editor_cursor_move(
		editor, (Position){0, editor->cursor.pos.y + 1});

	Position cursor_insert = editor->cursor.pos;
	Position start = cursor_remove;
	Position end = editor->cursor.pos;

	u32string text = u32string_from((char[]){'\n', '\0'});

	Operation op = operation_create_insert(
		cursor_remove, cursor_insert, start, end, text);

	stack_clear(&editor_get_actual_file(editor)->redo);
	stack_push(&editor_get_actual_file(editor)->undo, &op);

	return ret;
}


/// @brief Insert newline handling symmetric delimiters
///
/// Indents the current line, inserts a newline containing
/// the close delimiter and indents it too
///
/// @param editor Pointer to a @b Editor
/// @param cursor_remove Initial position of the cursor
///
/// @return Negative indicates failure
///
/// @warn @b cursor_remove does not indicate where
/// the cursor is currently, but rather the initial
/// position from when @b editor_insert_newline was
/// called
static int
insert_delimiter_pair(Editor* editor, Position cursor_remove)
{
	/*

	{ // already correct
	|}

	*/
	int use_spaces = editor_get_actual_file(editor)->file.use_spaces;

	size_t indent;
	size_t tab_size = editor_get_actual_file(editor)->file.tab_size;


	{
		const u32string* prev_text = file_get_line_text_const(
			&editor_get_actual_file(editor)->file,
			editor->cursor.pos.y - 1);

		indent = u32string_get_indent(
			prev_text, editor_get_actual_file(editor)->file.tab_size);
	}

	size_t new_indent = indent + tab_size;

	int ret;

	{
		u32string* text = file_get_line_text(
			&editor_get_actual_file(editor)->file,
			editor->cursor.pos.y);

		u32string_set_indent(
			text,
			new_indent,
			editor_get_actual_file(editor)->file.tab_size,
			use_spaces);
		editor->cursor.pos.x += u32string_get_indent_size(text);
	}

	ret = file_insert_newline(
		&editor_get_actual_file(editor)->file,
		editor->cursor.pos,
		NULL);

	if (ret < 0) {
		return ret;
	}

	editor->cursor.pos.y++;

	u32string* closing = file_get_line_text(
		&editor_get_actual_file(editor)->file, editor->cursor.pos.y);

	u32string_set_indent(
		closing,
		indent,
		editor_get_actual_file(editor)->file.tab_size,
		use_spaces);

	editor_cursor_move(
		editor,
		(Position){u32string_get_indent_size(file_get_line_text(
					   &editor_get_actual_file(editor)->file,
					   editor->cursor.pos.y - 1)),
				   editor->cursor.pos.y - 1});

	Position cursor_insert = editor->cursor.pos;

	Position start = cursor_remove;
	Position end = (Position){u32string_get_indent_size(closing),
							  editor->cursor.pos.y + 1};

	u32string text = u32string_from((char[]){'\n', '\0'});

	u32string prefix = u32string_new();
	u32string_set_indent(
		&prefix,
		new_indent,
		editor_get_actual_file(editor)->file.tab_size,
		use_spaces);
	u32string_append_raw(
		&text,
		u32string_into_ptr_const(&prefix),
		u32string_size(&prefix));
	u32string_free(&prefix);

	u32string_push(&text, U'\n');

	Operation op = operation_create_insert(
		start, end, cursor_remove, cursor_insert, text);

	stack_clear(&editor_get_actual_file(editor)->redo);
	stack_push(&editor_get_actual_file(editor)->undo, &op);

	return ret;
}


/// @brief Whether @b c is an open delimiter with
/// @b auto_indent
///
/// @param editor Pointer to a @b Editor
/// @param c Character being analyzed
///
/// @return 1 means true
static int
is_open_delimiter_with_auto_indent(Editor* editor, uint32_t c)
{
	const struct language_rules* rules = editor_get_rules(editor);

	if (!rules) {
		return 0;
	}

	for (size_t i = 0; i < rules->pair_count; i++) {
		if (c == (unsigned char)rules->pairs[i].open &&
			rules->pairs[i].auto_indent)
		{
			return 1;
		}
	}

	return 0;
}


/// @brief Whether the @b line has a open delimiter
///
/// @param editor Pointer to a @b Editor
/// @param x Start position
/// @param line Line
///
/// @return 1 means true
static int has_open_delimiter_in_line(
	Editor* editor, size_t x, const u32string* line)

{
	if (x == 0) {
		return 0;
	}

	for (size_t i = 1; i <= x; i++) {
		uint32_t c = u32string_char(line, x - i);

		if (is_open_delimiter_with_auto_indent(editor, c)) {
			return 1;
		}

		else if (u32_isspace(c)) {
			continue;
		}

		else {
			return 0;
		}
	}

	return 0;
}


/// @brief Insert a newline and indent it
///
/// Also creates an insert operation
///
/// @b prev_has_open_delimiter is used in order
/// to now whether the previous line has a open
/// delimiter. In this case, the current line
/// will have one extra level of indentation.
/// This behavior brought with it potentially undesirable
/// side effects. For example:
///
/// before: ({|))     , "|" is the cursor, the rest are delimiters
/// after:  ({\n\t|))
///
/// Even if the cursor is not between symmetric delimiters,
/// th newline will have an extra indentation level.
///
/// There is, however, a nasty little catch. The attentive
/// reader knows that this function is called when the
/// cursor is not between symmetric delimiters. So why
/// is the existence of an open delimiter relevant?
/// This decision is consequence of the following design choice:
///
/// before: {|     , "|" is the cursor, "{" is an open delimiter
/// after:  {\n\t|
///
/// That is: when the cursor is positioned immediately after
/// an opening delimiter, a new line should have an addtional
/// level of indentation; this level of indentation would
/// function like the indentation that defines the function's
/// block if the language used the off-side rule to defines
/// its blocks
///
/// @param editor Pointer to a @b Editor
/// @param cursor_remove Initial cursor position
///
/// @warn @b cursor_remove does not indicate where
/// the cursor is currently, but rather the initial
/// position from when @b editor_insert_newline was
/// called
static void
insert_newline_and_indent(Editor* editor, Position cursor_remove)
{
	/*
	\tasd // already correct
	|
	*/
	int use_spaces = editor_get_actual_file(editor)->file.use_spaces;

	size_t indent;
	size_t tab_size = editor_get_actual_file(editor)->file.tab_size;

	int prev_has_open_delimiter = 0;

	{
		u32string* prev_text = file_get_line_text(
			&editor_get_actual_file(editor)->file,
			editor->cursor.pos.y - 1);

		indent = u32string_get_indent(
			prev_text, editor_get_actual_file(editor)->file.tab_size);

		prev_has_open_delimiter = has_open_delimiter_in_line(
			editor, u32string_size(prev_text), prev_text);
	}

	size_t new_indent =
		(prev_has_open_delimiter) ? indent + tab_size : indent;

	u32string prefix = u32string_new();
	u32string_set_indent(
		&prefix,
		new_indent,
		editor_get_actual_file(editor)->file.tab_size,
		use_spaces);

	size_t new_indent_size = u32string_get_indent_size(&prefix);

	{
		// Imagine: prev = hello and text = \tworld
		// therefore, new_indent = 0, new_indent_size = 0
		u32string* text = file_get_line_text(
			&editor_get_actual_file(editor)->file,
			editor->cursor.pos.y);

		// Calling u32string_set_indent with the sum
		// new_indent + u32string_get_indent(text) would not
		// be entirely correct, as the indentation format
		// of text might end up changing. for example:
		// new_indent = 4, indent(text) = 4, text = "    hello", tab_size = 4, ie
		// the 4 indentation in the text consists of 4 spaces.
		// If use_spaces = 0, then these 4 spaces will become a \t.
		// Therefore, add_indent is called to preserve this indentation
		u32string_add_indent(
			text,
			new_indent,
			editor_get_actual_file(editor)->file.tab_size,
			use_spaces);
	}

	editor_cursor_move(
		editor, (Position){new_indent_size, editor->cursor.pos.y});

	Position cursor_insert = editor->cursor.pos;
	Position start = cursor_remove;
	Position end = editor->cursor.pos;

	u32string text = u32string_from((char[]){'\n', '\0'});

	u32string_append_raw(
		&text,
		u32string_into_ptr_const(&prefix),
		u32string_size(&prefix));
	u32string_free(&prefix);

	Operation op = operation_create_insert(
		start, end, cursor_remove, cursor_insert, text);

	stack_clear(&editor_get_actual_file(editor)->redo);
	stack_push(&editor_get_actual_file(editor)->undo, &op);
}


/// @brief Whether @b current and @b prev form a pair
/// of delimiters with @b auto_indent
///
/// @b prev probably is going to be an open delimiter,
/// while @b current will be a close delimiter
///
/// The name "current" is used because it refers to
/// the character over which the cursor is currently
/// positioned.
///
/// @param editor Pointer to a @b Editor
/// @param prev Immediately preceding character
/// @param current Actual character
///
/// @return 1 means true
static int is_between_delimiter_with_auto_indent(
	Editor* editor, uint32_t prev, uint32_t current)
{
	const struct language_rules* rules = editor_get_rules(editor);

	if (!rules) {
		return 0;
	}

	for (size_t i = 0; i < rules->pair_count; i++) {
		if (prev == (unsigned char)rules->pairs[i].open &&
			current == (unsigned char)rules->pairs[i].close &&
			rules->pairs[i].auto_indent)
		{
			return 1;
		}
	}

	return 0;
}


/// @details
///
/// This function is complex as ****
///
/// This complexity arises primarily from the existence
/// of language plugins, which add additional types
/// operations after inserting a newline:
///
/// - If the cursor is between symmetric delimiters with
/// auto_indent defined by the plugin, the operation
/// will insert a new extra line and extra indentations
/// so that the final result is something like:
///
/// before: {|}       , "|" indicates the position of the cursor
/// after:: {\n\t|\n} , "|" indicates the position of the cursor
///
/// Obviously, the content of the line before, between and after
/// the delimiters needs to be corrected in the proper way.
///
/// - If the plugin is using the auto_indent setting, then
/// all newlines must follow the indentation of the previous
/// line:
///
/// before: \thello|    , "|" indicates the position of the cursor
/// after:  \thello\n\t|, "|" indicates the position of the ...
///
/// If the file does not have a language plugin or if
/// @b ignore_autoindent is set to @b true, a new line
/// will be added in the standard way.
///
/// The responsabilities of the function are divided into
/// a few of smaller functions:
///
/// - is_between_delimiter_with_auto_indent
/// - insert_newline_and_indent
/// - has_open_delimiter_in_line
/// - is_open_delimiter_with_auto_indent
/// - insert_delimiter_pair
/// - only_insert_a_newline
///
/// LOL
int editor_insert_newline(
	Editor* editor,
	int ignore_autoindent,
	Result* result,
	int show_error)
{
	result_ok(result);

	if (editor_get_actual_file(editor)->readonly) {
		result_set_error(
			result,
			ERROR_FILE_READ_ONLY,
			"editor_insert_newline: file is read-only");

		if (show_error && result) {
			prompt_init(
				&editor->status_bar, PROMPT_READONLY, PT_INFO);
		}

		return EIE_NOT_FATAL_ERROR;
	}


	const struct language_rules* rules = editor_get_rules(editor);

	int ret = EIE_OK;

	if (ignore_autoindent || !rules || !rules->auto_indent) {
		ret = only_insert_a_newline(editor);

		if (ret < 0) {
			result_set_error(
				result,
				ERROR_FILE_HANDLE,
				"editor_insert_newline: "
				"failed to insert newline");

			if (show_error && result) {
				prompt_init(
					&editor->status_bar,
					result_reason(result),
					PT_INFO);
			}

			return ret;
		}

		if (editor->debug_mode) {
			log_write(&editor->log, "editor_insert_newline: SUCCESS");
		}

		return 0;
	}

	int is_delimiter_pair = 0;

	{
		const u32string* line_text = file_get_line_text_const(
			&editor_get_actual_file(editor)->file,
			editor->cursor.pos.y);

		// LOL
		is_delimiter_pair =
			(editor->cursor.pos.x > 0 &&
			 editor->cursor.pos.x < u32string_size(line_text)) &&
			is_between_delimiter_with_auto_indent(
				editor,
				u32string_char(line_text, editor->cursor.pos.x - 1),
				u32string_char(line_text, editor->cursor.pos.x));
	}

	editor_selection_clear(editor);

	// file->dirty = 1
	ret = file_insert_newline(
		&editor_get_actual_file(editor)->file,
		editor->cursor.pos,
		NULL);

	if (ret < 0) {
		result_set_error(
			result,
			ERROR_FILE_HANDLE,
			"editor_insert_newline: failed to insert newline");
		if (show_error && result) {
			prompt_init(
				&editor->status_bar, result_reason(result), PT_INFO);
		}
		return ret;
	}

	Position cursor_remove = editor->cursor.pos;

	editor->cursor.pos.y++;
	editor->cursor.pos.x = 0;

	if (is_delimiter_pair) {
		ret = insert_delimiter_pair(editor, cursor_remove);

		if (ret < 0) {
			return ret;
		}
	}

	else {
		insert_newline_and_indent(editor, cursor_remove);
	}

	if (editor->debug_mode) {
		log_write(&editor->log, "editor_insert_newline: SUCCESS");
	}

	return ret;
}


// --- DELETE ---


/// @brief Delete the content delimited by the selection
///
/// @param editor Pointer to a @b Editor
/// @param result Pointer to a @b Result
///
/// @return Negative indicates failure
static int delete_selection(Editor* editor, Result* result)
{
	if (editor->selecting) {
		editor->selecting = 0;
	}

	Position a, b;
	selection_normalize(&editor->sel, &a, &b);

	Position cursor_insert = b;
	Position cursor_remove = a;

	Clipboard cb = clipboard_new();

	int ret = file_copy_selection(
		&editor_get_actual_file(editor)->file,
		&cb,
		&editor->sel,
		result);

	if (ret < 0) {
		clipboard_free(&cb);

		return ret;
	}

	ret = file_delete_selection(
		&editor_get_actual_file(editor)->file, &editor->sel, result);

	if (ret < 0) {
		clipboard_free(&cb);
		return ret;
	}

	if (ret == EIE_NOT_AN_ERROR) {
		clipboard_free(&cb);
		return EIE_OK;
	}

	editor->cursor.pos = a;
	editor_cursor_update(editor);

	Position start = a;
	Position end = b;

	u32string text = u32string_clone(&cb.text);

	Operation op = operation_create_delete(
		start, end, cursor_remove, cursor_insert, text);

	clipboard_free(&cb);

	stack_clear(&editor_get_actual_file(editor)->redo);
	stack_push(&editor_get_actual_file(editor)->undo, &op);

	return EIE_OK;
}


/// @brief Delete a delimiter pair
///
/// The pair in question must have @b auto_complete
///
/// @param editor Pointer to a @b Editor
/// @param result Pointer to a @b Result
///
/// @return Negative indicates failure
///
/// @invariant The size of a delimiter must be equal
/// to 1
static int delete_delimiter_pair(Editor* editor, Result* result)
{
	int ret = EIE_OK;
	Position cursor_insert = editor->cursor.pos;

	uint32_t open;
	uint32_t close;

	{
		const u32string* text = file_get_line_text_const(
			&editor_get_actual_file(editor)->file,
			editor->cursor.pos.y);

		open = u32string_char(text, editor->cursor.pos.x - 1);
		close = u32string_char(text, editor->cursor.pos.x);
	}

	// the size of a delimiter is assumed to be equal
	// to 1

	editor->cursor.pos.x--; // x > 0, true

	for (size_t i = 0; i < 2; i++) {
		ret = file_delete_char(
			&editor_get_actual_file(editor)->file,
			(Position){editor->cursor.pos.x + 1,
					   editor->cursor.pos.y});

		if (ret < 0) {
			result_set_error(
				result,
				ERROR_FILE_HANDLE,
				"delete_delimiter_pair: failed to delete a char");

			return EIE_FATAL_ERROR;
		}
	}

	editor_cursor_update(editor);

	Position cursor_remove = editor->cursor.pos;
	Position start = editor->cursor.pos;
	Position end =
		(Position){editor->cursor.pos.x + 2, editor->cursor.pos.y};

	u32string text = u32string_from((char[]){open, close, '\0'});

	Operation op = operation_create_delete(
		start, end, cursor_remove, cursor_insert, text);

	stack_clear(&editor_get_actual_file(editor)->redo);
	stack_push(&editor_get_actual_file(editor)->undo, &op);

	return EIE_OK;
}


/// @brief Delete a single char
///
/// @param editor Pointer to a @b Editor
/// @param result Pointer to a @b Result
///
/// @return Negative indicates failure
///
/// @note Mergeable operation
static int delete_single_char(Editor* editor, Result* result)
{
	int ret = EIE_OK;
	Position cursor_insert = editor->cursor.pos;

	const u32string* line = file_get_line_text_const(
		&editor_get_actual_file(editor)->file, editor->cursor.pos.y);
	size_t start_x = grapheme_prev(line, editor->cursor.pos.x);
	size_t len = 0;
	(void)grapheme_cluster_width(
		line,
		start_x,
		0,
		editor_get_actual_file(editor)->file.tab_size,
		&len);
	if (len == 0) {
		len = 1;
	}

	u32string text = u32string_slice(line, start_x, start_x + len);

	for (size_t i = 0; i < len; i++) {
		ret = file_delete_char(
			&editor_get_actual_file(editor)->file,
			(Position){start_x + 1, editor->cursor.pos.y});
		if (ret < 0) {
			u32string_free(&text);
			result_set_reason(
				result,
				"delete_single_char: failed to delete the char");
			return ret;
		}
	}

	editor_cursor_move(
		editor, (Position){start_x, editor->cursor.pos.y});

	Position cursor_remove = editor->cursor.pos;
	Position start = editor->cursor.pos;
	Position end = (Position){start.x + len, start.y};

	Operation op = operation_create_delete(
		start, end, cursor_remove, cursor_insert, text);

	try_merge_operation(editor, &op, editor_get_IsWordChar(editor));

	return ret;
}


/// @brief Delete a newline
///
/// "delete a newline" means delete the current line
/// in File::lines and merge the potential content
/// that still remains on the line, along with the previous
/// line
///
/// @param editor Pointer to a @b Editor
/// @param editor Pointer to a @b Result
///
/// @return Negative indicates failure
int delete_newline(Editor* editor, Result* result)
{
	int ret = EIE_OK;
	Position cursor_insert = editor->cursor.pos;

	size_t prev_size = file_size_line(
		&editor_get_actual_file(editor)->file,
		editor->cursor.pos.y - 1);

	ret = file_merge_lines(
		&editor_get_actual_file(editor)->file,
		editor->cursor.pos.y,
		result);

	if (ret < 0) {
		return ret;
	}

	editor_cursor_move(
		editor, (Position){prev_size, editor->cursor.pos.y - 1});

	Position cursor_remove = editor->cursor.pos;
	Position start = editor->cursor.pos;
	Position end = (Position){0, start.y + 1};

	u32string text = u32string_from((char[]){'\n', '\0'});

	Operation op = operation_create_delete(
		start, end, cursor_remove, cursor_insert, text);

	stack_clear(&editor_get_actual_file(editor)->redo);
	stack_push(&editor_get_actual_file(editor)->undo, &op);

	return EIE_OK;
}


/// @brief Whether @b prev and @b current are symmetric
/// delimiters with @b auto_complete
///
/// @param editor Pointer to a @b Editor
/// @param prev Immediately previous character
/// @param current Current character
///
/// @return 1 means true
static int is_between_delimiters_with_auto_complete(
	Editor* editor, char prev, char current)
{
	const struct language_rules* rules = editor_get_rules(editor);

	if (!rules) {
		return 0;
	}

	for (size_t i = 0; i < rules->pair_count; i++) {
		if (prev == rules->pairs[i].open &&
			current == rules->pairs[i].close &&
			rules->pairs[i].auto_complete)
		{
			return 1;
		}
	}

	return 0;
}


/// @details
///
/// The existence of language plugins complicates this
/// function, which is already attempting to handle
/// selections and other cases.
///
/// If the cursor is between symmetric delimiters
/// with auto_complete enabled, both characters
/// will be deleted
///
/// The responsabilities of this function are divided
/// into smaller functions:
///
/// - is_between_delimiters_with_auto_complete
/// - delete_newline
/// - delete_single_char
/// - delete_delimiter_pair
/// - delete_selection
int editor_delete_char_or_selection(
	Editor* editor,
	char prev, // used only if !editor->sel.active
	char current,
	Result* result,
	int show_error)
{
	result_ok(result);

	if (editor_get_actual_file(editor)->readonly) {
		result_set_error(
			result,
			ERROR_FILE_READ_ONLY,
			"editor_delete_char_or_selection: "
			"file is read-only");

		if (show_error && result) {
			prompt_init(
				&editor->status_bar, PROMPT_READONLY, PT_INFO);
		}

		return EIE_NOT_FATAL_ERROR;
	}

	int ret = EIE_OK;

	if (editor->sel.active) {
		ret = delete_selection(editor, result);
	}

	else {
		if (editor->cursor.pos.x > 0) {
			if (editor_get_actual_file(editor)->language &&
				is_between_delimiters_with_auto_complete(
					editor, prev, current))
			{
				ret = delete_delimiter_pair(editor, result);
			}

			else {
				ret = delete_single_char(editor, result);
			}
		}

		// newline
		else if (
			editor->cursor.pos.y > 0 &&
			editor->cursor.pos.y <
				file_num_lines(&editor_get_actual_file(editor)->file))
		{
			ret = delete_newline(editor, result);
		}
	}

	if (ret < 0) {
		if (show_error && result) {
			prompt_init(
				&editor->status_bar, result_reason(result), PT_INFO);
		}

		return ret;
	}

	if (editor->debug_mode) {
		log_write(
			&editor->log, "editor_delete_char_or_selection: SUCCESS");
	}

	return ret;
}


int editor_del_from_cursor_left(
	Editor* editor, Result* result, int show_error)
{
	result_ok(result);

	if (editor_get_actual_file(editor)->readonly) {
		result_set_error(
			result,
			ERROR_FILE_READ_ONLY,
			"editor_del_from_cursor_left: file is read-only");

		if (show_error && result) {
			prompt_init(
				&editor->status_bar, PROMPT_READONLY, PT_INFO);
		}

		return EIE_NOT_FATAL_ERROR;
	}

	const u32string* line = file_get_line_text_const(
		&editor_get_actual_file(editor)->file, editor->cursor.pos.y);
	cursor_snap_to_grapheme(&editor->cursor, line);

	if (editor->cursor.pos.x == 0) {
		return EIE_NOT_AN_ERROR;
	}

	Selection editor_sel = editor->sel;
	int selection_active = editor_sel.active;
	int selecting = editor->selecting;

	editor_selection_clear(editor);
	selection_start(&editor->sel, POS_ZERO);

	editor->sel.start = (Position){0, editor->cursor.pos.y};

	editor->sel.end =
		(Position){editor->cursor.pos.x, editor->cursor.pos.y};

	int ret = editor_delete_char_or_selection(
		editor,
		'\0', // whatever
		'\0', // whatever
		result,
		show_error);

	if (ret < 0) {
		return ret;
	}

	if (selection_active) {
		editor->sel = editor_sel;
		editor->selecting = selecting;
	}

	else {
		editor_selection_clear(editor);
	}

	if (editor->debug_mode) {
		log_write(
			&editor->log, "editor_del_from_cursor_left: SUCCESS");
	}

	return ret;
}


int editor_del_from_cursor_right(
	Editor* editor, Result* result, int show_error)
{
	result_ok(result);

	if (editor_get_actual_file(editor)->readonly) {
		result_set_error(
			result,
			ERROR_FILE_READ_ONLY,
			"editor_del_from_cursor_right: "
			"file is read-only");

		if (show_error && result) {
			prompt_init(
				&editor->status_bar, PROMPT_READONLY, PT_INFO);
		}

		return EIE_NOT_FATAL_ERROR;
	}

	const u32string* line = file_get_line_text_const(
		&editor_get_actual_file(editor)->file, editor->cursor.pos.y);
	size_t size = u32string_size(line);
	cursor_snap_to_grapheme(&editor->cursor, line);

	if (editor->cursor.pos.x == size) {
		return EIE_NOT_AN_ERROR;
	}

	Selection editor_sel = editor->sel;
	int selection_active = editor_sel.active;
	int selecting = editor->selecting;

	editor_selection_clear(editor);
	selection_start(&editor->sel, POS_ZERO);

	editor->sel.start =
		(Position){editor->cursor.pos.x, editor->cursor.pos.y};

	editor->sel.end = (Position){size, editor->cursor.pos.y};

	int ret = editor_delete_char_or_selection(
		editor,
		'\0', // whatever
		'\0', // whatever
		result,
		show_error);

	if (ret < 0) {
		return ret;
	}

	if (selection_active) {
		editor->sel = editor_sel;
		editor->selecting = selecting;
	}

	else {
		editor_selection_clear(editor);
	}

	if (editor->debug_mode) {
		log_write(
			&editor->log, "editor_del_from_cursor_right: SUCCESS");
	}
	return ret;
}


// --- INDENT ---


/// @brief Indent a single line
///
/// @param editor Pointer to a @b Editor
/// @param y Position in File::lines
/// @param result Pointer to a @b Result
///
/// @return Negative indicates failure
///
/// @note Change the current selection
static int indent_line(Editor* editor, size_t y, Result* result)
{
	result_ok(result);

	if (y > file_num_lines(&editor_get_actual_file(editor)->file) - 1)
	{
		result_set_error(
			result,
			ERROR_INDEX_OUT_OF_BOUNDS,
			"editor_indent_line: line index is outside the file");

		return EIE_NOT_FATAL_ERROR;
	}

	int ret = EIE_OK;
	Position cursor_remove = editor->cursor.pos;

	ret = file_indent_a_line(
		&editor_get_actual_file(editor)->file, y, result);

	if (ret < 0) {
		return ret;
	}

	size_t tab_size =
		(editor_get_actual_file(editor)->file.use_spaces)
		? editor_get_actual_file(editor)->file.tab_size
		: 1;

	if (editor->cursor.pos.y == y) {
		editor_cursor_move(
			editor,
			(Position){editor->cursor.pos.x + tab_size,
					   editor->cursor.pos.y});
	}

	Position cursor_insert = editor->cursor.pos;
	Position start = (Position){0, y}; // only y coord is important
	Position end = (Position){0, y};   // only y coord is important

	Operation op = operation_create_indent(
		start, end, cursor_remove, cursor_insert);

	if (editor->sel.active) {
		if (editor->sel.start.y == y) {
			editor->sel.start.x += tab_size;
		}

		if (editor->sel.end.y == y) {
			editor->sel.end.x += tab_size;
		}
	}

	stack_clear(&editor_get_actual_file(editor)->redo);
	stack_push(&editor_get_actual_file(editor)->undo, &op);

	if (editor->debug_mode) {
		log_write(
			&editor->log,
			"indent_line: %zu indented",
			editor->cursor.pos.y);
	}

	return ret;
}


/// @brief Indent a selection
///
/// @param editor Pointer to a @b Editor
/// @param result Pointer to a @b Result
///
/// @return Negative indicates failure
///
/// @note Change the current selection
static int indent_selection(Editor* editor, Result* result)
{
	int ret = EIE_OK;
	Position cursor_remove = editor->cursor.pos;

	Position a, b;
	selection_normalize(&editor->sel, &a, &b);

	ret = file_indent_selection(
		&editor_get_actual_file(editor)->file, &editor->sel, result);
	if (ret < 0) {
		return ret;
	}

	size_t tab_size =
		(editor_get_actual_file(editor)->file.use_spaces)
		? editor_get_actual_file(editor)->file.tab_size
		: 1;

	editor_cursor_move(
		editor,
		(Position){editor->cursor.pos.x + tab_size,
				   editor->cursor.pos.y});

	Position cursor_insert = editor->cursor.pos;
	Position start = a; // only y coord is important
	Position end = b;	// only y coord is important

	Operation op = operation_create_indent(
		start, end, cursor_remove, cursor_insert);

	stack_clear(&editor_get_actual_file(editor)->redo);
	stack_push(&editor_get_actual_file(editor)->undo, &op);

	if (editor->debug_mode) {
		log_write(
			&editor->log,
			"indent_selection: start = %zu, end = %zu",
			a.y,
			b.y);
	}

	return ret;
}


int editor_indent_selection_or_line(
	Editor* editor, Result* result, int show_error)
{
	result_ok(result);

	if (editor_get_actual_file(editor)->readonly) {
		result_set_error(
			result,
			ERROR_FILE_READ_ONLY,
			"editor_indent_selection_or_line: "
			"file is read-only");

		if (show_error && result) {
			prompt_init(
				&editor->status_bar, PROMPT_READONLY, PT_INFO);
		}

		return EIE_NOT_FATAL_ERROR;
	}

	int ret;

	if (!editor->sel.active) {
		ret = indent_line(editor, editor->cursor.pos.y, result);
	}

	else {
		ret = indent_selection(editor, result);
	}

	if (ret < 0) {
		if (show_error && result) {
			prompt_init(
				&editor->status_bar, result_reason(result), PT_INFO);
		}

		return ret;
	}

	if (editor->debug_mode) {
		log_write(
			&editor->log, "editor_indent_selection_or_line: SUCCESS");
	}

	return 0;
}


// --- UNINDENT ---

static size_t
unindent_character_delta(const File* file, const u32string* line)
{
	size_t old_size = u32string_get_indent_size(line);
	size_t indent = u32string_get_indent(line, file->tab_size);
	size_t remaining =
		(indent >= file->tab_size) ? indent - file->tab_size : 0;
	size_t new_size = file->use_spaces || file->tab_size == 0
		? remaining
		: remaining / file->tab_size + remaining % file->tab_size;

	return (old_size >= new_size) ? old_size - new_size : 0;
}

static size_t subtract_clamped(size_t value, size_t amount)
{
	return (value >= amount) ? value - amount : 0;
}


/// @brief Unindent a single line
///
/// @param editor Pointer to a @b Editor
/// @param y Position in File::lines
/// @param result Pointer to a @b Result
///
/// @return Negative indicates failure
///
/// @note Change the current selection
static int unindent_line(Editor* editor, size_t y, Result* result)
{
	if (y > file_num_lines(&editor_get_actual_file(editor)->file) - 1)
	{
		result_set_error(
			result,
			ERROR_INDEX_OUT_OF_BOUNDS,
			"unindent_line: "
			"line index is outside the file");

		return EIE_NOT_FATAL_ERROR;
	}

	int ret = EIE_OK;
	Position cursor_insert = editor->cursor.pos;

	size_t move_cursor = 0;

	{
		const u32string* line = file_get_line_text_const(
			&editor_get_actual_file(editor)->file,
			editor->cursor.pos.y);

		move_cursor = unindent_character_delta(
			&editor_get_actual_file(editor)->file, line);
	}

	ret = file_unindent_a_line(
		&editor_get_actual_file(editor)->file, y, result);

	if (ret < 0) {
		return ret;
	}

	if (ret == EIE_NOT_AN_ERROR) {
		return 0;
	}

	if (editor->cursor.pos.y == y) {
		editor_cursor_move(
			editor,
			(Position){
				subtract_clamped(editor->cursor.pos.x, move_cursor),
				editor->cursor.pos.y});
	}

	Position cursor_remove = editor->cursor.pos;
	Position start = (Position){0, y}; // only y coord is important
	Position end = (Position){0, y};   // only y coord is important

	Operation op = operation_create_unindent(
		start, end, cursor_remove, cursor_insert);

	if (editor->sel.active) {
		if (editor->sel.start.y == y) {
			editor->sel.start.x =
				subtract_clamped(editor->sel.start.x, move_cursor);
		}

		if (editor->sel.end.y == y) {
			editor->sel.end.x =
				subtract_clamped(editor->sel.end.x, move_cursor);
		}
	}

	stack_clear(&editor_get_actual_file(editor)->redo);
	stack_push(&editor_get_actual_file(editor)->undo, &op);

	if (editor->debug_mode) {
		log_write(
			&editor->log,
			"editor_unindent_line: %zu unindented",
			editor->cursor.pos.y);
	}

	return ret;
}


/// @brief Unindent a selection
///
/// @param editor Pointer to a @b Editor
/// @param result Pointer to a @b Result
///
/// @return Negative indicates failure
///
/// @note Change the current selection
static int unindent_selection(Editor* editor, Result* result)
{
	int ret = EIE_OK;
	Position cursor_insert = editor->cursor.pos;

	Position a, b;
	selection_normalize(&editor->sel, &a, &b);

	// the start and end of the selection, as well
	// as the cursor, can have arbitrary indentation levels.
	// therefore, it is necessary to know how far each one
	// needs to move
	size_t move_cursor = 0;

	{
		const u32string* line_text = file_get_line_text_const(
			&editor_get_actual_file(editor)->file,
			editor->cursor.pos.y);

		move_cursor = unindent_character_delta(
			&editor_get_actual_file(editor)->file, line_text);
	}

	ret = file_unindent_selection(
		&editor_get_actual_file(editor)->file, &editor->sel, result);

	if (ret < 0) {
		return ret;
	}

	editor_cursor_move(
		editor,
		(Position){
			subtract_clamped(editor->cursor.pos.x, move_cursor),
			editor->cursor.pos.y});

	Position cursor_remove = editor->cursor.pos;
	Position start = a; // only y coord is important
	Position end = b;	// only y coord is important

	Operation op = operation_create_unindent(
		start, end, cursor_remove, cursor_insert);

	stack_clear(&editor_get_actual_file(editor)->redo);
	stack_push(&editor_get_actual_file(editor)->undo, &op);

	if (editor->debug_mode) {
		log_write(
			&editor->log,
			"editor_unindent_selection: start = %zu, end = %zu",
			a.y,
			b.y);
	}

	return ret;
}


int editor_unindent_selection_or_line(
	Editor* editor, Result* result, int show_error)
{
	result_ok(result);

	if (editor_get_actual_file(editor)->readonly) {
		result_set_error(
			result,
			ERROR_FILE_READ_ONLY,
			"editor_unindent_selection_or_line: file is read-only");

		if (show_error && result) {
			prompt_init(
				&editor->status_bar, PROMPT_READONLY, PT_INFO);
		}

		return EIE_NOT_FATAL_ERROR;
	}

	int ret;

	editor->selecting = 0;

	if (!editor->sel.active) {
		ret = unindent_line(editor, editor->cursor.pos.y, result);
	}

	else {
		ret = unindent_selection(editor, result);
	}

	if (ret < 0) {
		if (show_error && result) {
			prompt_init(
				&editor->status_bar, result_reason(result), PT_INFO);
		}

		return ret;
	}

	if (editor->debug_mode) {
		log_write(
			&editor->log,
			"editor_unindent_selection_or_line: SUCCESS");
	}

	return 0;
}


// --- APPEND AND PREPEND ---


/// TODO: REMOVE THIS FUNCTION
/// MOVE THIS OPERATION TO A LUA SCRIPT
int editor_insert_pattern_at(
	Editor* editor,
	const u32string* pattern,
	InsertAtType type,
	Result* result,
	int show_error)
{
	result_ok(result);
	if (editor_get_actual_file(editor)->readonly) {
		result_set_error(
			result,
			ERROR_FILE_READ_ONLY,
			"editor_insert_pattern_at: file is read-only");
		if (show_error && result) {
			prompt_init(
				&editor->status_bar, PROMPT_READONLY, PT_INFO);
		}

		return -1;
	}

	int ret = 0;

	Position first = {0, editor->cursor.pos.y};
	Position last = first;

	if (editor->sel.active) {
		selection_normalize(&editor->sel, &first, &last);
	}

	editor_selection_clear(editor);

	int failed = 0;

	size_t start_cursor_x = editor->cursor.pos.x;

	for (size_t y = first.y; y <= last.y; y++) {
		size_t start;
		size_t line_size =
			file_size_line(&editor_get_actual_file(editor)->file, y);

		switch (type) {
		case INSERTAT_CURSOR: {
			if (start_cursor_x > line_size) {
				start = line_size;
			}

			else {
				start = start_cursor_x;
			}

			break;
		}

		case INSERTAT_START:
			start = 0;
			break;

		case INSERTAT_END:
			start = line_size;
			break;

		default:
			assert(1 == 2 && "invalid INSERTART type");
		}

		editor_cursor_move(editor, (Position){start, y});

		// it's not very efficient to insert one character
		// at a time instead of adding everything at once,
		// but the first option is much simpler
		// another downside is that the undo doesn't consider
		// the entire pattern, but only the words that make
		// up it

		// TODO: use a clipboard instead
		for (size_t x = 0; x < u32string_size(pattern); x++) {
			if (editor_insert_char(
					editor,
					u32string_char(pattern, x),
					result,
					show_error) < 0)
			{
				failed = 1;
				break;
			}
		}

		if (failed) {
			ret = EIE_NOT_FATAL_ERROR;
			break;
		}
	}

	return ret;
}


/// TODO: REMOVE THIS FUNCTION
/// MOVE THIS OPERATION TO A LUA SCRIPT
int editor_append_pattern(
	Editor* editor,
	const u32string* pattern,
	Result* result,
	int show_error)
{
	return editor_insert_pattern_at(
		editor, pattern, INSERTAT_END, result, show_error);
}


/// TODO: REMOVE THIS FUNCTION
/// MOVE THIS OPERATION TO A LUA SCRIPT
int editor_prepend_pattern(
	Editor* editor,
	const u32string* pattern,
	Result* result,
	int show_error)
{
	return editor_insert_pattern_at(
		editor, pattern, INSERTAT_START, result, show_error);
}


// --- COMMENT ---


int editor_comment_line_or_selection(
	Editor* editor, Result* result, int show_error)
{
	result_ok(result);
	if (editor_get_actual_file(editor)->readonly) {
		result_set_error(
			result,
			ERROR_FILE_READ_ONLY,
			"editor_comment_line_or_selection: file is read-only");
		if (show_error && result) {
			prompt_init(
				&editor->status_bar, PROMPT_READONLY, PT_INFO);
		}

		return EIE_NOT_FATAL_ERROR;
	}

	int ret = EIE_OK;

	if (!editor_get_actual_file(editor)->language) {
		result_set_error(
			result,
			ERROR_PLUGIN_LOAD,
			"editor_comment_line_or_selection: no language plugin is "
			"active");
		if (editor->debug_mode) {
			log_write(
				&editor->log,
				"editor_comment_line_or_selection: lang plugin is "
				"NULL");
		}

		if (show_error && result) {
			prompt_init(
				&editor->status_bar,
				PROMPT_LANG_PLUGIN_NULL,
				PT_INFO);
		}

		return EIE_NOT_FATAL_ERROR;
	}

	const struct language_rules* rules =
		editor_get_actual_file(editor)->language->rules;

	if (!rules) {
		result_set_error(
			result,
			ERROR_CONFIG,
			"editor_comment_line_or_selection: language rules are "
			"unavailable");
		if (editor->debug_mode) {
			log_write(
				&editor->log,
				"editor_comment_line_or_selection: lang_rules is "
				"NULL");
		}

		if (show_error && result) {
			prompt_init(
				&editor->status_bar, PROMPT_LANG_RULES_NULL, PT_INFO);
		}

		return EIE_NOT_FATAL_ERROR;
	}

	const char* comment_fmt = rules->comment_fmt;

	if (!comment_fmt) {
		result_set_error(
			result,
			ERROR_CONFIG,
			"editor_comment_line_or_selection: comment format is "
			"unavailable");
		if (editor->debug_mode) {
			log_write(
				&editor->log,
				"editor_comment_line_or_selection: comment_fmt is "
				"NULL");
		}

		if (show_error && result) {
			prompt_init(
				&editor->status_bar,
				PROMPT_LANG_COMMENT_NULL,
				PT_INFO);
		}

		return EIE_NOT_FATAL_ERROR;
	}

	Position cursor_remove = editor->cursor.pos;
	Position cursor_insert = editor->cursor.pos;

	Position start, end;

	ssize_t move_cursor;

	if (!editor->sel.active) {
		ret = file_comment_line(
			&editor_get_actual_file(editor)->file,
			editor->cursor.pos.y,
			comment_fmt,
			&move_cursor);

		start = end = editor->cursor.pos;

		if (editor->debug_mode) {
			log_write(
				&editor->log,
				"editor_comment_line: %zu line",
				editor->cursor.pos.y);
		}
	}

	else {
		ret = file_comment_selection(
			&editor_get_actual_file(editor)->file,
			&editor->sel,
			comment_fmt,
			editor->cursor.pos.y,
			&move_cursor);

		Position a, b;
		selection_normalize(&editor->sel, &a, &b);

		start = a;
		end = b;

		if (editor->debug_mode) {
			log_write(
				&editor->log,
				"editor_comment_selection: start = %zu, end = %zu",
				a.y,
				b.y);
		}
	}

	if (ret < 0) {
		result_set_error(
			result,
			ERROR_FILE_HANDLE,
			"editor_comment_line_or_selection: failed to modify "
			"comment");
		if (show_error && result) {
			prompt_init(
				&editor->status_bar, result_reason(result), PT_INFO);
		}
		return ret;
	}

	editor->cursor.pos.x += move_cursor;
	editor_cursor_update(editor);

	if (move_cursor < 0) {
		cursor_remove.x += move_cursor;
	}

	else {
		cursor_insert.x += move_cursor;
	}

	Operation op = operation_create_comment(
		start, end, cursor_remove, cursor_insert);

	stack_clear(&editor_get_actual_file(editor)->redo);
	stack_push(&editor_get_actual_file(editor)->undo, &op);

	if (editor->debug_mode) {
		log_write(
			&editor->log,
			"editor_comment_line_or_selection: SUCCESS");
	}

	return ret;
}


/// --- REPLACE ---

// MAYBE: create a function that can be used by
// replace_pattern and replace_within_selection

// helper for editor_replace_pattern
static void range_delete(
	Editor* editor, const u32string* pattern, Vector* replacements)
{
	size_t pattern_size = u32string_size(pattern);

	// resolving a BUG 😠: 13/08/26
	int first = 1;
	size_t first_line = 0;
	size_t last_line = 0;

	for (size_t i = 0;
		 i < file_num_lines(&editor_get_actual_file(editor)->file);
		 i++)
	{
		Line* line = vector_get(
			&editor_get_actual_file(editor)->file.lines, i);

		ssize_t index;

		while ((index = u32string_find(
					&line->text,
					0,
					u32string_size(&line->text),
					pattern)) >= 0)
		{
			editor->sel.active = 0;

			last_line = i;

			if (first) {
				first_line = i;
				first = 0;
			}

			if (replacements) {
				Position pos = (Position){index, i};

				if (editor->debug_mode) {
					log_write(
						&editor->log,
						"found at: (%zu, %zu)",
						index,
						i);
				}

				vector_push(replacements, &pos);
			}

			u32string_remove_range(
				&line->text, index, index + pattern_size);
		}
	}

	if (editor->debug_mode) {
		log_write(&editor->log, "");
	}

	// resolving a BUG 😠: 13/08/26
	if (!first) {
		for (size_t i = first_line; i <= last_line; i++) {
			file_set_line_dirty(
				&editor_get_actual_file(editor)->file, i);
		}
	}
}

// helper for editor_replace_pattern
static void range_replace(
	Editor* editor,
	const u32string* pattern,
	const u32string* text,
	Vector* replacements)
{
	size_t pattern_size = u32string_size(pattern);
	size_t text_size = u32string_size(text);

	// resolving a BUG 😠: 13/08/26
	int first = 1;
	size_t first_line = 0;
	size_t last_line = 0;

	for (size_t i = 0;
		 i < file_num_lines(&editor_get_actual_file(editor)->file);
		 i++)
	{
		Line* line = vector_get(
			&editor_get_actual_file(editor)->file.lines, i);

		ssize_t index;
		size_t pos = 0;

		while ((index = u32string_find(
					&line->text,
					pos,
					u32string_size(&line->text),
					pattern)) >= 0)
		{
			last_line = i;

			if (first) {
				first_line = i;
				// resolving a BUG 😠: 13/08/26
				// line_text->dirty = 1;
				first = 0;
			}

			if (replacements) {
				Position pos = (Position){index, i};

				if (editor->debug_mode) {
					log_write(
						&editor->log,
						"found at: (%zu, %zu)",
						index,
						i);
				}

				vector_push(replacements, &pos);
			}

			u32string_remove_range(
				&line->text, index, index + pattern_size);

			u32string_insert_range_raw(
				&line->text,
				index,
				u32string_into_ptr_const(text),
				text_size);

			pos = index + text_size;
		}
	}

	if (editor->debug_mode) {
		log_write(&editor->log, "");
	}

	// resolving a BUG 😠: 13/08/26
	if (!first) {
		for (size_t i = first_line; i <= last_line; i++) {
			file_set_line_dirty(
				&editor_get_actual_file(editor)->file, i);
		}
	}
}

// Unified replace action for a whole file or the active selection.
static void range_selection_delete(
	Editor* editor, const u32string* pattern, Vector* replacements);
static void range_selection_replace(
	Editor* editor,
	const u32string* pattern,
	const u32string* text,
	Vector* replacements);

int editor_replace(
	Editor* editor,
	const u32string* pattern,
	const u32string* text,
	int within_selection,
	Result* result,
	int show_error)
{
	result_ok(result);
	const char* error = NULL;
	enum ErrorType error_type = ERROR_INVALID_ARGUMENT;

	if (!editor || !pattern || !text) {
		error = "editor_replace: editor, pattern, and text must not "
				"be NULL";
		error_type = ERROR_NULL_POINTER;
	}
	else if (editor_get_actual_file(editor)->readonly) {
		error = "editor_replace: file is read-only";
		error_type = ERROR_FILE_READ_ONLY;
	}
	else if (u32string_is_empty(pattern)) {
		error = "editor_replace: pattern must not be empty";
	}
	else if (within_selection && !editor->sel.active) {
		result_ok(result);
		return EIE_NOT_AN_ERROR;
	}

	if (error) {
		result_set_error(result, error_type, error);
		if (show_error && result && editor) {
			prompt_init(
				&editor->status_bar, result_reason(result), PT_INFO);
		}
		return EIE_NOT_FATAL_ERROR;
	}

	Vector replacements;
	vector_init(&replacements, sizeof(Position), NULL);
	if (within_selection) {
		if (u32string_is_empty(text)) {
			range_selection_delete(editor, pattern, &replacements);
		}
		else {
			range_selection_replace(
				editor, pattern, text, &replacements);
		}
	}
	else if (u32string_is_empty(text)) {
		range_delete(editor, pattern, &replacements);
	}
	else {
		range_replace(editor, pattern, text, &replacements);
	}

	editor_get_actual_file(editor)->file.dirty = 1;
	file_set_has_dirty_line(&editor_get_actual_file(editor)->file);
	size_t pattern_size = u32string_size(pattern);
	size_t text_size = u32string_size(text);
	ssize_t offset = (ssize_t)text_size - (ssize_t)pattern_size;
	if (editor->sel.active) {
		if (within_selection &&
			!selection_start_before_end(&editor->sel))
		{
			editor->sel.start.x += offset;
		}
		else {
			editor->sel.end.x += offset;
		}
	}

	Position cursor_remove = editor->cursor.pos;
	Position cursor_insert = editor->cursor.pos;
	if (offset < 0) {
		cursor_remove.x -= (size_t)-offset;
	}
	else {
		cursor_insert.x += (size_t)offset;
	}
	if (within_selection || offset != 0) {
		editor_cursor_move(
			editor,
			(Position){editor->cursor.pos.x + offset,
					   editor->cursor.pos.y});
	}

	Operation op = operation_create_replace(
		cursor_remove,
		cursor_insert,
		u32string_clone(pattern),
		u32string_clone(text),
		replacements);
	stack_clear(&editor_get_actual_file(editor)->redo);
	stack_push(&editor_get_actual_file(editor)->undo, &op);
	result_ok(result);
	return EIE_OK;
}

int editor_replace_pattern(
	Editor* editor,
	const u32string* pattern,
	const u32string* text,
	Result* result,
	int show_error)
{
	return editor_replace(
		editor, pattern, text, 0, result, show_error);
}

static void range_selection_delete(
	Editor* editor, const u32string* pattern, Vector* replacements)
{
	Position a, b;
	selection_normalize(&editor->sel, &a, &b);

	size_t pattern_size = u32string_size(pattern);

	// resolving a BUG 😠: 13/08/26
	int first = 1;
	size_t first_line = 0;
	size_t last_line = 0;

	for (size_t i = a.y; i <= b.y; i++) {
		Line* line = vector_get(
			&editor_get_actual_file(editor)->file.lines, i);

		ssize_t index;

		size_t find_from = 0;
		size_t find_until = u32string_size(&line->text);

		if (find_until == 0) {
			continue;
		}

		if (i == a.y) {
			if (a.x >= u32string_size(&line->text)) {
				continue;
			}


			find_from = a.x;
		}

		if (i == b.y) {
			if (b.x == 0) {
				continue;
			}

			find_until = b.x;
		}


		while ((index = u32string_find(
					&line->text, find_from, find_until, pattern)) >=
			   0)
		{
			editor->sel.active = 0;

			last_line = i;

			if (first) {
				first_line = i;
				// resolving a BUG 😠: 13/08/26
				// line->dirty = 1;
				first = 0;
			}

			if (replacements) {
				Position pos = (Position){index, i};

				vector_push(replacements, &pos);
			}

			// find_until = b.x <= line_size
			if (i == b.y) {
				// find_until = b.x - pattern_size
				find_until -= pattern_size;
			}

			// find_until = line_size
			else {
				find_until =
					u32string_size(&line->text) - pattern_size;
			}

			u32string_remove_range(
				&line->text, index, index + pattern_size);
		}
	}

	// resolving a BUG 😠: 13/08/26

	if (!first) {
		for (size_t i = first_line; i <= last_line; i++) {
			file_set_line_dirty(
				&editor_get_actual_file(editor)->file, i);
		}
	}
}

static void range_selection_replace(
	Editor* editor,
	const u32string* pattern,
	const u32string* text,
	Vector* replacements)
{
	Position a, b;
	selection_normalize(&editor->sel, &a, &b);

	size_t pattern_size = u32string_size(pattern);
	size_t text_size = u32string_size(text);

	// resolving a BUG 😠: 13/08/26
	int first = 1;
	size_t first_line = 0;
	size_t last_line = 0;

	for (size_t i = a.y; i <= b.y; i++) {
		Line* line = vector_get(
			&editor_get_actual_file(editor)->file.lines, i);

		ssize_t index;

		// where the search begins
		size_t pos = 0;

		// where the search ends
		size_t find_until = u32string_size(&line->text);

		if (find_until == 0) {
			continue;
		}

		if (i == a.y) {
			// end of the line, then nothing to find
			if (a.x >= u32string_size(&line->text)) {
				continue;
			}

			pos = a.x;

			// single line selection, then find_util <= u32string_size(&line->text)
			if (a.y == b.y) {
				find_until = b.x;
			}
		}

		if (i == b.y) {
			// beginning of the line, then nothing to find
			if (b.x == 0) {
				continue;
			}

			find_until = b.x;
		}

		while ((index = u32string_find(
					&line->text, pos, find_until, pattern)) >= 0)
		{
			last_line = i;

			if (first) {
				first_line = i;
				// resolving a BUG 😠: 13/08/26
				// line->dirty = 1;
				first = 0;
			}

			if (replacements) {
				Position pos = (Position){index, i};

				vector_push(replacements, &pos);
			}

			u32string_remove_range(
				&line->text, index, index + pattern_size);

			u32string_insert_range_raw(
				&line->text,
				index,
				u32string_into_ptr_const(text),
				text_size);

			pos = index + text_size;

			// more adequate names
			size_t old_size = pattern_size;
			size_t new_size = text_size;

			if (i == b.y) {
				if (new_size >= old_size) {
					find_until += new_size - old_size;
				}

				else {
					find_until -= old_size - new_size;
				}
			}

			else {
				find_until = u32string_size(&line->text);
			}
		}
	}

	// resolving a BUG 😠: 13/08/26
	if (!first) {
		for (size_t i = first_line; i <= last_line; i++) {
			file_set_line_dirty(
				&editor_get_actual_file(editor)->file, i);
		}
	}
}

int editor_replace_within_selection(
	Editor* editor,
	const u32string* pattern,
	const u32string* text,
	Result* result,
	int show_error)
{
	return editor_replace(
		editor, pattern, text, 1, result, show_error);
}


// --- LINEMOVE_UP ---


/// @brief Move a single line up
///
/// cursor_remove indicates where the cursor should
/// move when moving the lines up, while cursor_insert
/// indicates the opposite
///
/// @param editor Pointer to a @b Editor
/// @param result Pointer to a @b Result
///
/// @return Negative indicates failure
///
/// @note Change the current selection
///
/// @note Undo/redoable action
static int move_line_up(Editor* editor, Result* result)
{
	if (editor->cursor.pos.y == 0) {
		return EIE_NOT_AN_ERROR;
	}

	int ret = EIE_OK;

	Position cursor_insert = editor->cursor.pos;

	ret = file_move_line_up(
		&editor_get_actual_file(editor)->file,
		editor->cursor.pos.y,
		result);

	if (ret < 0) {
		return ret;
	}

	editor->cursor.pos.y--;
	editor_cursor_update(editor);

	Position cursor_remove = editor->cursor.pos;
	Position start = editor->cursor.pos;
	Position end = start;


	MoveDirection direction = LINEMOVE_UP;

	Operation op = operation_create_linemove(
		start, end, cursor_remove, cursor_insert, direction);

	stack_clear(&editor_get_actual_file(editor)->redo);
	stack_push(&editor_get_actual_file(editor)->undo, &op);

	return ret;
}


/// @brief Move a selection up
///
/// cursor_remove indicates where the cursor should
/// move when moving the lines up, while cursor_insert
/// indicates the opposite
///
/// @param editor Pointer to a @b Editor
/// @param result Pointer to a @b Result
///
/// @return Negative indicates failure
///
/// @note Change the current selection
///
/// @note Undo/redoable action
static int move_selection_up(Editor* editor, Result* result)
{
	int ret = EIE_OK;

	Position a, b;
	selection_normalize(&editor->sel, &a, &b);

	if (a.y == 0) {
		return EIE_NOT_AN_ERROR;
	}

	for (size_t i = a.y; i < b.y + 1; i++) {
		ret = file_move_line_up(
			&editor_get_actual_file(editor)->file, i, result);

		if (ret < 0) {
			return ret;
		}
	}

	a.y--;
	b.y--;

	Position cursor_insert = editor->cursor.pos;

	if (selection_start_before_end(&editor->sel)) {
		editor->sel.start = a;
		editor->sel.end = b;
	}

	else {
		editor->sel.start = b;
		editor->sel.end = a;
	}

	editor->cursor.pos.y--;
	editor_cursor_update(editor);

	Position cursor_remove = editor->cursor.pos;
	Position start = a;
	Position end = b;

	MoveDirection direction = LINEMOVE_UP;

	Operation op = operation_create_linemove(
		start, end, cursor_remove, cursor_insert, direction);

	stack_clear(&editor_get_actual_file(editor)->redo);
	stack_push(&editor_get_actual_file(editor)->undo, &op);

	return ret;
}


int editor_move_line_or_selection_up(
	Editor* editor, Result* result, int show_error)
{
	result_ok(result);

	if (editor_get_actual_file(editor)->readonly) {
		result_set_error(
			result,
			ERROR_FILE_READ_ONLY,
			"editor_move_line_or_selection_up: "
			"file is read-only");

		if (show_error && result) {
			prompt_init(
				&editor->status_bar, PROMPT_READONLY, PT_INFO);
		}

		return EIE_NOT_FATAL_ERROR;
	}

	int ret = EIE_OK;

	if (!editor->sel.active) {
		ret = move_line_up(editor, result);
	}

	else {
		ret = move_selection_up(editor, result);
	}

	if (ret < 0) {
		if (show_error && result) {
			prompt_init(
				&editor->status_bar, result_reason(result), PT_INFO);
		}

		return ret;
	}

	if (editor->debug_mode) {
		log_write(
			&editor->log,
			"editor_move_line_or_selection_up: SUCCESS");
	}

	return ret;
}


// --- LINEMOVE_DOWN ---


/// @brief Move a single line down
///
/// cursor_remove indicates where the cursor should
/// move when moving the lines up, while cursor_insert
/// indicates the opposite
///
/// @param editor Pointer to a @b Editor
/// @param result Pointer to a @b Result
///
/// @return Negative indicates failure
///
/// @note Change the current selection
///
/// @note Undo/redoable action
static int move_line_down(Editor* editor, Result* result)
{
	if (editor->cursor.pos.y >=
		file_num_lines(&editor_get_actual_file(editor)->file) - 1)
	{
		return EIE_NOT_AN_ERROR;
	}

	int ret = EIE_OK;

	Position cursor_remove = editor->cursor.pos;

	ret = file_move_line_down(
		&editor_get_actual_file(editor)->file,
		editor->cursor.pos.y,
		result);

	if (ret < 0) {
		return ret;
	}

	editor->cursor.pos.y++;
	editor_cursor_update(editor);

	Position cursor_insert = editor->cursor.pos;
	Position start = cursor_insert;
	Position end = start;

	MoveDirection direction = LINEMOVE_DOWN;

	Operation op = operation_create_linemove(
		start, end, cursor_remove, cursor_insert, direction);

	stack_clear(&editor_get_actual_file(editor)->redo);
	stack_push(&editor_get_actual_file(editor)->undo, &op);

	return ret;
}


/// @brief Move a selection down
///
/// cursor_remove indicates where the cursor should
/// move when moving the lines up, while cursor_insert
/// indicates the opposite
///
/// @param editor Pointer to a @b Editor
/// @param result Pointer to a @b Result
///
/// @return Negative indicates failure
///
/// @note Change the current selection
///
/// @note Undo/redoable action
static int move_selection_down(Editor* editor, Result* result)
{
	int ret = EIE_OK;

	Position a, b;
	selection_normalize(&editor->sel, &a, &b);

	if (b.y >=
		file_num_lines(&editor_get_actual_file(editor)->file) - 1)
	{
		return EIE_NOT_AN_ERROR;
	}

	size_t index = b.y;

	while (1) { // LOL
		ret = file_move_line_down(
			&editor_get_actual_file(editor)->file, index, result);

		if (ret < 0) {
			return ret;
		}

		if (index == a.y) {
			break;
		}

		index--;
	}

	a.y++;
	b.y++;

	Position cursor_remove = editor->cursor.pos;

	if (selection_start_before_end(&editor->sel)) {
		editor->sel.start = a;
		editor->sel.end = b;
	}

	else {
		editor->sel.start = b;
		editor->sel.end = a;
	}

	editor->cursor.pos.y++;
	editor_cursor_update(editor);

	Position cursor_insert = editor->cursor.pos;
	Position start = a;
	Position end = b;

	MoveDirection direction = LINEMOVE_DOWN;

	Operation op = operation_create_linemove(
		start, end, cursor_remove, cursor_insert, direction);

	stack_clear(&editor_get_actual_file(editor)->redo);
	stack_push(&editor_get_actual_file(editor)->undo, &op);

	return ret;
}


int editor_move_line_or_selection_down(
	Editor* editor, Result* result, int show_error)
{
	result_ok(result);

	if (editor_get_actual_file(editor)->readonly) {
		result_set_error(
			result,
			ERROR_FILE_READ_ONLY,
			"editor_move_line_or_selection_down: "
			"file is read-only");

		if (show_error && result) {
			prompt_init(
				&editor->status_bar, PROMPT_READONLY, PT_INFO);
		}

		return EIE_NOT_FATAL_ERROR;
	}

	int ret = EIE_OK;

	if (!editor->sel.active) {
		ret = move_line_down(editor, result);
	}

	else {
		ret = move_selection_down(editor, result);
	}

	if (ret < 0) {
		if (show_error && result) {
			prompt_init(
				&editor->status_bar, result_reason(result), PT_INFO);
		}

		return ret;
	}

	if (editor->debug_mode) {
		log_write(
			&editor->log,
			"editor_move_line_or_selection_down: SUCCESS");
	}

	return ret;
}
