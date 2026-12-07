#include <unistd.h>
#include <stdio.h>
#include <assert.h>
#include <poll.h>
#include <errno.h>
#include <string.h>

#include "terminal/parser.h"

#define PARSER_ESC_TIMEOUT_MS 50
#define PARSER_SEQ_TIMEOUT_MS 50

#define INPUT_PENDING_CAP 256

static unsigned char input_pending[INPUT_PENDING_CAP];
static size_t input_pending_len = 0;
static size_t input_pending_pos = 0;

int parser_has_pending_input(void)
{
	return input_pending_pos < input_pending_len;
}

void parser_reset_input(void)
{
	input_pending_pos = 0;
	input_pending_len = 0;
}

static void parser_compact_pending(void)
{
	if (input_pending_pos == 0) {
		return;
	}

	if (input_pending_pos >= input_pending_len) {
		input_pending_pos = 0;
		input_pending_len = 0;
		return;
	}

	size_t remaining = input_pending_len - input_pending_pos;
	memmove(
		input_pending, input_pending + input_pending_pos, remaining);
	input_pending_pos = 0;
	input_pending_len = remaining;
}

static int parser_pushback_byte(unsigned char c)
{
	if (input_pending_pos > 0) {
		input_pending[--input_pending_pos] = c;
		return 1;
	}

	parser_compact_pending();

	if (input_pending_len >= INPUT_PENDING_CAP) {
		return 0;
	}

	memmove(input_pending + 1, input_pending, input_pending_len);
	input_pending[0] = c;
	input_pending_len++;
	return 1;
}

static int parser_read_byte_timeout(unsigned char* c, int timeout_ms)
{
	if (parser_has_pending_input()) {
		*c = input_pending[input_pending_pos++];
		return 1;
	}

	struct pollfd pfd = {.fd = STDIN_FILENO, .events = POLLIN};

	for (;;) {
		int ret = poll(&pfd, 1, timeout_ms);

		if (ret > 0) {
			if (!(pfd.revents & (POLLIN | POLLHUP | POLLERR))) {
				return 0;
			}

			ssize_t n = read(STDIN_FILENO, c, 1);
			if (n == 1) {
				return 1;
			}

			if (n < 0 && errno == EINTR) {
				continue;
			}

			return 0;
		}

		if (ret == 0) {
			return 0;
		}

		if (errno == EINTR) {
			continue;
		}

		return 0;
	}
}

static int parser_read_byte(unsigned char* c)
{
	return parser_read_byte_timeout(c, 0);
}

static const struct event KEY_NONE = {
	.type = EVENT_KEY, .key = {KEY_CONTENT_NONE, 0}};

static const struct event KEY_ESCAPE = {
	.type = EVENT_KEY, .key = {'\033', 0}};

static const struct event KEY_ARROW_UP = {
	.type = EVENT_KEY, .key = {ARROW_UP, 0}};

static const struct event KEY_ARROW_DOWN = {
	.type = EVENT_KEY, .key = {ARROW_DOWN, 0}};

static const struct event KEY_ARROW_RIGHT = {
	.type = EVENT_KEY, .key = {ARROW_RIGHT, 0}};

static const struct event KEY_ARROW_LEFT = {
	.type = EVENT_KEY, .key = {ARROW_LEFT, 0}};

static const struct event EV_KEY_HOME = {
	.type = EVENT_KEY, .key = {KEY_HOME, 0}};

static const struct event EV_KEY_END = {
	.type = EVENT_KEY, .key = {KEY_END, 0}};

static const struct event EV_KEY_DELETE = {
	.type = EVENT_KEY, .key = {KEY_DELETE, 0}};

static const struct event EV_KEY_PAGE_UP = {
	.type = EVENT_KEY, .key = {KEY_PAGE_UP, 0}};

static const struct event EV_KEY_PAGE_DOWN = {
	.type = EVENT_KEY, .key = {KEY_PAGE_DOWN, 0}};

