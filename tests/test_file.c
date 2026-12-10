#define _POSIX_C_SOURCE 200809L
#define _XOPEN_SOURCE 700

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <signal.h>
#include <sys/resource.h>
#include <sys/stat.h>

#ifdef __linux__
#include <sys/xattr.h>
#endif

#ifdef __FreeBSD__
#include <sys/types.h>
#include <sys/extattr.h>
#endif

#include "file/file.h"
#include "util/files.h"
#include "test.h"

static int
write_bytes(const char* path, const char* data, size_t size)
{
	FILE* stream = fopen(path, "wb");

	if (!stream) {
		return -1;
	}

	int failed = fwrite(data, 1, size, stream) != size;

	if (fclose(stream) != 0) {
		failed = 1;
	}

	return failed ? -1 : 0;
}

static int file_contains(const char* path, const char* expected)
{
	FILE* stream = fopen(path, "rb");

	if (!stream) {
		return 0;
	}

	char actual[256];
	size_t size = fread(actual, 1, sizeof(actual) - 1, stream);
	int failed = ferror(stream);

	if (fclose(stream) != 0) {
		failed = 1;
	}

	actual[size] = '\0';

	return !failed && strcmp(actual, expected) == 0;
}

static int line_equals(File* file, size_t y, const char* expected)
{
	u32string* line = file_get_line_text(file, y);
	if (!line) {
		return 0;
	}

	char* actual = u32string_into_u8(line);
	if (!actual) {
		return 0;
	}

	int equal = strcmp(actual, expected) == 0;
	free(actual);
	return equal;
}

static int test_file_size_overflow(void)
{
	Result result;
	result_init(&result);
	size_t large_size = SIZE_MAX / sizeof(uint32_t) + 1;

	File file = {0};
	file_init(&file);
	Line empty = line_new();
	file_push(&file, &empty);
	file.tab_size = SIZE_MAX;
	file.use_spaces = 1;
	CHECK(
		file_indent_a_line(&file, 0, &result) == EIE_NOT_FATAL_ERROR);
	CHECK(result.type == ERROR_FILE_TOO_LARGE);
	CHECK(u32string_size(file_get_line_text(&file, 0)) == 0);
	result_ok(&result);
	file_free(&file);

	file = (File){0};
	file_init(&file);
	Line first = line_new();
	Line second = line_new();
	file_push(&file, &first);
	file_push(&file, &second);
	Line* first_line = vector_get(&file.lines, 0);
	first_line->text.text.size = large_size;
	CHECK(file_merge_lines(&file, 1, &result) == EIE_NOT_FATAL_ERROR);
	CHECK(result.type == ERROR_FILE_TOO_LARGE);
	first_line->text.text.size = 0;
	result_ok(&result);
	file_free(&file);

	file = (File){0};
	file_init(&file);
	first = line_new();
	second = line_new();
	file_push(&file, &first);
	file_push(&file, &second);
	first_line = vector_get(&file.lines, 0);
	Line* last_line = vector_get(&file.lines, 1);
	first_line->text.text.size = large_size;
	last_line->text.text.size = large_size;
	Selection selection = {0};
	selection_start(&selection, (Position){large_size, 0});
	selection_update(&selection, POS_ZERO);
	selection.end.y = 1;
	CHECK(
		file_delete_selection(&file, &selection, &result) ==
		EIE_NOT_FATAL_ERROR);
	CHECK(result.type == ERROR_FILE_TOO_LARGE);
	first_line->text.text.size = 0;
	last_line->text.text.size = 0;
	result_ok(&result);
	file_free(&file);

	file = (File){0};
	file_init(&file);
	first = line_new();
	file_push(&file, &first);
	first_line = vector_get(&file.lines, 0);
	first_line->text.text.size = large_size;
	Clipboard clipboard = clipboard_new();
	u32string_appendu8(&clipboard.text, "keep");
	Selection copy_selection = {0};
	selection_start(&copy_selection, POS_ZERO);
	selection_update(&copy_selection, (Position){large_size, 0});
	CHECK(
		file_copy_selection(
			&file, &clipboard, &copy_selection, &result) ==
		EIE_NOT_FATAL_ERROR);
	CHECK(result.type == ERROR_FILE_TOO_LARGE);
	char* clipboard_text = u32string_into_u8(&clipboard.text);
	CHECK(
		clipboard_text != NULL &&
		strcmp(clipboard_text, "keep") == 0);
	free(clipboard_text);
	first_line->text.text.size = 0;
	clipboard_free(&clipboard);
	result_free(&result);
	file_free(&file);
	return 0;
}

static int directory_has_prefix(const char* path, const char* prefix)
{
	DIR* directory = opendir(path);

	if (!directory) {
		return -1;
	}

	size_t prefix_size = strlen(prefix);
	int found = 0;
	struct dirent* entry;

	while ((entry = readdir(directory)) != NULL) {
		if (strncmp(entry->d_name, prefix, prefix_size) == 0) {
			found = 1;
			break;
		}
	}

	closedir(directory);

	return found;
}

