#include <string.h>
#include <stdlib.h>
#include <assert.h>
#include <stdio.h>

#include "editor/input/keyboard.h"
#include "editor/core/action.h"
#include "editor/core/cmd.h"
#include "editor/core/auto_complete.h"
#include "plugins/lua_plugin.h"
#include "util/files.h"

static int editor_handle_language_input(
	Editor* editor, const struct normal_key* key);

static void editor_handle_replace_pattern(
	Editor* editor, const struct normal_key* key);

static void editor_handle_find_pattern(
	Editor* editor, const struct normal_key* key);

static void
editor_handle_goto(Editor* editor, const struct normal_key* key);

static int editor_handle_lua_script(
	Editor* editor, const struct normal_key* key);

static int
editor_open_cmd(Editor* editor, const struct normal_key* key);

// --- MAIN FUNCTION ---

int editor_handle_normal_input(Editor* editor, struct normal_key key)
{
	uint32_t content = key.content;
	uint32_t modifiers = key.modifiers;

	if (editor->status_bar.active) {
		if (prompt_has_label(&editor->status_bar, PROMPT_FIND)) {
			editor_handle_find_pattern(editor, &key);
			return 1;
		}

		if (prompt_has_label(&editor->status_bar, PROMPT_GOTO)) {
			editor_handle_goto(editor, &key);
			return 1;
		}

		if (prompt_has_label(&editor->status_bar, PROMPT_CMD)) {
			return editor_open_cmd(editor, &key);
		}

		if (prompt_has_label(&editor->status_bar, PROMPT_REPLACE) ||
			prompt_has_label(&editor->status_bar, PROMPT_INSERT))
		{
			editor_handle_replace_pattern(editor, &key);
			return 1;
		}
	}

	int ret;

	if (editor_get_actual_file(editor)->language) {
		ret = editor_handle_language_input(editor, &key);

		if (ret == 1) {
			return 1;
		}

		else if (ret == EIE_FATAL_ERROR) {
			return 0;
		}
	}

	if (editor_handle_lua_script(editor, &key) == 1) {
		return 1;
	}

	/// --- NORMAL INPUT ---

	int status = EIE_OK;
	ret = 1;
	Result result;
	result_init(&result);

	if (normal_key_equal(&key, &editor->config.keybinds[ACTION_QUIT]))
	{
		ret = editor_quit(editor, NULL);
	}

	else if (normal_key_equal(
				 &key, &editor->config.keybinds[ACTION_QUIT_FORCED]))
	{
		ret = 0;
	}

	else if (normal_key_equal(
				 &key, &editor->config.keybinds[ACTION_GOTO]))
	{
		prompt_init(&editor->status_bar, PROMPT_GOTO, PT_INTERACTIVE);
	}

	else if (normal_key_equal(
				 &key, &editor->config.keybinds[ACTION_FIND]))
	{
		prompt_init(&editor->status_bar, PROMPT_FIND, PT_INTERACTIVE);
	}

	else if (normal_key_equal(
				 &key, &editor->config.keybinds[ACTION_SHOW_TABS]))
	{
		editor->config.show_tabs = !editor->config.show_tabs;
	}

	else if (normal_key_equal(
				 &key,
				 &editor->config.keybinds[ACTION_MOVE_START_LINE]))
	{
		editor_move_cursor_beginning_line(editor);
	}

	else if (normal_key_equal(
				 &key,
				 &editor->config.keybinds[ACTION_MOVE_END_LINE]))
	{
		editor_move_cursor_end_line(editor);
	}

	else if (normal_key_equal(
				 &key, &editor->config.keybinds[ACTION_SELECTION]))
	{
		editor_start_and_create_selection(editor);
	}

	else if (normal_key_equal(
				 &key, &editor->config.keybinds[ACTION_SELECT_LINE]))
	{
		if (editor->sel.active &&
			editor->sel.start.y != editor->sel.end.y)
		{
			editor_selection_complete(
				editor, editor->config.select_line_selects_next);
		}

		else {
			editor_select_line(
				editor, editor->config.select_line_selects_next);
		}
	}

	else if (normal_key_equal(
				 &key, &editor->config.keybinds[ACTION_SELECT_ALL]))
	{
		editor_select_all_file(editor);
	}

	else if (normal_key_equal(
				 &key, &editor->config.keybinds[ACTION_COPY]))
	{
		status = editor_copy_selection(editor, &result);
	}

	else if (normal_key_equal(
				 &key, &editor->config.keybinds[ACTION_PASTE]))
	{
		status = editor_paste_clipboard(editor, &result);
	}

	else if (normal_key_equal(
				 &key,
				 &editor->config
					  .keybinds[ACTION_DEL_FROM_CURSOR_LEFT]))
	{
		status = editor_del_from_cursor_left(editor, &result);
	}

	else if (normal_key_equal(
				 &key,
				 &editor->config
					  .keybinds[ACTION_DEL_FROM_CURSOR_RIGHT]))
	{
		status = editor_del_from_cursor_right(editor, &result);
	}

	else if (content == U'\t') {
		if (editor->sel.active) {
			status = editor_indent_selection_or_line(editor, &result);
		}

		else {
			int proceed = 1;

			if (editor->config.use_autocomplete) {
				proceed = editor_autocomp_word(editor);
			}

			if (proceed) {
				status = editor_insert_tab(editor, &result);
			}
		}
	}

	else if (normal_key_equal(
				 &key, &editor->config.keybinds[ACTION_INDENT]))
	{
		status = editor_indent_selection_or_line(editor, &result);
	}

	else if (normal_key_equal(
				 &key, &editor->config.keybinds[ACTION_UNINDENT]))
	{
		status = editor_unindent_selection_or_line(editor, &result);
	}

	else if (normal_key_equal(
				 &key, &editor->config.keybinds[ACTION_COMMENT]))
	{
		status = editor_comment_line_or_selection(editor, &result);
	}

	else if (content == U'\n' || content == U'\r') {
		status = editor_insert_newline(editor, 0, &result);
	}

	else if (normal_key_equal(
				 &key, &editor->config.keybinds[ACTION_MATCH]))
	{
		editor_match(editor);
	}

	else if (normal_key_equal(
				 &key, &editor->config.keybinds[ACTION_SAVE]))
	{
		status = editor_save_file(
			editor, editor->actual_file_index, &result);
	}

	// Backspace is DEL (127) in many terminals and BS (8) in others.
	else if (content == 127 || content == '\b') {
		if (!editor->sel.active && editor->cursor.pos.x > 0 &&
			editor->cursor.pos.x <
				file_size_line(
					&editor_get_actual_file(editor)->file,
					editor->cursor.pos.y))
		{
			const u32string* line = file_get_line_text(
				&editor_get_actual_file(editor)->file,
				editor->cursor.pos.y);

			status = editor_delete_char_or_selection(
				editor,
				u32string_char(line, editor->cursor.pos.x - 1),
				u32string_char(line, editor->cursor.pos.x),
				&result);
		}

		else {
			status = editor_delete_char_or_selection(
				editor, U' ', U' ', &result);
		}
	}

	else if (content == KEY_DELETE && modifiers == 0) {
		status = editor_del_from_cursor_right(editor, &result);
	}

	else if (content == KEY_HOME && modifiers == 0) {
		editor_move_cursor_beginning_line(editor);
	}

	else if (content == KEY_END && modifiers == 0) {
		editor_move_cursor_end_line(editor);
	}

	else if (content == KEY_PAGE_UP && modifiers == 0) {
		editor_scroll_up_terminal_size(editor);
	}

	else if (content == KEY_PAGE_DOWN && modifiers == 0) {
		editor_scroll_down_terminal_size(editor);
	}

	else if (content == ARROW_UP && modifiers == 0) {
		editor_move_cursor_up(editor);
	}

	else if (normal_key_equal(
				 &key, &editor->config.keybinds[ACTION_SCROLL_UP]))
	{
		editor_scroll_up(editor);
	}

	else if (normal_key_equal(
				 &key,
				 &editor->config.keybinds[ACTION_SCROLL_TERMINAL_UP]))
	{
		editor_scroll_up_terminal_size(editor);
	}

	else if (normal_key_equal(
				 &key,
				 &editor->config.keybinds[ACTION_SELECTION_MOVE_UP]))
	{
		status = editor_move_line_or_selection_up(editor, &result);
	}

	else if (content == ARROW_DOWN && modifiers == 0) {
		editor_move_cursor_down(editor);
	}

	else if (normal_key_equal(
				 &key, &editor->config.keybinds[ACTION_SCROLL_DOWN]))
	{
		editor_scroll_down(editor);
	}

	else if (normal_key_equal(
				 &key,
				 &editor->config
					  .keybinds[ACTION_SCROLL_TERMINAL_DOWN]))
	{
		editor_scroll_down_terminal_size(editor);
	}

	else if (normal_key_equal(
				 &key,
				 &editor->config
					  .keybinds[ACTION_SELECTION_MOVE_DOWN]))
	{
		status = editor_move_line_or_selection_down(editor, &result);
	}

	else if (content == ARROW_RIGHT && modifiers == 0) {
		editor_move_cursor_right(editor);
	}

	else if (normal_key_equal(
				 &key,
				 &editor->config.keybinds[ACTION_MOVE_WORD_RIGHT]))
	{
		editor_move_between_words_right(editor, 0);
	}

	else if (normal_key_equal(
				 &key,
				 &editor->config
					  .keybinds[ACTION_MOVE_FULLWORD_RIGHT]))
	{
		editor_move_between_words_right(editor, 1);
	}

	else if (content == ARROW_LEFT && modifiers == 0) {
		editor_move_cursor_left(editor);
	}

	else if (normal_key_equal(
				 &key,
				 &editor->config.keybinds[ACTION_MOVE_WORD_LEFT]))
	{
		editor_move_between_words_left(editor, 0);
	}

	else if (normal_key_equal(
				 &key,
				 &editor->config.keybinds[ACTION_MOVE_FULLWORD_LEFT]))
	{
		editor_move_between_words_left(editor, 1);
	}

	else if (normal_key_equal(
				 &key, &editor->config.keybinds[ACTION_SUSPEND]))
	{
		editor->suspend = 1;
	}

	else if (normal_key_equal(
				 &key, &editor->config.keybinds[ACTION_SCROLL_RIGHT]))
	{
		editor_scroll_right(editor);
	}

	else if (normal_key_equal(
				 &key, &editor->config.keybinds[ACTION_SCROLL_LEFT]))
	{
		editor_scroll_left(editor);
	}

	else if (normal_key_equal(
				 &key, &editor->config.keybinds[ACTION_REPLACE]))
	{
		prompt_init(
			&editor->status_bar, PROMPT_REPLACE, PT_INTERACTIVE);
	}

	else if (normal_key_equal(
				 &key, &editor->config.keybinds[ACTION_UNDO]))
	{
		status = editor_undo(editor, &result);
	}

	else if (normal_key_equal(
				 &key, &editor->config.keybinds[ACTION_REDO]))
	{
		status = editor_redo(editor, &result);
	}

	else if (normal_key_equal(
				 &key, &editor->config.keybinds[ACTION_NEXT_FILE]))
	{
		status = editor_change_next_file(editor, &result);
	}

	else if (normal_key_equal(
				 &key, &editor->config.keybinds[ACTION_PREV_FILE]))
	{
		status = editor_change_prev_file(editor, &result);
	}

	else if (normal_key_equal(
				 &key, &editor->config.keybinds[ACTION_NEW_FILE]))
	{
		status = editor_create_new_file(editor, 0, &result);
	}

	else if (normal_key_equal(
				 &key, &editor->config.keybinds[ACTION_CLOSE_FILE]))
	{
		status = editor_close_file(
			editor, editor->actual_file_index, &result);
	}

	else if (normal_key_equal(
				 &key,
				 &editor->config.keybinds[ACTION_CLOSE_FILE_FORCED]))
	{
		status = editor_close_file_forced(
			editor, editor->actual_file_index, &result);
	}

	else if (normal_key_equal(
				 &key, &editor->config.keybinds[ACTION_OPEN_CMD]))
	{
		prompt_init(&editor->status_bar, PROMPT_CMD, PT_INTERACTIVE);
	}

	else if (normal_key_equal(
				 &key, &editor->config.keybinds[ACTION_TERMINAL]))
	{
		status = editor_open_terminal(editor, &result);
	}

	else if (u32_is_printable(content) && modifiers == 0) {
		if (editor->sel.active) {
			editor_selection_clear(editor);
		}

		status = editor_insert_char(editor, content, &result);

		if (editor->debug_mode) {
			log_write(
				&editor->log,
				"editor_handle_input: a char has been written (%c)",
				content);
		}
	}

	if (status < 0) {
		prompt_init(
			&editor->status_bar, result_reason(&result), PT_INFO);
	}

	result_free(&result);

	if (status == EIE_FATAL_ERROR) {
		ret = 0;
	}

	return ret;
}


