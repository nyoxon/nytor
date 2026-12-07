/// @file selection.c
///
/// @brief Implementation of editor actions

#include "editor/core/action.h"

// --- SELECT ---

void editor_start_and_create_selection(Editor* editor)
{
	if (editor->sel.active) {
		editor_selection_clear(editor);
	}

	else {
		prompt_init(
			&editor->status_bar,
			"selection: active (right-click or "
			"ACTION_SELECTION to cancel)",
			PT_INFO);

		selection_start(&editor->sel, editor->cursor.pos);
		editor->selecting = 1;

		if (editor->debug_mode) {
			log_write(
				&editor->log,
				"editor_start_and_create_selection: SUCCESS");
		}
	}
}


void editor_selection_clear(Editor* editor)
{
	selection_clear(&editor->sel);
	editor->selecting = 0;

	if (editor->debug_mode) {
		log_write(&editor->log, "editor_selection_clear: SUCCESS");
	}
}


void editor_selection_complete(Editor* editor)
{
	if (!editor->sel.active) {
		return;
	}

	editor->selecting = 0;

	Position a, b;
	selection_normalize(&editor->sel, &a, &b);

	size_t line_size =
		file_size_line(&editor_get_actual_file(editor)->file, b.y);

	size_t lines =
		file_num_lines(&editor_get_actual_file(editor)->file);
	int select_after = (lines > 1 && b.y < lines - 1);

	select_after =
		select_after && editor->config.select_line_selects_next;

	if (selection_start_before_end(&editor->sel)) {
		editor->sel.start.x = 0;

		editor->sel.end = (select_after) ? (Position){0, b.y + 1}
										 : (Position){line_size, b.y};

		editor_cursor_move(editor, editor->sel.end);
	}

	else {
		editor->sel.end.x = 0;

		editor->sel.start = (select_after)
			? (Position){0, b.y + 1}
			: (Position){line_size, b.y};

		editor_cursor_move(editor, editor->sel.start);
	}
}


/// @details
///
/// There is a config::select_line_selects_next that
/// indicates whether must include the beginning
/// of the next line. This exists so that the
/// user can delete the entire row at once when
/// it is selected, that is, the content and the
/// line itself will be deleted.
///
/// Moves the cursor to the end of the selection
void editor_select_line(Editor* editor)
{
	if (editor->sel.active) {
		editor_selection_clear(editor);

		return;
	}

	else {
		size_t y = editor->cursor.pos.y;

		int ret = file_select_line(
			&editor_get_actual_file(editor)->file,
			y,
			&editor->sel,
			editor->config.select_line_selects_next);

		if (ret < 0) {
			return;
		}

		editor->selecting = 0;

		editor_cursor_move(editor, editor->sel.end);

		if (editor->debug_mode) {
			log_write(
				&editor->log,
				"editor_select_line: %zu selected",
				editor->cursor.pos.y);
		}
	}
}


/// @details
///
/// Moves the cursor to the end of the selection
void editor_select_all_file(Editor* editor)
{
	if (editor->sel.active) {
		editor_selection_clear(editor);

		return;
	}

	else {
		int ret = file_select_all_file(
			&editor_get_actual_file(editor)->file, &editor->sel);

		if (ret < 0 || ret == EIE_NOT_AN_ERROR) {
			return;
		}

		editor->selecting = 0;

		size_t last =
			file_num_lines(&editor_get_actual_file(editor)->file) - 1;

		editor_cursor_move(
			editor,
			(Position){
				file_size_line(
					&editor_get_actual_file(editor)->file, last),
				last});

		if (editor->debug_mode) {
			log_write(
				&editor->log, "editor_select_all_file: SUCCESS");
		}
	}
}