static int test_file_save_safety(void)
{
	char directory[] = "/tmp/nytor-save-XXXXXX";
	CHECK(mkdtemp(directory) != NULL);

	Result result;
	result_init(&result);

	char mode_path[256];
	CHECK(
		snprintf(
			mode_path, sizeof(mode_path), "%s/mode.txt", directory) >
		0);

	// Existing permissions are preserved across the rename.
	CHECK(write_bytes(mode_path, "old", 3) == 0);
	CHECK(chmod(mode_path, 0600) == 0);

#ifdef __linux__
	// Extended attributes must survive the atomic save. Some
	// filesystems do not support them; the check is skipped there.
	int xattr_supported =
		setxattr(mode_path, "user.nytor_test", "value", 5, 0) == 0;
#endif

#ifdef __FreeBSD__
	// The user namespace is the portable one on FreeBSD; the
	// system namespace may require privileges.
	int xattr_supported = extattr_set_file(
							  mode_path,
							  EXTATTR_NAMESPACE_USER,
							  "nytor_test",
							  "value",
							  5) == 5;
#endif

	FileOptions options = {
		.path = mode_path, .tab_size = 4, .use_spaces = 1};

	File file = {0};
	CHECK(file_open(&file, &options, &result) == EIE_OK);
	CHECK(file_insert_char(&file, (Position){0, 0}, U'X') == EIE_OK);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(file_contains(mode_path, "Xold"));

	struct stat st;
	CHECK(stat(mode_path, &st) == 0);
	CHECK((st.st_mode & 0777) == 0600);

#ifdef __linux__
	if (xattr_supported) {
		char xattr[16];
		ssize_t xattr_size = getxattr(
			mode_path, "user.nytor_test", xattr, sizeof(xattr));
		CHECK(xattr_size == 5);
		CHECK(memcmp(xattr, "value", 5) == 0);
	}
#endif

#ifdef __FreeBSD__
	if (xattr_supported) {
		char xattr[16];
		ssize_t xattr_size = extattr_get_file(
			mode_path,
			EXTATTR_NAMESPACE_USER,
			"nytor_test",
			xattr,
			sizeof(xattr));
		CHECK(xattr_size == 5);
		CHECK(memcmp(xattr, "value", 5) == 0);
	}
#endif

	file_free(&file);

	// A new file keeps the mode open(..., 0644) would produce.
	char new_path[256];
	CHECK(
		snprintf(
			new_path, sizeof(new_path), "%s/new.txt", directory) > 0);

	mode_t mask = umask(0);
	umask(mask);

	options.path = new_path;

	File new_file = {0};
	CHECK(file_open(&new_file, &options, &result) == EIE_OK);
	CHECK(
		file_insert_char(&new_file, (Position){0, 0}, U'A') ==
		EIE_OK);
	CHECK(file_save(&new_file, &result) == EIE_OK);
	CHECK(stat(new_path, &st) == 0);
	CHECK((st.st_mode & 0777) == (0644 & ~mask));
	file_free(&new_file);

	// Saving through a symlink still writes to its target.
	char real_path[256];
	char link_path[256];
	CHECK(
		snprintf(
			real_path, sizeof(real_path), "%s/real.txt", directory) >
		0);
	CHECK(
		snprintf(
			link_path, sizeof(link_path), "%s/link.txt", directory) >
		0);
	CHECK(write_bytes(real_path, "real", 4) == 0);
	CHECK(symlink(real_path, link_path) == 0);

	options.path = link_path;

	File link_file = {0};
	CHECK(file_open(&link_file, &options, &result) == EIE_OK);
	CHECK(
		file_insert_char(&link_file, (Position){0, 0}, U'Z') ==
		EIE_OK);
	CHECK(file_save(&link_file, &result) == EIE_OK);
	CHECK(lstat(link_path, &st) == 0 && S_ISLNK(st.st_mode));
	CHECK(file_contains(real_path, "Zreal"));
	file_free(&link_file);

	// The atomic rename intentionally breaks hard links.
	char hard_path[256];
	char hard_link[256];
	CHECK(
		snprintf(
			hard_path, sizeof(hard_path), "%s/hard.txt", directory) >
		0);
	CHECK(
		snprintf(
			hard_link,
			sizeof(hard_link),
			"%s/hard-link.txt",
			directory) > 0);
	CHECK(write_bytes(hard_path, "base", 4) == 0);
	CHECK(link(hard_path, hard_link) == 0);

	options.path = hard_path;

	File hard_file = {0};
	CHECK(file_open(&hard_file, &options, &result) == EIE_OK);
	CHECK(
		file_insert_char(&hard_file, (Position){0, 0}, U'Y') ==
		EIE_OK);
	CHECK(file_save(&hard_file, &result) == EIE_OK);
	CHECK(file_contains(hard_path, "Ybase"));
	CHECK(file_contains(hard_link, "base"));
	file_free(&hard_file);

	// A failed write leaves the original file intact and no
	// temporary file behind.
	char fail_path[256];
	CHECK(
		snprintf(
			fail_path, sizeof(fail_path), "%s/fail.txt", directory) >
		0);
	CHECK(write_bytes(fail_path, "original", 8) == 0);

	options.path = fail_path;

	File fail_file = {0};
	CHECK(file_open(&fail_file, &options, &result) == EIE_OK);
	CHECK(
		file_insert_char(&fail_file, (Position){8, 0}, U'X') ==
		EIE_OK);

	struct rlimit previous_limit;
	CHECK(getrlimit(RLIMIT_FSIZE, &previous_limit) == 0);

	struct rlimit limited = previous_limit;
	limited.rlim_cur = 4;

	struct sigaction previous_action;
	struct sigaction ignore_action;
	memset(&ignore_action, 0, sizeof(ignore_action));
	ignore_action.sa_handler = SIG_IGN;
	sigemptyset(&ignore_action.sa_mask);

	int action_saved =
		sigaction(SIGXFSZ, NULL, &previous_action) == 0;
	int action_set =
		action_saved && sigaction(SIGXFSZ, &ignore_action, NULL) == 0;
	int limit_set = setrlimit(RLIMIT_FSIZE, &limited) == 0;

	int save_ret = EIE_OK;

	if (limit_set && action_set) {
		save_ret = file_save(&fail_file, &result);
	}

	int restore_limit = setrlimit(RLIMIT_FSIZE, &previous_limit) == 0;

	if (action_set) {
		sigaction(SIGXFSZ, &previous_action, NULL);
	}

	CHECK(restore_limit);
	CHECK(action_set);
	CHECK(limit_set);
	CHECK(save_ret == EIE_NOT_FATAL_ERROR);
	CHECK(result.type == ERROR_SYS_WRITE);
	CHECK(fail_file.dirty);
	CHECK(file_contains(fail_path, "original"));
	CHECK(directory_has_prefix(directory, ".nytor-") == 0);
	file_free(&fail_file);
	result_free(&result);

	// A directory is never replaced by a regular file.
	char dir_target[256];
	CHECK(
		snprintf(
			dir_target, sizeof(dir_target), "%s/subdir", directory) >
		0);
	CHECK(mkdir(dir_target, 0700) == 0);

	File dir_file = {0};
	file_init(&dir_file);
	Line line = line_new();
	file_push(&dir_file, &line);
	dir_file.absolute = strdup(dir_target);
	CHECK(dir_file.absolute != NULL);
	dir_file.dirty = 1;

	CHECK(file_save(&dir_file, &result) < 0);
	CHECK(stat(dir_target, &st) == 0 && S_ISDIR(st.st_mode));
	file_free(&dir_file);
	result_free(&result);
	CHECK(rmdir(dir_target) == 0);

	// When the directory is not writable, the in-place fallback
	// still saves the file.
	char read_only_dir[256];
	char read_only_path[256];
	CHECK(
		snprintf(
			read_only_dir,
			sizeof(read_only_dir),
			"%s/readonly",
			directory) > 0);
	CHECK(
		snprintf(
			read_only_path,
			sizeof(read_only_path),
			"%s/data.txt",
			read_only_dir) > 0);
	CHECK(mkdir(read_only_dir, 0700) == 0);
	CHECK(write_bytes(read_only_path, "before", 6) == 0);
	CHECK(chmod(read_only_dir, 0500) == 0);

	options.path = read_only_path;

	File read_only_file = {0};
	CHECK(file_open(&read_only_file, &options, &result) == EIE_OK);
	CHECK(
		file_insert_char(&read_only_file, (Position){0, 0}, U'R') ==
		EIE_OK);

	int read_only_ret = file_save(&read_only_file, &result);
	CHECK(chmod(read_only_dir, 0700) == 0);
	CHECK(read_only_ret == EIE_OK);
	CHECK(file_contains(read_only_path, "Rbefore"));
	file_free(&read_only_file);
	result_free(&result);

	// A target longer than the project's path limit still saves
	// through the in-place fallback instead of being rejected.
	// The filesystem must allow a path longer than the artificial
	// temporary-name budget, otherwise the fallback cannot succeed.
	long path_limit = pathconf(directory, _PC_PATH_MAX);

	if (path_limit > PATH_MAX_LENGTH + 64) {
		char long_path[2048];
		int long_size =
			snprintf(long_path, sizeof(long_path), "%s", directory);
		CHECK(long_size > 0);

		size_t long_dir_ends[6];
		size_t long_dirs = 0;

		for (int i = 0; i < 6; i++) {
			char component[191];
			memset(component, 'a' + i, sizeof(component) - 1);
			component[sizeof(component) - 1] = '\0';

			int written = snprintf(
				long_path + long_size,
				sizeof(long_path) - (size_t)long_size,
				"/%s",
				component);
			CHECK(written > 0);
			long_size += written;

			CHECK(mkdir(long_path, 0700) == 0);
			long_dir_ends[long_dirs++] = (size_t)long_size;
		}

		int written = snprintf(
			long_path + long_size,
			sizeof(long_path) - (size_t)long_size,
			"/long.txt");
		CHECK(written > 0);
		long_size += written;

		CHECK((size_t)long_size > PATH_MAX_LENGTH + 32);

		File long_file = {0};
		file_init(&long_file);
		Line long_line = line_new();
		file_push(&long_file, &long_line);
		long_file.absolute = strdup(long_path);
		CHECK(long_file.absolute != NULL);
		long_file.dirty = 1;

		CHECK(file_save(&long_file, &result) == EIE_OK);
		CHECK(file_contains(long_path, ""));
		CHECK(stat(long_path, &st) == 0);
		file_free(&long_file);
		result_free(&result);

		CHECK(unlink(long_path) == 0);

		while (long_dirs > 0) {
			long_path[long_dir_ends[--long_dirs]] = '\0';
			CHECK(rmdir(long_path) == 0);
		}
	}

	CHECK(unlink(mode_path) == 0);
	CHECK(unlink(new_path) == 0);
	CHECK(unlink(link_path) == 0);
	CHECK(unlink(real_path) == 0);
	CHECK(unlink(hard_path) == 0);
	CHECK(unlink(hard_link) == 0);
	CHECK(unlink(fail_path) == 0);
	CHECK(unlink(read_only_path) == 0);
	CHECK(rmdir(read_only_dir) == 0);
	CHECK(rmdir(directory) == 0);

	return 0;
}

