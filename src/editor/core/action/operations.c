/// @file operations.c
///
/// @brief Implementation of editor actions

#include <assert.h>

#include "editor/core/action.h"

// --- OPERATION ---

static void
operation_select(Editor* editor, Position start, Position end)
{
	editor_selection_clear(editor);
	selection_start(&editor->sel, start);
	selection_update(&editor->sel, end);
	editor->selecting = 0;
}

static void
operation_select_lines(Editor* editor, size_t start, size_t end)
{
	Position a = {0, start};
	Position b = {
		file_size_line(&editor_get_actual_file(editor)->file, end),
		end};
	operation_select(editor, a, b);
}


/// @details
///
/// op->cursor_remove indicates where the cursor should
/// go when removing the text, while op->cursor_insert
/// indicates where the cursor should go when inserting
/// the text
void editor_operation_insert(Editor* editor, const Operation* op)
{
	if (u32string_is_empty(&op->insert.text)) {
		return;
	}

	editor_selection_clear(editor);

	editor->cursor.pos = op->cursor_remove;

	Clipboard cb;

	cb.text = u32string_clone(&op->insert.text);

	int ret = file_paste_clipboard(
		&editor_get_actual_file(editor)->file,
		&cb,
		&editor->cursor,
		NULL);

	clipboard_free(&cb);

	if (ret < 0) {
		return;
	}

	editor_cursor_move(editor, op->cursor_insert);

	operation_select(editor, op->cursor_remove, op->cursor_insert);

	if (editor->debug_mode) {
		log_write(
			&editor->log,
			"editor_operation_insert: "
			"cr = (%zu, %zu), "
			"ci = (%zu, %zu)",
			op->cursor_remove.x,
			op->cursor_remove.y,
			op->cursor_insert.x,
			op->cursor_insert.y);
	}
}


/// @details
///
/// op->cursor_remove indicates where the cursor should
/// go when removing the text, while op->cursor_insert
/// indicates where the cursor should go when inserting
/// the text
void editor_operation_remove(Editor* editor, const Operation* op)
{
	editor_selection_clear(editor);

	Selection sel;
	selection_start(&sel, POS_ZERO);

	sel.start = op->delete.start;
	sel.end = op->delete.end;

	editor->cursor.pos = op->cursor_insert;

	int ret = file_delete_selection(
		&editor_get_actual_file(editor)->file, &sel, NULL);

	if (ret < 0) {
		return;
	}

	editor_cursor_move(editor, op->cursor_remove);

	if (editor->debug_mode) {
		log_write(
			&editor->log,
			"editor_operation_remove: "
			"cr = (%zu, %zu), "
			"ci = (%zu, %zu)",
			op->cursor_remove.x,
			op->cursor_remove.y,
			op->cursor_insert.x,
			op->cursor_insert.y);
	}
}


/// @details
///
/// op->cursor_remove indicates where the cursor should
/// go when unindenting the text, while op->cursor_insert
/// indicates where the cursor should go when indenting
/// the text
void editor_operation_indent(Editor* editor, const Operation* op)
{
	editor_selection_clear(editor);

	size_t start = op->indent.start.y;
	size_t end = op->indent.end.y;

	for (size_t y = start; y <= end; y++) {
		int ret = file_indent_a_line(
			&editor_get_actual_file(editor)->file, y, NULL);

		if (ret < 0) {
			return;
		}
	}

	editor_cursor_move(editor, op->cursor_insert);

	operation_select_lines(editor, start, end);

	if (editor->debug_mode) {
		log_write(
			&editor->log,
			"editor_operation_indent: "
			"start = %zu, "
			"end = %zu, "
			"cr = (%zu, %zu), "
			"ci = (%zu, %zu)",
			op->indent.start.y,
			op->indent.end.y,
			op->cursor_remove.x,
			op->cursor_remove.y,
			op->cursor_insert.x,
			op->cursor_insert.y);
	}
}


