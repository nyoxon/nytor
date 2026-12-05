#define _POSIX_C_SOURCE 200809L
#include "test.h"

#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "editor/core/auto_complete.h"
#include "editor/core/history.h"
#include "editor/core/prompt.h"
#include "editor/core/editor_file.h"

static int setup_editor(Editor* editor, EditorFile* file) {
	memset(editor, 0, sizeof(*editor));
	memset(file, 0, sizeof(*file));
	file->file.tab_size = 4;
	vector_init(&editor->files, sizeof(EditorFile), NULL);
	editor_files_push(editor, file);
	editor->actual_file_index = 0;
	editor->tsize = (TerminalSize){.rows = 24, .cols = 80};
	prompt_init(&editor->status_bar, PROMPT_CMD, PT_INTERACTIVE);
	return 0;
}

static void teardown_editor(Editor* editor) {
	if (editor->has_window) window_close(&editor->window);
	u32string_free(&editor->status_bar.label);
	u32string_free(&editor->status_bar.buf);
	vector_free(&editor->files);
}

static int sorted_u32_candidates(const Vector* candidates) {
	for (size_t i = 1; i < candidates->size; i++) {
		const u32string* previous = vector_get_const(candidates, i - 1);
		const u32string* current = vector_get_const(candidates, i);
		char* a = u32string_into_u8(previous);
		char* b = u32string_into_u8(current);
		int sorted = strcmp(a, b) <= 0;
		free(a);
		free(b);
		if (!sorted) return 0;
	}
	return 1;
}

int test_autocomplete(void) {
	Editor editor;
	EditorFile file;
	setup_editor(&editor, &file);
	u32string_appendu8(&editor.status_bar.buf, "s");
	editor.status_bar.cursor.pos.x = 1;
	CHECK(editor_autocomp_prompt(&editor) == 0);
	CHECK(editor.has_window && editor.window.content.size > 1);
	CHECK(sorted_u32_candidates(&editor.window.content));
	editor.window.cursor.pos.y = 0;
	CHECK(editor.window.on_select(&editor) == WINDOW_CLOSE);
	CHECK(u32string_equalu8(&editor.status_bar.buf, "save "));
	window_close(&editor.window);
	editor.has_window = 0;
	editor.status_bar.cursor.pos.x = 0;
	CHECK(editor_autocomp_prompt(&editor) == -1);
	teardown_editor(&editor);

	char home[] = "/tmp/nytor-autocomplete-XXXXXX";
	CHECK(mkdtemp(home) != NULL);
	char alpha[256], alpine[256], directory[256];
	CHECK(snprintf(alpha, sizeof(alpha), "%s/Alpha", home) > 0);
	CHECK(snprintf(alpine, sizeof(alpine), "%s/Alpine", home) > 0);
	CHECK(snprintf(directory, sizeof(directory), "%s/Alps", home) > 0);
	FILE* stream = fopen(alpha, "w");
	CHECK(stream != NULL && fclose(stream) == 0);
	stream = fopen(alpine, "w");
	CHECK(stream != NULL && fclose(stream) == 0);
	CHECK(mkdir(directory, 0700) == 0);
	char* old_home = getenv("HOME") ? strdup(getenv("HOME")) : NULL;
	CHECK(setenv("HOME", home, 1) == 0);

	setup_editor(&editor, &file);
	u32string_appendu8(&editor.status_bar.buf, "open ~/Al");
	editor.status_bar.cursor.pos.x = 9;
	CHECK(editor_autocomp_prompt(&editor) == 0);
	CHECK(editor.has_window && editor.window.content.size == 3);
	CHECK(sorted_u32_candidates(&editor.window.content));
	CHECK(u32string_equalu8(vector_get(&editor.window.content, 0), "~/Alpha"));
	CHECK(u32string_equalu8(vector_get(&editor.window.content, 1), "~/Alpine"));
	CHECK(u32string_equalu8(vector_get(&editor.window.content, 2), "~/Alps/"));
	editor.window.cursor.pos.y = 0;
	CHECK(editor.window.on_select(&editor) == WINDOW_CLOSE);
	CHECK(u32string_equalu8(&editor.status_bar.buf, "open ~/Alpha "));
	teardown_editor(&editor);
	if (old_home) {
		setenv("HOME", old_home, 1);
		free(old_home);
	} else {
		unsetenv("HOME");
	}
	unlink(alpha);
	unlink(alpine);
	CHECK(rmdir(directory) == 0);
	CHECK(rmdir(home) == 0);

	memset(&editor, 0, sizeof(editor));
	memset(&file, 0, sizeof(file));
	file.file.tab_size = 4;
	file.file.lines = (Vector){0};
	file_init(&file.file);
	Line current = line_with_text(u32string_from("ap"));
	Line other = line_with_text(u32string_from("apple apricot apricot"));
	file_push(&file.file, &current);
	file_push(&file.file, &other);
	stack_init(&file.undo, 8, sizeof(Operation), vector_operation_destroy);
	stack_init(&file.redo, 8, sizeof(Operation), vector_operation_destroy);
	vector_init(&editor.files, sizeof(EditorFile), NULL);
	editor_files_push(&editor, &file);
	editor.actual_file_index = 0;
	EditorFile* ef = editor_get_actual_file(&editor);
	editor.cursor.pos = (Position){2, 0};
	editor.tsize = (TerminalSize){.rows = 24, .cols = 80};
	CHECK(editor_autocomp_word(&editor) == 0);
	CHECK(editor.has_window && editor.window.content.size == 2);
	CHECK(u32string_equalu8(vector_get(&editor.window.content, 0), "apricot"));
	CHECK(u32string_equalu8(vector_get(&editor.window.content, 1), "apple"));
	editor.cursor.pos = (Position){2, 0};
	editor.window.cursor.pos.y = 0;
	CHECK(editor.window.on_select(&editor) == WINDOW_CLOSE);
	CHECK(u32string_equalu8(file_get_line_text(&ef->file, 0), "apricot "));
	window_close(&editor.window);
	stack_free(&ef->undo);
	stack_free(&ef->redo);
	file_free(&ef->file);
	vector_free(&editor.files);
	return 0;
}
