#include <assert.h>

#include "editor/input/input.h"
#include "editor/core/action.h"

static int prompt_input_is_navigation(const struct normal_key* key)
{
	uint32_t c = key->content;
	uint32_t m = key->modifiers;

	if (c == ARROW_RIGHT && m == 0) {
		return 1;
	}
	if (c == ARROW_LEFT && m == 0) {
		return 1;
	}
	if (c == 127 || c == '\b') {
		return 1;
	}
	if (u32_is_printable(c) && m == 0) {
		return 1;
	}

	return 0;
}

static int
prompt_input_is_editor_local(Editor* editor, struct normal_key key)
{
	if (prompt_input_is_navigation(&key)) {
		return 1;
	}

	if (normal_key_equal(
			&key, &editor->config.keybinds[ACTION_MOVE_START_LINE]))
	{
		return 1;
	}
	if (normal_key_equal(
			&key, &editor->config.keybinds[ACTION_MOVE_END_LINE]))
	{
		return 1;
	}
	if (normal_key_equal(
			&key,
			&editor->config.keybinds[ACTION_DEL_FROM_CURSOR_LEFT]))
	{
		return 1;
	}
	if (normal_key_equal(
			&key,
			&editor->config.keybinds[ACTION_DEL_FROM_CURSOR_RIGHT]))
	{
		return 1;
	}

	return 0;
}

int editor_handle_input(
	Editor* editor, struct event event, RenderNeed* need)
{
	int ret = 1;
	RenderNeed render_need = RENDER_EDITOR;

	if (editor->has_window) {
		ret = editor_handle_window_input(editor, event);
		if (need) {
			*need = RENDER_EDITOR;
		}
		return ret;
	}

	if (editor->status_bar.active &&
		editor->status_bar.type == PT_INFO)
	{
		if (event.type == EVENT_KEY) {
			prompt_deactivate(
				&editor->status_bar, editor->tsize.rows);
		}

		if (event.type == EVENT_MOUSE && event.mouse.pressed) {
			prompt_deactivate(
				&editor->status_bar, editor->tsize.rows);
		}
	}

	if (editor->status_bar.active &&
		editor->status_bar.type == PT_INTERACTIVE &&
		event.type == EVENT_KEY &&
		prompt_input_is_editor_local(editor, event.key))
	{
		render_need = RENDER_PROMPT;
	}

	switch (event.type) {
	case EVENT_KEY:
		ret = editor_handle_normal_input(editor, event.key);
		break;

	case EVENT_MOUSE:
		ret = editor_handle_mouse_input(editor, event.mouse);
		break;

	default:
		ret = 0;
		break;
	}

	cursor_clamp(
		&editor->cursor,
		file_size_line(
			&editor_get_actual_file(editor)->file,
			editor->cursor.pos.y),
		file_num_lines(&editor_get_actual_file(editor)->file));
	cursor_snap_to_grapheme(
		&editor->cursor,
		file_get_line_text(
			&editor_get_actual_file(editor)->file,
			editor->cursor.pos.y));

	if (editor->config.cursor_follow_scroll) {
		update_scroll(
			&editor->view,
			editor->cursor.pos,
			editor_cursor_screen_x(editor),
			&editor->tsize);
	}

	// If prompt state changed (e.g. Enter/Esc closed it), redraw editor.
	if (render_need == RENDER_PROMPT) {
		if (!editor->status_bar.active ||
			editor->status_bar.type != PT_INTERACTIVE)
		{
			render_need = RENDER_EDITOR;
		}
	}

	if (need) {
		*need = render_need;
	}

	return ret;
}

void editor_handle_file_change(Editor* editor)
{
	if (editor_get_actual_file(editor)->externally_deleted) {
		editor_handle_deleted(editor);

		return;
	}

	if (editor_get_actual_file(editor)->externally_moved_from) {
		editor_handle_moved_from(editor);

		return;
	}

	if (editor_get_actual_file(editor)->externally_modified) {
		editor_handle_modified(editor);

		return;
	}

	if (editor_get_actual_file(editor)->externally_attrib_changed) {
		editor_handle_attrib_changed(editor);

		return;
	}
}