static int test_file_zero_length_edits(void)
{
	Result result;
	result_init(&result);

	// Unindenting a line that contains only one indentation unit
	// leaves an empty line; no zero-sized buffer should be touched.
	File file = {0};
	file_init(&file);
	Line line = line_new();
	u32string_appendu8(&line.text, "\t");
	file_push(&file, &line);
	file.use_spaces = 0;
	file.tab_size = 4;
	CHECK(file_unindent_a_line(&file, 0, &result) == EIE_OK);
	CHECK(u32string_size(file_get_line_text(&file, 0)) == 0);
	result_ok(&result);
	file_free(&file);

	// The same applies to spaces when the line is exactly one tab wide.
	file = (File){0};
	file_init(&file);
	line = line_new();
	u32string_appendu8(&line.text, "    ");
	file_push(&file, &line);
	file.use_spaces = 1;
	file.tab_size = 4;
	CHECK(file_unindent_a_line(&file, 0, &result) == EIE_OK);
	CHECK(u32string_size(file_get_line_text(&file, 0)) == 0);
	result_ok(&result);
	file_free(&file);

	// A zero-width tab leaves an empty line untouched when indenting.
	file = (File){0};
	file_init(&file);
	line = line_new();
	file_push(&file, &line);
	file.use_spaces = 1;
	file.tab_size = 0;
	CHECK(file_indent_a_line(&file, 0, &result) == EIE_OK);
	CHECK(u32string_size(file_get_line_text(&file, 0)) == 0);
	result_ok(&result);
	file_free(&file);

	// Merging two empty lines produces an empty line.
	file = (File){0};
	file_init(&file);
	line = line_new();
	file_push(&file, &line);
	line = line_new();
	file_push(&file, &line);
	CHECK(file_merge_lines(&file, 1, &result) == EIE_OK);
	CHECK(file_num_lines(&file) == 1);
	CHECK(u32string_size(file_get_line_text(&file, 0)) == 0);
	result_ok(&result);
	file_free(&file);

	// Deleting every character of a line keeps the line, now empty.
	file = (File){0};
	file_init(&file);
	line = line_new();
	u32string_appendu8(&line.text, "abc");
	file_push(&file, &line);
	Selection selection = {0};
	selection_start(&selection, (Position){0, 0});
	selection_update(&selection, (Position){3, 0});
	CHECK(
		file_delete_selection(&file, &selection, &result) == EIE_OK);
	CHECK(file_num_lines(&file) == 1);
	CHECK(u32string_size(file_get_line_text(&file, 0)) == 0);
	result_ok(&result);
	file_free(&file);

	// Joining two empty lines through a multiline selection also
	// results in a single empty line.
	file = (File){0};
	file_init(&file);
	line = line_new();
	file_push(&file, &line);
	line = line_new();
	file_push(&file, &line);
	selection = (Selection){0};
	selection_start(&selection, (Position){0, 0});
	selection_update(&selection, (Position){0, 1});
	CHECK(
		file_delete_selection(&file, &selection, &result) == EIE_OK);
	CHECK(file_num_lines(&file) == 1);
	CHECK(u32string_size(file_get_line_text(&file, 0)) == 0);
	result_ok(&result);
	file_free(&file);

	// An empty selection is a no-op and leaves the clipboard intact.
	file = (File){0};
	file_init(&file);
	line = line_new();
	u32string_appendu8(&line.text, "abc");
	file_push(&file, &line);
	Clipboard clipboard = clipboard_new();
	u32string_appendu8(&clipboard.text, "keep");
	selection = (Selection){0};
	selection_start(&selection, POS_ZERO);
	CHECK(
		file_copy_selection(&file, &clipboard, &selection, &result) ==
		EIE_NOT_AN_ERROR);
	char* clipboard_text = u32string_into_u8(&clipboard.text);
	CHECK(
		clipboard_text != NULL &&
		strcmp(clipboard_text, "keep") == 0);
	free(clipboard_text);
	clipboard_free(&clipboard);
	result_ok(&result);
	file_free(&file);

	result_free(&result);

	return 0;
}