/// @details
///
/// op->cursor_remove indicates where the cursor should
/// go when unindenting the text, while op->cursor_insert
/// indicates where the cursor should go when indenting
/// the text
void editor_operation_unindent(Editor* editor, const Operation* op)
{
	editor_selection_clear(editor);

	size_t start = op->unindent.start.y;
	size_t end = op->unindent.end.y;

	for (size_t y = start; y <= end; y++) {
		int ret = file_unindent_a_line(
			&editor_get_actual_file(editor)->file, y, NULL);

		if (ret < 0) {
			return;
		}
	}

	editor_cursor_move(editor, op->cursor_remove);

	operation_select_lines(editor, start, end);

	if (editor->debug_mode) {
		log_write(
			&editor->log,
			"editor_operation_unindent: "
			"start = %zu, "
			"end = %zu, "
			"cr = (%zu, %zu), "
			"ci = (%zu, %zu)",
			op->unindent.start.y,
			op->unindent.end.y,
			op->cursor_remove.x,
			op->cursor_remove.y,
			op->cursor_insert.x,
			op->cursor_insert.y);
	}
}


/// @details
///
/// op->cursor_remove indicates where the cursor should move
/// when un/discommenting the text, while op->cursor_insert
/// indicates where the cursor should move when commenting
/// the text
void editor_operation_comment(Editor* editor, const Operation* op)
{
	editor_selection_clear(editor);

	if (!editor_get_actual_file(editor)->language) {
		return;
	}

	const struct language_rules* rules =
		editor_get_actual_file(editor)->language->rules;

	if (!rules) {
		return;
	}

	const char* comment_fmt = rules->comment_fmt;

	if (!comment_fmt) {
		return;
	}


	size_t start = op->comment.start.y;
	size_t end = op->comment.end.y;
	ssize_t move_cursor = 0;

	for (size_t y = start; y <= end; y++) {
		file_comment_line(
			&editor_get_actual_file(editor)->file,
			y,
			comment_fmt,
			&move_cursor);
	}

	operation_select_lines(editor, start, end);

	if (move_cursor < 0) {
		editor_cursor_move(editor, op->cursor_remove);
	}

	else if (move_cursor >= 0) {
		editor_cursor_move(editor, op->cursor_insert);
	}

	if (editor->debug_mode) {
		log_write(
			&editor->log,
			"editor_operation_comment: "
			"start = %zu, "
			"end = %zu, "
			"cr = (%zu, %zu), "
			"ci = (%zu, %zu)",
			op->comment.start.y,
			op->comment.end.y,
			op->cursor_remove.x,
			op->cursor_remove.y,
			op->cursor_insert.x,
			op->cursor_insert.y);
	}
}


/// @brief Remove the patterns in the positions indicated
/// by @b replacements
///
/// The "bug" mentioned in the code comments relates to the
/// fact that removing text from positions that likely
/// do not belong to consistently contigous lines makes
/// it impossible to correctly update the tokens within the file
/// in a manner consistent with the rest of the mechanism
/// that is already used for this purpose.
/// Perhaps this isn't a bug, but rather a consequence of the
/// nature of the token modification.
///
/// @param editor Pointer to a @b Editor
/// @param pattern Pattern to be removed
/// @param replacements Positions where the removals took place
static void delete_from_replacements(
	Editor* editor, const u32string* pattern, Vector* replacements)
{
	size_t pattern_size = u32string_size(pattern);
	size_t y = 0;
	size_t deletes = 0;

	u32string* line_text =
		vector_get(&editor_get_actual_file(editor)->file.lines, y);

	Vector new_replacements;

	vector_init(&new_replacements, sizeof(Position), NULL);

	for (size_t i = 0; i < replacements->size; i++) {
		const Position* pos = vector_get_const(replacements, i);

		if (y != pos->y) {
			y = pos->y;

			line_text = vector_get(
				&editor_get_actual_file(editor)->file.lines, y);

			deletes = 0;
		}

		size_t offset = deletes * pattern_size;
		size_t begin = pos->x - offset;
		size_t end = pos->x + pattern_size - offset;

		Position new_pos = (Position){begin, y};

		vector_push(&new_replacements, &new_pos);

		u32string_remove_range(line_text, begin, end);

		deletes++;
	}

	assert(replacements->size == new_replacements.size);

	// resolving a BUG 😠: 13/08/26
	size_t start = ((Position*)vector_get(replacements, 0))->y;
	size_t end =
		((Position*)vector_get(replacements, replacements->size - 1))
			->y;

	for (size_t y = start; y <= end; y++) {
		file_set_line_dirty(&editor_get_actual_file(editor)->file, y);
	}

	vector_free(replacements);
	*replacements = new_replacements;
}


