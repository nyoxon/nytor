#define _POSIX_C_SOURCE 200809L
#include "test.h"

#include <stdlib.h>
#include <string.h>

#include "editor/core/action.h"
#include "editor/core/config.h"
#include "editor/core/editor_file.h"
#include "editor/core/history.h"
#include "editor/editor.h"
#include "file/line.h"
#include "plugins/lua_plugin.h"
#include "util/types/clipboard.h"

static void init_editor_file(EditorFile* file)
{
	memset(file, 0, sizeof(*file));
	file_init(&file->file);
	file->file.tab_size = 4;
	file->file.use_spaces = 1;
	file->readonly = 0;
	file->type = EDITOR_FILE_LOADED;
	stack_init(
		&file->undo,
		HISTORY_CAPACITY,
		sizeof(Operation),
		vector_operation_destroy);
	stack_init(
		&file->redo,
		HISTORY_CAPACITY,
		sizeof(Operation),
		vector_operation_destroy);
}


static int lua_available(Editor* editor)
{
	char err[256] = {0};
	int ret = lua_plugin_run_string(
		editor, "nyt.actual_file_index()", 0, NULL, err, sizeof(err));
	if (ret < 0 && strstr(err, "Lua runtime unavailable")) {
		return 0;
	}
	return 1;
}

static int run_lua(Editor* editor, const char* script, char* err, size_t err_size)
{
	return lua_plugin_run_string(editor, script, 0, NULL, err, err_size);
}