static int test_file_comment_operations(void)
{
	File file = {0};
	file_init(&file);
	file.use_spaces = 1;
	file.tab_size = 4;

	Line line = line_new();
	u32string_appendu8(&line.text, "    alpha");
	file_push(&file, &line);
	line = line_new();
	u32string_appendu8(&line.text, "");
	file_push(&file, &line);
	line = line_new();
	u32string_appendu8(&line.text, "    beta");
	file_push(&file, &line);

	const char* comment_fmt = "//";

	// Comment line validates bounds.
	CHECK(
		file_comment_line(&file, 99, comment_fmt, NULL) ==
		EIE_NOT_FATAL_ERROR);
	CHECK(line_equals(&file, 0, "    alpha"));

	// Comment/uncomment a single indented line.
	ssize_t move_cursor = 0;
	CHECK(
		file_comment_line(&file, 0, comment_fmt, &move_cursor) ==
		EIE_OK);
	CHECK(move_cursor == 3);
	CHECK(line_equals(&file, 0, "    // alpha"));

	CHECK(
		file_comment_line(&file, 0, comment_fmt, &move_cursor) ==
		EIE_OK);
	CHECK(move_cursor == -3);
	CHECK(line_equals(&file, 0, "    alpha"));

	// Selection comment uses the smallest indent and skips no lines.
	Selection sel = {0};
	selection_start(&sel, (Position){0, 0});
	selection_update(&sel, (Position){0, 2});
	CHECK(
		file_comment_selection(
			&file, &sel, comment_fmt, 0, &move_cursor) == EIE_OK);
	CHECK(move_cursor == 3);
	CHECK(line_equals(&file, 0, "    // alpha"));
	CHECK(line_equals(&file, 1, "// "));
	CHECK(line_equals(&file, 2, "    // beta"));

	// Uncommenting the same selection restores the original text.
	CHECK(
		file_comment_selection(
			&file, &sel, comment_fmt, 0, &move_cursor) == EIE_OK);
	CHECK(move_cursor == -3);
	CHECK(line_equals(&file, 0, "    alpha"));
	CHECK(line_equals(&file, 1, ""));
	CHECK(line_equals(&file, 2, "    beta"));

	// A selection that is only an empty line should not read out of
	// bounds when the comment marker is absent.
	Selection empty_sel = {0};
	selection_start(&empty_sel, (Position){0, 1});
	selection_update(&empty_sel, (Position){0, 1});
	CHECK(
		file_comment_selection(
			&file, &empty_sel, comment_fmt, 1, &move_cursor) ==
		EIE_OK);
	CHECK(line_equals(&file, 1, "// "));

	CHECK(
		file_comment_selection(
			&file, &empty_sel, comment_fmt, 1, &move_cursor) ==
		EIE_OK);
	CHECK(line_equals(&file, 1, ""));

	// Invalid selections are rejected without touching the file.
	Selection bad_sel = {0};
	bad_sel.active = 1;
	bad_sel.start = (Position){0, 0};
	bad_sel.end = (Position){0, 99};
	CHECK(
		file_comment_selection(
			&file, &bad_sel, comment_fmt, 0, NULL) ==
		EIE_NOT_FATAL_ERROR);
	CHECK(line_equals(&file, 0, "    alpha"));

	// Mixed tabs/spaces: visual indent is used to pick the insertion point,
	// but insertion respects tab boundaries (indent both space and tab).
	file_free(&file);
	file_init(&file);
	file.use_spaces = 1;
	file.tab_size = 4;
	line = line_new();
	u32string_appendu8(&line.text, "    alpha");
	file_push(&file, &line);
	line = line_new();
	u32string_appendu8(&line.text, "\t\tbeta");
	file_push(&file, &line);
	line = line_new();
	u32string_appendu8(&line.text, "\t    gamma");
	file_push(&file, &line);

	sel = (Selection){0};
	selection_start(&sel, (Position){0, 0});
	selection_update(&sel, (Position){0, 2});
	CHECK(
		file_comment_selection(
			&file, &sel, comment_fmt, 0, &move_cursor) == EIE_OK);
	CHECK(move_cursor == 3);
	CHECK(line_equals(&file, 0, "    // alpha"));
	CHECK(line_equals(&file, 1, "\t// \tbeta"));
	CHECK(line_equals(&file, 2, "\t//     gamma"));

	CHECK(
		file_comment_selection(
			&file, &sel, comment_fmt, 0, &move_cursor) == EIE_OK);
	CHECK(move_cursor == -3);
	CHECK(line_equals(&file, 0, "    alpha"));
	CHECK(line_equals(&file, 1, "\t\tbeta"));
	CHECK(line_equals(&file, 2, "\t    gamma"));

	CHECK(
		file_comment_selection(NULL, &sel, comment_fmt, 0, NULL) ==
		EIE_FATAL_ERROR);

	file_free(&file);

	return 0;
}