/// @brief Replace the patterns in the positions indicated
/// by @b replacements
///
/// The "bug" mentioned in the code comments relates to the
/// fact that removing text from positions that likely
/// do not belong to consistently contigous lines makes
/// it impossible to correctly update the tokens within the file
/// in a manner consistent with the rest of the mechanism
/// that is already used for this purpose.
/// Perhaps this isn't a bug, but rather a consequence of the
/// nature of the token modification.
///
/// @param editor Pointer to a @b Editor
/// @param pattern Pattern to be replaced
/// @param text Text to replace @b pattern
/// @param replacements Positions where the replacements took place
static void replace_from_replacements(
	Editor* editor,
	const u32string* pattern,
	const u32string* text,
	Vector* replacements)
{
	size_t pattern_size = u32string_size(pattern);
	size_t text_size = u32string_size(text);
	size_t y = 0;
	size_t replaces = 0;
	ssize_t size_offset = text_size - pattern_size;

	u32string* line_text =
		vector_get(&editor_get_actual_file(editor)->file.lines, y);

	Vector new_replacements;

	vector_init(&new_replacements, sizeof(Position), NULL);

	for (size_t i = 0; i < replacements->size; i++) {
		const Position* pos = vector_get_const(replacements, i);

		if (y != pos->y) {
			y = pos->y;
			line_text = vector_get(
				&editor_get_actual_file(editor)->file.lines, y);

			replaces = 0;
		}

		ssize_t replace_offset = replaces * size_offset;
		size_t begin = pos->x + replace_offset;
		size_t end = pos->x + pattern_size + replace_offset;

		Position new_pos = (Position){begin, y};

		vector_push(&new_replacements, &new_pos);

		u32string_remove_range(line_text, begin, end);

		u32string_insert_range_raw(
			line_text,
			begin,
			u32string_into_ptr_const(text),
			text_size);

		replaces++;
	}

	assert(replacements->size == new_replacements.size);

	// resolving a BUG 😠: 13/08/26
	size_t start = ((Position*)vector_get(replacements, 0))->y;
	size_t end =
		((Position*)vector_get(replacements, replacements->size - 1))
			->y;

	for (size_t y = start; y <= end; y++) {
		file_set_line_dirty(&editor_get_actual_file(editor)->file, y);
	}

	vector_free(replacements);
	*replacements = new_replacements;
}


/// @details
///
/// op->cursor_remove indicates where the cursor should
/// move when replacing the larger pattern with the smaller
/// one, while op->cursor_insert indicates the opposite
void editor_operation_replace(Editor* editor, Operation* op)
{
	if (u32string_is_empty(&op->replace.old_text) &&
		u32string_is_empty(&op->replace.new_text))
	{
		return;
	}

	editor_selection_clear(editor);

	if (u32string_is_empty(&op->replace.new_text)) {
		delete_from_replacements(
			editor, &op->replace.old_text, &op->replace.replacements);
	}

	else {
		replace_from_replacements(
			editor,
			&op->replace.old_text,
			&op->replace.new_text,
			&op->replace.replacements);
	}

	file_set_has_dirty_line(&editor_get_actual_file(editor)->file);

	size_t pattern_size = u32string_size(&op->replace.old_text);
	size_t text_size = u32string_size(&op->replace.new_text);

	ssize_t offset = (ssize_t)text_size - (ssize_t)pattern_size;

	editor->cursor.pos =
		(offset > 0) ? op->cursor_insert : op->cursor_remove;

	editor_cursor_update(editor);

	if (op->replace.replacements.size > 0 && text_size > 0) {
		const Position* replacement =
			vector_get_const(&op->replace.replacements, 0);
		Position end = *replacement;
		end.x += text_size;
		operation_select(editor, *replacement, end);
	}
}