/// @details
///
/// Moves the cursor to the end of the selection
void editor_select_word(Editor* editor)
{
	size_t start = 0;
	size_t end = 0;
	size_t y = editor->cursor.pos.y;
	size_t x = editor->cursor.pos.x;

	const u32string* line = file_get_line_text_const(
		&editor_get_actual_file(editor)->file, y);

	size_t size = u32string_size(line);

	if (x == size) {
		x = size - 1;
	}

	IsWordChar is_word = editor_get_IsWordChar(editor);

	if (is_word(u32string_char(line, x))) {
		for (size_t i = x; i-- > 0;) {
			if (!is_word(u32string_char(line, i))) {
				start = i + 1;
				break;
			}
		}

		for (size_t i = x; i < size; i++) {
			if (!is_word(u32string_char(line, i))) {
				end = i;
				break;
			}

			if (i == (size - 1)) {
				end = size;
				break;
			}
		}
	}

	else {
		for (size_t i = x; i-- > 0;) {
			if (is_word(u32string_char(line, i))) {
				start = i + 1;
				break;
			}
		}

		for (size_t i = x; i < size; i++) {
			if (is_word(u32string_char(line, i))) {
				end = i;
				break;
			}

			if (i == (size - 1)) {
				end = size;
			}
		}


		if (size > 1 && end == 0) {
			end = (x == size - 1) ? x : x + 1;
		}
	}


	if (start != end) {
		editor->sel.active = 1;
		editor->selecting = 0;
		editor->sel.start.x = start;
		editor->sel.end.x = end;
		editor->sel.start.y = y;
		editor->sel.end.y = y;

		editor_cursor_move(editor, (Position){end, y});
	}

	else {
		editor_selection_clear(editor);
	}

	if (editor->debug_mode) {
		log_write(
			&editor->log,
			"editor_select_word: start = (%zu, %zu), end = (%zu, "
			"%zu)",
			start,
			y,
			end,
			y);
	}
}


// --- COPY AND PASTE ---

int editor_copy_selection(
	Editor* editor, Result* result, int show_error)
{
	int ret = EIE_OK;
	result_ok(result);

	if (editor->sel.active) {
		ret = file_copy_selection(
			&editor_get_actual_file(editor)->file,
			&editor->cb,
			&editor->sel,
			result);

		if (CB_BACKEND != CLIPBOARD_NONE) {
			clipboard_set(&editor->cb.text);
		}

		// editor_selection_clear(editor); --- OPTIONAL ---
		editor->selecting = 0;
	}

	if (ret < 0) {
		if (editor->debug_mode) {
			log_write(
				&editor->log,
				"editor_copy_selection: %s",
				result_reason(result));
		}

		if (show_error && result) {
			prompt_init(
				&editor->status_bar, result_reason(result), PT_INFO);
		}

		return ret;
	}

	if (editor->debug_mode) {
		log_write(&editor->log, "editor_copy_selection: SUCCESS");
	}

	return ret;
}


/// @details
///
/// Operates only when the content is not empty
int editor_insert_clipboard(
	Editor* editor,
	const Clipboard* cb,
	Result* result,
	int show_error)
{
	result_ok(result);
	if (editor_get_actual_file(editor)->readonly) {
		result_set_error(
			result,
			ERROR_FILE_READ_ONLY,
			"editor_insert_clipboard: file is read-only");

		if (show_error && result) {
			prompt_init(
				&editor->status_bar, PROMPT_READONLY, PT_INFO);
		}

		return EIE_NOT_FATAL_ERROR;
	}

	if (!u32string_is_empty(&cb->text)) {
		editor_selection_clear(editor);

		Position cursor_remove = editor->cursor.pos;
		int ret = file_paste_clipboard(
			&editor_get_actual_file(editor)->file,
			cb,
			&editor->cursor,
			result);

		editor_cursor_update(editor);

		if (ret < 0) {
			if (editor->debug_mode) {
				log_write(
					&editor->log,
					"editor_insert_clipboard: %s",
					result_reason(result));
			}

			result_set_error(
				result,
				ERROR_FILE_HANDLE,
				"editor_insert_clipboard: "
				"failed to paste clipboard");

			if (show_error && result) {
				prompt_init(
					&editor->status_bar,
					result_reason(result),
					PT_INFO);
			}

			return ret;
		}

		if (ret == EIE_NOT_AN_ERROR) {
			result_ok(result);
			return ret;
		}

		Position cursor_insert = editor->cursor.pos;
		Position start = cursor_remove;
		Position end = editor->cursor.pos;

		u32string text = u32string_clone(&cb->text);

		Operation op = operation_create_insert(
			start, end, cursor_remove, cursor_insert, text);

		stack_clear(&editor_get_actual_file(editor)->redo);
		stack_push(&editor_get_actual_file(editor)->undo, &op);

		// the added content is selected
		selection_start(&editor->sel, cursor_remove);
		selection_update(&editor->sel, cursor_insert);

		editor->selecting = 0;
	}

	if (editor->debug_mode) {
		log_write(&editor->log, "editor_insert_clipboard: SUCCESS");
	}

	return EIE_OK;
}


