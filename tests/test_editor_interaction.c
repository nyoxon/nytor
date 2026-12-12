#include "test.h"

#include "editor/core/action.h"
#include "editor/input/keyboard.h"
#include "editor/input/mouse.h"
#include "editor/input/input.h"
#include "editor/render/render.h"
#include "editor/core/history.h"
#include "editor/core/config.h"
#include "editor/core/editor_file.h"
#include "editor/core/prompt.h"
#include "plugins/plugin.h"
#include "terminal/input.h"
#include <dlfcn.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>

static int
capture_editor(Editor* editor, char* output, size_t capacity)
{
	FILE* capture = tmpfile();
	if (!capture) {
		return -1;
	}
	fflush(stdout);
	int saved_stdout = dup(STDOUT_FILENO);
	if (saved_stdout < 0 || dup2(fileno(capture), STDOUT_FILENO) < 0)
	{
		fclose(capture);
		return -1;
	}
	editor_render(editor);
	fflush(stdout);
	int restored = dup2(saved_stdout, STDOUT_FILENO);
	close(saved_stdout);
	if (restored < 0 || fseek(capture, 0, SEEK_SET) != 0) {
		fclose(capture);
		return -1;
	}
	size_t size = fread(output, 1, capacity - 1, capture);
	output[size] = '\0';
	fclose(capture);
	return (int)size;
}

static void strip_csi(const char* input, char* output)
{
	size_t out = 0;
	for (size_t i = 0; input[i]; i++) {
		if ((unsigned char)input[i] == 0x1B && input[i + 1] == '[') {
			i += 2;
			while (input[i] &&
				   !((unsigned char)input[i] >= 0x40 &&
					 (unsigned char)input[i] <= 0x7E))
			{
				i++;
			}
			continue;
		}
		output[out++] = input[i];
	}
	output[out] = '\0';
}