static const struct event EV_KEY_INSERT = {
	.type = EVENT_KEY, .key = {KEY_INSERT, 0}};

static void parse_ascii(unsigned char c, struct event* event)
{
	if (c == '\b' || c == '\t' || c == '\n' || c == 127) {
		event->key.content = c;
	}

	else if (c >= 1 && c <= 26) {
		event->key.content = 'a' + c - 1;
		event->key.modifiers = KEY_MOD_CTRL;
	}

	else if (c == '\0') {
		event->key.content = c;
		event->key.modifiers = KEY_MOD_CTRL;
	}

	else if (c == 0) {
		event->key.content = '@';
		event->key.modifiers = KEY_MOD_CTRL;
	}

	else if (c == 27) {
		event->key.content = '[';
		event->key.modifiers = KEY_MOD_CTRL;
	}

	else if (c == 28) {
		event->key.content = '\\';
		event->key.modifiers = KEY_MOD_CTRL;
	}

	else if (c == 29) {
		event->key.content = ']';
		event->key.modifiers = KEY_MOD_CTRL;
	}

	else if (c == 30) {
		event->key.content = '^';
		event->key.modifiers = KEY_MOD_CTRL;
	}

	else if (c == 31) {
		event->key.content = '_';
		event->key.modifiers = KEY_MOD_CTRL;
	}

	else {
		event->key.content = c;
	}
}

static int is_utf8_continuation(unsigned char c)
{
	return (c & 0xC0) == 0x80;
}

static uint32_t utf8_min_value(size_t len)
{
	switch (len) {
	case 2:
		return 0x80;
	case 3:
		return 0x800;
	case 4:
		return 0x10000;
	default:
		return 0;
	}
}

static void parse_utf8(unsigned char b0, struct event* event)
{
	unsigned char bytes[4] = {b0, 0, 0, 0};
	size_t len = 0;

	if ((b0 & 0xE0) == 0xC0) {
		len = 2;
	}
	else if ((b0 & 0xF0) == 0xE0) {
		len = 3;
	}
	else if ((b0 & 0xF8) == 0xF0) {
		len = 4;
	}
	else {
		event->key.content = 0xFFFD;
		return;
	}

	for (size_t i = 1; i < len; i++) {
		if (!parser_read_byte_timeout(
				&bytes[i], PARSER_SEQ_TIMEOUT_MS))
		{
			event->key.content = 0xFFFD;
			return;
		}

		if (!is_utf8_continuation(bytes[i])) {
			(void)parser_pushback_byte(bytes[i]);
			event->key.content = 0xFFFD;
			return;
		}
	}

	uint32_t cp = 0;

	if (len == 2) {
		cp = ((bytes[0] & 0x1F) << 6) | (bytes[1] & 0x3F);
	}
	else if (len == 3) {
		cp = ((bytes[0] & 0x0F) << 12) | ((bytes[1] & 0x3F) << 6) |
			(bytes[2] & 0x3F);
	}
	else {
		cp = ((bytes[0] & 0x07) << 18) | ((bytes[1] & 0x3F) << 12) |
			((bytes[2] & 0x3F) << 6) | (bytes[3] & 0x3F);
	}

	if (cp < utf8_min_value(len) || cp > 0x10FFFF ||
		(cp >= 0xD800 && cp <= 0xDFFF))
	{
		event->key.content = 0xFFFD;
		return;
	}

	event->key.content = cp;
}


static struct event normal_key(unsigned char c)
{
	struct event event = KEY_NONE;

	if ((c & 0x80) == 0) {
		parse_ascii(c, &event);
	}
	else {
		parse_utf8(c, &event);
	}

	return event;
}

