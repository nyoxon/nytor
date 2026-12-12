#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#include "util/types/u32string.h"
#include "util/files.h"
#include "util/types/cursor.h"
#include "editor/core/prompt.h"
#include "util/unicode.h"
#include "terminal/output.h"

const char PROMPT_SAVED[] = "saved";
const char PROMPT_REPLACE[] = "to replace: ";
const char PROMPT_INSERT[] = "to insert: ";
const char PROMPT_EMPTY_STRING[] = "operation denied: empty string";
const char PROMPT_NOT_FOUND[] = "pattern not found";
const char PROMPT_PERM_DENIED[] =
	"operation denied: permission denied";
const char PROMPT_FIND[] = "find: ";
const char PROMPT_GOTO[] = "goto: ";
const char PROMPT_CMD[] = "> ";
const char PROMPT_READONLY[] = "operation denied: read only";
const char PROMPT_INVALID_ARG[] =
	"operation denied: invalid argument";
const char PROMPT_NO_ARGS[] = "operation denied: no arguments";
const char PROMPT_FILE_EXISTS[] =
	"operation denied: file already exists";
const char PROMPT_FILE_DNT_EXIST[] =
	"operation denied: file doesn't exist";
const char PROMPT_INVALID_COMMAND[] =
	"operation denied: invalid command";
const char PROMPT_OUT_OF_BOUNDS[] =
	"operation denied: index out of bounds";
const char PROMPT_INSUFFICIENT_ARGS[] =
	"operation denied: insufficient arguments";
const char PROMPT_LANG_PLUGIN_NULL[] =
	"operation denied: lang plugin is null";
const char PROMPT_LANG_COMMENT_NULL[] =
	"operaiton denied: lang comment format is null";
const char PROMPT_LANG_RULES_NULL[] =
	"operation denied: lang rules is null";
const char PROMPT_LANG_PAIRS_NULL[] =
	"operation denied: lang pairs is null";
const char PROMPT_INVALID_FILENAME[] =
	"operation denied: file not found";
const char PROMPT_MULTILINE_ON_MATCH[] =
	"operation denied: the selection must not be multiline";
const char PROMPT_EMPTY_ON_MATCH[] =
	"operation denied: empty selection";
const char PROMPT_ARG_TOO_LONG[] =
	"operation denied: argument is too long";
const char PROMPT_INVALID_LANGUAGE[] =
	"operation denied: there is no language plugin associated";
const char PROMPT_FILE_MODIFIED[] =
	"warning: file has been modified externally";
const char PROMPT_FILE_DELETED[] =
	"warning: file has been deleted externally";
const char PROMPT_FILE_ATTRIB_CHANGED[] =
	"warning: file permissions have changed";
const char PROMPT_FILE_MOVED_FROM[] =
	"warning: file has been moved or renamed externally";
const char PROMPT_FILE_UNTITLED[] =
	"operation denied: file is untitled, use saveas";
const char PROMPT_HAS_EQUAL_FILE[] =
	"warning: a different file with the same name has been found";
const char PROMPT_FILE_EXISTS_INTERNALLY[] =
	"operation denied: file is already open";
const char PROMPT_UNSAVED_CHANGES[] =
	"changes haven't been saved, what do you wanna do?";
const char PROMPT_SAVE_BEFORE_EXIT[] = "save before exit?";
const char PROMPT_FILE_UNSAVED_CHANGES[] =
	"operation denied: changes haven't been saved";
const char PROMPT_FAILED[] = "operation failed: (internal error)";
const char PROMPT_INTERNAL[] = "operation denied: internal file";


Prompt prompt_new(TerminalSize tsize)
{
	Prompt pt;

	pt.active = 0;
	pt.type = PT_INFO;
	pt.invert_color = 0;
	pt.label = u32string_new();
	pt.buf = u32string_new();

	pt.view.col_offset = 0;
	pt.view.row_offset = 0;

	pt.tsize = tsize;

	pt.cursor.pos = POS_ZERO;

	return pt;
}

void prompt_init(Prompt* pt, const char* label, PromptType type)
{
	if (pt->active) {
		u32string_free(&pt->label);
		u32string_free(&pt->buf);
	}

	pt->active = 1;

	pt->label = (label) ? u32string_from(label) : u32string_new();
	pt->buf = u32string_new();

	pt->type = type;

	pt->invert_color = 0;

	pt->cursor.pos = POS_ZERO;

	pt->view.col_offset = 0;
	pt->view.row_offset = 0;
}

void prompt_deactivate(Prompt* pt, size_t vtsize)
{
	if (!pt->active) {
		return;
	}

	u32string_free(&pt->label);
	u32string_free(&pt->buf);

	pt->active = 0;

	pt->invert_color = 0;
	pt->cursor.pos = POS_ZERO;

	pt->view.col_offset = 0;
	pt->view.row_offset = 0;

	clean_prompt(vtsize);
}