static int test_file_newline_bounds(void)
{
	Result result;
	result_init(&result);

	File file = {0};
	file_init(&file);
	Line line = line_new();
	u32string_appendu8(&line.text, "abc");
	file_push(&file, &line);

	// A line index outside the file must not be read.
	CHECK(
		file_insert_newline(&file, (Position){0, 1}, &result) ==
		EIE_NOT_FATAL_ERROR);
	CHECK(result.type == ERROR_INDEX_OUT_OF_BOUNDS);
	CHECK(file_num_lines(&file) == 1);
	CHECK(line_equals(&file, 0, "abc"));

	// A column past the end of the line must not underflow.
	result_ok(&result);
	CHECK(
		file_insert_newline(&file, (Position){4, 0}, &result) ==
		EIE_NOT_FATAL_ERROR);
	CHECK(result.type == ERROR_INDEX_OUT_OF_BOUNDS);
	CHECK(file_num_lines(&file) == 1);
	CHECK(line_equals(&file, 0, "abc"));

	// A null file is rejected before it is dereferenced.
	result_ok(&result);
	CHECK(
		file_insert_newline(NULL, POS_ZERO, &result) ==
		EIE_FATAL_ERROR);
	CHECK(result.type == ERROR_NULL_POINTER);

	// The end of the line remains a valid insertion point.
	result_ok(&result);
	CHECK(
		file_insert_newline(&file, (Position){3, 0}, &result) ==
		EIE_OK);
	CHECK(result.type == ERROR_OK);
	CHECK(file_num_lines(&file) == 2);
	CHECK(line_equals(&file, 0, "abc"));
	CHECK(line_equals(&file, 1, ""));

	result_free(&result);
	file_free(&file);

	return 0;
}