/// @brief Handle scripts associated with keybinds
///
/// @return 0 indicates that the handle_input function
/// should continue, 1 indicates that it should stop.
static int
editor_handle_lua_script(Editor* editor, const struct normal_key* key)
{
	for (size_t i = 0; i < editor->config.script_keybinds.size; i++) {
		const struct script_keybind* sk =
			vector_get_const(&editor->config.script_keybinds, i);
		if (!normal_key_equal(key, &sk->key)) {
			continue;
		}

		char path[PATH_MAX_LENGTH];
		if (!lua_plugin_find(sk->name, path, sizeof(path))) {
			char msg[PATH_MAX_LENGTH + 64];
			snprintf(
				msg,
				sizeof(msg),
				"lua script not found: %s",
				sk->name);
			prompt_init(&editor->status_bar, msg, PT_INFO);
			return 1;
		}

		char err[256] = {0};
		if (lua_plugin_run(editor, path, 0, NULL, err, sizeof(err)) <
			0)
		{
			lua_plugin_show_error(editor, err);
		}
		return 1;
	}

	return 0;
}

/// --- LANGUAGE ---

static int editor_handle_open_delimiters(Editor* editor, uint32_t key)
{
	if (editor_get_actual_file(editor)->readonly) {
		prompt_init(&editor->status_bar, PROMPT_READONLY, PT_INFO);

		return EIE_NOT_FATAL_ERROR;
	}

	uint32_t open = key;
	uint32_t close = key;

	const struct language_rules* rules =
		(editor_get_actual_file(editor)->language)
		? editor_get_actual_file(editor)->language->rules
		: NULL;

	// if (editor->config.use_autocomplete) {
	// 	editor_decrement_line_freq(
	// 		editor,
	// 		editor->cursor.pos.y
	// 	);
	// }

	if (!rules) {
		Result result;
		result_init(&result);

		int ret = editor_insert_char(editor, key, &result);

		if (ret < 0) {
			prompt_init(
				&editor->status_bar, result_reason(&result), PT_INFO);

			result_free(&result);

			return ret;
		}

		if (editor->debug_mode) {
			log_write(
				&editor->log,
				"editor_handle_open_delimiters: SUCCESS");
		}

		result_free(&result);

		return 0;
	}

	int found_pair = 0;

	for (size_t i = 0; i < rules->pair_count; i++) {
		Result result;
		result_init(&result);
		if (open == (unsigned char)rules->pairs[i].open) {
			if (u32_decode(&rules->pairs[i].close, 1, &close) < 0) {
				int ret = editor_insert_char(editor, key, &result);

				if (ret < 0) {
					prompt_init(
						&editor->status_bar,
						result_reason(&result),
						PT_INFO);
				}

				result_free(&result);

				return ret;
			}

			found_pair = 1;
			result_free(&result);
			break;
		}

		result_free(&result);
	}

	if (!found_pair) {
		Result result;
		result_init(&result);
		int ret = editor_insert_char(editor, key, &result);

		if (ret < 0) {
			prompt_init(
				&editor->status_bar, result_reason(&result), PT_INFO);
		}

		result_free(&result);
		return ret;
	}

	Position cursor_remove = editor->cursor.pos;

	Line* line = vector_get(
		&editor_get_actual_file(editor)->file.lines,
		editor->cursor.pos.y);

	u32string* line_text = &line->text;

	u32string_insert(line_text, open, editor->cursor.pos.x);
	u32string_insert(line_text, close, editor->cursor.pos.x + 1);

	file_set_line_dirty(
		&editor_get_actual_file(editor)->file, editor->cursor.pos.y);
	file_set_has_dirty_line(&editor_get_actual_file(editor)->file);

	editor_cursor_move(
		editor,
		(Position){editor->cursor.pos.x + 1, editor->cursor.pos.y});

	Position cursor_insert = editor->cursor.pos;
	Position start = cursor_remove;
	Position end =
		(Position){editor->cursor.pos.x + 1, editor->cursor.pos.y};

	u32string text =
		u32string_from_raw_copy((uint32_t[]){open, close}, 2);

	Operation op = operation_create_insert(
		start, end, cursor_remove, cursor_insert, text);

	stack_clear(&editor_get_actual_file(editor)->redo);
	stack_push(&editor_get_actual_file(editor)->undo, &op);

	editor_get_actual_file(editor)->file.dirty = 1;

	if (editor->debug_mode) {
		log_write(
			&editor->log, "editor_handle_open_delimiters: SUCCESS");
	}

	return 0;
}

