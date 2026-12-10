#include "test.h"

#include "editor/core/history.h"
#include "editor/core/scroll.h"
#include "window/window.h"
#include "window/action.h"
#include "window/render.h"

#include <unistd.h>
#include <string.h>
#include <locale.h>

static int capture_window(Window* window, char* output, size_t capacity) {
	FILE* capture = tmpfile();
	if (!capture) return -1;
	fflush(stdout);
	int saved_stdout = dup(STDOUT_FILENO);
	if (saved_stdout < 0 || dup2(fileno(capture), STDOUT_FILENO) < 0) {
		fclose(capture);
		return -1;
	}
	struct window_color color = {0};
	TermOutput out;
	term_output_init(&out);
	window_draw(&out, window, &color);
	term_output_flush(&out);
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

int test_editor_core(void) {
	setlocale(LC_CTYPE, "");
	Position start = {2, 1};
	Position end = {5, 1};
	Position cursor_before = {2, 1};
	Position cursor_after = {5, 1};
	u32string inserted_text = u32string_from("abc");
	Operation insert = operation_create_insert(
		start, end, cursor_before, cursor_after, inserted_text);
	CHECK(insert.type == OP_INSERT);
	Operation inverse = operation_inverse(&insert);
	CHECK(inverse.type == OP_DELETE);
	CHECK(inverse.delete.start.x == start.x && inverse.delete.end.x == end.x);
	CHECK(inverse.cursor_remove.x == cursor_before.x);
	u32string_free(&insert.insert.text);

	Operation indent = operation_create_indent(
		(Position){0, 2}, (Position){0, 4}, cursor_before, cursor_after);
	Operation unindent = operation_inverse(&indent);
	CHECK(unindent.type == OP_UNINDENT);
	CHECK(unindent.unindent.start.y == 2 && unindent.unindent.end.y == 4);

	View view = {0};
	TerminalSize size = {.rows = 8, .cols = 20};
	update_scroll(&view, (Position){0, 30}, 0, &size);
	CHECK(view.row_offset > 0);
	CHECK(view.row_offset <= 30);
	update_scroll(&view, (Position){0, 0}, 0, &size);
	CHECK(view.row_offset == 0);
	update_scroll(&view, (Position){0, 0}, 50, &size);
	CHECK(view.col_offset > 0);

	WindowOptions options = {
		.pos_type = WINDOWPOS_CENTRALIZED,
		.sw = 0.5f,
		.sh = 0.5f,
		.tsize = {.rows = 24, .cols = 80},
		.tab_size = 4
	};
	Window window = window_new(&options);
	CHECK(window_width(&window) <= 40 && window_height(&window) <= 12);
	CHECK(window.pos.x + window_width(&window) + 2 <= window.tsize.cols);
	CHECK(window.pos.y + window_height(&window) + 2 <= window.tsize.rows);
	u32string first = u32string_from("abcdef");
	u32string second = u32string_from("xy");
	vector_push(&window.content, &first);
	vector_push(&window.content, &second);
	window.cursor.pos = (Position){5, 0};
	window_sync_cursor(&window);
	window_move_cursor_down(&window);
	CHECK(window.cursor.pos.y == 1 && window.cursor.pos.x == 2);
	window_move_cursor_right(&window);
	CHECK(window.cursor.pos.x == 2);
	TerminalSize small = {.rows = 3, .cols = 3};
	window_update_size(&window, &small);
	CHECK(window.cursor.pos.y < window.content.size);
	window_close(&window);

	options.tsize = (TerminalSize){.rows = 2, .cols = 2};
	Window tiny = window_new(&options);
	CHECK(window_width(&tiny) == 0 && window_height(&tiny) == 0);
	window_close(&tiny);

	options.pos_type = WINDOWPOS_CUSTOM;
	options.pos = POS_ZERO;
	options.sw = 0.4f;
	options.sh = 0.25f;
	options.tsize = (TerminalSize){.rows = 8, .cols = 10};
	Window rendered = window_new(&options);
	u32string clipped = u32string_from("ABC界");
	uint32_t control_text[] = {'X', 1, 'Y'};
	u32string controls = u32string_from_raw_copy(control_text, 3);
	vector_push(&rendered.content, &clipped);
	vector_push(&rendered.content, &controls);
	CHECK(window_cursor_is_visible(&rendered));
	char output[8192];
	CHECK(capture_window(&rendered, output, sizeof(output)) > 0);
	CHECK(strstr(output, "ABC") != NULL);
	CHECK(strstr(output, "\xE7\x95\x8C") == NULL);
	CHECK(memchr(output, 1, strlen(output)) == NULL);
	rendered.view.row_offset = 2;
	CHECK(!window_cursor_is_visible(&rendered));
	window_close(&rendered);

	return 0;
}