static void apply_modifier(struct event* event, int modifier)
{
	switch (modifier) {
	case KEY_MOD_SHIFT:
		event->key.modifiers |= KEY_MOD_SHIFT;
		break;

	case KEY_MOD_ALT:
		event->key.modifiers |= KEY_MOD_ALT;
		break;

	case KEY_MOD_SHIFT_ALT:
		event->key.modifiers |= KEY_MOD_SHIFT_ALT;
		break;

	case KEY_MOD_CTRL:
		event->key.modifiers |= KEY_MOD_CTRL;
		break;

	case KEY_MOD_CTRL_SHIFT:
		event->key.modifiers |= KEY_MOD_CTRL_SHIFT;
		break;

	case KEY_MOD_CTRL_ALT:
		event->key.modifiers |= KEY_MOD_CTRL_ALT;
		break;

	case KEY_MOD_CTRL_SHIFT_ALT:
		event->key.modifiers |= KEY_MOD_CTRL_SHIFT_ALT;
		break;
	}
}

static struct event parse_special_key(int key, int modifier)
{
	struct event event = KEY_NONE;

	switch (key) {
	case 1:
	case 7:
		event = EV_KEY_HOME;
		break;
	case 2:
		event = EV_KEY_INSERT;
		break;
	case 3:
		event = EV_KEY_DELETE;
		break;
	case 4:
	case 8:
		event = EV_KEY_END;
		break;
	case 5:
		event = EV_KEY_PAGE_UP;
		break;
	case 6:
		event = EV_KEY_PAGE_DOWN;
		break;
	default:
		return KEY_NONE;
	}

	apply_modifier(&event, modifier);
	return event;
}

static struct event parse_csi_number(unsigned char first)
{
	unsigned char c = first;
	int value = 0;
	int modifier = 0;
	int reading_modifier = 0;

	do {
		if (c == ';') {
			reading_modifier = 1;
		}
		else if (c == '~') {
			return parse_special_key(value, modifier);
		}
		else if (c >= '0' && c <= '9') {
			if (reading_modifier) {
				modifier = modifier * 10 + c - '0';
			}
			else {
				value = value * 10 + c - '0';
			}
		}
		else {
			struct event event = KEY_NONE;

			switch (c) {
			case 'A':
				event = KEY_ARROW_UP;
				break;
			case 'B':
				event = KEY_ARROW_DOWN;
				break;
			case 'C':
				event = KEY_ARROW_RIGHT;
				break;
			case 'D':
				event = KEY_ARROW_LEFT;
				break;
			case 'H':
				event = EV_KEY_HOME;
				break;
			case 'F':
				event = EV_KEY_END;
				break;
			default:
				return KEY_NONE;
			}

			apply_modifier(&event, modifier);
			return event;
		}
	} while (parser_read_byte_timeout(&c, PARSER_SEQ_TIMEOUT_MS));

	return KEY_NONE;
}

static struct event parse_mouse(void)
{
	unsigned int button = 0;
	unsigned int x = 0;
	unsigned int y = 0;
	int pressed = 0;
	int saw_button = 0;
	int saw_x = 0;
	int saw_y = 0;
	int got_button_end = 0;
	int got_x_end = 0;
	int got_end = 0;

	unsigned char c;

	while (parser_read_byte_timeout(&c, PARSER_SEQ_TIMEOUT_MS)) {
		if (c == ';') {
			got_button_end = 1;
			break;
		}

		if (c >= '0' && c <= '9') {
			saw_button = 1;
			if (button < 1000000u) {
				button = button * 10u + (unsigned int)(c - '0');
			}
			continue;
		}

		return KEY_NONE;
	}

	if (!saw_button || !got_button_end) {
		return KEY_NONE;
	}

	while (parser_read_byte_timeout(&c, PARSER_SEQ_TIMEOUT_MS)) {
		if (c == ';') {
			got_x_end = 1;
			break;
		}

		if (c >= '0' && c <= '9') {
			saw_x = 1;
			if (x < 1000000u) {
				x = x * 10u + (unsigned int)(c - '0');
			}
			continue;
		}

		return KEY_NONE;
	}

	if (!saw_x || !got_x_end) {
		return KEY_NONE;
	}

