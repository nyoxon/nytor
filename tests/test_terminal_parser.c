#define _POSIX_C_SOURCE 200809L
#include "test.h"

#include <unistd.h>
#include <string.h>

#include "terminal/parser.h"

static int parse_bytes(const unsigned char* bytes, size_t size,
	struct event* event) {
	int input_pipe[2];
	int saved_stdin = dup(STDIN_FILENO);
	if (saved_stdin < 0 || pipe(input_pipe) != 0) return -1;
	if (write(input_pipe[1], bytes, size) != (ssize_t)size) return -1;
	close(input_pipe[1]);
	if (dup2(input_pipe[0], STDIN_FILENO) < 0) return -1;
	close(input_pipe[0]);
	*event = parser_read_key();
	int restore = dup2(saved_stdin, STDIN_FILENO);
	close(saved_stdin);
	return restore < 0 ? -1 : 0;
}

int test_terminal_parser(void) {
	struct event event;
	const unsigned char ctrl_c[] = {3};
	CHECK(parse_bytes(ctrl_c, sizeof(ctrl_c), &event) == 0);
	CHECK(event.type == EVENT_KEY && event.key.content == 'c');
	CHECK(event.key.modifiers == KEY_MOD_CTRL);

	const unsigned char utf8[] = {0xCF, 0x80};
	CHECK(parse_bytes(utf8, sizeof(utf8), &event) == 0);
	CHECK(event.type == EVENT_KEY && event.key.content == 0x03C0);

	const unsigned char ctrl_up[] = "\033[1;5A";
	CHECK(parse_bytes(ctrl_up, sizeof(ctrl_up) - 1, &event) == 0);
	CHECK(event.type == EVENT_KEY && event.key.content == ARROW_UP);
	CHECK(event.key.modifiers == KEY_MOD_CTRL);

	const unsigned char mouse[] = "\033[<0;12;7M";
	CHECK(parse_bytes(mouse, sizeof(mouse) - 1, &event) == 0);
	CHECK(event.type == EVENT_MOUSE);
	CHECK(event.mouse.button == 0 && event.mouse.x == 12 && event.mouse.y == 7);
	CHECK(event.mouse.pressed);
	const unsigned char truncated_escape[] = {0x1B, '['};
	CHECK(parse_bytes(truncated_escape, sizeof(truncated_escape), &event) == 0);
	CHECK(event.type == EVENT_KEY && event.key.content == 0x1B);
	return 0;
}