int editor_paste_clipboard(
	Editor* editor, Result* result, int show_error)
{
	result_ok(result);

	if (editor_get_actual_file(editor)->readonly) {
		result_set_error(
			result,
			ERROR_FILE_READ_ONLY,
			"editor_paste_clipboard: file is read-only");

		if (show_error && result) {
			prompt_init(
				&editor->status_bar, PROMPT_READONLY, PT_INFO);
		}

		return EIE_NOT_FATAL_ERROR;
	}

	if (CB_BACKEND != CLIPBOARD_NONE) {
		u32string_free(&editor->cb.text); // may contain something
		editor->cb.text = clipboard_get();
	}

	int ret = EIE_OK;

	ret = editor_insert_clipboard(
		editor, &editor->cb, result, show_error);

	if (ret < 0) {
		log_write(
			&editor->log, "editor_paste_clipboard: internal error");

		return ret;
	}

	if (editor->debug_mode) {
		log_write(&editor->log, "editor_paste_clipboard: SUCCESS");
	}

	return ret;
}


// --- MOVE_CURSOR ---

void editor_move_cursor_right(Editor* editor)
{
	editor_cursor_update(editor);

	const u32string* line = file_get_line_text_const(
		&editor_get_actual_file(editor)->file, editor->cursor.pos.y);
	size_t size = u32string_size(line);
	if (editor->cursor.pos.x >= size) {
		return;
	}

	if (editor->sel.active && !editor->selecting) {
		editor_selection_clear(editor);
	}

	size_t next = grapheme_next(line, editor->cursor.pos.x);
	editor_cursor_move(
		editor, (Position){next, editor->cursor.pos.y});

	if (editor->selecting) {
		selection_update(&editor->sel, editor->cursor.pos);
	}

	if (editor->debug_mode) {
		log_write(&editor->log, "editor_move_cursor_right: SUCCESS");
	}
}


void editor_move_cursor_left(Editor* editor)
{
	editor_cursor_update(editor);

	if (editor->cursor.pos.x == 0) {
		return;
	}

	if (editor->sel.active && !editor->selecting) {
		editor_selection_clear(editor);
	}

	const u32string* line = file_get_line_text_const(
		&editor_get_actual_file(editor)->file, editor->cursor.pos.y);
	size_t prev = grapheme_prev(line, editor->cursor.pos.x);
	editor_cursor_move(
		editor, (Position){prev, editor->cursor.pos.y});

	if (editor->selecting) {
		selection_update(&editor->sel, editor->cursor.pos);
	}

	if (editor->debug_mode) {
		log_write(&editor->log, "editor_move_cursor_left: SUCCESS");
	}
}


void editor_move_cursor_up(Editor* editor)
{
	editor_cursor_update(editor);

	if (editor->cursor.pos.y == 0) {
		return;
	}

	if (editor->sel.active && !editor->selecting) {
		editor_selection_clear(editor);
	}

	size_t y = editor->cursor.pos.y - 1;

	const u32string* text = file_get_line_text_const(
		&editor_get_actual_file(editor)->file, y);

	size_t x = screen_to_file_x(
		text,
		editor->cursor.preferred_column,
		editor_get_actual_file(editor)->file.tab_size);

	editor_cursor_move(editor, (Position){x, y});

	if (editor->selecting) {
		selection_update(&editor->sel, editor->cursor.pos);
	}

	if (editor->debug_mode) {
		log_write(&editor->log, "editor_move_cursor_up: SUCCESS");
	}
}


void editor_move_cursor_down(Editor* editor)
{
	editor_cursor_update(editor);

	if (editor->cursor.pos.y >=
		file_num_lines(&editor_get_actual_file(editor)->file) - 1)
	{
		return;
	}

	if (editor->sel.active && !editor->selecting) {
		editor_selection_clear(editor);
	}

	size_t y = editor->cursor.pos.y + 1;

	const u32string* text = file_get_line_text_const(
		&editor_get_actual_file(editor)->file, y);

	size_t x = screen_to_file_x(
		text,
		editor->cursor.preferred_column,
		editor_get_actual_file(editor)->file.tab_size);

	editor_cursor_move(editor, (Position){x, y});

	if (editor->selecting) {
		selection_update(&editor->sel, editor->cursor.pos);
	}

	if (editor->debug_mode) {
		log_write(&editor->log, "editor_move_cursor_down: SUCCESS");
	}
}


void editor_move_cursor_beginning_line(Editor* editor)
{
	if (editor->sel.active && !editor->selecting) {
		editor_selection_clear(editor);
	}

	editor_cursor_move(editor, (Position){0, editor->cursor.pos.y});

	if (editor->sel.active) {
		editor->sel.end.x = 0;
	}

	if (editor->debug_mode) {
		log_write(
			&editor->log,
			"editor_move_cursor_to_beginning_of_line: SUCCESS");
	}
}