	while (parser_read_byte_timeout(&c, PARSER_SEQ_TIMEOUT_MS)) {
		if (c == 'M' || c == 'm') {
			pressed = (c == 'M');
			got_end = 1;
			break;
		}

		if (c >= '0' && c <= '9') {
			saw_y = 1;
			if (y < 1000000u) {
				y = y * 10u + (unsigned int)(c - '0');
			}
			continue;
		}

		return KEY_NONE;
	}

	if (!saw_y || !got_end) {
		return KEY_NONE;
	}

	struct mouse_event mouse = {(int)button, (int)x, (int)y, pressed};
	struct event event;

	event.type = EVENT_MOUSE;
	event.mouse = mouse;

	return event;
}

static struct event parse_ss3(void)
{
	unsigned char c;

	if (!parser_read_byte_timeout(&c, PARSER_SEQ_TIMEOUT_MS)) {
		/* ESC O with no following byte: treat as Alt+O. */
		struct event e = {0};
		e.type = EVENT_KEY;
		e.key.content = 'O';
		e.key.modifiers = KEY_MOD_ALT;
		return e;
	}

	switch (c) {
	case 'A':
		return KEY_ARROW_UP;
	case 'B':
		return KEY_ARROW_DOWN;
	case 'C':
		return KEY_ARROW_RIGHT;
	case 'D':
		return KEY_ARROW_LEFT;
	case 'H':
		return EV_KEY_HOME;
	case 'F':
		return EV_KEY_END;
	default:
		/* Unknown SS3 sequence: consume the final byte as before. */
		return KEY_NONE;
	}
}

static void consume_unknown_csi(void)
{
	unsigned char c;

	while (parser_read_byte_timeout(&c, PARSER_SEQ_TIMEOUT_MS)) {
		if (c >= '@' && c <= '~') {
			return;
		}
	}
}

static struct event parse_escape_sequence(void)
{
	unsigned char c;

	if (!parser_read_byte(&c)) {
		return KEY_ESCAPE;
	}

	switch (c) {
	case '[':
		break;

	case 'O':
		return parse_ss3();

	default: {
		struct event e = {0};

		e.type = EVENT_KEY;
		e.key.content = c;
		e.key.modifiers = KEY_MOD_ALT;
		return e;
	}
	}

	if (!parser_read_byte_timeout(&c, PARSER_SEQ_TIMEOUT_MS)) {
		/* ESC [ with no following byte: treat as Alt+[. */
		struct event e = {0};
		e.type = EVENT_KEY;
		e.key.content = '[';
		e.key.modifiers = KEY_MOD_ALT;
		return e;
	}

	switch (c) {
	case 'A':
		return KEY_ARROW_UP;
	case 'B':
		return KEY_ARROW_DOWN;
	case 'C':
		return KEY_ARROW_RIGHT;
	case 'D':
		return KEY_ARROW_LEFT;
	case 'H':
		return EV_KEY_HOME;
	case 'F':
		return EV_KEY_END;
	case 'Z': {
		struct event e = {0};
		e.type = EVENT_KEY;
		e.key.content = '\t';
		e.key.modifiers = KEY_MOD_SHIFT;
		return e;
	}
	case '<':
		return parse_mouse();
	case '1':
	case '2':
	case '3':
	case '4':
	case '5':
	case '6':
	case '7':
	case '8':
		return parse_csi_number(c);
	default:
		if (c < '@' || c > '~') {
			consume_unknown_csi();
		}
		return KEY_NONE;
	}
}

struct event parser_read_key(void)
{
	unsigned char c;

	if (parser_has_pending_input()) {
		if (!parser_read_byte(&c)) {
			return KEY_NONE;
		}
	}
	else {
		if (read(STDIN_FILENO, &c, 1) != 1) {
			return KEY_NONE;
		}
	}

	if (c != '\033') {
		struct event e = normal_key(c);

		return e;
	}

	if (!parser_read_byte_timeout(&c, PARSER_ESC_TIMEOUT_MS)) {
		return KEY_ESCAPE;
	}

	(void)parser_pushback_byte(c);
	return parse_escape_sequence();
}