int test_editor_interaction(void)
{
	Editor editor = {0};
	EditorFile file = {0};
	file_init(&file.file);
	file.file.tab_size = 4;
	file.file.use_spaces = 1;
	file.readonly = 0;
	file.type = EDITOR_FILE_LOADED;
	Line first = line_with_text(u32string_from("alpha"));
	Line second = line_with_text(u32string_from("beta"));
	file_push(&file.file, &first);
	file_push(&file.file, &second);
	stack_init(
		&file.undo,
		HISTORY_CAPACITY,
		sizeof(Operation),
		vector_operation_destroy);
	stack_init(
		&file.redo,
		HISTORY_CAPACITY,
		sizeof(Operation),
		vector_operation_destroy);
	vector_init(&editor.files, sizeof(EditorFile), NULL);
	editor_files_push(&editor, &file);
	editor.actual_file_index = 0;
	EditorFile* ef = editor_get_actual_file(&editor);
	editor.tsize = (TerminalSize){.rows = 24, .cols = 80};
	editor.cursor.pos = (Position){2, 0};
	config_default(&editor.config);
	editor.config.line_numbers = 0;

	CHECK(
		editor_handle_normal_input(
			&editor, (struct normal_key){'X', 0}) == 1);
	CHECK(u32string_equalu8(
		file_get_line_text(&ef->file, 0), "alXpha"));
	CHECK(
		editor_handle_normal_input(
			&editor, (struct normal_key){'z', KEY_MOD_CTRL}) == 1);
	CHECK(
		u32string_equalu8(file_get_line_text(&ef->file, 0), "alpha"));
	CHECK(
		editor_handle_normal_input(
			&editor, (struct normal_key){'y', KEY_MOD_CTRL}) == 1);
	CHECK(u32string_equalu8(
		file_get_line_text(&ef->file, 0), "alXpha"));

	struct mouse_event click = {
		.button = MOUSE_BUTTON_LEFT, .x = 3, .y = 2, .pressed = 1};
	CHECK(editor_handle_mouse_input(&editor, click) == 1);
	CHECK(editor.cursor.pos.y == 1 && editor.cursor.pos.x == 2);
	selection_clear(&editor.sel);

	/* Unicode/grapheme-lite: cursor snaps to cluster boundary. */
	{
		u32string line = u32string_new();
		u32string_push(&line, 0x263A); /* ☺ */
		u32string_push(&line, 0xFE0F); /* VS16 */
		u32string_push(&line, (uint32_t)'!');
		for (size_t i = 0; i < ef->file.lines.size; i++) {
			Line* oldl = vector_get(&ef->file.lines, i);
			line_free(oldl);
		}
		ef->file.lines.size = 0;
		Line l = line_with_text(line);
		file_push(&ef->file, &l);
		editor.cursor.pos = (Position){1, 0}; /* inside cluster */
		cursor_snap_to_grapheme(
			&editor.cursor, file_get_line_text(&ef->file, 0));
		CHECK(editor.cursor.pos.x == 0);
		editor.cursor.pos = (Position){2, 0}; /* after cluster */
		cursor_snap_to_grapheme(
			&editor.cursor, file_get_line_text(&ef->file, 0));
		CHECK(editor.cursor.pos.x == 2);
	}

	/* Unicode/grapheme-lite: cursor snaps to cluster boundary. */
	{
		u32string line = u32string_new();
		u32string_push(&line, 0x263A); /* ☺ */
		u32string_push(&line, 0xFE0F); /* VS16 */
		u32string_push(&line, (uint32_t)'!');
		/* Reset file content (small test-only reset). */
		for (size_t i = 0; i < ef->file.lines.size; i++) {
			Line* old = vector_get(&ef->file.lines, i);
			line_free(old);
		}
		ef->file.lines.size = 0;
		Line l = line_with_text(line);
		file_push(&ef->file, &l);
		editor.cursor.pos = (Position){1, 0}; /* inside cluster */
		cursor_snap_to_grapheme(
			&editor.cursor, file_get_line_text(&ef->file, 0));
		CHECK(editor.cursor.pos.x == 0);
		editor.cursor.pos = (Position){2, 0}; /* after cluster */
		cursor_snap_to_grapheme(
			&editor.cursor, file_get_line_text(&ef->file, 0));
		CHECK(editor.cursor.pos.x == 2);

		/* Backspace/delete should not split cluster when cursor is at cluster end. */
		editor.cursor.pos = (Position){2, 0}; /* end of cluster */
		CHECK(
			editor_delete_char_or_selection(
				&editor, ' ', ' ', NULL) >= 0);
		CHECK(
			u32string_equalu8(file_get_line_text(&ef->file, 0), "!"));

		/* Recreate and test delete-from-cursor-right on a cluster.
		 * Function semantics: delete to end of line. Cursor inside cluster must be
		 * snapped to boundary first (no half-cluster left behind). */
		for (size_t i = 0; i < ef->file.lines.size; i++) {
			Line* oldl = vector_get(&ef->file.lines, i);
			line_free(oldl);
		}
		ef->file.lines.size = 0;
		u32string line2 = u32string_new();
		u32string_push(&line2, 0x263A);
		u32string_push(&line2, 0xFE0F);
		u32string_push(&line2, (uint32_t)'!');
		Line l2 = line_with_text(line2);
		file_push(&ef->file, &l2);
		editor.cursor.pos = (Position){1, 0}; /* inside cluster */
		cursor_snap_to_grapheme(
			&editor.cursor, file_get_line_text(&ef->file, 0));
		CHECK(editor.cursor.pos.x == 0);
		CHECK(editor_del_from_cursor_right(&editor, NULL) >= 0);
		CHECK(
			u32string_equalu8(file_get_line_text(&ef->file, 0), ""));
	}
	/* Restore original content for the remaining interaction checks. */
	for (size_t i = 0; i < ef->file.lines.size; i++) {
		Line* oldl = vector_get(&ef->file.lines, i);
		line_free(oldl);
	}
	ef->file.lines.size = 0;
	Line l0 = line_with_text(u32string_from("alXpha"));
	Line l1 = line_with_text(u32string_from("beta"));
	file_push(&ef->file, &l0);
	file_push(&ef->file, &l1);
	editor.cursor.pos = (Position){2, 1};
	editor.view.row_offset = 0;
	editor.view.col_offset = 0;
	editor.selecting = 0;
	struct mouse_event selection = {
		.button = MOUSE_BUTTON_RIGHT, .x = 2, .y = 1, .pressed = 1};
	CHECK(editor_handle_mouse_input(&editor, selection) == 1);
	CHECK(editor.sel.active);
	editor.config.left_click_end_selection = 1;
	CHECK(editor_handle_mouse_input(&editor, click) == 1);
	CHECK(!editor.sel.active);
	char render_output[8192];
	CHECK(
		capture_editor(
			&editor, render_output, sizeof(render_output)) > 0);
	char plain_output[8192];
	strip_csi(render_output, plain_output);
	CHECK(strstr(plain_output, "alXpha") != NULL);
	CHECK(strstr(plain_output, "beta") != NULL);

	/* RenderNeed / prompt rendering: prompt-local input should request
	 * prompt-only redraw; non-local should request editor redraw. */
	{
		prompt_init(&editor.status_bar, PROMPT_FIND, PT_INTERACTIVE);
		RenderNeed need = RENDER_EDITOR;
		struct event ev = {0};
		ev.type = EVENT_KEY;
		ev.key = (struct normal_key){'a', 0};
		CHECK(editor_handle_input(&editor, ev, &need) == 1);
		CHECK(need == RENDER_PROMPT);
		CHECK(editor.status_bar.active);
		CHECK(u32string_equalu8(&editor.status_bar.buf, "a"));

		ev.key = (struct normal_key){ARROW_LEFT, 0};
		need = RENDER_EDITOR;
		CHECK(editor_handle_input(&editor, ev, &need) == 1);
		CHECK(need == RENDER_PROMPT);
		CHECK(editor.status_bar.cursor.pos.x == 0);

		/* prompt draw should keep the interactive cursor owned by prompt */
		FILE* cap = tmpfile();
		CHECK(cap != NULL);
		fflush(stdout);
		int saved = dup(STDOUT_FILENO);
		CHECK(saved >= 0);
		CHECK(dup2(fileno(cap), STDOUT_FILENO) >= 0);
		editor_render(&editor);
		fflush(stdout);
		CHECK(dup2(saved, STDOUT_FILENO) >= 0);
		close(saved);
		fseek(cap, 0, SEEK_SET);
		char outbuf[4096];
		size_t n = fread(outbuf, 1, sizeof(outbuf) - 1, cap);
		outbuf[n] = '\0';
		fclose(cap);
		/* interactive prompt should end with cursor visible at prompt row */
		CHECK(strstr(outbuf, "\033[?25h") != NULL);
		CHECK(strstr(outbuf, "\033[24;") != NULL);

		/* Find/quit key deactivates find prompt; that requires full editor redraw */
		ev.key = (struct normal_key){'f', KEY_MOD_CTRL}; /* ACTION_FIND default */
		need = RENDER_PROMPT;
		CHECK(editor_handle_input(&editor, ev, &need) == 1);
		CHECK(need == RENDER_EDITOR);
		CHECK(!editor.status_bar.active);
	}

	/* Search/match/block use on-demand tokenization (no stored line tokens). */
	{
		void* handle = dlopen("build/plugins/lexers/c/c_lexer.so", RTLD_NOW | RTLD_LOCAL);
		CHECK(handle != NULL);
		plugin_init_t init;
		void* sym = dlsym(handle, "plugin_init");
		memcpy(&init, &sym, sizeof(init));
		CHECK(init != NULL);
		const struct language_plugin* plugin = init();
		CHECK(plugin && plugin->create_lexer);
		editor_get_actual_file(&editor)->lexer = plugin->create_lexer();
		editor_get_actual_file(&editor)->language = plugin;

		/* rebuild file content */
		for (size_t i = 0; i < ef->file.lines.size; i++) {
			Line* oldl = vector_get(&ef->file.lines, i);
			line_free(oldl);
		}
		ef->file.lines.size = 0;
		Line a = line_with_text(u32string_from("int main() {"));
		Line b = line_with_text(u32string_from("  printf(\"hello\");"));
		Line c = line_with_text(u32string_from("  return 0;"));
		Line d = line_with_text(u32string_from("}"));
		file_push(&ef->file, &a);
		file_push(&ef->file, &b);
		file_push(&ef->file, &c);
		file_push(&ef->file, &d);
		editor_get_actual_file(&editor)->tokenized = 0;
		editor_file_create_tokens(editor_get_actual_file(&editor));

		u32string pat = u32string_from("return");
		editor.cursor.pos = POS_ZERO;
		CHECK(editor_find_next_pattern_match(&editor, (Position){0,0}, &pat, 1) == 1);
		CHECK(editor.sel.active);
		CHECK(editor.sel.start.y == 2 && editor.sel.start.x == 2);
		CHECK(editor.sel.end.y == 2 && editor.sel.end.x == 8);
		u32string_free(&pat);

		/* match should select next occurrence/pattern behavior; at least not crash */
		editor.cursor.pos = (Position){0,0};
		editor.sel.active = 0;
		pat = u32string_from("int");
		CHECK(editor_find_next_pattern_match(&editor, (Position){0,0}, &pat, 1) == 1);
		u32string_free(&pat);

		/* block match on braces */
		editor.cursor.pos = (Position){12, 0}; /* on { */
		CHECK(editor_find_actual_block(&editor) == 1);
		CHECK(editor.cursor.pos.y == 3 && editor.cursor.pos.x == 0);

		/* find from inside string should ignore delimiter-like chars in tokens */
		editor.cursor.pos = (Position){10, 1}; /* inside "hello" */
		/* just ensure call is safe */
		(void)editor_find_actual_block(&editor);

		if (editor_get_actual_file(&editor)->lexer &&
			editor_get_actual_file(&editor)->lexer->destroy)
		{
			editor_get_actual_file(&editor)->lexer->destroy(
				editor_get_actual_file(&editor)->lexer);
		}
		editor_get_actual_file(&editor)->lexer = NULL;
		editor_get_actual_file(&editor)->language = NULL;
		dlclose(handle);
	}

	/* Regression: horizontal clipping must keep columns aligned when a tab or
	 * wide character crosses the left edge. */
	u32string_free(&file_get_line(&ef->file, 0)->text);
	file_get_line(&ef->file, 0)->text = u32string_from("\tABCD");
	editor.view.col_offset =
		2; /* tab width is 4: first 2 cols clipped */
	editor.tsize.cols = 10;
	editor.config.show_tabs = 0;
	CHECK(
		capture_editor(
			&editor, render_output, sizeof(render_output)) > 0);
	strip_csi(render_output, plain_output);
	CHECK(strstr(plain_output, "  ABCD") != NULL);

	u32string_free(&file_get_line(&ef->file, 0)->text);
	file_get_line(&ef->file, 0)->text = u32string_from("界!");
	editor.view.col_offset =
		1; /* wide char (2 cols) clipped on left */
	CHECK(
		capture_editor(
			&editor, render_output, sizeof(render_output)) > 0);
	strip_csi(render_output, plain_output);
	CHECK(strstr(plain_output, " !") != NULL);
	CHECK(strstr(plain_output, "界!") == NULL);

	stack_free(&ef->undo);
	stack_free(&ef->redo);
	file_free(&ef->file);
	vector_free(&editor.files);
	u32string_free(&editor.status_bar.label);
	u32string_free(&editor.status_bar.buf);
	vector_free(&editor.config.language_plugins);
	return 0;
}