int test_lua_api(void)
{
	Editor editor;
	memset(&editor, 0, sizeof(editor));
	config_default(&editor.config);
	editor.tsize = (TerminalSize){.rows = 24, .cols = 80};
	vector_init(&editor.files, sizeof(EditorFile), NULL);

	EditorFile file;
	memset(&file, 0, sizeof(file));
	editor_files_push(&editor, &file);
	editor.actual_file_index = 0;
	EditorFile* ef = editor_get_actual_file(&editor);
	file_init(&ef->file);
	ef->file.tab_size = 4;
	ef->file.use_spaces = 1;
	ef->file.absolute = NULL;
	ef->file.relative = NULL;
	ef->file.filename = NULL;
	ef->readonly = 0;
	ef->type = EDITOR_FILE_LOADED;
	stack_init(
		&ef->undo,
		HISTORY_CAPACITY,
		sizeof(Operation),
		vector_operation_destroy);
	stack_init(
		&ef->redo,
		HISTORY_CAPACITY,
		sizeof(Operation),
		vector_operation_destroy);
	{
		Line first = line_with_text(u32string_from("alpha"));
		Line second = line_with_text(u32string_from("beta"));
		file_push(&ef->file, &first);
		file_push(&ef->file, &second);
	}

	if (!lua_available(&editor)) {
		fprintf(stdout, "SKIP Lua API tests (Lua runtime unavailable)\n");
		editor_close_window(&editor);
		for (size_t i = 0; i < editor.files.size; i++) {
			EditorFile* e = vector_get(&editor.files, i);
			stack_free(&e->undo);
			stack_free(&e->redo);
			file_free(&e->file);
		}
		vector_free(&editor.files);
		config_free(&editor.config);
		return 0;
	}

	char err[256] = {0};

	/* basic file/line queries */
	CHECK(run_lua(&editor,
		"if nyt.file_count() ~= 1 then error('file_count') end\n"
		"if nyt.actual_file_index() ~= 1 then error('current_file') end\n"
		"if nyt.line_count(1) ~= 2 then error('line_count') end\n"
		"local ok, line = nyt.line(1); if ok ~= 0 or line ~= 'alpha' then error('line1') end\n"
		"ok, line = nyt.line(2); if ok ~= 0 or line ~= 'beta' then error('line2') end\n"
		"if nyt.line_size(1) ~= 5 then error('line_length') end\n",
		err, sizeof(err)) == 0);

	/* invalid indexes return safe errors */
	CHECK(run_lua(&editor,
		"if nyt.line_count(99) ~= -1 then error('bad line_count') end\n"
		"local ok, _ = nyt.line(99); if ok == 0 then error('bad line') end\n"
		"if nyt.change_file(99) ~= -1 then error('bad change_file') end\n",
		err, sizeof(err)) == 0);

	/* cursor/set_cursor */
	CHECK(run_lua(&editor,
		"nyt.set_cursor(2,1)\n"
		"local x,y = nyt.cursor()\n"
		"if x ~= 2 or y ~= 1 then error('cursor') end\n",
		err, sizeof(err)) == 0);
	CHECK(editor.cursor.pos.x == 1);
	CHECK(editor.cursor.pos.y == 0);

	/* insert + dirty + selection */
	CHECK(run_lua(&editor,
		"nyt.set_cursor(1,1)\n"
		"if nyt.insert('X') ~= 0 then error('insert') end\n"
		"local ok, line = nyt.line(1); if ok ~= 0 or line ~= 'Xalpha' then error('inserted') end\n"
		"if nyt.is_actual_dirty() ~= true then error('dirty') end\n"
		"nyt.select_range(1,1,2,1)\n"
		"if nyt.has_selection() ~= true then error('has_sel') end\n"
		"if nyt.get_selection() ~= 'X' then error('sel') end\n"
		"local sx,sy,ex,ey = nyt.get_selection_limits()\n"
		"if sx ~= 1 or sy ~= 1 or ex ~= 2 or ey ~= 1 then error('limits') end\n"
		"nyt.selection_clear()\n"
		"if nyt.has_selection() ~= false then error('cleared') end\n",
		err, sizeof(err)) == 0);

	/* set_line_dirty / set_name / tab settings */
	CHECK(run_lua(&editor,
		"if nyt.set_line_dirty(1) ~= 0 then error('set_line_dirty') end\n"
		"if nyt.set_line_dirty(99) ~= -1 then error('bad set_line_dirty') end\n"
		"if nyt.set_name(1, 'renamed.txt') ~= 0 then error('set_name') end\n"
		"if nyt.actual_filename() ~= 'renamed.txt' then error('actual_filename') end\n"
		"if nyt.set_actual_tab_size(2) ~= 0 then error('set_actual_tab_size') end\n"
		"if nyt.actual_tab_size() ~= 2 then error('actual_tab_size') end\n"
		"local us = nyt.actual_use_spaces()\n"
		"nyt.toggle_actual_use_spaces()\n"
		"local toggled = nyt.actual_use_spaces()\n"
		"if not (us == false and toggled == true or "
		"us == true and toggled == false) then error('toggle use_spaces') end\n",
		err, sizeof(err)) == 0);

	/* readonly toggle API returns ints */
	char tmpname[] = "/tmp/nytor-lua-XXXXXX";
	int tfd = mkstemp(tmpname);
	CHECK(tfd >= 0);
	close(tfd);
	ef = editor_get_actual_file(&editor);
	free(ef->file.absolute);
	ef->file.absolute = strdup(tmpname);
	CHECK(ef->file.absolute != NULL);
	CHECK(run_lua(&editor,
		"if nyt.set_readonly(1) ~= 0 then error('set_readonly') end\n"
		"local ok, readonly = nyt.is_readonly(1); if ok ~= 0 or readonly ~= true then error('readonly') end\n"
		"if nyt.set_writeable(1) ~= 0 then error('set_writeable') end\n"
		"ok, readonly = nyt.is_readonly(1); if ok ~= 0 or readonly ~= false then error('writeable') end\n",
		err, sizeof(err)) == 0);
	unlink(tmpname);
	free(ef->file.absolute);
	ef->file.absolute = NULL;

	/* close_current_file refuses when dirty (untitled dirty file) */
	ef->file.dirty = 1;
	ef->new_file = 0;
	ef->internal = 0;
	CHECK(run_lua(&editor,
		"if nyt.close_actual_file() ~= -1 then error('close should fail') end\n",
		err, sizeof(err)) == 0);
	CHECK(editor.files.size == 1);

	/* window: create no-callback window, keep open after script, then close */
	CHECK(editor.has_window == 0);
	CHECK(run_lua(&editor,
		"local r = nyt.window('center', {'one','two'}, nil)\n"
		"if r ~= 1 then error('window create') end\n"
		"if nyt.has_window() ~= true then error('has_window') end\n",
		err, sizeof(err)) == 0);
	CHECK(editor.has_window == 1);
	CHECK(editor.window.content.size == 2);
	CHECK(editor.lua_window_state == NULL); /* no-callback: runtime released */
	editor_close_window(&editor);
	CHECK(editor.has_window == 0);

	/* window invalid position fails */
	CHECK(run_lua(&editor,
		"if nyt.window('topleft', {'x'}, nil) ~= 0 then error('bad pos') end\n"
		"if nyt.has_window() ~= false then error('window should not exist') end\n",
		err, sizeof(err)) == 0);

	/* arg global */
	{
		char* argvv[] = {"a1", "b2"};
		CHECK(lua_plugin_run_string(
			&editor,
			"if arg[1] ~= 'a1' or arg[2] ~= 'b2' then error('arg') end",
			2, argvv, err, sizeof(err)) == 0);
	}

	/* cleanup */
	editor_close_window(&editor);
	for (size_t i = 0; i < editor.files.size; i++) {
		EditorFile* e = vector_get(&editor.files, i);
		stack_free(&e->undo);
		stack_free(&e->redo);
		file_free(&e->file);
	}
	vector_free(&editor.files);
	u32string_free(&editor.status_bar.label);
	u32string_free(&editor.status_bar.buf);
	config_free(&editor.config);
	return 0;
}