static int
editor_handle_close_delimiters(Editor* editor, uint32_t key)
{
	const u32string* line = file_get_line_text(
		&editor_get_actual_file(editor)->file, editor->cursor.pos.y);

	size_t size = u32string_size(line);

	if (editor->cursor.pos.x < size &&
		u32string_char(line, editor->cursor.pos.x) == key)
	{
		editor_move_cursor_right(editor);
	}

	else {
		Result result;
		result_init(&result);

		int ret = editor_insert_char(editor, key, &result);

		if (ret < 0) {
			prompt_init(
				&editor->status_bar, result_reason(&result), PT_INFO);
		}

		result_free(&result);

		return ret;
	}

	if (editor->debug_mode) {
		log_write(
			&editor->log, "editor_handle_close_delimiters: SUCCESS");
	}

	return 0;
}

static int editor_handle_language_input(
	Editor* editor, const struct normal_key* key)
{
	uint32_t content = key->content;
	uint32_t modifiers = key->modifiers;

	const struct language_rules* rules =
		(editor_get_actual_file(editor)->language)
		? (editor_get_actual_file(editor)->language->rules)
		: NULL;

	if (!rules) {
		return 0;
	}

	for (size_t i = 0; i < rules->pair_count; i++) {
		if (content == (uint32_t)rules->pairs[i].open &&
			modifiers == 0)
		{
			if (rules->pairs[i].auto_complete) {
				int ret =
					editor_handle_open_delimiters(editor, content);

				if (ret == EIE_FATAL_ERROR) {
					return ret;
				}

				return 1;
			}

			else {
				return 0;
				;
			}
		}

		else if (
			content == (uint32_t)rules->pairs[i].close &&
			modifiers == 0)
		{
			if (rules->pairs[i].auto_complete) {
				int ret =
					editor_handle_close_delimiters(editor, content);

				if (ret == EIE_FATAL_ERROR) {
					return ret;
				}

				return 1;
			}

			else {
				return 0;
				;
			}
		}
	}

	return 0;
}