int test_file_io(void)
{
	char directory[] = "/tmp/nytor-tests-XXXXXX";
	CHECK(mkdtemp(directory) != NULL);

	char existing_path[256];
	char empty_path[256];
	char missing_path[256];
	char invalid_path[256];
	CHECK(
		snprintf(
			existing_path,
			sizeof(existing_path),
			"%s/existing.txt",
			directory) > 0);
	CHECK(
		snprintf(
			empty_path,
			sizeof(empty_path),
			"%s/empty.txt",
			directory) > 0);
	CHECK(
		snprintf(
			missing_path,
			sizeof(missing_path),
			"%s/missing.txt",
			directory) > 0);
	CHECK(
		snprintf(
			invalid_path,
			sizeof(invalid_path),
			"%s/invalid.txt",
			directory) > 0);

	char real_parent[256];
	char real_subdir[256];
	char symlink_path[256];
	char real_target[256];
	char lexical_target[256];
	char through_symlink[256];
	char missing_parent_path[256];
	CHECK(
		snprintf(
			real_parent, sizeof(real_parent), "%s/real", directory) >
		0);
	CHECK(
		snprintf(
			real_subdir, sizeof(real_subdir), "%s/sub", real_parent) >
		0);
	CHECK(
		snprintf(
			symlink_path,
			sizeof(symlink_path),
			"%s/link",
			directory) > 0);
	CHECK(
		snprintf(
			real_target,
			sizeof(real_target),
			"%s/name.txt",
			real_parent) > 0);
	CHECK(
		snprintf(
			lexical_target,
			sizeof(lexical_target),
			"%s/name.txt",
			directory) > 0);
	CHECK(
		snprintf(
			through_symlink,
			sizeof(through_symlink),
			"%s/../name.txt",
			symlink_path) > 0);
	CHECK(
		snprintf(
			missing_parent_path,
			sizeof(missing_parent_path),
			"%s/not-created/../new.txt",
			directory) > 0);
	CHECK(mkdir(real_parent, 0700) == 0);
	CHECK(mkdir(real_subdir, 0700) == 0);
	CHECK(write_bytes(real_target, "real", 4) == 0);
	CHECK(write_bytes(lexical_target, "lexical", 7) == 0);
	CHECK(symlink(real_subdir, symlink_path) == 0);

	FileName prepared_name = {0};
	CHECK(file_name_prepare(through_symlink, &prepared_name) == 0);
	char expected_absolute[PATH_MAX_LENGTH];
	CHECK(realpath(through_symlink, expected_absolute) != NULL);
	CHECK(strcmp(prepared_name.absolute, expected_absolute) == 0);
	char* previous_absolute = prepared_name.absolute;
	errno = 0;
	CHECK(file_name_prepare("", &prepared_name) < 0);
	CHECK(
		errno == EINVAL &&
		prepared_name.absolute == previous_absolute);
	CHECK(strcmp(prepared_name.absolute, expected_absolute) == 0);
	errno = 0;
	CHECK(file_name_prepare(missing_parent_path, &prepared_name) < 0);
	CHECK(
		errno == ENOENT &&
		prepared_name.absolute == previous_absolute);
	file_name_free(&prepared_name);

	CHECK(unlink(symlink_path) == 0);
	CHECK(unlink(real_target) == 0);
	CHECK(unlink(lexical_target) == 0);
	CHECK(rmdir(real_subdir) == 0);
	CHECK(rmdir(real_parent) == 0);

	const char initial[] = "alpha\n"
						   "\xce\xb2"
						   "eta";
	CHECK(
		write_bytes(existing_path, initial, sizeof(initial) - 1) ==
		0);
	CHECK(write_bytes(empty_path, "", 0) == 0);
	const char invalid_utf8[] = {(char)0xc3, '('};
	CHECK(
		write_bytes(
			invalid_path, invalid_utf8, sizeof(invalid_utf8)) == 0);

	FileOptions options = {
		.path = existing_path, .tab_size = 4, .use_spaces = 1};
	File file = {0};
	Result result;
	result_init(&result);

	CHECK(file_open(&file, &options, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_num_lines(&file) == 2);
	CHECK(line_equals(&file, 0, "alpha"));
	CHECK(line_equals(
		&file,
		1,
		"\xce\xb2"
		"eta"));


	// insert char
	CHECK(file_insert_char(&file, (Position){5, 0}, U'!') == EIE_OK);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_contains(
		existing_path,
		"alpha!\n"
		"\xce\xb2"
		"eta"));


	// save not dirty
	CHECK(file_save(&file, &result) == EIE_NOT_AN_ERROR);
	CHECK(result.type == ERROR_OK && result.reason == NULL);


	// delete char
	CHECK(file_delete_char(&file, (Position){6, 0}) == EIE_OK);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_contains(
		existing_path,
		"alpha\n"
		"\xce\xb2"
		"eta"));


	// insert newline at the end
	CHECK(
		file_insert_newline(&file, (Position){5, 0}, &result) ==
		EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_num_lines(&file) == 3);
	CHECK(file_contains(
		existing_path,
		"alpha\n"
		"\n"
		"\xce\xb2"
		"eta"));


	// merge
	CHECK(file_merge_lines(&file, 1, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_num_lines(&file) == 2);
	CHECK(file_contains(
		existing_path,
		"alpha\n"
		"\xce\xb2"
		"eta"));


	// insert newline in the middle
	CHECK(
		file_insert_newline(&file, (Position){2, 0}, &result) ==
		EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_num_lines(&file) == 3);
	CHECK(file_contains(
		existing_path,
		"al\n"
		"pha\n"
		"\xce\xb2"
		"eta"));


	// merge again
	CHECK(file_merge_lines(&file, 1, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_num_lines(&file) == 2);
	CHECK(file_contains(
		existing_path,
		"alpha\n"
		"\xce\xb2"
		"eta"));


	// merge at the beginning
	CHECK(file_merge_lines(&file, 0, &result) == EIE_NOT_FATAL_ERROR);
	CHECK(result.type == ERROR_INDEX_OUT_OF_BOUNDS);


	// merge at the end
	CHECK(file_merge_lines(&file, 2, &result) == EIE_NOT_FATAL_ERROR);
	CHECK(result.type == ERROR_INDEX_OUT_OF_BOUNDS);


	// move line down
	CHECK(file_move_line_down(&file, 0, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_num_lines(&file) == 2);
	CHECK(file_contains(
		existing_path,
		"\xce\xb2"
		"eta\n"
		"alpha"));


	// move line up
	CHECK(file_move_line_up(&file, 1, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_num_lines(&file) == 2);
	CHECK(file_contains(
		existing_path,
		"alpha\n"
		"\xce\xb2"
		"eta"));


	// try to move the first line up
	CHECK(file_move_line_up(&file, 0, &result) == EIE_NOT_AN_ERROR);
	CHECK(!file.dirty);
	CHECK(file_contains(
		existing_path,
		"alpha\n"
		"\xce\xb2"
		"eta"));

	// try to move the last line down
	CHECK(file_move_line_down(&file, 1, &result) == EIE_NOT_AN_ERROR);
	CHECK(!file.dirty);
	CHECK(file_contains(
		existing_path,
		"alpha\n"
		"\xce\xb2"
		"eta"));


	// indent a line using spaces
	CHECK(file_indent_a_line(&file, 0, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_num_lines(&file) == 2);
	CHECK(file_contains(
		existing_path,
		"    alpha\n"
		"\xce\xb2"
		"eta"));


	// unindent a line using spaces
	CHECK(file_unindent_a_line(&file, 0, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_num_lines(&file) == 2);
	CHECK(file_contains(
		existing_path,
		"alpha\n"
		"\xce\xb2"
		"eta"));


	// insert n > tab_size
	CHECK(file_insert_char(&file, (Position){0, 0}, U' ') == EIE_OK);
	CHECK(file_insert_char(&file, (Position){0, 0}, U' ') == EIE_OK);
	CHECK(file_insert_char(&file, (Position){0, 0}, U' ') == EIE_OK);
	CHECK(file_insert_char(&file, (Position){0, 0}, U' ') == EIE_OK);
	CHECK(file_insert_char(&file, (Position){0, 0}, U' ') == EIE_OK);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_contains(
		existing_path,
		"     alpha\n"
		"\xce\xb2"
		"eta"));


	// unindent a line using spaces
	CHECK(file_unindent_a_line(&file, 0, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_num_lines(&file) == 2);
	CHECK(file_contains(
		existing_path,
		" alpha\n"
		"\xce\xb2"
		"eta"));


	// unindent a line using spaces
	CHECK(file_unindent_a_line(&file, 0, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_num_lines(&file) == 2);
	CHECK(file_contains(
		existing_path,
		"alpha\n"
		"\xce\xb2"
		"eta"));


	file.use_spaces = 0;


	// indent a line tabs
	CHECK(file_indent_a_line(&file, 0, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_num_lines(&file) == 2);
	CHECK(file_contains(
		existing_path,
		"\talpha\n"
		"\xce\xb2"
		"eta"));


	// unindent a line tabs
	CHECK(file_unindent_a_line(&file, 0, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_num_lines(&file) == 2);
	CHECK(file_contains(
		existing_path,
		"alpha\n"
		"\xce\xb2"
		"eta"));


	Selection sel;
	selection_start(&sel, POS_ZERO);
	sel.start = (Position){5, 0};
	sel.end = (Position){0, 1};


	// indent a selection using tabs
	CHECK(file_indent_selection(&file, &sel, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_num_lines(&file) == 2);
	CHECK(file_contains(
		existing_path,
		"\talpha\n"
		"\t\xce\xb2"
		"eta"));

	CHECK(position_equal(&sel.end, &(Position){1, 1}));


	// unindent a selection using tabs
	CHECK(file_unindent_selection(&file, &sel, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_num_lines(&file) == 2);
	CHECK(file_contains(
		existing_path,
		"alpha\n"
		"\xce\xb2"
		"eta"));


	CHECK(position_equal(&sel.end, &(Position){0, 1}));


	file.use_spaces = 1;


	// indent a selection using spaces
	CHECK(file_indent_selection(&file, &sel, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_num_lines(&file) == 2);
	CHECK(file_contains(
		existing_path,
		"    alpha\n"
		"    \xce\xb2"
		"eta"));


	CHECK(position_equal(&sel.end, &(Position){4, 1}));


	// unindent a selection using spaces
	CHECK(file_unindent_selection(&file, &sel, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_num_lines(&file) == 2);
	CHECK(file_contains(
		existing_path,
		"alpha\n"
		"\xce\xb2"
		"eta"));

	CHECK(position_equal(&sel.end, &(Position){0, 1}));


	const char comment_fmt[] = "//";


	// comment a line
	CHECK(file_comment_line(&file, 0, comment_fmt, NULL) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_num_lines(&file) == 2);
	CHECK(file_contains(
		existing_path,
		"// alpha\n"
		"\xce\xb2"
		"eta"));


	// uncomment a line
	CHECK(file_comment_line(&file, 0, comment_fmt, NULL) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_num_lines(&file) == 2);
	CHECK(file_contains(
		existing_path,
		"alpha\n"
		"\xce\xb2"
		"eta"));


	// comment without space
	CHECK(file_insert_char(&file, (Position){0, 0}, U'/') == EIE_OK);
	CHECK(file_insert_char(&file, (Position){0, 0}, U'/') == EIE_OK);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_contains(
		existing_path,
		"//alpha\n"
		"\xce\xb2"
		"eta"));


	// uncomment a line
	CHECK(file_comment_line(&file, 0, comment_fmt, NULL) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_num_lines(&file) == 2);
	CHECK(file_contains(
		existing_path,
		"alpha\n"
		"\xce\xb2"
		"eta"));


	// comment a selection
	CHECK(
		file_comment_selection(&file, &sel, comment_fmt, 67, NULL) ==
		EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_num_lines(&file) == 2);
	CHECK(file_contains(
		existing_path,
		"// alpha\n"
		"// \xce\xb2"
		"eta"));


	CHECK(position_equal(&sel.start, &(Position){8, 0}));
	CHECK(position_equal(&sel.end, &(Position){3, 1}));


	// uncomment a selection
	CHECK(
		file_comment_selection(&file, &sel, comment_fmt, 67, NULL) ==
		EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_num_lines(&file) == 2);
	CHECK(file_contains(
		existing_path,
		"alpha\n"
		"\xce\xb2"
		"eta"));


	CHECK(position_equal(&sel.start, &(Position){5, 0}));
	CHECK(position_equal(&sel.end, &(Position){0, 1}));


	// one line already commented
	CHECK(file_insert_char(&file, (Position){0, 0}, U'/') == EIE_OK);
	CHECK(file_insert_char(&file, (Position){0, 0}, U'/') == EIE_OK);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_contains(
		existing_path,
		"//alpha\n"
		"\xce\xb2"
		"eta"));


	// comment a selection with one line already commented
	// this line will be commented anyway
	CHECK(
		file_comment_selection(&file, &sel, comment_fmt, 67, NULL) ==
		EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_num_lines(&file) == 2);
	CHECK(file_contains(
		existing_path,
		"// //alpha\n"
		"// \xce\xb2"
		"eta"));


	CHECK(position_equal(&sel.start, &(Position){8, 0}));
	CHECK(position_equal(&sel.end, &(Position){3, 1}));


	// comment a commented selection
	CHECK(
		file_comment_selection(&file, &sel, comment_fmt, 67, NULL) ==
		EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_num_lines(&file) == 2);
	CHECK(file_contains(
		existing_path,
		"//alpha\n"
		"\xce\xb2"
		"eta"));


	CHECK(position_equal(&sel.start, &(Position){5, 0}));
	CHECK(position_equal(&sel.end, &(Position){0, 1}));


	// uncomment a line
	CHECK(file_comment_line(&file, 0, comment_fmt, NULL) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_num_lines(&file) == 2);
	CHECK(file_contains(
		existing_path,
		"alpha\n"
		"\xce\xb2"
		"eta"));


	// select a line, without the next
	CHECK(file_select_line(&file, 0, &sel, 0) == EIE_OK);
	CHECK(position_equal(&sel.start, &(Position){0, 0}));
	CHECK(position_equal(&sel.end, &(Position){5, 0}));


	// select a line, with the next
	CHECK(file_select_line(&file, 0, &sel, 1) == EIE_OK);
	CHECK(position_equal(&sel.start, &(Position){0, 0}));
	CHECK(position_equal(&sel.end, &(Position){0, 1}));


	// select the last line, with the next
	CHECK(file_select_line(&file, 1, &sel, 1) == EIE_OK);
	CHECK(position_equal(&sel.start, &(Position){0, 1}));
	CHECK(position_equal(&sel.end, &(Position){4, 1}));


	// select the entire file
	CHECK(file_select_all_file(&file, &sel) == EIE_OK);
	CHECK(position_equal(&sel.start, &(Position){0, 0}));
	CHECK(position_equal(&sel.end, &(Position){4, 1}));


	// copy selection
	Clipboard cb = clipboard_new();

	CHECK(file_copy_selection(&file, &cb, &sel, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);

	char* cb_text = u32string_into_u8(&cb.text);
	CHECK(
		strcmp(
			cb_text,
			"alpha\n"
			"\xce\xb2"
			"eta") == 0);

	free(cb_text);


	// paste clipboard

	Cursor c;
	c.pos = (Position){2, 0};

	CHECK(file_paste_clipboard(&file, &cb, &c, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_contains(
		existing_path,
		"alalpha\n"
		"\xce\xb2"
		"etapha\n"
		"\xce\xb2"
		"eta"));

	cb_text = u32string_into_u8(&cb.text);
	CHECK(
		strcmp(
			cb_text,
			"alpha\n"
			"\xce\xb2"
			"eta") == 0);

	free(cb_text);

	clipboard_free(&cb);


	// delete selection
	sel.active = 1;
	sel.start = (Position){2, 0};
	sel.end = (Position){4, 1};

	CHECK(file_delete_selection(&file, &sel, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_save(&file, &result) == EIE_OK);
	CHECK(result.type == ERROR_OK && result.reason == NULL);
	CHECK(file_contains(
		existing_path,
		"alpha\n"
		"\xce\xb2"
		"eta"));


	CHECK(unlink(existing_path) == 0);
	CHECK(file_sync(&file, &result) < 0);
	CHECK(result.type == ERROR_FILE_DOES_NOT_EXIST);
	CHECK(line_equals(&file, 0, "alpha"));
	file_free(&file);

	options.path = empty_path;
	File empty_file = {0};
	CHECK(file_open(&empty_file, &options, &result) == EIE_OK);
	CHECK(file_num_lines(&empty_file) == 1);
	CHECK(line_equals(&empty_file, 0, ""));
	file_free(&empty_file);

	options.path = missing_path;
	File missing_file = {0};
	CHECK(file_open(&missing_file, &options, NULL) == EIE_OK);
	CHECK(missing_file.dirty);
	CHECK(access(missing_path, F_OK) < 0 && errno == ENOENT);
	CHECK(file_save(&missing_file, NULL) == EIE_OK);
	CHECK(access(missing_path, F_OK) == 0);
	file_free(&missing_file);

	options.path = invalid_path;
	File invalid_file = {0};
	CHECK(
		file_open(&invalid_file, &options, &result) ==
		EIE_FATAL_ERROR);
	CHECK(result.type == ERROR_INVALID_FILE);
	result_free(&result);

	CHECK(unlink(empty_path) == 0);
	CHECK(unlink(missing_path) == 0);
	CHECK(unlink(invalid_path) == 0);
	CHECK(rmdir(directory) == 0);

	CHECK(test_file_size_overflow() == 0);
	CHECK(test_file_save_safety() == 0);
	CHECK(test_file_zero_length_edits() == 0);
	CHECK(test_file_newline_bounds() == 0);
	CHECK(test_file_comment_operations() == 0);

	return 0;
}