void editor_move_cursor_end_line(Editor* editor)
{
	if (editor->sel.active && !editor->selecting) {
		editor_selection_clear(editor);
	}

	size_t line_size = file_size_line(
		&editor_get_actual_file(editor)->file, editor->cursor.pos.y);

	editor_cursor_move(
		editor, (Position){line_size, editor->cursor.pos.y});

	if (editor->sel.active && editor->selecting) {
		editor->sel.end.x = line_size;
	}

	if (editor->debug_mode) {
		log_write(
			&editor->log,
			"editor_move_cursor_to_end_of_line: SUCCESS");
	}
}


// --- SCROLL ---

void editor_scroll_up(Editor* editor)
{
	if (editor->view.row_offset > 0) {
		editor->view.row_offset--;

		if (editor->config.cursor_follow_scroll &&
			editor->cursor.pos.y >
				editor->view.row_offset + editor->tsize.rows - 1)
		{
			editor->cursor.pos.y--;
			editor->cursor.pos.x = 0;
		}

		if (editor->debug_mode) {
			log_write(
				&editor->log,
				"editor_scroll_up: row = %zu",
				editor->view.row_offset);
		}
	}
}


/// @details
///
/// The function must use the cursor's position on
/// the screen, not the inside the editor itself
void editor_scroll_left(Editor* editor)
{
	if (editor->view.col_offset > 0) {
		const u32string* line = file_get_line_text(
			&editor_get_actual_file(editor)->file,
			editor->cursor.pos.y);

		size_t file_x = screen_to_file_x(
			line,
			editor->view.col_offset - 1,
			editor_get_actual_file(editor)->file.tab_size);

		if (file_x >= u32string_size(line)) {
			return;
		}

		size_t x = file_to_screen_x(
			line,
			file_x,
			editor_get_actual_file(editor)->file.tab_size);

		uint32_t c = u32string_char(line, file_x);

		size_t width = char_screen_width(
			c, x, editor_get_actual_file(editor)->file.tab_size);

		size_t offset = (editor->view.col_offset >= width)
			? width
			: editor->view.col_offset;

		editor->view.col_offset -= offset;

		if (editor->config.cursor_follow_scroll) {
			editor_clamp_cursor_to_view(editor);
		}

		if (editor->debug_mode) {
			log_write(
				&editor->log,
				"editor_scroll_left: col = %zu",
				editor->view.col_offset);
		}
	}
}

void editor_scroll_down(Editor* editor)
{
	size_t lines =
		file_num_lines(&editor_get_actual_file(editor)->file);

	if (editor->view.row_offset < lines) {
		editor->view.row_offset++;

		if (editor->config.cursor_follow_scroll &&
			editor->view.row_offset < lines &&
			editor->cursor.pos.y < editor->view.row_offset)
		{
			editor->cursor.pos.y++;
			editor->cursor.pos.x = 0;
		}

		if (editor->debug_mode) {
			log_write(
				&editor->log,
				"editor_scroll_down: row = %zu",
				editor->view.row_offset);
		}
	}
}


/// @details
///
/// The function must use the cursor's position on
/// the screen, not the inside the editor itself
void editor_scroll_right(Editor* editor)
{
	const u32string* line = file_get_line_text(
		&editor_get_actual_file(editor)->file, editor->cursor.pos.y);

	size_t screen_size_line = file_to_screen_x(
		line,
		u32string_size(line),
		editor_get_actual_file(editor)->file.tab_size);

	if (editor->view.col_offset >= screen_size_line) {
		return;
	}

	size_t file_x = screen_to_file_x(
		line,
		editor->view.col_offset,
		editor_get_actual_file(editor)->file.tab_size);

	if (file_x >= u32string_size(line)) {
		return;
	}

	uint32_t c = u32string_char(line, file_x);

	size_t x = file_to_screen_x(
		line,
		editor->view.col_offset,
		editor_get_actual_file(editor)->file.tab_size);

	size_t width = char_screen_width(
		c, x, editor_get_actual_file(editor)->file.tab_size);

	editor->view.col_offset += width;

	if (editor->config.cursor_follow_scroll) {
		editor_clamp_cursor_to_view(editor);
	}

	if (editor->debug_mode) {
		log_write(
			&editor->log,
			"editor_scroll_right: col = %zu",
			editor->view.col_offset);
	}
}