/// --- GOTO ---

static void
editor_handle_goto(Editor* editor, const struct normal_key* key)
{
	if ((key->content == U'\n' || key->content == U'\r')) {
		long y;

		if (u32string_is_empty(&editor->status_bar.buf)) {
			editor->cursor.pos.y = 0;
			editor->cursor.pos.x = 0;

			editor_cursor_update(editor);
			selection_update(&editor->sel, editor->cursor.pos);
		}

		else if ((y = u32stol(&editor->status_bar.buf)) >= 0) {
			if (y == 0) {
				editor->cursor.pos.y =
					file_num_lines(
						&editor_get_actual_file(editor)->file) -
					1;
			}

			else {
				editor->cursor.pos.y =
					((size_t)y >=
					 file_num_lines(
						 &editor_get_actual_file(editor)->file))
					? file_num_lines(
						  &editor_get_actual_file(editor)->file) -
						1
					: (size_t)y - 1;
			}

			editor->cursor.pos.x = 0;

			editor_cursor_update(editor);
			selection_update(&editor->sel, editor->cursor.pos);
		}

		else {
			prompt_init(
				&editor->status_bar, PROMPT_INVALID_ARG, PT_INFO);

			return;
		}

		if (editor->status_bar.type == PT_INTERACTIVE) {
			prompt_deactivate(
				&editor->status_bar, editor->tsize.rows);
		}
	}

	else if (
		normal_key_equal(
			key, &editor->config.keybinds[ACTION_QUIT]) ||
		normal_key_equal(key, &editor->config.keybinds[ACTION_GOTO]))
	{
		prompt_deactivate(&editor->status_bar, editor->tsize.rows);
	}

	else {
		prompt_handle_normal_input(
			&editor->status_bar, key, editor->config.keybinds);
	}
}