void prompt_init_u32string(
	Prompt* pt, const u32string* lb, PromptType type)
{
	// pt must be created by prompt_new()
	u32string_free(&pt->label);
	u32string_free(&pt->buf);
	// ------

	pt->active = 1;

	pt->label = u32string_clone(lb);
	pt->buf = u32string_new();

	pt->type = type;

	pt->invert_color = 0;
}

static size_t prompt_cursor_screen_x(const Prompt* pt)
{
	size_t screen_x = 0;

	screen_x +=
		file_to_screen_x(&pt->label, u32string_size(&pt->label), 0);

	screen_x += file_to_screen_x(&pt->buf, pt->cursor.pos.x, 0);

	return screen_x;
}

void prompt_update_size(Prompt* pt, TerminalSize tsize)
{
	pt->tsize = tsize;

	update_scroll(
		&pt->view,
		pt->cursor.pos,
		prompt_cursor_screen_x(pt),
		&pt->tsize);
}

static void
prompt_move_screen_cursor(const Prompt* pt, TermOutput* out)
{
	size_t cursor_screen_x = prompt_cursor_screen_x(pt);

	Position screen_cursor = (Position){
		cursor_screen_x - pt->view.col_offset, pt->tsize.rows + 1};

	term_output_move_cursor(out, screen_cursor.x, screen_cursor.y);
}

void prompt_draw(
	Prompt* pt, const struct style* style, const TerminalSize* tsize)
{
	if (!pt->active) {
		return;
	}

	// Keep cursor/scroll consistent before rendering.
	pt->tsize = *tsize;
	if (pt->type == PT_INTERACTIVE) {
		size_t buf_size = u32string_size(&pt->buf);
		if (pt->cursor.pos.x > buf_size) {
			pt->cursor.pos.x = buf_size;
		}
		cursor_snap_to_grapheme(&pt->cursor, &pt->buf);
		prompt_cursor_update(pt);
	}

	TermOutput out;
	term_output_init(&out);

	term_output_move_cursor(&out, 0, tsize->rows);
	term_output_clear_line(&out);
	term_output_write_color(&out, style);

	if (pt->invert_color) {
		term_output_invert_color(&out);
	}

	size_t label_size = u32string_size(&pt->label);
	size_t buf_size = u32string_size(&pt->buf);

	size_t sizes_sum = 0;
	sizes_sum += file_to_screen_x(&pt->label, label_size, 0);
	sizes_sum += file_to_screen_x(&pt->buf, buf_size, 0);

	ssize_t remaining = tsize->cols;
	size_t visible_cols = tsize->cols;

	if (sizes_sum <= visible_cols) {
		term_output_u32_range(&out, &pt->label, 0, label_size);
		term_output_u32_range(&out, &pt->buf, 0, buf_size);
		remaining -= (ssize_t)sizes_sum;
	}
	else {
		size_t start = pt->view.col_offset;
		size_t right = start + visible_cols;
		size_t screen_x = 0;

		for (size_t i = 0; i < label_size && remaining > 0;) {
			UnicodeCluster cl;
			if (!unicode_cluster_at(&pt->label, i, screen_x, 0, &cl))
			{
				break;
			}
			size_t end = screen_x + cl.width;
			if (end <= start) {
				screen_x = end;
				i += cl.len;
				continue;
			}
			if (screen_x >= right) {
				break;
			}
			UnicodeClusterView v = unicode_cluster_view(
				screen_x, cl.width, start, right);
			if (v.clipped || cl.width == 0 ||
				!u32_is_printable(cl.cp))
			{
				if (cl.width == 0 && !v.clipped) {
					for (size_t k = 0; k < cl.len; k++) {
						term_output_u32_cp(
							&out, u32string_char(&pt->label, i + k));
					}
				}
				else if (
					!u32_is_printable(cl.cp) && !v.clipped &&
					cl.width == 2)
				{
					char hex[2];
					static const char* digits = "0123456789ABCDEF";
					hex[0] =
						digits[((unsigned char)cl.cp >> 4) & 0xF];
					hex[1] = digits[((unsigned char)cl.cp) & 0xF];
					term_output_write(&out, hex, 2);
					remaining -= 2;
				}
				else {
					for (size_t k = 0; k < v.visible && remaining > 0;
						 k++)
					{
						term_output_repeat(&out, ' ', 1);
						remaining--;
					}
				}
				screen_x = end;
				i += cl.len;
				continue;
			}
			for (size_t k = 0; k < cl.len; k++) {
				term_output_u32_cp(
					&out, u32string_char(&pt->label, i + k));
			}
			remaining -= (ssize_t)cl.width;
			screen_x = end;
			i += cl.len;
		}

		/* render buf after label in screen columns */
		size_t label_screen =
			file_to_screen_x(&pt->label, label_size, 0);
		size_t buf_start =
			start > label_screen ? start - label_screen : 0;
		size_t buf_right = buf_start + visible_cols;
		screen_x = 0;
		for (size_t i = 0; i < buf_size && remaining > 0;) {
			UnicodeCluster cl;
			if (!unicode_cluster_at(&pt->buf, i, screen_x, 0, &cl)) {
				break;
			}
			size_t end = screen_x + cl.width;
			if (end <= buf_start) {
				screen_x = end;
				i += cl.len;
				continue;
			}
			if (screen_x >= buf_right) {
				break;
			}
			UnicodeClusterView v = unicode_cluster_view(
				screen_x, cl.width, buf_start, buf_right);
			if (v.clipped || cl.width == 0 ||
				!u32_is_printable(cl.cp))
			{
				if (cl.width == 0 && !v.clipped) {
					for (size_t k = 0; k < cl.len; k++) {
						term_output_u32_cp(
							&out, u32string_char(&pt->buf, i + k));
					}
				}
				else if (
					!u32_is_printable(cl.cp) && !v.clipped &&
					cl.width == 2)
				{
					char hex[2];
					static const char* digits = "0123456789ABCDEF";
					hex[0] =
						digits[((unsigned char)cl.cp >> 4) & 0xF];
					hex[1] = digits[((unsigned char)cl.cp) & 0xF];
					term_output_write(&out, hex, 2);
					remaining -= 2;
				}
				else {
					for (size_t k = 0; k < v.visible && remaining > 0;
						 k++)
					{
						term_output_repeat(&out, ' ', 1);
						remaining--;
					}
				}
				screen_x = end;
				i += cl.len;
				continue;
			}
			for (size_t k = 0; k < cl.len; k++) {
				term_output_u32_cp(
					&out, u32string_char(&pt->buf, i + k));
			}
			remaining -= (ssize_t)cl.width;
			screen_x = end;
			i += cl.len;
		}
	}

	if (remaining < 0) {
		remaining = 0;
	}
	// Avoid writing the terminal's last column on the bottom row: that can
	// trigger autowrap/scroll and make the prompt flicker.
	term_output_repeat(&out, ' ', (size_t)remaining);

	if (pt->type == PT_INTERACTIVE) {
		prompt_move_screen_cursor(pt, &out);
		term_output_show_cursor(&out);
	}

	term_output_reset_color(&out);
	term_output_flush(&out);
}

