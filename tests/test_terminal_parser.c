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

	/* Invalid UTF-8: continuation without leader, invalid byte, overlong,
	 * surrogate, and truncated sequence.
	 */
	const unsigned char invalid_cont[] = {0x80};
	CHECK(parse_bytes(invalid_cont, sizeof(invalid_cont), &event) == 0);
	CHECK(event.type == EVENT_KEY && event.key.content == 0xFFFD);

	const unsigned char invalid_byte[] = {0xFF};
	CHECK(parse_bytes(invalid_byte, sizeof(invalid_byte), &event) == 0);
	CHECK(event.type == EVENT_KEY && event.key.content == 0xFFFD);

	const unsigned char overlong[] = {0xC0, 0xAF};
	CHECK(parse_bytes(overlong, sizeof(overlong), &event) == 0);
	CHECK(event.type == EVENT_KEY && event.key.content == 0xFFFD);

	const unsigned char surrogate[] = {0xED, 0xA0, 0x80};
	CHECK(parse_bytes(surrogate, sizeof(surrogate), &event) == 0);
	CHECK(event.type == EVENT_KEY && event.key.content == 0xFFFD);

	const unsigned char truncated_utf8[] = {0xE2, 0x82};
	CHECK(parse_bytes(truncated_utf8, sizeof(truncated_utf8), &event) == 0);
	CHECK(event.type == EVENT_KEY && event.key.content == 0xFFFD);

	const unsigned char ctrl_up[] = "\033[1;5A";
	CHECK(parse_bytes(ctrl_up, sizeof(ctrl_up) - 1, &event) == 0);
	CHECK(event.type == EVENT_KEY && event.key.content == ARROW_UP);
	CHECK(event.key.modifiers == KEY_MOD_CTRL);

	/* Common navigation keys (CSI / SS3 / tilde forms). */
	const unsigned char home_csi[] = "\033[H";
	CHECK(parse_bytes(home_csi, sizeof(home_csi) - 1, &event) == 0);
	CHECK(event.type == EVENT_KEY && event.key.content == KEY_HOME);
	CHECK(event.key.modifiers == 0);

	const unsigned char end_csi[] = "\033[F";
	CHECK(parse_bytes(end_csi, sizeof(end_csi) - 1, &event) == 0);
	CHECK(event.type == EVENT_KEY && event.key.content == KEY_END);

	const unsigned char home_ss3[] = "\033OH";
	CHECK(parse_bytes(home_ss3, sizeof(home_ss3) - 1, &event) == 0);
	CHECK(event.type == EVENT_KEY && event.key.content == KEY_HOME);

	const unsigned char end_ss3[] = "\033OF";
	CHECK(parse_bytes(end_ss3, sizeof(end_ss3) - 1, &event) == 0);
	CHECK(event.type == EVENT_KEY && event.key.content == KEY_END);

	const unsigned char delete_key[] = "\033[3~";
	CHECK(parse_bytes(delete_key, sizeof(delete_key) - 1, &event) == 0);
	CHECK(event.type == EVENT_KEY && event.key.content == KEY_DELETE);

	const unsigned char page_up[] = "\033[5~";
	CHECK(parse_bytes(page_up, sizeof(page_up) - 1, &event) == 0);
	CHECK(event.type == EVENT_KEY && event.key.content == KEY_PAGE_UP);

	const unsigned char page_down[] = "\033[6~";
	CHECK(parse_bytes(page_down, sizeof(page_down) - 1, &event) == 0);
	CHECK(event.type == EVENT_KEY && event.key.content == KEY_PAGE_DOWN);

	const unsigned char shift_home[] = "\033[1;2H";
	CHECK(parse_bytes(shift_home, sizeof(shift_home) - 1, &event) == 0);
	CHECK(event.type == EVENT_KEY && event.key.content == KEY_HOME);
	CHECK(event.key.modifiers == KEY_MOD_SHIFT);

	const unsigned char mouse[] = "\033[<0;12;7M";
	CHECK(parse_bytes(mouse, sizeof(mouse) - 1, &event) == 0);
	CHECK(event.type == EVENT_MOUSE);
	CHECK(event.mouse.button == 0 && event.mouse.x == 12 && event.mouse.y == 7);
	CHECK(event.mouse.pressed);

	const unsigned char mouse_release[] = "\033[<0;12;7m";
	CHECK(parse_bytes(mouse_release, sizeof(mouse_release) - 1, &event) == 0);
	CHECK(event.type == EVENT_MOUSE);
	CHECK(event.mouse.button == 0 && event.mouse.x == 12 && event.mouse.y == 7);
	CHECK(!event.mouse.pressed);

	const unsigned char bad_mouse[] = "\033[<0;12;7X";
	CHECK(parse_bytes(bad_mouse, sizeof(bad_mouse) - 1, &event) == 0);
	CHECK(event.type == EVENT_KEY && event.key.content == KEY_CONTENT_NONE);

	const unsigned char truncated_mouse[] = "\033[<0;12;7";
	CHECK(parse_bytes(truncated_mouse, sizeof(truncated_mouse) - 1, &event) == 0);
	CHECK(event.type == EVENT_KEY && event.key.content == KEY_CONTENT_NONE);

	/* Interrupted/unknown CSI should be consumed and not crash/hang. */
	const unsigned char unknown_csi[] = "\033[999X";
	CHECK(parse_bytes(unknown_csi, sizeof(unknown_csi) - 1, &event) == 0);
	CHECK(event.type == EVENT_KEY && event.key.content == KEY_CONTENT_NONE);

	const unsigned char shift_tab[] = "\033[Z";
	CHECK(parse_bytes(shift_tab, sizeof(shift_tab) - 1, &event) == 0);
	CHECK(event.type == EVENT_KEY && event.key.content == '\t');
	CHECK(event.key.modifiers == KEY_MOD_SHIFT);

	const unsigned char ctrl_delete[] = "\033[3;5~";
	CHECK(parse_bytes(ctrl_delete, sizeof(ctrl_delete) - 1, &event) == 0);
	CHECK(event.type == EVENT_KEY && event.key.content == KEY_DELETE);
	CHECK(event.key.modifiers == KEY_MOD_CTRL);

	/* ESC [ with no following byte: treat as Alt+[ (not a hanging CSI). */
	const unsigned char alt_bracket[] = {0x1B, '['};
	CHECK(parse_bytes(alt_bracket, sizeof(alt_bracket), &event) == 0);
	CHECK(event.type == EVENT_KEY && event.key.content == '[');
	CHECK(event.key.modifiers == KEY_MOD_ALT);

	/* A bare ESC should not consume the next typed byte. */
	const unsigned char bare_escape_then_a[] = {0x1B, 'a'};
	CHECK(parse_bytes(bare_escape_then_a, 1, &event) == 0);
	CHECK(event.type == EVENT_KEY && event.key.content == 0x1B);
	CHECK(parse_bytes(bare_escape_then_a + 1, 1, &event) == 0);
	CHECK(event.type == EVENT_KEY && event.key.content == 'a');
	CHECK(event.key.modifiers == 0);
	return 0;
}
