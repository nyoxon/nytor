#ifndef CONFIG_H
#define CONFIG_H

#include <stddef.h>

#include "terminal/input.h"
#include "terminal/style.h"
#include "plugins/language_syntax.h"
#include "util/types/vector.h"

#define PATH_MAX_LENGTH 1024

struct script_keybind {
	struct normal_key key;
	char name[PATH_MAX_LENGTH];
};

struct config {
	char shell[PATH_MAX_LENGTH];
	int auto_shell;

	char theme_path[PATH_MAX_LENGTH];
	Vector language_plugins;
	Vector script_keybinds;

	size_t tab_size;
	int use_spaces;

	int line_numbers;
	int cursor_follow_scroll;
	int show_tabs;
	int left_click_end_selection;
	int auto_save_quit;
	int use_autocomplete;
	int select_line_selects_next;
	// int soft_wrap; // maybe someday

	struct ui ui;
	struct style theme[HL_COUNT];
	struct normal_key keybinds[ACTION_COUNT];
};

void config_default(struct config* config);
int config_load(struct config* config);

int config_load_specific_theme(
	struct config* config, const char* theme);

void config_check_equal_keybinds(
	const struct config* config, int* index1, int* index2);

int config_check_valid_keybinds(
	const struct config* config, int* index);

int config_check_script_keybind_conflicts(
	const struct config* config,
	size_t* script_index,
	int* action_index);

void config_free(struct config* config);
void vector_char_array_destroy(void* ptr);


#endif