int prompt_has_label(const Prompt* pt, const char* label)
{
	return u32string_equalu8(&pt->label, label);
}

int prompt_buf_to_u32string(const Prompt* pt, u32string* string)
{
	if (!pt || u32string_is_empty(&pt->buf) || !string) {
		return -1;
	}

	char* buf = u32string_into_u8(&pt->buf);

	if (buf[0] != U'"') {
		char* space = strchr(buf, ' ');

		if (space) {
			char tmp[512];
			size_t size = space - buf;
			strncpy(tmp, buf, size);

			tmp[size] = '\0';

			*string = u32string_from(tmp);
		}

		else {
			*string = u32string_from(buf);
		}

		free(buf);
		return 0;
	}

	else {
		char tmp[512];
		int valid = parse_quoted(buf, tmp, sizeof(tmp));

		if (!valid) {
			free(buf);
			return -1;
		}

		if (strlen(tmp) == 0) {
			free(buf);
			return -2;
		}

		*string = u32string_from(tmp);

		free(buf);
		return 0;
	}
}

int prompt_buf_to_u8string(const Prompt* pt, char** string)
{
	if (!pt || u32string_is_empty(&pt->buf) || !string) {
		return -1;
	}

	char* buf = u32string_into_u8(&pt->buf);

	if (buf[0] != '"') {
		char* space = strchr(buf, ' ');

		if (space) {
			size_t size = space - buf;
			*string = malloc(size + 1);

			if (!(*string)) {
				free(buf);
				return -1;
			}

			memcpy(*string, buf, size * sizeof(char));

			(*string)[size] = '\0';
		}

		else {
			size_t size = u32string_size(&pt->buf);
			*string = malloc(size + 1);

			if (!(*string)) {
				free(buf);
				return -1;
			}

			memcpy(*string, buf, size * sizeof(char));

			(*string)[size] = '\0';
		}

		free(buf);
		return 0;
	}

	else {
		char tmp[512];
		int valid = parse_quoted(buf, tmp, sizeof(tmp));

		if (!valid) {
			free(buf);
			return -1;
		}

		if (strlen(tmp) == 0) {
			free(buf);
			return -2;
		}

		*string = strdup(tmp);

		free(buf);
		return 0;
	}
}