/// @details
///
/// op->cursor_remove indicates where the cursor should
/// move when moving the lines up, while op->cursor_insert
/// indicates the opposite
void editor_operation_linemove(Editor* editor, Operation* op)
{
	editor_selection_clear(editor);

	size_t start = op->linemove.start.y;
	size_t end = op->linemove.end.y;

	if (editor->debug_mode) {
		log_write(
			&editor->log,
			"editor_operation_linemove: "
			"start = %zu, "
			"end = %zu, "
			"cr = (%zu, %zu), "
			"ci = (%zu, %zu)",
			start,
			end,
			op->cursor_remove.x,
			op->cursor_remove.y,
			op->cursor_insert.x,
			op->cursor_insert.y);
	}

	if (op->linemove.direction == LINEMOVE_UP) {
		if (start != end) {
			for (size_t i = start; i < end + 1; i++) {
				int ret = file_move_line_up(
					&editor_get_actual_file(editor)->file, i, NULL);

				if (ret < 0) {
					return;
				}
			}
		}

		else {
			int ret = file_move_line_up(
				&editor_get_actual_file(editor)->file, start, NULL);

			if (ret < 0) {
				return;
			}
		}

		if (op->linemove.start.y > 0) {
			op->linemove.start.y--;
			op->linemove.end.y--;
		}

		editor_cursor_move(editor, op->cursor_remove);
	}

	else {
		if (start != end) {
			size_t index = end;

			while (1) {
				int ret = file_move_line_down(
					&editor_get_actual_file(editor)->file,
					index,
					NULL);

				if (ret < 0) {
					return;
				}

				if (index == start) {
					break;
				}

				index--;
			}
		}

		else {
			int ret = file_move_line_down(
				&editor_get_actual_file(editor)->file, start, NULL);

			if (ret < 0) {
				return;
			}
		}

		if (op->linemove.start.y <
			file_num_lines(&editor_get_actual_file(editor)->file) - 1)
		{
			op->linemove.start.y++;
			op->linemove.end.y++;
		}

		editor_cursor_move(editor, op->cursor_insert);
	}

	operation_select_lines(
		editor, op->linemove.start.y, op->linemove.end.y);
}


/// --- UNDO AND REDO