// -- FIND --

static void editor_handle_find_pattern(
	Editor* editor, const struct normal_key* key)
{
	if (key->content == U'\n' || key->content == U'\r') {
		if (u32string_is_empty(&editor->status_bar.buf)) {
			prompt_deactivate(
				&editor->status_bar, editor->tsize.rows);

			prompt_init(
				&editor->status_bar, PROMPT_EMPTY_STRING, PT_INFO);

			return;
		}

		u32string pattern;
		int ret =
			prompt_buf_to_u32string(&editor->status_bar, &pattern);

		if (ret == -1) {
			prompt_init(
				&editor->status_bar, PROMPT_EMPTY_STRING, PT_INFO);

			return;
		}

		else if (ret == -2) {
			prompt_init(
				&editor->status_bar, PROMPT_EMPTY_STRING, PT_INFO);

			return;
		}

		int found;

		if (editor->sel.active) {
			found = editor_find_next_pattern_within_selection(
				editor, &pattern, 1);
		}

		else {
			found = editor_find_next_pattern_match(
				editor, POS_ZERO, &pattern, 1);
		}


		if (!found) {
			prompt_init(&editor->status_bar, "not found", PT_INFO);
		}

		else {
			prompt_deactivate(
				&editor->status_bar, editor->tsize.rows);
		}

		u32string_free(&pattern);
	}

	else if (
		normal_key_equal(
			key, &editor->config.keybinds[ACTION_QUIT]) ||
		normal_key_equal(key, &editor->config.keybinds[ACTION_FIND]))
	{
		prompt_deactivate(&editor->status_bar, editor->tsize.rows);
	}

	else {
		prompt_handle_normal_input(
			&editor->status_bar, key, editor->config.keybinds);
	}
}