void prompt_cursor_update(Prompt* pt)
{
	size_t text_cols = pt->tsize.cols;
	size_t cursor_x = prompt_cursor_screen_x(pt);

	if (text_cols == 0) {
		pt->view.col_offset = 0;
		return;
	}

	if (cursor_x < pt->view.col_offset) {
		if (cursor_x < text_cols) {
			pt->view.col_offset = 0;
		}
		else {
			pt->view.col_offset = cursor_x;
		}
	}

	if (cursor_x >= pt->view.col_offset + text_cols) {
		pt->view.col_offset = cursor_x - text_cols + 1;
	}
}

static void prompt_cursor_move(Prompt* pt, Position pos)
{
	size_t buf_size = u32string_size(&pt->buf);

	if (pos.x > buf_size) {
		return;
	}

	pt->cursor.pos = pos;
	prompt_cursor_update(pt);
}

static void prompt_move_cursor_right(Prompt* pt)
{
	size_t size = u32string_size(&pt->buf);
	if (pt->cursor.pos.x >= size) {
		return;
	}

	prompt_cursor_move(
		pt,
		(Position){grapheme_next(&pt->buf, pt->cursor.pos.x),
				   pt->cursor.pos.y});
}

static void prompt_move_cursor_left(Prompt* pt)
{
	if (pt->cursor.pos.x == 0) {
		return;
	}

	prompt_cursor_move(
		pt,
		(Position){grapheme_prev(&pt->buf, pt->cursor.pos.x),
				   pt->cursor.pos.y});
}

static void prompt_move_beginning(Prompt* pt)
{
	pt->cursor.pos.x = 0;
	prompt_cursor_update(pt);
}

static void prompt_move_end(Prompt* pt)
{
	pt->cursor.pos.x = u32string_size(&pt->buf);
	prompt_cursor_update(pt);
}

static void prompt_insert_char(Prompt* pt, uint32_t c)
{
	u32string_insert(&pt->buf, c, pt->cursor.pos.x);

	pt->cursor.pos.x++;
	prompt_cursor_update(pt);
}

static void prompt_delete_char(Prompt* pt)
{
	if (pt->cursor.pos.x == 0) {
		return;
	}

	size_t start = grapheme_prev(&pt->buf, pt->cursor.pos.x);
	u32string_remove_range(&pt->buf, start, pt->cursor.pos.x);

	pt->cursor.pos.x = start;
	prompt_cursor_update(pt);
}

static void prompt_del_from_cursor_left(Prompt* pt)
{
	if (pt->cursor.pos.x == 0) {
		return;
	}

	u32string_remove_range(&pt->buf, 0, pt->cursor.pos.x);

	pt->cursor.pos.x = 0;
	prompt_cursor_update(pt);
}

static void prompt_del_from_cursor_right(Prompt* pt)
{
	size_t size = u32string_size(&pt->buf);

	if (pt->cursor.pos.x == size) {
		return;
	}

	u32string_remove_range(&pt->buf, pt->cursor.pos.x, size);

	pt->cursor.pos.x = size;
	prompt_cursor_update(pt);
}

void prompt_handle_normal_input(
	Prompt* pt,
	const struct normal_key* key,
	const struct normal_key* keybinds)
{
	uint32_t content = key->content;
	uint32_t modifiers = key->modifiers;

	if (content == ARROW_RIGHT && modifiers == 0) {
		prompt_move_cursor_right(pt);
	}

	else if (content == ARROW_LEFT && modifiers == 0) {
		prompt_move_cursor_left(pt);
	}

	else if (content == 127 || content == '\b') {
		prompt_delete_char(pt);
	}

	else if (normal_key_equal(key, &keybinds[ACTION_MOVE_START_LINE]))
	{
		prompt_move_beginning(pt);
	}

	else if (normal_key_equal(key, &keybinds[ACTION_MOVE_END_LINE])) {
		prompt_move_end(pt);
	}

	else if (normal_key_equal(
				 key, &keybinds[ACTION_DEL_FROM_CURSOR_LEFT]))
	{
		prompt_del_from_cursor_left(pt);
	}

	else if (normal_key_equal(
				 key, &keybinds[ACTION_DEL_FROM_CURSOR_RIGHT]))
	{
		prompt_del_from_cursor_right(pt);
	}

	else if (u32_is_printable(content) && modifiers == 0) {
		prompt_insert_char(pt, content);
	}

	cursor_clamp(&pt->cursor, u32string_size(&pt->buf), 1);
	cursor_snap_to_grapheme(&pt->cursor, &pt->buf);
}