int editor_undo(Editor* editor, Result* result, int show_error)
{
	result_ok(result);
	if (editor_get_actual_file(editor)->readonly) {
		result_set_error(
			result,
			ERROR_FILE_READ_ONLY,
			"editor_undo: file is read-only");
		if (show_error && result) {
			prompt_init(
				&editor->status_bar, PROMPT_READONLY, PT_INFO);
		}

		return EIE_NOT_FATAL_ERROR;
	}

	if (stack_empty(&editor_get_actual_file(editor)->undo)) {
		return EIE_NOT_AN_ERROR;
	}

	editor_get_actual_file(editor)->file.dirty = 1;

	Operation op;
	stack_pop(&editor_get_actual_file(editor)->undo, &op);

	switch (op.type) {
	case OP_INSERT: {
		Operation redo_op = operation_inverse(&op);

		editor_operation_remove(editor, &redo_op);

		stack_push(&editor_get_actual_file(editor)->redo, &redo_op);

		break;
	}

	case OP_DELETE: {
		Operation redo_op = operation_inverse(&op);

		editor_operation_insert(editor, &redo_op);

		stack_push(&editor_get_actual_file(editor)->redo, &redo_op);

		break;
	}

	case OP_INDENT: {
		Operation redo_op = operation_inverse(&op);

		editor_operation_unindent(editor, &redo_op);

		stack_push(&editor_get_actual_file(editor)->redo, &redo_op);

		break;
	}

	case OP_UNINDENT: {
		Operation redo_op = operation_inverse(&op);

		editor_operation_indent(editor, &redo_op);

		stack_push(&editor_get_actual_file(editor)->redo, &redo_op);

		break;
	}

	case OP_COMMENT: {
		Operation redo_op = operation_inverse(&op);

		editor_operation_comment(editor, &redo_op);

		stack_push(&editor_get_actual_file(editor)->redo, &redo_op);

		break;
	}

	case OP_REPLACE: {
		Operation redo_op = operation_inverse(&op);

		editor_operation_replace(editor, &redo_op);

		stack_push(&editor_get_actual_file(editor)->redo, &redo_op);

		break;
	}

	case OP_LINEMOVE: {
		Operation redo_op = operation_inverse(&op);

		editor_operation_linemove(editor, &redo_op);

		stack_push(&editor_get_actual_file(editor)->redo, &redo_op);

		break;
	}

	default:
		break;
	}

	if (editor->debug_mode) {
		log_write(&editor->log, "editor_undo: type %d", op.type);
	}
	return EIE_OK;
}

int editor_redo(Editor* editor, Result* result, int show_error)
{
	result_ok(result);
	if (editor_get_actual_file(editor)->readonly) {
		result_set_error(
			result,
			ERROR_FILE_READ_ONLY,
			"editor_redo: file is read-only");
		if (show_error && result) {
			prompt_init(
				&editor->status_bar, PROMPT_READONLY, PT_INFO);
		}

		return EIE_NOT_FATAL_ERROR;
	}

	if (stack_empty(&editor_get_actual_file(editor)->redo)) {
		return EIE_NOT_AN_ERROR;
	}


	editor_get_actual_file(editor)->file.dirty = 1;

	Operation op;
	stack_pop(&editor_get_actual_file(editor)->redo, &op);

	switch (op.type) {
	case OP_INSERT: {
		Operation undo_op = operation_inverse(&op);

		editor_operation_remove(editor, &undo_op);

		stack_push(&editor_get_actual_file(editor)->undo, &undo_op);

		break;
	}

	case OP_DELETE: {
		Operation undo_op = operation_inverse(&op);

		editor_operation_insert(editor, &undo_op);

		stack_push(&editor_get_actual_file(editor)->undo, &undo_op);

		break;
	}

	case OP_INDENT: {
		Operation undo_op = operation_inverse(&op);

		editor_operation_unindent(editor, &undo_op);

		stack_push(&editor_get_actual_file(editor)->undo, &undo_op);

		break;
	}

	case OP_UNINDENT: {
		Operation undo_op = operation_inverse(&op);

		editor_operation_indent(editor, &undo_op);

		stack_push(&editor_get_actual_file(editor)->undo, &undo_op);

		break;
	}

	case OP_COMMENT: {
		Operation undo_op = operation_inverse(&op);

		editor_operation_comment(editor, &undo_op);

		stack_push(&editor_get_actual_file(editor)->undo, &undo_op);

		break;
	}

	case OP_REPLACE: {
		Operation undo_op = operation_inverse(&op);

		editor_operation_replace(editor, &undo_op);

		stack_push(&editor_get_actual_file(editor)->undo, &undo_op);

		break;
	}

	case OP_LINEMOVE: {
		Operation undo_op = operation_inverse(&op);

		editor_operation_linemove(editor, &undo_op);

		stack_push(&editor_get_actual_file(editor)->undo, &undo_op);

		break;
	}

	default:
		break;
	}

	if (editor->debug_mode) {
		log_write(&editor->log, "editor_redo: type %d", op.type);
	}
	return EIE_OK;
}