void editor_scroll_up_terminal_size(Editor* editor)
{
	if (editor->view.row_offset > 0) {
		size_t delta = editor->tsize.rows;

		if (delta > editor->view.row_offset) {
			delta = editor->view.row_offset;
		}

		editor->view.row_offset -= delta;

		if (editor->config.cursor_follow_scroll) {
			if (editor->cursor.pos.y >= delta) {
				editor->cursor.pos.y -= delta;
			}
			else {
				editor->cursor.pos.y = 0;
			}
		}

		if (editor->debug_mode) {
			log_write(
				&editor->log,
				"editor_scroll_up_terminal_size: row = %zu",
				editor->view.row_offset);
		}
	}
}

void editor_scroll_down_terminal_size(Editor* editor)
{
	size_t lines =
		file_num_lines(&editor_get_actual_file(editor)->file);

	size_t max_offset =
		(lines > editor->tsize.rows) ? lines - editor->tsize.rows : 0;

	if (editor->view.row_offset < max_offset) {
		size_t delta = editor->tsize.rows;

		if (editor->view.row_offset + delta > max_offset) {
			delta = max_offset - editor->view.row_offset;
		}

		editor->view.row_offset += delta;

		if (editor->config.cursor_follow_scroll) {
			editor->cursor.pos.y += delta;

			if (editor->cursor.pos.y >= lines) {
				editor->cursor.pos.y = lines - 1;
			}
		}

		if (editor->debug_mode) {
			log_write(
				&editor->log,
				"editor_scroll_down_terminal_size: row = %zu",
				editor->view.row_offset);
		}
	}
}


/// --- MOVE_BETWEEN ---

void editor_move_between_words_right(Editor* editor, int fullword)
{
	size_t end = 0;
	size_t y = editor->cursor.pos.y;
	size_t x = editor->cursor.pos.x;

	const u32string* line = file_get_line_text_const(
		&editor_get_actual_file(editor)->file, y);

	size_t size = u32string_size(line);

	if (x == size) {
		return;
	}

	IsWordChar is_word =
		(fullword) ? is_utf_word_char : editor_get_IsWordChar(editor);

	if (is_word(u32string_char(line, x))) {
		for (size_t i = x; i < size; i++) {
			if (!is_word(u32string_char(line, i))) {
				end = i;
				break;
			}

			if (i == (size - 1)) {
				end = size;
			}
		}
	}

	else {
		for (size_t i = x; i < size; i++) {
			if (is_word(u32string_char(line, i))) {
				end = i;
				break;
			}

			if (i == (size - 1)) {
				end = size;
			}
		}
	}

	// if (end == 0) {
	// 	return;
	// }

	editor_cursor_move(editor, (Position){end, editor->cursor.pos.y});

	if (editor->debug_mode) {
		log_write(
			&editor->log,
			"editor_move_between_words_right: end before = (%zu, "
			"%zu)",
			editor->sel.end.x,
			editor->sel.end.y);
	}

	selection_update(&editor->sel, editor->cursor.pos);

	if (editor->debug_mode) {
		log_write(
			&editor->log,
			"editor_move_between_words_right: end after = (%zu, %zu)",
			editor->sel.end.x,
			editor->sel.end.y);
	}
}

void editor_move_between_words_left(Editor* editor, int fullword)
{
	if (editor->cursor.pos.x == 0) {
		return;
	}

	size_t start = 0;
	size_t y = editor->cursor.pos.y;
	size_t x = editor->cursor.pos.x;

	const u32string* line = file_get_line_text_const(
		&editor_get_actual_file(editor)->file, y);

	IsWordChar is_word =
		(fullword) ? is_utf_word_char : editor_get_IsWordChar(editor);

	if (is_word(u32string_char(line, x - 1))) {
		for (size_t i = x; i-- > 0;) {
			if (!is_word(u32string_char(line, i))) {
				start = i + 1;
				break;
			}
		}
	}

	else {
		for (size_t i = x; i-- > 0;) {
			if (is_word(u32string_char(line, i))) {
				start = i + 1;
				break;
			}
		}
	}

	editor_cursor_move(
		editor, (Position){start, editor->cursor.pos.y});

	if (editor->debug_mode) {
		log_write(
			&editor->log,
			"editor_move_between_words_left: end before = (%zu, %zu)",
			editor->sel.end.x,
			editor->sel.end.y);
	}

	selection_update(&editor->sel, editor->cursor.pos);

	if (editor->debug_mode) {
		log_write(
			&editor->log,
			"editor_move_between_words_left: end after = (%zu, %zu)",
			editor->sel.end.x,
			editor->sel.end.y);
	}
}
