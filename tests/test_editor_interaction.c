#include "test.h"

#include "editor/core/action.h"
#include "editor/input/keyboard.h"
#include "editor/input/mouse.h"
#include "editor/render/render.h"
#include "editor/core/history.h"
#include "editor/core/config.h"
#include "editor/core/editor_file.h"
#include <unistd.h>
#include <string.h>

static int capture_editor(Editor* editor, char* output, size_t capacity) {
	FILE* capture = tmpfile();
	if (!capture) return -1;
	fflush(stdout);
	int saved_stdout = dup(STDOUT_FILENO);
	if (saved_stdout < 0 || dup2(fileno(capture), STDOUT_FILENO) < 0) {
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

static void strip_csi(const char* input, char* output) {
	size_t out = 0;
	for (size_t i = 0; input[i]; i++) {
		if ((unsigned char)input[i] == 0x1B && input[i + 1] == '[') {
			i += 2;
			while (input[i] && !((unsigned char)input[i] >= 0x40 &&
				(unsigned char)input[i] <= 0x7E)) i++;
			continue;
		}
		output[out++] = input[i];
	}
	output[out] = '\0';
}

int test_editor_interaction(void) {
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
	stack_init(&file.undo, HISTORY_CAPACITY, sizeof(Operation), vector_operation_destroy);
	stack_init(&file.redo, HISTORY_CAPACITY, sizeof(Operation), vector_operation_destroy);
	vector_init(&editor.files, sizeof(EditorFile), NULL);
	editor_files_push(&editor, &file);
	editor.actual_file_index = 0;
	EditorFile* ef = editor_get_actual_file(&editor);
	editor.tsize = (TerminalSize){.rows = 24, .cols = 80};
	editor.cursor.pos = (Position){2, 0};
	config_default(&editor.config);
	editor.config.line_numbers = 0;

	CHECK(editor_handle_normal_input(&editor, (struct normal_key){'X', 0}) == 1);
	CHECK(u32string_equalu8(file_get_line_text(&ef->file, 0), "alXpha"));
	CHECK(editor_handle_normal_input(&editor,
		(struct normal_key){'z', KEY_MOD_CTRL}) == 1);
	CHECK(u32string_equalu8(file_get_line_text(&ef->file, 0), "alpha"));
	CHECK(editor_handle_normal_input(&editor,
		(struct normal_key){'y', KEY_MOD_CTRL}) == 1);
	CHECK(u32string_equalu8(file_get_line_text(&ef->file, 0), "alXpha"));

	struct mouse_event click = {
		.button = MOUSE_BUTTON_LEFT,
		.x = 3,
		.y = 2,
		.pressed = 1
	};
	CHECK(editor_handle_mouse_input(&editor, click) == 1);
	CHECK(editor.cursor.pos.y == 1 && editor.cursor.pos.x == 2);
	selection_clear(&editor.sel);
	editor.selecting = 0;
	struct mouse_event selection = {
		.button = MOUSE_BUTTON_RIGHT,
		.x = 2,
		.y = 1,
		.pressed = 1
	};
	CHECK(editor_handle_mouse_input(&editor, selection) == 1);
	CHECK(editor.sel.active);
	editor.config.left_click_end_selection = 1;
	CHECK(editor_handle_mouse_input(&editor, click) == 1);
	CHECK(!editor.sel.active);
	char render_output[8192];
	CHECK(capture_editor(&editor, render_output, sizeof(render_output)) > 0);
	char plain_output[8192];
	strip_csi(render_output, plain_output);
	CHECK(strstr(plain_output, "alXpha") != NULL);
	CHECK(strstr(plain_output, "beta") != NULL);

	/* Regression: horizontal clipping must keep columns aligned when a tab or
	 * wide character crosses the left edge. */
	u32string_free(&file_get_line(&ef->file, 0)->text);
	file_get_line(&ef->file, 0)->text = u32string_from("\tABCD");
	editor.view.col_offset = 2; /* tab width is 4: first 2 cols clipped */
	editor.tsize.cols = 10;
	editor.config.show_tabs = 0;
	CHECK(capture_editor(&editor, render_output, sizeof(render_output)) > 0);
	strip_csi(render_output, plain_output);
	CHECK(strstr(plain_output, "  ABCD") != NULL);

	u32string_free(&file_get_line(&ef->file, 0)->text);
	file_get_line(&ef->file, 0)->text = u32string_from("界!");
	editor.view.col_offset = 1; /* wide char (2 cols) clipped on left */
	CHECK(capture_editor(&editor, render_output, sizeof(render_output)) > 0);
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
