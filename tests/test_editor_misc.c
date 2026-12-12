#define _POSIX_C_SOURCE 200809L
#include "test.h"

#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "editor/core/config.h"
#include "util/types/cursor.h"
#include "util/types/u32string.h"
#include "editor/core/prompt.h"
#include "editor/core/cmd.h"
#include "editor/editor.h"
#include "util/types/clipboard.h"
#include "util/types/stack.h"

int test_editor_misc(void) {
	Prompt initial_prompt = prompt_new((TerminalSize) {0});
	CHECK(initial_prompt.invert_color == 0);
	u32string_free(&initial_prompt.label);
	u32string_free(&initial_prompt.buf);

	Stack stack;
	stack_init(&stack, 2, sizeof(int), NULL);
	int one = 1, two = 2, three = 3;
	CHECK(stack_empty(&stack));
	stack_push(&stack, &one);
	stack_push(&stack, &two);
	stack_push(&stack, &three);
	CHECK(stack.size == 2);
	CHECK(*(int*)stack_at(&stack, 0) == 2);
	CHECK(*(int*)stack_peek(&stack) == 3);
	int popped = 0;
	stack_pop(&stack, &popped);
	CHECK(popped == 3 && stack.size == 1);
	stack_clear(&stack);
	CHECK(stack_empty(&stack));
	stack_free(&stack);

	Clipboard clipboard = clipboard_new();
	u32string_appendu8(&clipboard.text, "one\ntwo\n");
	CHECK(clipboard_count_newlines(&clipboard) == 2);
	CB_BACKEND = CLIPBOARD_NONE;
	clipboard_set(&clipboard.text);
	clipboard_free(&clipboard);

	struct config config;
	config_default(&config);
	CHECK(config.tab_size == 4 && config.use_autocomplete == 1);
	int invalid_key = -1;
	CHECK(config_check_valid_keybinds(&config, &invalid_key) == -1);
	CHECK(invalid_key == -1);
	int duplicate_a = -1, duplicate_b = -1;
	config_check_equal_keybinds(&config, &duplicate_a, &duplicate_b);
	CHECK(duplicate_a == -1 && duplicate_b == -1);
	config.keybinds[ACTION_SAVE] = config.keybinds[ACTION_QUIT];
	config_check_equal_keybinds(&config, &duplicate_a, &duplicate_b);
	CHECK(duplicate_a == ACTION_SAVE && duplicate_b == ACTION_QUIT);
	config.keybinds[ACTION_SAVE] = (struct normal_key){'i', KEY_MOD_CTRL};
	CHECK(config_check_valid_keybinds(&config, &invalid_key) == 0);
	CHECK(invalid_key == ACTION_SAVE);
	vector_free(&config.language_plugins);

	char config_home[] = "/tmp/nytor-config-XXXXXX";
	CHECK(mkdtemp(config_home) != NULL);
	char config_parent[256], config_dir[256], config_path[320];
	CHECK(snprintf(config_parent, sizeof(config_parent), "%s/.config",
		config_home) > 0);
	CHECK(mkdir(config_parent, 0700) == 0);
	CHECK(snprintf(config_dir, sizeof(config_dir), "%s/.config/nytor",
		config_home) > 0);
	CHECK(mkdir(config_dir, 0700) == 0);
	CHECK(snprintf(config_path, sizeof(config_path), "%s/config.ny",
		config_dir) > 0);
	FILE* config_stream = fopen(config_path, "w");
	CHECK(config_stream != NULL);
	fputs("[ui]\ntab_size = 8\nuse_spaces = true\nline_numbers = false\n",
		config_stream);
	CHECK(fclose(config_stream) == 0);
	char* saved_home = getenv("HOME") ? strdup(getenv("HOME")) : NULL;
	CHECK(setenv("HOME", config_home, 1) == 0);
	config_default(&config);
	CHECK(config_load(&config) == 0);
	CHECK(config.tab_size == 8 && config.use_spaces == 1);
	CHECK(config.line_numbers == 0);
	config_free(&config);
	if (saved_home) {
		CHECK(setenv("HOME", saved_home, 1) == 0);
		free(saved_home);
	} else {
		unsetenv("HOME");
	}
	CHECK(unlink(config_path) == 0);
	CHECK(rmdir(config_dir) == 0);
	CHECK(rmdir(config_parent) == 0);
	CHECK(rmdir(config_home) == 0);

	Prompt prompt = {0};
	struct config prompt_config;
	config_default(&prompt_config);
	prompt_init(&prompt, PROMPT_FIND, PT_INTERACTIVE);
	prompt_handle_normal_input(&prompt, &(struct normal_key){'c', 0},
		prompt_config.keybinds);
	prompt_handle_normal_input(&prompt, &(struct normal_key){'a', 0},
		prompt_config.keybinds);
	prompt_handle_normal_input(&prompt, &(struct normal_key){'t', 0},
		prompt_config.keybinds);
	CHECK(prompt.cursor.pos.x == 3);
	prompt_handle_normal_input(&prompt, &(struct normal_key){ARROW_LEFT, 0},
		prompt_config.keybinds);
	prompt_handle_normal_input(&prompt, &(struct normal_key){'r', 0},
		prompt_config.keybinds);
	char* prompt_text = NULL;
	CHECK(prompt_buf_to_u8string(&prompt, &prompt_text) == 0);
	CHECK(strcmp(prompt_text, "cart") == 0);
	free(prompt_text);
	prompt_handle_normal_input(&prompt, &(struct normal_key){127, 0},
		prompt_config.keybinds);
	CHECK(u32string_equalu8(&prompt.buf, "cat"));

	/* prompt horizontal scroll/cursor: typing past visible width keeps cursor
	 * within the visible window (regression for prompt render/scroll bugs). */
	{
		Prompt p = prompt_new((TerminalSize){.rows = 2, .cols = 6});
		prompt_init(&p, ">", PT_INTERACTIVE);
		p.tsize = (TerminalSize){.rows = 2, .cols = 6};
		const char* text = "abcdef";
		for (const char* c = text; *c; c++) {
			prompt_handle_normal_input(
				&p, &(struct normal_key){(uint32_t)(unsigned char)*c, 0},
				prompt_config.keybinds);
		}
		CHECK(p.cursor.pos.x == 6);
		CHECK(u32string_equalu8(&p.buf, "abcdef"));
		/* cursor screen x = label(1) + 6 = 7; with cols=6 offset must advance */
		CHECK(p.view.col_offset > 0);
		CHECK(p.view.col_offset <= p.cursor.pos.x + 1);

		prompt_handle_normal_input(
			&p, &(struct normal_key){ARROW_LEFT, 0}, prompt_config.keybinds);
		prompt_handle_normal_input(
			&p, &(struct normal_key){ARROW_LEFT, 0}, prompt_config.keybinds);
		CHECK(p.cursor.pos.x == 4);

		prompt_handle_normal_input(
			&p,
			&(struct normal_key){'Z', 0},
			prompt_config.keybinds);
		CHECK(p.cursor.pos.x == 5);
		CHECK(u32string_equalu8(&p.buf, "abcdZef"));

		/* move to beginning should reset/bring offset to cursor */
		prompt_handle_normal_input(
			&p, &prompt_config.keybinds[ACTION_MOVE_START_LINE],
			prompt_config.keybinds);
		CHECK(p.cursor.pos.x == 0);
		CHECK(p.view.col_offset == 0);

		prompt_update_size(&p, (TerminalSize){.rows = 2, .cols = 20});
		CHECK(p.tsize.cols == 20);

		u32string_free(&p.label);
		u32string_free(&p.buf);
	}
	CHECK(prompt_has_label(&prompt, PROMPT_FIND));
	u32string_free(&prompt.label);
	u32string_free(&prompt.buf);
	vector_free(&prompt_config.language_plugins);

	Editor editor = {0};
	prompt_init(&editor.status_bar, PROMPT_CMD, PT_INTERACTIVE);
	u32string empty_command = u32string_new();
	CHECK(editor_handle_cmd(&editor, &empty_command) == 0);
	CHECK(prompt_has_label(&editor.status_bar, PROMPT_CMD));
	u32string_free(&empty_command);
	u32string invalid_command = u32string_from("not-a-real-command");
	CHECK(editor_handle_cmd(&editor, &invalid_command) == 0);
	CHECK(u32string_equalu8(
		&editor.status_bar.label,
		"invalid command: \"not-a-real-command\". use \"help\" to list commands"));
	u32string_free(&invalid_command);
	u32string_free(&editor.status_bar.label);
	u32string_free(&editor.status_bar.buf);
	CHECK(COMMANDS_COUNT > 0);
	for (size_t i = 0; i < COMMANDS_COUNT; i++) {
		CHECK(COMMANDS[i].name != NULL);
		CHECK(COMMANDS[i].usage != NULL);
		CHECK(COMMANDS[i].summary != NULL);
		CHECK(COMMANDS[i].details != NULL);
	}
	return 0;
}
