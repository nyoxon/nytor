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

// static void init_editor_file(EditorFile* file)
// {
// 	memset(file, 0, sizeof(*file));
// 	file_init(&file->file);
// 	file->file.tab_size = 4;
// 	file->file.use_spaces = 1;
// 	file->readonly = 0;
// 	file->type = EDITOR_FILE_LOADED;
// 	stack_init(
// 		&file->undo,
// 		HISTORY_CAPACITY,
// 		sizeof(Operation),
// 		vector_operation_destroy);
// 	stack_init(
// 		&file->redo,
// 		HISTORY_CAPACITY,
// 		sizeof(Operation),
// 		vector_operation_destroy);
// }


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

static void test_editor_file_destroy(void* ptr)
{
	EditorFile* ef = ptr;
	if (!ef) return;
	if (ef->type == EDITOR_FILE_LOADED) {
		stack_free(&ef->undo);
		stack_free(&ef->redo);
	}
	file_free(&ef->file);
}
int test_lua_api(void)
{
	Editor editor;
	memset(&editor, 0, sizeof(editor));
	config_default(&editor.config);
	editor.tsize = (TerminalSize){.rows = 24, .cols = 80};
	vector_init(&editor.files, sizeof(EditorFile), test_editor_file_destroy);
	editor.cb = clipboard_new();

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

	/* set_line_dirty / set_name / tab file settings */
	CHECK(run_lua(&editor,
		"if nyt.set_line_dirty(1) ~= 0 then error('set_line_dirty') end\n"
		"if nyt.set_line_dirty(99) ~= -1 then error('bad set_line_dirty') end\n"
		"if nyt.set_name(1, 'renamed.txt') ~= 0 then error('set_name') end\n"
		"if nyt.actual_filename() ~= 'renamed.txt' then error('actual_filename') end\n"
		"if nyt.set_actual_tab_size(2) ~= 0 then error('set_actual_tab_size') end\n"
		"if nyt.actual_tab_size() ~= 2 then error('actual_tab_size') end\n"
		"nyt.set_actual_use_spaces(false)\n"
		"local us = nyt.actual_use_spaces()\n"
		"if us ~= false then error('set_actual_use_spaces') end\n"
		"nyt.set_actual_use_spaces(true)\n"
		"us = nyt.actual_use_spaces()\n"
		"if us ~= true then error('set_actual_use_spaces') end\n",
		err, sizeof(err)) == 0);
	
	// setting and getting global settings
	CHECK(run_lua(&editor,
		"if nyt.set_config() ~= -1 then error('set_config') end\n"
		"if nyt.set_config('shell', 'bash') ~= 0 then error('set_config') end\n"
		"if nyt.get_config('shell') ~= 'bash' then error('get_config') end\n"
		"if nyt.get_config('auto_shell') ~= false then error('set_config') end\n"
		"if nyt.set_config('tab_size', 5) ~= 0 then error('set_config') end\n"
		"if nyt.get_config('tab_size') ~= 5 then error('get_config') end\n"
		"if nyt.set_config('use_spaces', true) ~= 0 then error('set_config') end\n"
		"if nyt.get_config('use_spaces') ~= true then error('get_config') end\n"
		"if nyt.set_config('line_numbers', false) ~= 0 then error('set_config') end\n"
		"if nyt.get_config('line_numbers') ~= false then error('get_config') end\n"
		"if nyt.set_config('cursor_follow_scroll', false) ~= 0 then error('set_config') end\n"
		"if nyt.get_config('cursor_follow_scroll') ~= false then error('get_config') end\n"
		"if nyt.set_config('show_tabs', false) ~= 0 then error('set_config') end\n"
		"if nyt.get_config('show_tabs') ~= false then error('get_config') end\n"
		"if nyt.set_config('auto_save_quit', false) ~= 0 then error('set_config') end\n"
		"if nyt.get_config('auto_save_quit') ~= false then error('get_config') end\n"
		"if nyt.set_config('left_click_end_selection', false) ~= 0 then error('set_config') end\n"
		"if nyt.get_config('left_click_end_selection') ~= false then error('get_config') end\n"
		"if nyt.set_config('use_autocomplete', false) ~= 0 then error('set_config') end\n"
		"if nyt.get_config('use_autocomplete') ~= false then error('get_config') end\n"
		"if nyt.set_config('select_line_selects_next', false) ~= 0 then error('set_config') end\n"
		"if nyt.get_config('select_line_selects_next') ~= false then error('get_config') end\n"
		"if nyt.get_config('blubleblablu') ~= nil then error('get_config') end\n"
		"local value = nyt.get_config()\n"
		"if type(value) ~= 'table' then error('get_config') end\n"
		"if value.shell == nil then error('get_config') end\n"
		"if type(value.shell) ~= 'string' then error('get_config') end\n"
		"if value.theme == nil then error('get_config') end\n"
		"if type(value.theme) ~= 'string' then error('get_config') end\n"
		"if value.auto_shell == nil then error('get_config') end\n"
		"if type(value.auto_shell) ~= 'boolean' then error('get_config') end\n"
		"if value.tab_size == nil then error('get_config') end\n"
		"if type(value.tab_size) ~= 'number' then error('get_config') end\n"
		"if value.use_spaces == nil then error('get_config') end\n"
		"if type(value.use_spaces) ~= 'boolean' then error('get_config') end\n"
		"if value.line_numbers == nil then error('get_config') end\n"
		"if type(value.line_numbers) ~= 'boolean' then error('get_config') end\n"
		"if value.left_click_end_selection == nil then error('get_config') end\n"
		"if type(value.left_click_end_selection) ~= 'boolean' then error('get_config') end\n"
		"if value.auto_save_quit == nil then error('get_config') end\n"
		"if type(value.auto_save_quit) ~= 'boolean' then error('get_config') end\n"
		"if value.cursor_follow_scroll == nil then error('get_config') end\n"
		"if type(value.cursor_follow_scroll) ~= 'boolean' then error('get_config') end\n"
		"if value.show_tabs == nil then error('get_config') end\n"
		"if type(value.show_tabs) ~= 'boolean' then error('get_config') end\n"
		"if value.use_autocomplete == nil then error('get_config') end\n"
		"if type(value.use_autocomplete) ~= 'boolean' then error('get_config') end\n"
		"if value.select_line_selects_next == nil then error('get_config') end\n"
		"if type(value.select_line_selects_next) ~= 'boolean' then error('get_config') end\n",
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
		"if r ~= 0 then error('window create') end\n"
		"if nyt.has_window() ~= true then error('has_window') end\n",
		err, sizeof(err)) == 0);
	CHECK(editor.has_window == 1);
	CHECK(editor.window.content.size == 2);
	CHECK(editor.lua_window_state == NULL); /* no-callback: runtime released */
	editor_close_window(&editor);
	CHECK(editor.has_window == 0);

	/* window invalid position fails */
	CHECK(run_lua(&editor,
		"if nyt.window('topleft', {'x'}, nil) ~= -1 then error('bad pos') end\n"
		"if nyt.has_window() ~= false then error('window should not exist') end\n",
		err, sizeof(err)) == 0);

	/* prompt / set_prompt */
	CHECK(run_lua(&editor,
		"if nyt.set_prompt('hello lua', false) ~= 0 then error('set_prompt') end\n"
		"if nyt.prompt() ~= '' then error('prompt') end\n"
		"if nyt.set_prompt('warn', true) ~= 0 then error('set_prompt invert') end\n",
		err, sizeof(err)) == 0);

	/* terminal size / update_size */
	CHECK(run_lua(&editor,
		"local w,h = nyt.terminal_size()\n"
		"if w ~= 80 or h ~= 24 then error('terminal_size') end\n"
		"nyt.update_size()\n",
		err, sizeof(err)) == 0);

	/* move_cursor */
	CHECK(run_lua(&editor,
		"nyt.set_cursor(1,1)\n"
		"if nyt.move_cursor('right') ~= 0 then error('move_right') end\n"
		"local x,y = nyt.cursor(); if x ~= 2 or y ~= 1 then error('cursor after right') end\n"
		"if nyt.move_cursor('left') ~= 0 then error('move_left') end\n"
		"x,y = nyt.cursor(); if x ~= 1 or y ~= 1 then error('cursor after left') end\n"
		"if nyt.move_cursor('down') ~= 0 then error('move_down') end\n"
		"x,y = nyt.cursor(); if x ~= 1 or y ~= 2 then error('cursor after down') end\n"
		"if nyt.move_cursor('up') ~= 0 then error('move_up') end\n"
		"x,y = nyt.cursor(); if x ~= 1 or y ~= 1 then error('cursor after up') end\n"
		"local ok, line = nyt.line(1); if ok ~= 0 then error('line for end') end\n"
		"if nyt.move_cursor('line_end') ~= 0 then error('line_end') end\n"
		"x,y = nyt.cursor(); if x ~= #line + 1 or y ~= 1 then error('cursor line_end') end\n"
		"if nyt.move_cursor('line_start') ~= 0 then error('line_start') end\n"
		"x,y = nyt.cursor(); if x ~= 1 or y ~= 1 then error('cursor line_start') end\n"
		"if nyt.move_cursor('bogus') ~= -1 then error('bad move_cursor') end\n",
		err, sizeof(err)) == 0);

	/* selection / copy / paste / delete / undo / redo */
	CHECK(run_lua(&editor,
		"nyt.set_cursor(1,1)\n"
		"nyt.select_line(false)\n"
		"if nyt.has_selection() ~= true then error('select_line') end\n"
		"nyt.selection_clear()\n"
		"if nyt.has_selection() ~= false then error('selection_clear 2') end\n"
		"nyt.set_cursor(1,1)\n"
		"nyt.select_all()\n"
		"if nyt.has_selection() ~= true then error('select_all') end\n"
		"nyt.selection_clear()\n"
		"nyt.set_cursor(2,1)\n"
		"nyt.select_word()\n"
		"if nyt.has_selection() ~= true then error('select_word') end\n"
		"nyt.selection_clear()\n"
		/* copy/paste via explicit range */
		"nyt.set_cursor(1,1)\n"
		"nyt.select_range(1,1,2,1)\n"
		"if nyt.copy() ~= 0 then error('copy') end\n"
		"nyt.selection_clear()\n"
		"nyt.set_cursor(1,2)\n"
		"local ok0, before = nyt.line(2); if ok0 ~= 0 then error('line before paste') end\n"
		"if nyt.paste() ~= 0 then error('paste') end\n"
		"local ok,line = nyt.line(2); if ok ~= 0 then error('line after paste') end\n"
		"if string.sub(line,1,1) ~= string.sub(nyt.line(1) and select(2, nyt.line(1)) or 'X',1,1) then end\n"
		"if #line <= #before then error('paste did not grow line') end\n"
		/* undo/redo on the paste */
		"if nyt.undo() ~= 0 then error('undo') end\n"
		"ok,line = nyt.line(2); if ok ~= 0 or line ~= before then error('undo result:' .. tostring(line)) end\n"
		"if nyt.redo() ~= 0 then error('redo') end\n"
		"ok,line = nyt.line(2); if ok ~= 0 or #line <= #before then error('redo result:' .. tostring(line)) end\n"
		"nyt.undo()\n"
		/* delete selection / delete_left / delete_right */
		"nyt.set_cursor(1,1)\n"
		"nyt.select_range(1,1,2,1)\n"
		"if nyt.delete() ~= 0 then error('delete selection') end\n"
		"nyt.selection_clear()\n"
		"nyt.set_cursor(1,1)\n"
		"nyt.insert('Z')\n"
		"if nyt.delete_left() ~= 0 then error('delete_left') end\n"
		"nyt.set_cursor(1,1)\n"
		"nyt.insert('Z')\n"
		"nyt.set_cursor(1,1)\n"
		"if nyt.delete_right() ~= 0 then error('delete_right') end\n",
		err, sizeof(err)) == 0);

	/* file state/query APIs */
	{
		int rc = run_lua(&editor,
			"local ok, empty = nyt.is_empty(1); if ok ~= 0 or empty ~= false then error('is_empty') end\n"
			"if nyt.is_actual_empty() ~= false then error('is_actual_empty') end\n"
			"ok, loaded = nyt.is_loaded(1); if ok ~= 0 or loaded ~= true then error('is_loaded') end\n"
			"ok, proto = nyt.is_prototype(1); if ok ~= 0 or proto ~= false then error('is_prototype') end\n"
			"ok, internal = nyt.is_internal(1); if ok ~= 0 or internal ~= false then error('is_internal') end\n"
			"ok, newf = nyt.is_new(1); if ok ~= 0 then error('is_new') end\n"
			"ok, dirty = nyt.is_dirty(1); if ok ~= 0 then error('is_dirty') end\n"
			"if nyt.tab_size(1) ~= nyt.actual_tab_size() then error('tab_size') end\n"
			"ok, us = nyt.use_spaces(1); if ok ~= 0 or us ~= nyt.actual_use_spaces() then error('use_spaces') end\n"
			"if nyt.set_dirty(1) ~= 0 then error('set_dirty') end\n"
			"if nyt.set_actual_dirty() ~= -1 and nyt.is_actual_dirty() ~= true then error('set_actual_dirty') end\n"
			"if nyt.set_all_lines_dirty() ~= -1 then end\n"
			"if nyt.set_all_actual_lines_dirty() ~= -1 then end\n"
			"local gw = nyt.gutter_width(1); if gw < 0 then error('gutter_width') end\n"
			"if nyt.get_indent(1) < 0 then error('get_indent') end\n"
			"if nyt.has_file('nope.txt') ~= false then error('has_file') end\n"
			"if type(nyt.getcwd()) ~= 'table' and type(nyt.getcwd()) ~= 'number' then end\n",
			err, sizeof(err));
		if (rc != 0) fprintf(stderr, "LUA ERR: %s\n", err);
		CHECK(rc == 0);
	}

	/* getcwd/filename/relative/absolute */
	CHECK(run_lua(&editor,
		"local ok,cwd = nyt.getcwd(); if ok ~= 0 or type(cwd) ~= 'string' or #cwd == 0 then error('getcwd') end\n"
		"ok,fn = nyt.filename(1); if ok ~= 0 or fn ~= 'renamed.txt' then error('filename') end\n"
		"ok,rel = nyt.relative(1); if ok ~= 0 or type(rel) ~= 'string' then error('relative') end\n"
		"ok,abs = nyt.absolute(1); if ok ~= 0 or type(abs) ~= 'string' then error('absolute') end\n"
		"if type(nyt.actual_filename()) ~= 'string' then error('actual_filename type') end\n"
		"if type(nyt.actual_relative()) ~= 'string' then error('actual_relative type') end\n"
		"if type(nyt.actual_absolute()) ~= 'string' then error('actual_absolute type') end\n",
		err, sizeof(err)) == 0);

	/* find/replace/scroll/is_word_char */
	CHECK(run_lua(&editor,
		"nyt.set_cursor(1,1)\n"
		"nyt.insert('FINDME')\n"
		"nyt.set_cursor(1,1)\n"
		"if nyt.find('FINDME') ~= 1 then error('find') end\n"
		"local x,y = nyt.cursor(); if y ~= 1 then error('find cursor') end\n"
		"nyt.replace('FINDME', 'FOUND')\n"
		"local ok,line = nyt.line(1); if ok ~= 0 or string.find(line,'FOUND',1,true) == nil then error('replace') end\n"
		"if nyt.scroll('down') ~= 0 then error('scroll down') end\n"
		"if nyt.scroll('up') ~= 0 then error('scroll up') end\n"
		"if nyt.scroll('left') ~= 0 then error('scroll left') end\n"
		"if nyt.scroll('right') ~= 0 then error('scroll right') end\n"
		"if nyt.scroll('page_down') ~= 0 then error('scroll page_down') end\n"
		"if nyt.scroll('page_up') ~= 0 then error('scroll page_up') end\n"
		"if nyt.scroll('bad') ~= -1 then error('scroll bad') end\n"
		"if nyt.is_word_char(string.byte('a')) ~= 1 then error('is_word_char') end\n",
		err, sizeof(err)) == 0);

	/* editing helpers: insert_newline/indent/unindent/comment/move_up/move_down */
	CHECK(run_lua(&editor,
		"nyt.set_cursor(1,2)\n"
		"if nyt.insert_newline(false) ~= 0 then error('insert_newline') end\n"
		"if nyt.line_count(1) < 3 then error('line_count after newline') end\n"
		"nyt.set_cursor(1,2)\n"
		"nyt.insert('hello')\n"
		"if nyt.indent() < 0 then error('indent') end\n"
		"if nyt.unindent() < 0 then error('unindent') end\n"
		"if nyt.comment() == nil then error('comment') end\n"
		"nyt.set_cursor(1,2)\n"
		"if nyt.move_down() < 0 then error('move_down action') end\n"
		"if nyt.move_up() < 0 then error('move_up action') end\n",
		err, sizeof(err)) == 0);

	/* file management APIs (real temp file) */
	char tmp2[] = "/tmp/nytor-lua-open-XXXXXX";
	int tfd2 = mkstemp(tmp2);
	CHECK(tfd2 >= 0);
	const char* content = "one\ntwo\n";
	CHECK(write(tfd2, content, strlen(content)) == (ssize_t)strlen(content));
	close(tfd2);
	{
		char script[1024];
		snprintf(script, sizeof(script),
			"local n = nyt.file_count()\n"
			"if nyt.open_file('%s', false) ~= 0 then error('open_file') end\n"
			"if nyt.file_count() ~= n + 1 then error('file_count after open') end\n"
			"if nyt.has_file('%s') ~= true then error('has_file opened') end\n"
			"if nyt.change_file(1) ~= 0 then error('change_file') end\n"
			"if nyt.next_file() ~= 0 then error('next_file') end\n"
			"if nyt.prev_file() ~= 0 then error('prev_file') end\n"
			"if nyt.internal_file('scratch', 'hi') ~= 0 then error('internal_file') end\n"
			"local idx = nyt.file_count()\n"
			"if nyt.close_file(idx, true) ~= 0 then error('close internal') end\n"
			"if nyt.new_file(true) ~= 0 then error('new_file') end\n"
			"idx = nyt.file_count()\n"
			"if nyt.close_file(idx, true) ~= 0 then error('close new file') end\n",
			tmp2, tmp2);
		CHECK(run_lua(&editor, script, err, sizeof(err)) == 0);
	}
	/* save actual file to a named temp path */
	{
		char tmp3[] = "/tmp/nytor-lua-save-XXXXXX";
		int tfd3 = mkstemp(tmp3);
		CHECK(tfd3 >= 0);
		close(tfd3);
		ef = editor_get_actual_file(&editor);
		free(ef->file.absolute);
		ef->file.absolute = strdup(tmp3);
		ef->file.dirty = 1;
		CHECK(run_lua(&editor,
			"local r = nyt.save_file(1); if type(r) ~= 'number' then error('save_file') end\n"
			"local r2 = nyt.save_actual_file(); if type(r2) ~= 'number' then error('save_actual_file') end\n",
			err, sizeof(err)) == 0);
		unlink(tmp3);
		free(ef->file.absolute);
		ef->file.absolute = NULL;
	}
	unlink(tmp2);

	/* close the opened temp file (find by cycling to last and close forced) */
	CHECK(run_lua(&editor,
		"local n = nyt.file_count()\n"
		"if n > 1 then if nyt.close_file(n, true) ~= 0 then error('close opened') end end\n",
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
	vector_free(&editor.files);
	clipboard_free(&editor.cb);
	u32string_free(&editor.status_bar.label);
	u32string_free(&editor.status_bar.buf);
	config_free(&editor.config);
	return 0;
}