/// --- REPLACE ---

static void editor_handle_replace_pattern(
	Editor* editor, const struct normal_key* key)
{
	static int selected_before = 0;
	static int already_checked = 0;

	if (key->content == U'\n' || key->content == U'\r') {
		if (editor_get_actual_file(editor)->replace) {
			size_t selected = selected_before;

			selected_before = 0;
			already_checked = 0;

			if (u32string_is_empty(&editor->status_bar.buf)) {
				editor_get_actual_file(editor)->replace_text =
					u32string_new();
			}

			else {
				int ret = prompt_buf_to_u32string(
					&editor->status_bar,
					&editor_get_actual_file(editor)->replace_text);

				if (ret == -1) {
					prompt_init(
						&editor->status_bar,
						PROMPT_INVALID_ARG,
						PT_INFO);

					editor_get_actual_file(editor)->replace = 0;
					u32string_free(&editor_get_actual_file(editor)
										->replace_pattern);
					return;
				}
			}

			// // debug
			// char* a = u32string_into_u8(&editor_get_actual_file(editor)->replace_pattern);
			// char* b = u32string_into_u8(&editor_get_actual_file(editor)->replace_text);

			// log_write(&editor->log, "pat: %s, size: %zu",
			// 	a, strlen(a));
			// log_write(&editor->log, "text: %s, size: %zu",
			// 	b, strlen(b));

			// u32string_free(&editor_get_actual_file(editor)->replace_pattern);
			// u32string_free(&editor_get_actual_file(editor)->replace_text);

			// free(a); free(b);

			// prompt_deactivate(
			// 	&editor->status_bar,
			// 	editor->tsize.rows
			// );
			// editor_get_actual_file(editor)->replace = 0;

			// return;

			Result result;
			result_init(&result);

			int status = EIE_OK;

			if (selected) {
				status = editor_replace_within_selection(
					editor,
					&editor_get_actual_file(editor)->replace_pattern,
					&editor_get_actual_file(editor)->replace_text,
					&result);
			}

			else {
				status = editor_replace_pattern(
					editor,
					&editor_get_actual_file(editor)->replace_pattern,
					&editor_get_actual_file(editor)->replace_text,
					&result);
			}

			u32string_free(
				&editor_get_actual_file(editor)->replace_pattern);
			u32string_free(
				&editor_get_actual_file(editor)->replace_text);

			if (status < 0) {
				prompt_init(
					&editor->status_bar,
					result_reason(&result),
					PT_INFO);
			}

			else {
				prompt_deactivate(
					&editor->status_bar, editor->tsize.rows);
			}

			result_free(&result);

			editor_get_actual_file(editor)->replace = 0;
		}

		else {
			if (u32string_is_empty(&editor->status_bar.buf)) {
				prompt_init(
					&editor->status_bar,
					PROMPT_EMPTY_STRING,
					PT_INFO);

				already_checked = 0;
				selected_before = 0;
				return;
			}

			int ret = prompt_buf_to_u32string(
				&editor->status_bar,
				&editor_get_actual_file(editor)->replace_pattern);

			if (ret == -1) {
				prompt_init(
					&editor->status_bar, PROMPT_INVALID_ARG, PT_INFO);

				already_checked = 0;
				selected_before = 0;
				return;
			}

			else if (ret == -2) {
				prompt_init(
					&editor->status_bar,
					PROMPT_EMPTY_STRING,
					PT_INFO);

				already_checked = 0;
				selected_before = 0;
				return;
			}

			int found;

			if (editor->sel.active) {
				found = editor_find_next_pattern_within_selection(
					editor,
					&editor_get_actual_file(editor)->replace_pattern,
					0);
			}

			else {
				found = editor_find_next_pattern_match(
					editor,
					POS_ZERO,
					&editor_get_actual_file(editor)->replace_pattern,
					1);
			}


			if (found) {
				prompt_init(
					&editor->status_bar,
					PROMPT_INSERT,
					PT_INTERACTIVE);

				editor_get_actual_file(editor)->replace = 1;
			}

			else {
				u32string_free(
					&editor_get_actual_file(editor)->replace_pattern);
				prompt_init(
					&editor->status_bar, PROMPT_NOT_FOUND, PT_INFO);

				already_checked = 0;
				selected_before = 0;
			}
		}
	}

	else if (
		normal_key_equal(
			key, &editor->config.keybinds[ACTION_QUIT]) ||
		normal_key_equal(
			key, &editor->config.keybinds[ACTION_REPLACE]))
	{
		prompt_deactivate(&editor->status_bar, editor->tsize.rows);

		already_checked = 0;
		selected_before = 0;

		if (editor_get_actual_file(editor)->replace) {
			u32string_free(
				&editor_get_actual_file(editor)->replace_pattern);
			editor_get_actual_file(editor)->replace = 0;
		}
	}

	else {
		if (!already_checked) {
			selected_before = editor->sel.active;
			already_checked = 1;
		}

		prompt_handle_normal_input(
			&editor->status_bar, key, editor->config.keybinds);
	}
}

int editor_open_cmd(Editor* editor, const struct normal_key* key)
{
	if ((key->content == U'\n' || key->content == U'\r')) {
		if (u32string_is_empty(&editor->status_bar.buf)) {
			prompt_init(
				&editor->status_bar, PROMPT_INVALID_ARG, PT_INFO);

			return 1;
		}

		int ret = editor_handle_cmd(editor, &editor->status_bar.buf);

		if (editor->status_bar.type == PT_INTERACTIVE) {
			prompt_deactivate(
				&editor->status_bar, editor->tsize.rows);
		}

		if (ret < 0) {
			return 0;
		}

		return 1;
	}

	else if (
		normal_key_equal(
			key, &editor->config.keybinds[ACTION_QUIT]) ||
		normal_key_equal(
			key, &editor->config.keybinds[ACTION_OPEN_CMD]))
	{
		prompt_deactivate(&editor->status_bar, editor->tsize.rows);
	}

	else if (key->content == U'\t') {
		editor_autocomp_prompt(editor);
	}

	else {
		prompt_handle_normal_input(
			&editor->status_bar, key, editor->config.keybinds);
	}

	return 1;
}
