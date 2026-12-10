#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <assert.h>
#include <errno.h>
#include <sys/stat.h>

#ifdef __linux__
#include <sys/xattr.h>
#endif

#ifdef __FreeBSD__
#include <sys/extattr.h>
#endif

#include "file/file.h"
#include "terminal/input.h"
#include "util/files.h"
#include "util/unicode.h"

static void vector_line_destroy(void* ptr)
{
	Line* line = (Line*)ptr;
	line_free(line);
}

static int checked_size_add(size_t a, size_t b, size_t* out)
{
	if (a > SIZE_MAX - b) {
		errno = EOVERFLOW;
		return -1;
	}

	*out = a + b;
	return 0;
}

static int checked_u32_allocation_size(size_t count, size_t* bytes)
{
	if (count > SIZE_MAX / sizeof(uint32_t)) {
		errno = EOVERFLOW;
		return -1;
	}

	*bytes = count * sizeof(uint32_t);
	return 0;
}

void file_name_free(FileName* name)
{
	if (!name) {
		return;
	}

	free(name->filename);
	free(name->relative);
	free(name->absolute);
	name->filename = NULL;
	name->relative = NULL;
	name->absolute = NULL;
}

static int normalize_absolute_path(
	const char* path, char* absolute, size_t absolute_size)
{
	if (!path || path[0] == '\0' || path[strlen(path) - 1] == '/') {
		errno = EINVAL;
		return -1;
	}

	char cwd[PATH_MAX_LENGTH];
	char candidate[PATH_MAX_LENGTH];
	if (path[0] == '/') {
		int n = snprintf(candidate, sizeof(candidate), "%s", path);
		if (n < 0 || (size_t)n >= sizeof(candidate)) {
			errno = ENAMETOOLONG;
			return -1;
		}
	}
	else {
		if (!getcwd(cwd, sizeof(cwd))) {
			return -1;
		}

		int n = snprintf(
			candidate, sizeof(candidate), "%s/%s", cwd, path);
		if (n < 0 || (size_t)n >= sizeof(candidate)) {
			errno = ENAMETOOLONG;
			return -1;
		}
	}

	char resolved[PATH_MAX_LENGTH];
	if (realpath(candidate, resolved)) {
		size_t resolved_size = strlen(resolved);
		if (resolved_size + 1 > absolute_size) {
			errno = ENAMETOOLONG;
			return -1;
		}
		memcpy(absolute, resolved, resolved_size + 1);
		return 0;
	}

	// Resolve the longest existing prefix using the original component order.
	// This preserves symlink semantics for paths such as link/../new-file.
	char prefix[PATH_MAX_LENGTH];
	memcpy(prefix, candidate, strlen(candidate) + 1);
	char suffix[PATH_MAX_LENGTH] = {0};
	while (!realpath(prefix, resolved)) {
		char* slash = strrchr(prefix, '/');
		if (!slash) {
			// The filesystem root should always resolve; preserve errno if it
			// does not, since the path cannot be canonicalized safely.
			return -1;
		}

		const char* basename = slash + 1;
		size_t basename_size = strlen(basename);
		size_t suffix_size = strlen(suffix);
		if (basename_size + (suffix_size ? 1 : 0) + suffix_size + 1 >
			sizeof(suffix))
		{
			errno = ENAMETOOLONG;
			return -1;
		}

		char next_suffix[PATH_MAX_LENGTH];
		int n = snprintf(
			next_suffix,
			sizeof(next_suffix),
			"%s%s%s",
			basename,
			suffix_size ? "/" : "",
			suffix);
		if (n < 0 || (size_t)n >= sizeof(next_suffix)) {
			errno = ENAMETOOLONG;
			return -1;
		}
		memcpy(suffix, next_suffix, (size_t)n + 1);

		if (slash == prefix) {
			slash[1] = '\0';
		}
		else {
			*slash = '\0';
		}
	}

	size_t used = strlen(resolved);
	memcpy(absolute, resolved, used + 1);
	const char* part = suffix;
	while (*part) {
		while (*part == '/') {
			part++;
		}
		if (!*part) {
			break;
		}

		const char* end = part;
		while (*end && *end != '/') {
			end++;
		}
		size_t length = (size_t)(end - part);
		if (length == 1 && part[0] == '.') {
			part = end;
			continue;
		}
		if (length == 2 && part[0] == '.' && part[1] == '.') {
			// A parent traversal after an unresolved component cannot be
			// canonicalized without changing the path's filesystem semantics.
			errno = ENOENT;
			return -1;
		}

		size_t separator = used > 1 ? 1 : 0;
		if (used + separator + length + 1 > absolute_size) {
			errno = ENAMETOOLONG;
			return -1;
		}
		if (separator) {
			absolute[used++] = '/';
		}
		memcpy(absolute + used, part, length);
		used += length;
		absolute[used] = '\0';
		part = end;
	}
	return 0;
}

int file_name_prepare(const char* path, FileName* out)
{
	if (!out) {
		errno = EINVAL;
		return -1;
	}

	if (!path) {
		file_name_free(out);
		return 0;
	}
	if (path[0] == '\0') {
		errno = EINVAL;
		return -1;
	}

	char cwd[PATH_MAX_LENGTH];
	char absolute[PATH_MAX_LENGTH];
	char relative[PATH_MAX_LENGTH] = {0};

	if (normalize_absolute_path(path, absolute, sizeof(absolute)) < 0)
	{
		return -1;
	}

	if (path[0] == '/') {
		if (!getcwd(cwd, sizeof(cwd))) {
			return -1;
		}

		size_t common = 0;
		while (cwd[common] && absolute[common] &&
			   cwd[common] == absolute[common])
		{
			common++;
		}

		if (cwd[common] != '\0' ||
			(absolute[common] != '\0' && absolute[common] != '/'))
		{
			while (common > 0 && cwd[common - 1] != '/') {
				common--;
			}
		}

		size_t up = 0;
		if (cwd[common]) {
			up = 1;
			for (size_t i = common; cwd[i]; i++) {
				if (cwd[i] == '/') {
					up++;
				}
			}
		}

		size_t used = 0;
		while (up > 0) {
			if (used + 3 >= sizeof(relative)) {
				errno = ENAMETOOLONG;
				return -1;
			}
			memcpy(relative + used, "../", 3);
			used += 3;
			up--;
		}
		relative[used] = '\0';

		const char* rest = absolute + common;
		while (*rest == '/') {
			rest++;
		}

		if (*rest) {
			size_t rest_size = strlen(rest);
			if (used + rest_size + 1 > sizeof(relative)) {
				errno = ENAMETOOLONG;
				return -1;
			}
			memcpy(relative + used, rest, rest_size + 1);
		}
		else if (used > 0 && relative[used - 1] == '/') {
			relative[used - 1] = '\0';
		}
	}
	else {
		size_t path_size = strlen(path);
		if (path_size + 1 > sizeof(relative)) {
			errno = ENAMETOOLONG;
			return -1;
		}
		memcpy(relative, path, path_size + 1);
	}

	const char* filename = strrchr(path, '/');
	filename = filename ? filename + 1 : path;

	FileName prepared = {0};
	prepared.absolute = strdup(absolute);
	prepared.relative = strdup(relative);
	prepared.filename = strdup(filename);
	if (!prepared.absolute || !prepared.relative ||
		!prepared.filename)
	{
		file_name_free(&prepared);
		return -1;
	}

	file_name_free(out);
	*out = prepared;
	return 0;
}

void file_set_name_take(File* file, FileName* name)
{
	assert(file != NULL);
	assert(name != NULL);

	free(file->filename);
	free(file->relative);
	free(file->absolute);

	file->filename = name->filename;
	file->relative = name->relative;
	file->absolute = name->absolute;

	name->filename = NULL;
	name->relative = NULL;
	name->absolute = NULL;
}

int file_set_name(File* file, const char* path)
{
	if (!file) {
		errno = EINVAL;
		return -1;
	}

	FileName prepared = {0};
	if (file_name_prepare(path, &prepared) < 0) {
		return -1;
	}

	file_set_name_take(file, &prepared);
	return 0;
}

static void set_file_name_error(Result* result, const char* operation)
{
	int saved_errno = errno;
	char reason[512];

	snprintf(
		reason,
		sizeof(reason),
		"%s: %s",
		operation,
		strerror(saved_errno));
	result_set_error(
		result,
		saved_errno == ENOMEM ? ERROR_MALLOC : ERROR_INVALID_ARGUMENT,
		reason);
	errno = saved_errno;
}

void file_init(File* file)
{
	if (!file) {
		return;
	}

	file->filename = NULL;
	file->relative = NULL;
	file->absolute = NULL;
	file->dirty = 0;
	file->has_dirty_line = 0;
	file->tab_size = 0;
	file->use_spaces = 0;
	vector_init(&file->lines, sizeof(Line), vector_line_destroy);
}

void file_free(File* file)
{
	if (!file) {
		return;
	}

	free(file->filename);
	free(file->relative);
	free(file->absolute);
	file->filename = NULL;
	file->relative = NULL;
	file->absolute = NULL;

	vector_free(&file->lines);

	file->dirty = 0;
	file->has_dirty_line = 0;
	file->tab_size = 0;
	file->use_spaces = 0;
}

void file_set_line_dirty(File* file, size_t y)
{
	Line* line = vector_get(&file->lines, y);
	line->dirty = 1;
}

void file_set_all_lines_dirty(File* file)
{
	for (size_t i = 0; i < file->lines.size; i++) {
		Line* line = vector_get(&file->lines, i);
		line->dirty = 1;
	}
}

void file_set_has_dirty_line(File* file)
{
	file->has_dirty_line = 1;
}

u32string* file_get_line_text(File* file, size_t y)
{
	Line* line = vector_get(&file->lines, y);
	return &line->text;
}

const u32string* file_get_line_text_const(const File* file, size_t y)
{
	const Line* line = vector_get_const(&file->lines, y);
	return (const u32string*)&line->text;
}

Vector* file_get_line_tokens(File* file, size_t y)
{
	Line* line = vector_get(&file->lines, y);
	return &line->tokens;
}

Line* file_get_line(File* file, size_t y)
{
	return vector_get(&file->lines, y);
}


size_t file_num_lines(const File* file)
{
	return file->lines.size;
}

size_t file_size_line(const File* file, size_t y)
{
	const u32string* line = vector_get_const(&file->lines, y);

	if (!line) {
		return 0;
	}

	return u32string_size(line);
}

void file_push(File* file, Line* line)
{
	if (!file || !line) {
		return;
	}

	vector_push(&file->lines, line);
}

// attempts to read exactly n bytes
static ssize_t readn(int fd, void* vptr, size_t n)
{
	size_t nleft;
	ssize_t nread;
	char* ptr;

	ptr = vptr;
	nleft = n;

	while (nleft > 0) {
		if ((nread = read(fd, ptr, nleft)) < 0) {
			// interrupted by a signal, then reset
			if (errno == EINTR) {
				continue;
			}

			// error
			else {
				return -1;
			}
		}

		// EOF
		else if (nread == 0) {
			break;
		}

		nleft -= nread;
		ptr += nread;
	}

	return n - nleft;
}

// open and read a fd
static uint32_t* read_file(
	const char* path,
	ssize_t* size,
	Result* result,
	enum ErrorType* error_type)
{
	assert(path != NULL && "the path passed to read_file is NULL");
	assert(
		size != NULL &&
		"the size pointer passed to read_file is NULL");

	enum ErrorType ignored_error_type;

	if (!error_type) {
		error_type = &ignored_error_type;
	}

	*size = -1;
	*error_type = ERROR_OK;
	result_ok(result);

	int fd = open(path, O_RDONLY);

	if (fd < 0) {
		enum ErrorType type = (errno == ENOENT)
			? ERROR_FILE_DOES_NOT_EXIST
			: ERROR_FILE_HANDLE;

		char reason[512];

		snprintf(
			reason, sizeof(reason), "read_file: %s", strerror(errno));

		*error_type = type;
		result_set_error(result, type, reason);

		return NULL;
	}

	off_t file_size = lseek(fd, 0, SEEK_END);

	// file is likely not seekable
	if (file_size < 0) {
		int saved_errno = errno;
		close(fd);

		char reason[512];

		snprintf(
			reason,
			sizeof(reason),
			"read_file: %s",
			strerror(saved_errno));

		*error_type = ERROR_SYS_SEEK;
		result_set_error(result, ERROR_SYS_SEEK, reason);

		return NULL;
	}

	// file too large
	if ((uintmax_t)file_size > SIZE_MAX / sizeof(uint32_t)) {
		close(fd);

		*error_type = ERROR_FILE_TOO_LARGE;

		result_set_error(
			result,
			ERROR_FILE_TOO_LARGE,
			"read_file: file is too large to load");

		return NULL;
	}

	// empty file
	if (file_size == 0) {
		if (close(fd) < 0) {
			int saved_errno = errno;
			char reason[512];

			snprintf(
				reason,
				sizeof(reason),
				"read_file: %s",
				strerror(saved_errno));

			*error_type = ERROR_SYS_CLOSE;

			result_set_error(result, ERROR_SYS_CLOSE, reason);

			return NULL;
		}

		*size = 0;
		result_ok(result);

		return NULL;
	}

	if (lseek(fd, 0, SEEK_SET) < 0) {
		int saved_errno = errno;

		close(fd);

		char reason[512];

		snprintf(
			reason,
			sizeof(reason),
			"read_file: %s",
			strerror(saved_errno));

		*error_type = ERROR_SYS_SEEK;

		result_set_error(result, ERROR_SYS_SEEK, reason);

		return NULL;
	}

	char* bytes = malloc((size_t)file_size);

	if (!bytes) {
		close(fd);
		*error_type = ERROR_MALLOC;

		result_set_error(
			result, ERROR_MALLOC, "read_file: out of memory");

		return NULL;
	}

	ssize_t bytes_read = readn(fd, bytes, (size_t)file_size);

	int read_errno = errno;
	int close_status = close(fd);
	int close_errno = errno;

	if (bytes_read < 0) {
		free(bytes);
		char reason[512];

		snprintf(
			reason,
			sizeof(reason),
			"read_file: %s",
			strerror(read_errno));

		*error_type = ERROR_SYS_READ;

		result_set_error(result, ERROR_SYS_READ, reason);

		return NULL;
	}

	if (close_status < 0) {
		free(bytes);
		char reason[512];

		snprintf(
			reason,
			sizeof(reason),
			"read_file: %s",
			strerror(close_errno));

		*error_type = ERROR_SYS_CLOSE;

		result_set_error(result, ERROR_SYS_CLOSE, reason);

		return NULL;
	}

	if (bytes_read < file_size) {
		free(bytes);
		*error_type = ERROR_SYS_READ;

		result_set_error(
			result,
			ERROR_SYS_READ,
			"read_file: unexpected end of file while reading");

		return NULL;
	}

	uint32_t* data = malloc((size_t)file_size * sizeof(*data));

	if (!data) {
		free(bytes);
		*error_type = ERROR_MALLOC;

		result_set_error(
			result, ERROR_MALLOC, "read_file: out of memory");

		return NULL;
	}

	size_t byte_offset = 0;
	size_t codepoint_count = 0;

	while (byte_offset < (size_t)bytes_read) {
		uint32_t codepoint;

		int decoded_bytes = u32_decode(
			bytes + byte_offset,
			(size_t)bytes_read - byte_offset,
			&codepoint);

		if (decoded_bytes <= 0) {
			free(bytes);
			free(data);
			*error_type = ERROR_INVALID_FILE;

			result_set_error(
				result,
				ERROR_INVALID_FILE,
				"read_file: file contains invalid UTF-8");

			return NULL;
		}

		data[codepoint_count++] = codepoint;
		byte_offset += (size_t)decoded_bytes;
	}

	free(bytes);
	*size = (ssize_t)codepoint_count;

	// The empty file was handled before allocating, so there is always
	// at least one code point here. Keep the guard explicit: realloc with
	// a zero size may free the original allocation and return NULL.
	if (codepoint_count > 0) {
		uint32_t* resized_data =
			realloc(data, codepoint_count * sizeof(*data));

		if (resized_data) {
			data = resized_data;
		}
	}

	else {
		free(data);
		data = NULL;
	}

	result_ok(result);

	return data;
}

// creates the lines based on the '\n' present in the file
static void split_lines(File* file, const uint32_t* data, size_t size)
{
	size_t start = 0;

	while (start < size) {
		int crlf = 0;
		size_t end = start;

		for (;;) {
			if (end >= size) {
				break;
			}

			if (data[end] == '\n') {
				break;
			}

			if (data[end] == '\r' && end < size - 1 &&
				data[end + 1] == '\n')
			{
				crlf = 1;
				break;
			}

			end++;
		}

		u32string text = u32string_new();

		for (size_t i = start; i < end; i++) {
			u32string_push(&text, data[i]);
		}

		Line line = line_with_text(text);
		file_push(file, &line);

		start = end + 1;

		if (crlf) {
			start++;
		}
	}

	// a final newline terminates the last line and
	// leaves an empty line after
	// it. Keeping that line is necessary for
	// file_save() to write the newline
	// back (it writes separators between stored lines).
	if (size > 0 && data[size - 1] == '\n') {
		u32string text = u32string_new();
		Line line = line_with_text(text);

		file_push(file, &line);
	}

	if (size > 0) {
		file->has_dirty_line = 1;
	}
}

static void
file_create_empty(File* file, size_t tab_size, int use_spaces)
{
	file_init(file);
	file->filename = NULL;
	file->relative = NULL;
	file->absolute = NULL;
	file->dirty = 1;
	file->has_dirty_line = 0;
	file->tab_size = tab_size;
	file->use_spaces = use_spaces;

	Line line = line_new();
	line.dirty = 0;

	file_push(file, &line);
}


/// --- FILE_OPEN ---
int file_open(File* file, FileOptions* options, Result* result)
{
	if (!file || !options) {
		result_set_error(
			result,
			ERROR_INVALID_ARGUMENT,
			"file_open: file or options is NULL");

		return EIE_FATAL_ERROR;
	}

	result_ok(result);

	const char* path = options->path;
	size_t tab_size = options->tab_size;
	int use_spaces = options->use_spaces;

	if (!path) {
		file_create_empty(file, tab_size, use_spaces);
		return EIE_OK;
	}

	ssize_t size = -1;
	enum ErrorType read_error = ERROR_OK;

	uint32_t* data = read_file(path, &size, result, &read_error);

	if (!data) {
		if (read_error == ERROR_FILE_DOES_NOT_EXIST) {
			int fd = open(path, O_CREAT | O_EXCL | O_RDWR, 0644);

			if (fd < 0) {
				char reason[512];

				snprintf(
					reason,
					sizeof(reason),
					"file_open: %s",
					strerror(errno));

				result_set_error(
					result,
					(errno == ENOENT) ? ERROR_FILE_DOES_NOT_EXIST
									  : ERROR_FILE_HANDLE,
					reason);

				return EIE_FATAL_ERROR;
			}

			else {
				close(fd);
				unlink(path);
			}

			file_create_empty(file, tab_size, use_spaces);
			if (file_set_name(file, path) < 0) {
				set_file_name_error(result, "file_open");
				file_free(file);
				return EIE_FATAL_ERROR;
			}
			result_ok(result);

			return EIE_OK;
		}

		if (size == 0) {
			file_create_empty(file, tab_size, use_spaces);
			if (file_set_name(file, path) < 0) {
				set_file_name_error(result, "file_open");
				file_free(file);
				return EIE_FATAL_ERROR;
			}

			file->dirty = 0; // empty, but already exists
			result_ok(result);

			return EIE_OK;
		}

		return EIE_FATAL_ERROR;
	}

	file_init(file);
	file->dirty = 0;
	file->has_dirty_line = 1;
	file->tab_size = tab_size;
	file->use_spaces = use_spaces;

	if (file_set_name(file, path) < 0) {
		set_file_name_error(result, "file_open");
		free(data);
		file_free(file);
		return EIE_FATAL_ERROR;
	}

	split_lines(file, data, size);

	free(data);

	result_ok(result);

	return EIE_OK;
}

// convert only indentation spaces
void file_convert_spaces_to_tabs(File* file)
{
	size_t tab_size = file->tab_size;

	if (tab_size == 0) {
		return;
	}

	u32string tab = u32string_from("\t");

	for (size_t i = 0; i < file->lines.size; i++) {
		u32string* text = vector_get(&file->lines, i);

		int first = 1;
		size_t run_start = 0;
		size_t run_len = 0;

		for (size_t j = 0; j < u32string_size(text); j++) {
			uint32_t c = u32string_char(text, j);

			if (run_len == 0) {
				run_start = j;
			}

			if (c == U' ') {
				run_len++;
			}

			else {
				break;
			}

			if (run_len % tab_size == 0) {
				if (first) {
					file_set_line_dirty(file, i);
					first = 0;
				}

				u32string_remove_range(
					text, run_start, run_start + run_len);

				u32string_insert_range_raw(
					text,
					run_start,
					u32string_into_ptr_const(&tab),
					1);

				j = run_start;

				run_len = 0;
			}
		}

		file_set_line_dirty(file, i);
	}

	u32string_free(&tab);

	file->dirty = 1;
	file->has_dirty_line = 1;
}


// convert all tabs
void file_convert_tabs_to_spaces(File* file)
{
	size_t tab_size = file->tab_size;

	if (tab_size == 0) {
		return;
	}

	u32string spaces = u32string_new();

	for (size_t i = 0; i < tab_size; i++) {
		u32string_push(&spaces, U' ');
	}

	for (size_t i = 0; i < file->lines.size; i++) {
		u32string* text = vector_get(&file->lines, i);

		int first = 1;
		size_t screen_x = 0;

		for (size_t j = 0; j < u32string_size(text); j++) {
			uint32_t c = u32string_char(text, j);

			if (c == U'\t') {
				if (first) {
					file_set_line_dirty(file, i);
					first = 0;
				}

				size_t quant = tab_size - (screen_x % tab_size);

				u32string_remove_range(text, j, j + 1);

				u32string_insert_range_raw(
					text,
					j,
					u32string_into_ptr_const(&spaces),
					quant);

				screen_x += quant;
				j += quant - 1;
			}

			else {
				size_t len = 0;
				size_t width = grapheme_cluster_width(
					text, j, screen_x, tab_size, &len);

				if (len == 0) {
					len = 1;
				}

				screen_x += width;
				j += len - 1;
			}
		}

		file_set_line_dirty(file, i);
	}

	u32string_free(&spaces);

	file->dirty = 1;
	file->has_dirty_line = 1;
}


/// --- FILE_SYNC ---
int file_sync(File* file, Result* result)
{
	result_ok(result);

	if (!file || !file->absolute) {
		result_set_error(
			result,
			ERROR_INVALID_ARGUMENT,
			"file_sync: file or path is NULL");

		return EIE_FATAL_ERROR;
	}

	ssize_t size = -1;

	uint32_t* data = read_file(file->absolute, &size, result, NULL);

	if (size < 0) {
		return EIE_FATAL_ERROR;
	}

	vector_free(&file->lines);

	if (size == 0) {
		Line line = line_new();
		line.dirty = 0;
		file_push(file, &line);
		file->has_dirty_line = 0;
	}

	else {
		split_lines(file, data, (size_t)size);
		file->has_dirty_line = 1;
	}

	file->dirty = 0;
	free(data);
	result_ok(result);

	return EIE_OK;
}

// similar to readn
static int write_all(int fd, const char* data, size_t size)
{
	size_t written = 0;

	while (written < size) {
		ssize_t count = write(fd, data + written, size - written);

		if (count < 0) {
			if (errno == EINTR) {
				continue;
			}

			return -1;
		}

		if (count == 0) {
			errno = EIO;
			return -1;
		}

		written += (size_t)count;
	}

	return 0;
}


struct save_failure {
	int failed;
	int saved_errno;
	enum ErrorType type;
};

/// @brief Records a save failure in @b result
static int save_error(
	Result* result,
	enum ErrorType type,
	const char* operation,
	int error)
{
	char reason[512];

	snprintf(
		reason,
		sizeof(reason),
		"file_save: %s: %s",
		operation,
		strerror(error));

	result_set_error(result, type, reason);

	return EIE_NOT_FATAL_ERROR;
}

/// @brief Fills @b out with the parent directory of @b path
static int
save_parent_path(const char* path, char* out, size_t out_size)
{
	const char* slash = strrchr(path, '/');

	if (!slash || !slash[1]) {
		errno = EINVAL;
		return -1;
	}

	size_t length = (slash == path) ? 1 : (size_t)(slash - path);

	if (length + 1 > out_size) {
		errno = ENAMETOOLONG;
		return -1;
	}

	memcpy(out, path, length);
	out[length] = '\0';

	return 0;
}

/// @brief Builds a temporary path next to @b path
///
/// The temporary name deliberately differs from the final name so
/// the file-watching layer does not mistake its events for changes
/// to the file being saved.
static int
save_temp_path(const char* path, char* out, size_t out_size)
{
	char directory[PATH_MAX_LENGTH];
	const char* slash = strrchr(path, '/');

	if (!slash || !slash[1]) {
		errno = EINVAL;
		return -1;
	}

	if (save_parent_path(path, directory, sizeof(directory)) < 0) {
		return -1;
	}

	int n = snprintf(
		out,
		out_size,
		"%s%s.nytor-%s-XXXXXX",
		directory,
		strcmp(directory, "/") == 0 ? "" : "/",
		slash + 1);

	if (n < 0 || (size_t)n >= out_size) {
		errno = ENAMETOOLONG;
		return -1;
	}

	return 0;
}

/// @brief Writes every line of @b file to @b fd
static void
write_file_lines(File* file, int fd, struct save_failure* failure)
{
	for (size_t i = 0; i < file->lines.size; i++) {
		u32string* line_text = file_get_line_text(file, i);
		char* text = u32string_into_u8(line_text);

		if (!text) {
			failure->failed = 1;
			failure->saved_errno = ENOMEM;
			failure->type = ERROR_MALLOC;

			return;
		}

		size_t text_size = strlen(text);

		if (write_all(fd, text, text_size) < 0) {
			failure->failed = 1;
			failure->saved_errno = errno;
			failure->type = ERROR_SYS_WRITE;
			free(text);

			return;
		}

		free(text);

		if (i + 1 < file->lines.size && write_all(fd, "\n", 1) < 0) {
			failure->failed = 1;
			failure->saved_errno = errno;
			failure->type = ERROR_SYS_WRITE;

			return;
		}
	}
}

/// @brief Whether an error allows falling back to in-place writing
static int save_can_fallback(int error)
{
	return error == EACCES || error == EPERM || error == EROFS;
}

/// @brief Whether the filesystem rejects permission changes
///
/// Filesystems such as vfat expose fixed permissions and may
/// refuse fchmod. The in-place path preserves the actual mode.
static int save_mode_unsupported(int error)
{
	return error == EACCES || error == EPERM || error == EINVAL ||
		error == ENOTSUP || error == EOPNOTSUPP;
}

/// @brief Whether fsync is unsupported by the filesystem
static int save_sync_unsupported(int error)
{
	return error == EINVAL || error == ENOTSUP || error == EOPNOTSUPP;
}

/// @brief Maps an errno value to the matching file error type
static enum ErrorType save_errno_type(int error)
{
	return (error == ENOENT || error == ENOTDIR)
		? ERROR_FILE_DOES_NOT_EXIST
		: ERROR_FILE_HANDLE;
}

// Bounds for the best-effort extended-attribute copy. Attributes
// larger than these are skipped instead of risking huge
// allocations from a malformed attribute list.
#define SAVE_XATTR_LIST_MAX (1024 * 1024)
#define SAVE_XATTR_VALUE_MAX (64 * 1024)

#ifdef __linux__
/// @brief Copies the extended attributes of @b from to @b to
///
/// Best-effort: attributes that cannot be read or written are
/// skipped and never fail the save. On Linux this also carries
/// POSIX ACLs, which are stored as system.posix_acl_* xattrs.
static void save_copy_xattrs(int from, int to)
{
	ssize_t list_size = flistxattr(from, NULL, 0);

	if (list_size <= 0 || list_size > SAVE_XATTR_LIST_MAX) {
		return;
	}

	char* names = malloc((size_t)list_size);

	if (!names) {
		return;
	}

	ssize_t used = flistxattr(from, names, (size_t)list_size);

	if (used < 0) {
		free(names);
		return;
	}

	for (ssize_t offset = 0; offset < used;) {
		const char* name = names + offset;
		size_t name_size = strnlen(name, (size_t)(used - offset));

		if (name_size == 0 || offset + (ssize_t)name_size >= used) {
			break;
		}

		offset += (ssize_t)name_size + 1;

		ssize_t value_size = fgetxattr(from, name, NULL, 0);

		if (value_size < 0 || value_size > SAVE_XATTR_VALUE_MAX) {
			continue;
		}

		char* value = malloc((size_t)value_size + 1);

		if (!value) {
			continue;
		}

		ssize_t copied =
			fgetxattr(from, name, value, (size_t)value_size);

		if (copied == value_size) {
			(void)fsetxattr(to, name, value, (size_t)copied, 0);
		}

		free(value);
	}

	free(names);
}
#elif defined(__FreeBSD__)
#define SAVE_EXTATTR_NAME_MAX 256

/// @brief Copies one extended-attribute namespace
static void
save_copy_extattr_namespace(int from, int to, int namespace)
{
	ssize_t list_size = extattr_list_fd(from, namespace, NULL, 0);

	if (list_size <= 0 || list_size > SAVE_XATTR_LIST_MAX) {
		return;
	}

	char* list = malloc((size_t)list_size);

	if (!list) {
		return;
	}

	ssize_t used =
		extattr_list_fd(from, namespace, list, (size_t)list_size);

	if (used < 0) {
		free(list);
		return;
	}

	for (ssize_t offset = 0; offset < used;) {
		size_t name_size = (unsigned char)list[offset];

		offset++;

		if (name_size == 0 || name_size >= SAVE_EXTATTR_NAME_MAX ||
			offset + (ssize_t)name_size > used)
		{
			break;
		}

		char name[SAVE_EXTATTR_NAME_MAX];

		memcpy(name, list + offset, name_size);
		name[name_size] = '\0';
		offset += (ssize_t)name_size;

		ssize_t value_size =
			extattr_get_fd(from, namespace, name, NULL, 0);

		if (value_size < 0 || value_size > SAVE_XATTR_VALUE_MAX) {
			continue;
		}

		char* value = malloc((size_t)value_size + 1);

		if (!value) {
			continue;
		}

		ssize_t copied = extattr_get_fd(
			from, namespace, name, value, (size_t)value_size);

		if (copied == value_size) {
			(void)extattr_set_fd(
				to, namespace, name, value, (size_t)copied);
		}

		free(value);
	}

	free(list);
}

/// @brief Copies the user and system extended attributes
static void save_copy_xattrs(int from, int to)
{
	save_copy_extattr_namespace(from, to, EXTATTR_NAMESPACE_USER);
	save_copy_extattr_namespace(from, to, EXTATTR_NAMESPACE_SYSTEM);
}
#else
/// @brief Extended attributes are not copied on this platform
static void save_copy_xattrs(int from, int to)
{
	(void)from;
	(void)to;
}
#endif

/// @brief Copies the original file's extended attributes to @b to
///
/// The source is opened by path because only its descriptor is
/// needed. Failures are ignored: the save itself already succeeds.
static void save_copy_file_xattrs(const char* path, int to)
{
	int from = open(path, O_RDONLY);

	if (from < 0) {
		return;
	}

	save_copy_xattrs(from, to);
	close(from);
}

/// @brief Best-effort directory sync after a rename
///
/// Some filesystems do not support fsync on directories, so
/// failures are ignored. The file contents were already synced.
static void save_sync_parent(const char* path)
{
	char directory[PATH_MAX_LENGTH];

	if (save_parent_path(path, directory, sizeof(directory)) < 0) {
		return;
	}

	int fd = open(directory, O_RDONLY | O_DIRECTORY);

	if (fd < 0) {
		return;
	}

	(void)fsync(fd);
	close(fd);
}

/// @brief Writes the whole file through a temporary and a rename
///
/// When the temporary cannot be created or renamed because of
/// permissions, @b fallback is set and the caller may retry the
/// legacy in-place write. Any other failure leaves the original
/// file untouched.
///
/// @note This is a best-effort implementation
static int file_save_atomic(
	File* file,
	const struct stat* existing,
	Result* result,
	int* fallback)
{
	// The temporary adds a fixed prefix and suffix to the target's
	// basename, so allow a small margin beyond the project's path limit.
	char temp[PATH_MAX_LENGTH + 32];
	int fd = -1;
	int temp_ready = 0;
	enum ErrorType type = ERROR_FILE_HANDLE;
	const char* operation;
	int saved_errno = 0;

	*fallback = 0;

	if (save_temp_path(file->absolute, temp, sizeof(temp)) < 0) {
		saved_errno = errno;

		// A target too long for the temporary name still fits
		// the filesystem; keep it writable through the in-place
		// path instead of rejecting the save.
		if (saved_errno == ENAMETOOLONG) {
			*fallback = 1;

			return EIE_NOT_FATAL_ERROR;
		}

		return save_error(
			result, ERROR_FILE_HANDLE, "temporary path", saved_errno);
	}

	fd = mkstemp(temp);

	if (fd < 0) {
		saved_errno = errno;

		if (save_can_fallback(saved_errno)) {
			*fallback = 1;

			return EIE_NOT_FATAL_ERROR;
		}

		return save_error(
			result,
			save_errno_type(saved_errno),
			"create temporary file",
			saved_errno);
	}

	temp_ready = 1;

	// Try to preserve ownership first: fchown may clear the
	// set-user-ID and set-group-ID bits, which fchmod restores below.
	if (existing) {
		(void)fchown(fd, existing->st_uid, existing->st_gid);
	}

	mode_t mode;

	if (existing) {
		mode = existing->st_mode & 07777;
	}

	else {
		// mkstemp creates the file with 0600. Replicate the
		// mode open(..., 0644) would have produced under umask.
		mode_t mask = umask(0);
		umask(mask);
		mode = 0644 & ~mask;
	}

	if (fchmod(fd, mode) < 0) {
		saved_errno = errno;
		operation = "set permissions";

		if (save_mode_unsupported(saved_errno)) {
			*fallback = 1;
		}

		goto cleanup;
	}

	struct save_failure failure = {0};

	write_file_lines(file, fd, &failure);

	if (failure.failed) {
		saved_errno = failure.saved_errno;
		type = failure.type;
		operation = "write";

		goto cleanup;
	}

	// Extended attributes are copied after fchmod because on Linux
	// POSIX ACLs are xattrs and the mode change may otherwise
	// overwrite them. The copy is best-effort and never fails a
	// save; the original file is only read here.
	save_copy_file_xattrs(file->absolute, fd);

	if (fsync(fd) < 0) {
		saved_errno = errno;

		if (!save_sync_unsupported(saved_errno)) {
			type = ERROR_SYS_WRITE;
			operation = "fsync";

			goto cleanup;
		}
	}

	if (close(fd) < 0) {
		saved_errno = errno;
		fd = -1;
		type = ERROR_SYS_CLOSE;
		operation = "close";

		goto cleanup;
	}

	fd = -1;

	if (rename(temp, file->absolute) < 0) {
		saved_errno = errno;
		type = ERROR_SYS_WRITE;
		operation = "rename";

		if (save_can_fallback(saved_errno)) {
			*fallback = 1;
		}

		goto cleanup;
	}

	save_sync_parent(file->absolute);

	return EIE_OK;

cleanup:
	if (fd >= 0) {
		close(fd);
	}

	if (temp_ready) {
		unlink(temp);
	}

	if (*fallback) {
		return EIE_NOT_FATAL_ERROR;
	}

	return save_error(result, type, operation, saved_errno);
}

/// @brief Legacy in-place write
///
/// Used for non-regular files and when the atomic path cannot
/// create or rename its temporary because of permissions.
static int file_save_in_place(File* file, Result* result)
{
	int fd = open(file->absolute, O_WRONLY | O_TRUNC | O_CREAT, 0644);

	if (fd < 0) {
		int saved_errno = errno;

		enum ErrorType type = (saved_errno == ENOENT)
			? ERROR_FILE_DOES_NOT_EXIST
			: ERROR_FILE_HANDLE;

		char reason[512];

		snprintf(
			reason,
			sizeof(reason),
			"file_save: %s",
			strerror(saved_errno));

		result_set_error(result, type, reason);

		return EIE_NOT_FATAL_ERROR;
	}

	struct save_failure failure = {0};

	write_file_lines(file, fd, &failure);

	if (close(fd) < 0 && !failure.failed) {
		failure.failed = 1;
		failure.saved_errno = errno;
		failure.type = ERROR_SYS_CLOSE;
	}

	if (failure.failed) {
		return save_error(
			result, failure.type, "write", failure.saved_errno);
	}

	return EIE_OK;
}

// save or create a file
int file_save(File* file, Result* result)
{
	result_ok(result);

	if (!file || !file->absolute) {
		result_set_error(
			result,
			ERROR_INVALID_ARGUMENT,
			"file_save: file or path is NULL");

		return EIE_FATAL_ERROR;
	}

	if (!file->dirty) {
		return EIE_NOT_AN_ERROR;
	}

	struct stat existing;
	int has_existing = 0;

	if (stat(file->absolute, &existing) == 0) {
		has_existing = 1;
	}

	else if (errno != ENOENT) {
		return save_error(result, ERROR_FILE_HANDLE, "stat", errno);
	}

	// Replacing a device, FIFO or directory with a regular file
	// would be destructive, so those keep the in-place path.
	if (has_existing && !S_ISREG(existing.st_mode)) {
		return file_save_in_place(file, result);
	}

	int fallback = 0;
	int ret = file_save_atomic(
		file, has_existing ? &existing : NULL, result, &fallback);

	if (ret == EIE_OK) {
		file->dirty = 0;
		result_ok(result);

		return EIE_OK;
	}

	if (fallback) {
		result_ok(result);

		return file_save_in_place(file, result);
	}

	return ret;
}


/// --- FILE_CREATE_TOKENS ---
void file_create_tokens(File* file, struct lexer* lexer)
{
	if (!file || !lexer) {
		return;
	}

	enum lex_state state;

	for (size_t i = 0; i < file->lines.size; i++) {
		Line* line = vector_get(&file->lines, i);

		if (i == 0) {
			line_tokenize(line, lexer); // line.dirty = 0
			state = line->state_out;
		}

		else {
			line->state_in = state;

			line_tokenize(line, lexer); // line.dirty = 0

			// propagation
			if (u32string_is_empty(&line->text)) {
				line->state_out = state;
			}

			state = line->state_out;
		}
	}

	file->has_dirty_line = 0;
}


void file_destroy_tokens(File* file)
{
	for (size_t i = 0; i < file->lines.size; i++) {
		Line* line = vector_get(&file->lines, i);

		// clean the vector, but keeps the destroyer
		vector_free(&line->tokens);
	}
}

static enum lex_state get_state_before(File* file, size_t first_dirty)
{
	if (first_dirty == 0) {
		return LEX_STATE_NORMAL;
	}

	const Line* line = file_get_line(file, first_dirty - 1);

	return line->state_out;
}


/// --- FILE_RECALCULATE_TOKENS ---
void file_recalculate_tokens(
	File* file, struct lexer* lexer, ssize_t* start, ssize_t* end)
{
	if (!file || !lexer) {
		return;
	}

	if (!file->has_dirty_line) {
		return;
	}

	ssize_t first_dirty = -1;
	ssize_t last_dirty = -1;

	for (size_t i = 0; i < file->lines.size; i++) {
		Line* line = file_get_line(file, i);

		if (line->dirty) {
			if (first_dirty < 0) {
				first_dirty = i;
			}

			last_dirty = i;
		}
	}

	/*
	There was a
	version of this function that recalculated tokens
	only for dirty lines; however, with the addition
	of states, an additional step was needed.

	The reason for it is simply the result of calling
	lexer->reset() at the end of the function. The reset
	function resets the lexer's state, meaning the lexer
	plugin no longer knows whether it is inside a block
	of comment, a string, etc. In my lexer implementation,
	for the lexer to determine the current block context,
	it needs to tokenize the line where that block begins.
	The problem is: if you modify a line that is not the
	start line of the block context, only that line will
	be set as dirty, which means that the lexer will not
	know that he is inside a context block.

	For example, consider the following code:

	  "
	1:
	2: (comment block begin)
	3:
	4: hello
	5: goodbye
	6:
	7: (comment block end)
	8:
	9: hello world
	10: goodbye world
	  "

	The first time the lexer tokenizes the file, it will
	necessarily tokenize the line number 2, which is the
	line where the comment block begins. During this process,
	it will detect that it's inside a comment block and will
	maintain this context state until it encounters the end
	of the block, while also marking every line it encounters
	along the way as a "comment".
	At the end of the process, the states of each line are
	as follows:

	1: in = normal, out = normal
	2: in = normal, out = comment
	3: in = comment, out = comment,
	4: in = comment, out = comment,
	5: in = comment, out = comment,
	6: in = comment, out = comment,
	7: in = comment, out = normal,
	8: in = normal, out = normal
	9: in = normal, out = normal,
	10: in = normal, out = normal

	Now, if you only modify the line number 4, for example,
	it will be set as dirty. However, since line 2 will not
	be dirty, the comment state will be lost and line 4
	will not be marked as a comment (HL_COMMENT).

	The use of states resolves this problem as follows:
	when setting line->state_in to state, which is the
	state_out of the line immediately above the current
	one and sending this information to the lexer via
	tokenize_line, the lexer can use the value of
	state_in to determine whether to treat that line
	as part of the previous line context.

	But there is still another problem. Suppose you change
	the boundaries of the comment block somehow, for example,
	by deleting the string that marks the end of the block.
	By doing that, the expected result is that the rest of
	the entire file becomes a comment. The problem is:
	you only modified the line containing the end of the
	comment block, which means that is the only line in
	the file that will be marked as dirty; therefore,
	if line.dirty is the only condition for tokenizing a line,
	the rest of the file won't be retokenized as it should be.

	How to solve that problem? After removing the end of
	the comment block, the states will be as follow:

	1: in = normal, out = normal
	2: in = normal, out = comment
	3: in = comment, out = comment,
	4: in = comment, out = comment,
	5: in = comment, out = comment,
	6: in = comment, out = comment,
	7: in = comment, out = comment,
	8: in = normal, out = normal 	// not dirty
	9: in = normal, out = normal, 	// not dirty
	10: in = normal, out = normal 	// not dirty

	Note that line8.state_in != line7.state_out, and that is
	exactly the new condition that must be taken into consideration, ie,

	actual_line.state_in != prev_line.state_out

	Why that works? Note that the fundamental relationship
	within retokenization is the fact that line->state_in becomes
	state (prev_line.state_out); that occurs to propagate the
	context from the previous line to the current one as
	demonstrated in the discussion above. Therefore, the fact
	that those values differ necessarily tells us that the
	context from the prev line needs to be passed to the current
	one, even though the current line is not marked as dirty.

	Notice that this completely solves our problems; since
	line8.in != line7.out, line 8 will be retokenized and marked
	as comment:

	7: in = comment, out = comment,
	8: in = comment, out = comment,
	9: in = normal, out = normal,

	Since, line9.in != line8.out, line 9 will be retokenized and
	marked as comment:

	7: in = comment, out = comment,
	8: in = comment, out = comment,
	9: in = comment, out = comment,

	and so on...

	In words, that new condition asks: "the state this line should
	receive is different from the state in which it was originally
	analyzed?" If so, the line must be retokenized.

	However, how does the function now know when to stop tokenizing?
	The condition is: !dirty && old_in == line->state_in &&
								old_out == line->state_out

	That condition, in words, means: "this line has not
	changed, the context in which it was analyzed has
	not changed, and the context it produces has not
	changed."

	If the condition is true, we know that the context of the
	previous line is exactly the state of the current line before.


				 same state_out			   same state_in
	previous_line	---->		actual_line  ---->		 no tokenization

	For example, remember the first example where we modified the
	line number 4. That line will be retokenized, but what about
	the following lines? The states will be:

	1: in = normal, out = normal
	2: in = normal, out = comment
	3: in = comment, out = comment,
	4: in = comment, out = comment, // dirty
	5: in = comment, out = comment, // not dirty
	6: in = comment, out = comment, // not dirty
	7: in = comment, out = normal, 	// not dirty
	8: in = normal, out = normal 	// ..
	9: in = normal, out = normal,
	10: in = normal, out = normal

	At the end of the tokenization of the line 4, the program will
	check the stop condition:

	line 4:
		!dirty ? false -> continues to line 5

	line 5:
		!dirty ? true
		old_in == line->state_in ? true
		old_out == line->state_out ? true
		-> stop at line 5

	That means that the context of the line 4 don't need be
	passed to the line 5, because the line 5 already has it.

	Now, imagine a more complicated example which ilustrates
	the reason (!dirty) is necessary:

	  "
	1:
	2:
	3:
	4: hello
	5: goodbye
	6:
	7:
	8:
	9: hello world
	10: goodbye world
	  "

	Suppose that you enter a newline as follows:

	  "
	1:
	2:
	3:
	4: he
	5: llo
	6: goodbye
	7:
	8:
	9:
	10: hello world
	11: goodbye world
	  "

	Both lines 4 and 5 are dirty now. After line 4's tokenization
	we'll have: old_in (NORMAL) == line->state_in (NORMAL) and
	old_out (NORMAL) == line->state_out (NORMAL). Therefore, if
	(!dirty) were not taken into account, the loop would terminate
	at line 4, and line 5 would not be tokenized at all.

	*/

	/*
	BUG 😠: 13/08/26

	I was finally reviewing the code for the final release
	when i stumbled upon a GAMER bug.

	The bug occurs when the replace operation takes place.
	Since that operation can modify non-contiguous lines,
	this function's loop will not reach all the lines
	it's supposed to reach.

	Example:

	10 asd
	11 asd
	12 very angry
	13 asd

	replace "asd" by "blablu"

	10 blablu 			dirty
	11 blablu 			dirty
	12 very angry 		ndirty
	13 blablue			dirty

	The loop will reach line 12, see that it's not dirty and
	that no state propagation is required; therefore, it will
	stop there and line 13 (along with any subsequent lines)
	will not be tokenized.

	I thought of a few things to solve this:

	1) a File having a flag indicator whether it was modified
	via replace and, in that case, the first and last lines
	that were modified

	2) a File having a count of dirty lines

	The recalculation loop must not stop at an unchanged line
	when a later line is already dirty. It now records the last
	dirty line and only applies the stop condition after reaching it.
	*/

	if (start) {
		*start = first_dirty;
	}

	if (first_dirty >= 0) {
		enum lex_state state = get_state_before(file, first_dirty);

		for (size_t i = first_dirty; i < file->lines.size; i++) {
			Line* line = file_get_line(file, i);

			enum lex_state old_in = line->state_in;
			enum lex_state old_out = line->state_out;

			int dirty = line->dirty;

			int needs_tokenize = dirty || state != line->state_in;

			if (needs_tokenize) {
				line->state_in = state;

				// i thought of this behavior without
				// giving it much thought, but it
				// seems correct to me

				if (u32string_is_empty(&line->text)) {
					line->state_out = state;
				}

				line_tokenize(line, lexer);
			}

			state = line->state_out;

			// stop condition
			if (i >= (size_t)last_dirty && !dirty &&
				old_in == line->state_in &&
				old_out == line->state_out)
			{
				if (end) {
					*end = i;
				}

				break;
			}

			if (end && i == file->lines.size - 1) {
				*end = i;
			}
		}

		lexer->reset(lexer);
	}

	file->has_dirty_line = 0;
}


/// --- FILE_INSERT_CHAR ---
int file_insert_char(File* file, const Position pos, uint32_t c)
{
	Line* line = vector_get(&file->lines, pos.y);

	u32string* line_text = &line->text;

	u32string_insert(line_text, c, pos.x);

	file->dirty = 1;
	file->has_dirty_line = 1;
	line->dirty = 1;

	return EIE_OK;
}


/// --- FILE_DELETE_CHAR ---
int file_delete_char(File* file, const Position pos)
{
	if (pos.x == 0) {
		return EIE_NOT_AN_ERROR;
	}

	Line* line = vector_get(&file->lines, pos.y);

	u32string* line_text = &line->text;

	u32string_remove(line_text, pos.x - 1, NULL);

	file->dirty = 1;
	file->has_dirty_line = 1;

	line->dirty = 1;

	return EIE_OK;
}


/// --- FILE_INSERT_NEWLINE ---
int file_insert_newline(
	File* file, const Position pos, Result* result)
{
	result_ok(result);

	if (!file) {
		result_set_error(
			result,
			ERROR_NULL_POINTER,
			"file_insert_newline: file is a null pointer");

		return EIE_FATAL_ERROR;
	}

	if (pos.y >= file->lines.size) {
		result_set_error(
			result,
			ERROR_INDEX_OUT_OF_BOUNDS,
			"file_insert_newline: line is outside the file");

		return EIE_NOT_FATAL_ERROR;
	}

	Line* line = vector_get(&file->lines, pos.y);

	if (!line) {
		result_set_error(
			result,
			ERROR_NULL_POINTER,
			"file_insert_newline: line is a null pointer");

		return EIE_NOT_FATAL_ERROR;
	}

	u32string* line_text = &line->text;
	size_t line_size = u32string_size(line_text);

	if (pos.x > line_size) {
		result_set_error(
			result,
			ERROR_INDEX_OUT_OF_BOUNDS,
			"file_insert_newline: column is outside the line");

		return EIE_NOT_FATAL_ERROR;
	}

	// tail = new line
	size_t tail_size = line_size - pos.x;
	size_t tail_allocation;

	if (checked_u32_allocation_size(tail_size, &tail_allocation) < 0)
	{
		result_set_error(
			result,
			ERROR_FILE_TOO_LARGE,
			"file_insert_newline: new line is too large");

		return EIE_NOT_FATAL_ERROR;
	}

	uint32_t* tail_text = NULL;

	if (tail_size > 0) {
		tail_text = malloc(tail_allocation);

		if (!tail_text) {
			result_set_error(
				result,
				ERROR_MALLOC,
				"file_insert_newline: tail_text is invalid");

			return EIE_NOT_FATAL_ERROR;
		}

		memcpy(
			tail_text,
			u32string_into_ptr_const(line_text) + pos.x,
			tail_size * sizeof(*tail_text));
	}

	u32string new_text = u32string_from_raw(tail_text, tail_size);
	Line new_line = line_with_text(new_text);

	// head = original line
	size_t head_size = pos.x;
	size_t head_allocation;

	if (checked_u32_allocation_size(head_size, &head_allocation) < 0)
	{
		result_set_error(
			result,
			ERROR_FILE_TOO_LARGE,
			"file_insert_newline: original line is too large");

		line_free(&new_line);

		return EIE_NOT_FATAL_ERROR;
	}

	uint32_t* head_text = NULL;

	if (head_size > 0) {
		head_text = malloc(head_allocation);

		if (!head_text) {
			result_set_error(
				result,
				ERROR_MALLOC,
				"file_insert_newline: head_text is invalid");

			line_free(&new_line);

			return EIE_NOT_FATAL_ERROR;
		}

		memcpy(
			head_text,
			u32string_into_ptr_const(line_text),
			head_size * sizeof(*head_text));
	}

	u32string_replace_text_raw(line_text, head_text, head_size);

	file->dirty = 1;
	line->dirty = 1;
	file->has_dirty_line = 1;

	vector_insert(&file->lines, pos.y + 1, &new_line);

	result_ok(result);

	return EIE_OK;
}


/// --- FILE_MERGE_LINES ---
int file_merge_lines(File* file, size_t y, Result* result)
{
	result_ok(result);

	if (y == 0 || y >= file->lines.size) {
		result_set_error(
			result,
			ERROR_INDEX_OUT_OF_BOUNDS,
			"file_merge_lines: index out of bounds");

		return EIE_NOT_FATAL_ERROR;
	}

	Line* prev_line = vector_get(&file->lines, y - 1);
	u32string* prev_text = &prev_line->text;

	size_t old_prev_size = u32string_size(prev_text);
	u32string* curr = file_get_line_text(file, y);

	size_t curr_size = u32string_size(curr);
	size_t new_size;
	size_t allocation_size;
	if (checked_size_add(old_prev_size, curr_size, &new_size) < 0 ||
		checked_u32_allocation_size(new_size, &allocation_size) < 0)
	{
		result_set_error(
			result,
			ERROR_FILE_TOO_LARGE,
			"file_merge_lines: merged line is too large");
		return EIE_NOT_FATAL_ERROR;
	}

	uint32_t* new_text = NULL;

	if (new_size > 0) {
		new_text = malloc(allocation_size);

		if (!new_text) {
			result_set_error(
				result,
				ERROR_MALLOC,
				"file_merge_lines: new_text is invalid");

			return EIE_NOT_FATAL_ERROR;
		}

		if (old_prev_size > 0) {
			memcpy(
				new_text,
				u32string_into_ptr_const(prev_text),
				old_prev_size * sizeof(*new_text));
		}

		if (curr_size > 0) {
			memcpy(
				new_text + old_prev_size,
				u32string_into_ptr_const(curr),
				curr_size * sizeof(*new_text));
		}
	}

	u32string_replace_text_raw(prev_text, new_text, new_size);

	file->dirty = 1;
	file->has_dirty_line = 1;
	prev_line->dirty = 1;

	vector_remove_and_destroy(&file->lines, y);

	result_ok(result);

	return EIE_OK;
}


/// --- FILE_INDENT_CHAR ---
int file_indent_a_line(File* file, size_t y, Result* result)
{
	result_ok(result);

	Line* line = vector_get(&file->lines, y);
	u32string* line_text = &line->text;

	size_t tab_size = (file->use_spaces) ? file->tab_size : 1;

	size_t size = u32string_size(line_text);
	size_t new_size;
	size_t allocation_size;
	if (checked_size_add(tab_size, size, &new_size) < 0 ||
		checked_u32_allocation_size(new_size, &allocation_size) < 0)
	{
		result_set_error(
			result,
			ERROR_FILE_TOO_LARGE,
			"file_indent_a_line: indented line is too large");
		return EIE_NOT_FATAL_ERROR;
	}

	uint32_t* new_text = NULL;

	if (new_size > 0) {
		new_text = malloc(allocation_size);

		if (!new_text) {
			result_set_error(
				result,
				ERROR_MALLOC,
				"file_indent_a_line: new_text is a null pointer");

			return EIE_NOT_FATAL_ERROR;
		}

		uint32_t c = (file->use_spaces) ? U' ' : U'\t';

		for (size_t i = 0; i < tab_size; i++) {
			new_text[i] = c;
		}

		if (size > 0) {
			memcpy(
				new_text + tab_size,
				u32string_into_ptr_const(line_text),
				size * sizeof(*new_text));
		}
	}

	u32string_replace_text_raw(line_text, new_text, new_size);

	file->dirty = 1;
	file->has_dirty_line = 1;
	line->dirty = 1; // the tokens must change their inner positions

	result_ok(result);

	return EIE_OK;
}


/// --- FILE_INDENT_SELECTION ---
int file_indent_selection(File* file, Selection* sel, Result* result)
{
	result_ok(result);

	int ret = EIE_OK;

	size_t tab_size = (file->use_spaces) ? file->tab_size : 1;

	Position a, b;
	selection_normalize(sel, &a, &b);

	for (size_t i = a.y; i < b.y + 1; i++) {
		ret = file_indent_a_line(file, i, result);

		if (ret < 0) {
			return EIE_FATAL_ERROR;
		}
	}

	a.x += tab_size;
	b.x += tab_size;

	if (selection_start_before_end(sel)) {
		sel->start.x = (sel->start.x == 0) ? 0 : a.x;

		sel->start.y = a.y;
		sel->end = b;
	}

	else {
		sel->start = b;
		sel->end.x = (sel->end.x == 0) ? 0 : a.x;
		sel->end.y = a.y;
	}

	return ret;
}


/// --- FILE_UNINDENT_LINE ---
static size_t
unindent_prefix_characters(File* file, const u32string* line)
{
	size_t old_size = u32string_get_indent_size(line);
	size_t indent = u32string_get_indent(line, file->tab_size);
	size_t remaining =
		(indent >= file->tab_size) ? indent - file->tab_size : 0;
	size_t new_size;

	if (file->use_spaces || file->tab_size == 0) {
		new_size = remaining;
	}
	else {
		new_size =
			remaining / file->tab_size + (remaining % file->tab_size);
	}

	return (old_size >= new_size) ? old_size - new_size : 0;
}

int file_unindent_a_line(File* file, size_t y, Result* result)
{
	result_ok(result);

	Line* line = vector_get(&file->lines, y);
	u32string* line_text = &line->text;

	size_t indent = u32string_get_indent(line_text, file->tab_size);
	size_t tab_size = file->tab_size;

	if (indent == 0) {
		return EIE_NOT_AN_ERROR;
	}

	size_t remaining_indent =
		(indent >= tab_size) ? indent - tab_size : 0;
	u32string_set_indent(
		line_text,
		remaining_indent,
		file->tab_size,
		file->use_spaces);

	file->dirty = 1;
	file->has_dirty_line = 1;
	line->dirty = 1; // the tokens must change their inner positions

	result_ok(result);

	return EIE_OK;
}


/// --- FILE_UNINDENT_SELECTION---
int file_unindent_selection(
	File* file, Selection* sel, Result* result)
{
	result_ok(result);

	int ret = EIE_OK;
	int changed = 0;

	Position a, b;
	selection_normalize(sel, &a, &b);

	// the start and end of the selection can have
	// carbitrary indentation levels. therefore, it is
	// necessary to know how far each one needs to move
	size_t move_start_sel = 0;
	size_t move_end_sel = 0;

	{
		u32string* line_text = file_get_line_text(file, a.y);

		move_start_sel = unindent_prefix_characters(file, line_text);

		line_text = file_get_line_text(file, b.y);

		move_end_sel = unindent_prefix_characters(file, line_text);
	}

	for (size_t i = a.y; i < b.y + 1; i++) {
		ret = file_unindent_a_line(file, i, result);

		if (ret < 0) {
			return EIE_FATAL_ERROR;
		}

		if (ret == EIE_OK) {
			changed = 1;
		}
	}

	a.x = (a.x >= move_start_sel) ? a.x - move_start_sel : 0;
	b.x = (b.x >= move_end_sel) ? b.x - move_end_sel : 0;

	if (selection_start_before_end(sel)) {
		sel->start.x = (sel->start.x == 0) ? 0 : a.x;
		sel->start.y = a.y;

		sel->end = b;
	}

	else {
		sel->start = b;

		sel->end.x = (sel->end.x == 0) ? 0 : a.x;
		sel->end.y = a.y;
	}

	return changed ? EIE_OK : EIE_NOT_AN_ERROR;
}


/// --- FILE_MOVE_LINE_UP ---
int file_move_line_up(File* file, size_t y, Result* result)
{
	result_ok(result);

	if (y == 0) {
		return EIE_NOT_AN_ERROR;
	}

	int ret = vector_swap(&file->lines, y, y - 1);

	if (ret < 0) {
		result_set_error(
			result,
			ERROR_VECTOR,
			"file_move_line_up: error returned by vector_swap");

		return EIE_NOT_FATAL_ERROR;
	}

	file->dirty = 1;

	result_ok(result);

	return EIE_OK;
}


/// --- FILE_MOVE_LINE_DOWN ---
int file_move_line_down(File* file, size_t y, Result* result)
{
	result_ok(result);

	if (y >= file->lines.size - 1) {
		return EIE_NOT_AN_ERROR;
	}

	int ret = vector_swap(&file->lines, y, y + 1);

	if (ret < 0) {
		result_set_error(
			result,
			ERROR_VECTOR,
			"file_move_line_down: error returned by vector_swap");

		return EIE_NOT_FATAL_ERROR;
	}

	file->dirty = 1;

	result_ok(result);

	return EIE_OK;
}


/// --- COMMENT ---
int file_comment_line(
	File* file,
	size_t y,
	const char* comment_fmt,
	ssize_t* move_cursor)
{
	if (!file || !comment_fmt) {
		return EIE_FATAL_ERROR;
	}

	if (y >= file->lines.size) {
		return EIE_NOT_FATAL_ERROR;
	}

	size_t comment_fmt_size = strlen(comment_fmt);

	if (comment_fmt_size == 0) {
		if (move_cursor) {
			*move_cursor = 0;
		}

		return EIE_NOT_AN_ERROR;
	}

	u32string* line_text = file_get_line_text(file, y);

	if (!line_text) {
		return EIE_NOT_FATAL_ERROR;
	}

	size_t indent = u32string_get_indent_size(line_text);
	int is_comment = u32string_is_comment(
		line_text, indent, comment_fmt, comment_fmt_size);

	u32string u32_comment_fmt = u32string_from(comment_fmt);

	if (!is_comment) {
		u32string_push(&u32_comment_fmt, ' ');

		u32string_insert_range_raw(
			line_text,
			indent,
			u32string_into_ptr_const(&u32_comment_fmt),
			comment_fmt_size + 1);

		if (move_cursor) {
			*move_cursor = (ssize_t)(comment_fmt_size + 1);
		}
	}

	else {
		ssize_t index = u32string_find(
			line_text,
			indent,
			u32string_size(line_text),
			&u32_comment_fmt);

		if (index < 0) {
			u32string_free(&u32_comment_fmt);

			if (move_cursor) {
				*move_cursor = 0;
			}

			return EIE_NOT_FATAL_ERROR;
		}

		size_t comment_end = (size_t)index + comment_fmt_size;
		int has_space = comment_end < u32string_size(line_text) &&
			u32string_char(line_text, comment_end) == U' ';

		u32string_remove_range(
			line_text,
			(size_t)index,
			comment_end + (size_t)has_space);

		if (move_cursor) {
			*move_cursor = -((ssize_t)comment_fmt_size + has_space);
		}
	}

	u32string_free(&u32_comment_fmt);

	file_set_line_dirty(file, y);
	file->dirty = 1;
	file->has_dirty_line = 1;

	return EIE_OK;
}


static size_t indent_char_index_for_visual(
	const u32string* line_text, size_t visual_target, size_t tab_size)
{
	size_t visual = 0;
	size_t i = 0;
	size_t size = u32string_size(line_text);

	while (i < size && visual < visual_target) {
		uint32_t c = u32string_char(line_text, i);

		if (c == U' ') {
			visual++;
			i++;
		}

		else if (c == U'\t') {
			size_t width = (tab_size > 0) ? tab_size : 1;
			size_t next = visual + width;

			if (next > visual_target) {
				break;
			}

			visual = next;
			i++;
		}

		else {
			break;
		}
	}

	return i;
}

// helper for file_comment_selection
static int all_lines_comment(
	File* file,
	size_t start,
	size_t end,
	const char* comment_fmt,
	size_t* smallest_indent)
{
	size_t comment_fmt_size = strlen(comment_fmt);
	size_t small = 0;
	int all_lines = 1;
	int saw_non_empty = 0;

	for (size_t i = start; i < end; i++) {
		u32string* line_text = file_get_line_text(file, i);

		if (u32string_is_empty(line_text)) {
			continue;
		}

		// Visual width is used to compare indentation across mixed
		// spaces/tabs; the char index is used for comment detection.
		size_t indent =
			u32string_get_indent(line_text, file->tab_size);

		if (!saw_non_empty) {
			small = indent;
			saw_non_empty = 1;
		}
		else if (indent < small) {
			small = indent;
		}

		size_t indent_index = u32string_get_indent_size(line_text);
		int is_comment = u32string_is_comment(
			line_text, indent_index, comment_fmt, comment_fmt_size);

		if (!is_comment) {
			all_lines = 0;
		}
	}

	if (!saw_non_empty) {
		all_lines = 0;
	}

	if (smallest_indent) {
		*smallest_indent = small;
	}

	return all_lines;
}

static int has_space_after_comment(
	const u32string* line_text, size_t index, size_t comment_fmt_size)
{
	size_t comment_end = index + comment_fmt_size;

	return comment_end < u32string_size(line_text) &&
		u32string_char(line_text, comment_end) == U' ';
}

// helper for file_comment_selection
// here, line_text is supposed to be a commented line
static int
space_after_comment(File* file, size_t y, size_t comment_fmt_size)
{
	u32string* line_text = file_get_line_text(file, y);

	if (!line_text || u32string_is_empty(line_text)) {
		return 0;
	}

	size_t indent = u32string_get_indent_size(line_text);

	return has_space_after_comment(
		line_text, indent, comment_fmt_size);
}

int file_comment_selection(
	File* file,
	Selection* sel,
	const char* comment_fmt,
	size_t cursor_y,
	ssize_t* move_cursor)
{
	if (!file || !sel) {
		return EIE_FATAL_ERROR;
	}

	if (!comment_fmt || strlen(comment_fmt) == 0) {
		if (move_cursor) {
			*move_cursor = 0;
		}

		return EIE_NOT_FATAL_ERROR;
	}

	if (!sel->active) {
		if (move_cursor) {
			*move_cursor = 0;
		}

		return EIE_NOT_AN_ERROR;
	}

	Position a, b;
	selection_normalize(sel, &a, &b);

	if (a.y >= file->lines.size || b.y >= file->lines.size) {
		return EIE_NOT_FATAL_ERROR;
	}

	size_t comment_fmt_size = strlen(comment_fmt);
	size_t smallest_indent = 0;

	int comment = !all_lines_comment(
		file, a.y, b.y + 1, comment_fmt, &smallest_indent);

	if (move_cursor && cursor_y >= a.y && cursor_y <= b.y) {
		int has_space =
			space_after_comment(file, cursor_y, comment_fmt_size);

		*move_cursor = (comment) ? (ssize_t)comment_fmt_size + 1
			: has_space			 ? -((ssize_t)comment_fmt_size + 1)
								 : -((ssize_t)comment_fmt_size);
	}

	int start_has_space =
		space_after_comment(file, a.y, comment_fmt_size);
	int end_has_space =
		space_after_comment(file, b.y, comment_fmt_size);

	ssize_t move_start_sel = (comment) ? (ssize_t)comment_fmt_size + 1
		: start_has_space ? -((ssize_t)comment_fmt_size + 1)
						  : -((ssize_t)comment_fmt_size);

	ssize_t move_end_sel = (comment) ? (ssize_t)comment_fmt_size + 1
		: end_has_space ? -((ssize_t)comment_fmt_size + 1)
						: -((ssize_t)comment_fmt_size);

	u32string u32_comment_fmt = u32string_from(comment_fmt);
	u32string comment_with_space = u32string_from(comment_fmt);
	u32string_push(&comment_with_space, ' ');

	for (size_t i = a.y; i < b.y + 1; i++) {
		u32string* line_text = file_get_line_text(file, i);

		if (!line_text) {
			u32string_free(&u32_comment_fmt);
			u32string_free(&comment_with_space);

			return EIE_NOT_FATAL_ERROR;
		}

		if (comment) {
			// Empty lines have no indentation to preserve. For non-empty
			// lines, insert at the char boundary matching the smallest
			// visual indent (tabs may be multi-column).
			size_t insert_at = u32string_is_empty(line_text)
				? 0
				: indent_char_index_for_visual(
					  line_text, smallest_indent, file->tab_size);

			u32string_insert_range_raw(
				line_text,
				insert_at,
				u32string_into_ptr_const(&comment_with_space),
				comment_fmt_size + 1);
		}

		else {
			// Uncomment at the line's own indentation boundary (not the
			// selection's smallest indent), matching old block/line
			// comment behavior and mixed space/tab indentation.
			size_t indent = u32string_get_indent_size(line_text);

			ssize_t index = u32string_find(
				line_text,
				indent,
				u32string_size(line_text),
				&u32_comment_fmt);

			if (index < 0) {
				// Empty lines are ignored by the "all lines commented"
				// check; skip them instead of corrupting state.
				continue;
			}

			size_t comment_index = (size_t)index;
			int has_space = has_space_after_comment(
				line_text, comment_index, comment_fmt_size);
			size_t comment_end = comment_index + comment_fmt_size;

			u32string_remove_range(
				line_text,
				comment_index,
				comment_end + (size_t)has_space);
		}

		file_set_line_dirty(file, i);
	}

	u32string_free(&u32_comment_fmt);
	u32string_free(&comment_with_space);

	{
		ssize_t start_x = (ssize_t)sel->start.x;
		ssize_t end_x = (ssize_t)sel->end.x;

		if (selection_start_before_end(sel)) {
			start_x += move_start_sel;
			end_x += move_end_sel;
		}
		else {
			end_x += move_start_sel;
			start_x += move_end_sel;
		}

		if (start_x < 0) {
			start_x = 0;
		}
		if (end_x < 0) {
			end_x = 0;
		}

		sel->start.x = (size_t)start_x;
		sel->end.x = (size_t)end_x;
	}

	file->dirty = 1;
	file->has_dirty_line = 1;

	return EIE_OK;
}

static int
delete_within_line(File* file, Position start, Position end)
{
	Line* line = vector_get(&file->lines, start.y);

	if (!line) {
		return -1;
	}

	u32string* line_text = &line->text;

	if (!line_text) {
		return -1;
	}

	size_t size = u32string_size(line_text);
	if (start.x > end.x || end.x > size) {
		return -1;
	}

	size_t new_size = size - (end.x - start.x);
	size_t allocation_size;

	if (checked_u32_allocation_size(new_size, &allocation_size) < 0) {
		errno = EOVERFLOW;
		return -1;
	}

	uint32_t* new_text = NULL;

	if (new_size > 0) {
		new_text = malloc(allocation_size);

		if (!new_text) {
			return -1;
		}

		if (start.x > 0) {
			memcpy(
				new_text,
				u32string_into_ptr_const(line_text),
				start.x * sizeof(*new_text));
		}

		if (size > end.x) {
			memcpy(
				new_text + start.x,
				u32string_into_ptr_const(line_text) + end.x,
				(size - end.x) * sizeof(*new_text));
		}
	}

	u32string_replace_text_raw(line_text, new_text, new_size);

	line->dirty = 1;

	return 0;
}

static int delete_multiline(File* file, Position start, Position end)
{
	errno = 0;

	Line* first_line = vector_get(&file->lines, start.y);

	if (!first_line) {
		return -1;
	}

	u32string* first = &first_line->text;
	u32string* last = file_get_line_text(file, end.y);

	if (!first || !last) {
		return -1;
	}

	size_t last_size = u32string_size(last);
	if (start.x > u32string_size(first) || end.x > last_size) {
		return -1;
	}

	size_t prefix_size = start.x;
	size_t suffix_size = last_size - end.x;

	size_t new_size;
	size_t allocation_size;
	if (checked_size_add(prefix_size, suffix_size, &new_size) < 0 ||
		checked_u32_allocation_size(new_size, &allocation_size) < 0)
	{
		errno = EOVERFLOW;
		return -1;
	}

	uint32_t* new_text = NULL;

	if (new_size > 0) {
		new_text = malloc(allocation_size);

		if (!new_text) {
			return -1;
		}

		if (prefix_size > 0) {
			memcpy(
				new_text,
				u32string_into_ptr_const(first),
				prefix_size * sizeof(*new_text));
		}

		if (suffix_size > 0) {
			memcpy(
				new_text + prefix_size,
				u32string_into_ptr_const(last) + end.x,
				suffix_size * sizeof(*new_text));
		}
	}

	u32string_replace_text_raw(first, new_text, new_size);

	first_line->dirty = 1;

	for (size_t y = start.y + 1; y <= end.y; y++) {
		vector_remove_and_destroy(&file->lines, start.y + 1);
	}

	return 0;
}

int file_delete_selection(File* file, Selection* sel, Result* result)
{
	result_ok(result);

	if (!file) {
		result_set_error(
			result,
			ERROR_NULL_POINTER,
			"file_delete_selection: file is a null pointer");

		return EIE_FATAL_ERROR;
	}

	if (!sel) {
		result_set_error(
			result,
			ERROR_NULL_POINTER,
			"file_delete_selection: sel is a null pointer");

		return EIE_FATAL_ERROR;
	}

	if (!sel->active) {
		return EIE_NOT_AN_ERROR; // not an error
	}

	Position a, b;
	selection_normalize(sel, &a, &b);

	if (a.y >= file->lines.size || b.y >= file->lines.size) {
		result_set_error(
			result,
			ERROR_INDEX_OUT_OF_BOUNDS,
			"file_delete_selection: selection line is outside the "
			"file");
		return EIE_FATAL_ERROR;
	}

	const u32string* first_line = file_get_line_text_const(file, a.y);
	const u32string* last_line = file_get_line_text_const(file, b.y);
	if (a.x > u32string_size(first_line) ||
		b.x > u32string_size(last_line))
	{
		result_set_error(
			result,
			ERROR_INDEX_OUT_OF_BOUNDS,
			"file_delete_selection: selection column is outside the "
			"line");
		return EIE_FATAL_ERROR;
	}

	if (position_equal(&a, &b)) {
		return EIE_NOT_AN_ERROR;
	}

	if (a.y == b.y) {
		if (delete_within_line(file, a, b) < 0) {
			result_set_error(
				result,
				ERROR_MALLOC,
				"file_delete_selection: out of memory");

			return EIE_NOT_FATAL_ERROR;
		}
	}

	else {
		if (delete_multiline(file, a, b) < 0) {
			if (errno == EOVERFLOW) {
				result_set_error(
					result,
					ERROR_FILE_TOO_LARGE,
					"file_delete_selection: resulting line is too "
					"large");
			}
			else {
				result_set_error(
					result,
					ERROR_MALLOC,
					"file_delete_selection: out of memory");
			}

			return EIE_NOT_FATAL_ERROR;
		}
	}

	file->dirty = 1;
	file->has_dirty_line = 1;

	selection_clear(sel);

	result_ok(result);

	return EIE_OK;
}


/// --- COPY/PASTE ---
int file_copy_selection(
	const File* file,
	Clipboard* cb,
	const Selection* sel,
	Result* result)
{
	result_ok(result);

	if (!file || !cb || !sel) {
		result_set_error(
			result,
			ERROR_INVALID_ARGUMENT,
			"file_copy_selection: file, clipboard or selection is "
			"NULL");
		return EIE_FATAL_ERROR;
	}

	if (!sel->active) {
		return EIE_NOT_AN_ERROR;
	}

	Position a, b;
	selection_normalize(sel, &a, &b);

	if (position_equal(&a, &b)) {
		return EIE_NOT_AN_ERROR;
	}

	if (a.y > b.y || a.y >= file->lines.size ||
		b.y >= file->lines.size)
	{
		result_set_error(
			result,
			ERROR_INDEX_OUT_OF_BOUNDS,
			"file_copy_selection: selection line is outside the "
			"file");
		return EIE_NOT_FATAL_ERROR;
	}

	size_t total_size = 0;

	for (size_t y = a.y; y <= b.y; y++) {
		const u32string* line_text =
			file_get_line_text_const(file, y);

		if (!line_text) {
			result_set_error(
				result,
				ERROR_NULL_POINTER,
				"file_copy_selection: line_text is a null pointer");

			return EIE_NOT_FATAL_ERROR;
		}

		size_t start = (y == a.y) ? a.x : 0;
		size_t end = (y == b.y) ? b.x : u32string_size(line_text);
		size_t line_size = u32string_size(line_text);
		if (start > end || end > line_size) {
			result_set_error(
				result,
				ERROR_INDEX_OUT_OF_BOUNDS,
				"file_copy_selection: selection column is outside "
				"the line");
			return EIE_NOT_FATAL_ERROR;
		}

		if (checked_size_add(total_size, end - start, &total_size) <
			0)
		{
			result_set_error(
				result,
				ERROR_FILE_TOO_LARGE,
				"file_copy_selection: selection is too large");
			return EIE_NOT_FATAL_ERROR;
		}

		if (y < b.y &&
			checked_size_add(total_size, 1, &total_size) < 0)
		{
			result_set_error(
				result,
				ERROR_FILE_TOO_LARGE,
				"file_copy_selection: selection is too large");
			return EIE_NOT_FATAL_ERROR;
		}
	}

	size_t allocation_size;
	if (checked_u32_allocation_size(total_size, &allocation_size) < 0)
	{
		result_set_error(
			result,
			ERROR_FILE_TOO_LARGE,
			"file_copy_selection: selection is too large");
		return EIE_NOT_FATAL_ERROR;
	}

	uint32_t* cb_text = NULL;

	if (total_size > 0) {
		cb_text = malloc(allocation_size);

		if (!cb_text) {
			result_set_error(
				result,
				ERROR_MALLOC,
				"file_copy_selection: out of memory");

			return EIE_NOT_FATAL_ERROR;
		}

		size_t pos = 0;

		for (size_t y = a.y; y <= b.y; y++) {
			const u32string* line_text =
				file_get_line_text_const(file, y);

			size_t start = (y == a.y) ? a.x : 0;
			size_t end = (y == b.y) ? b.x : u32string_size(line_text);

			size_t size = end - start;

			if (size > 0) {
				memcpy(
					cb_text + pos,
					u32string_into_ptr_const(line_text) + start,
					size * sizeof(*cb_text));
			}

			pos += size;

			if (y < b.y) {
				cb_text[pos++] = U'\n';
			}
		}
	}

	u32string_replace_text_raw(&cb->text, cb_text, total_size);

	result_ok(result);

	return EIE_OK;
}

static int paste_inline(
	File* file, const Clipboard* cb, Cursor* c, Result* result)
{
	Line* line = vector_get(&file->lines, c->pos.y);

	if (!line) {
		result_set_error(
			result,
			ERROR_INDEX_OUT_OF_BOUNDS,
			"paste_inline: cursor line is outside the file");
		return EIE_NOT_FATAL_ERROR;
	}

	u32string* line_text = &line->text;

	u32string_insert_range_raw(
		line_text,
		c->pos.x,
		u32string_into_ptr_const(&cb->text),
		u32string_size(&cb->text));

	c->pos.x += u32string_size(&cb->text);
	line->dirty = 1;

	return EIE_OK;
}

static void line_append_or_replace(
	u32string* line, const uint32_t* text, size_t size)
{
	if (u32string_is_empty(line)) {
		u32string_replace_text_raw_copy(line, text, size);
	}

	else {
		u32string_append_raw(line, text, size);
	}
}

static void insert_first_segment(
	File* file, size_t first_index, size_t size, const Clipboard* cb)
{
	Line* prefix = vector_get(&file->lines, first_index);

	u32string* prefix_text = &prefix->text;

	line_append_or_replace(
		prefix_text, u32string_into_ptr_const(&cb->text), size);

	prefix->dirty = 1;
}

static void insert_middle_segment(
	File* file,
	size_t start,
	size_t index,
	size_t size,
	const Clipboard* cb)
{
	u32string new_text = u32string_from_raw_copy(
		u32string_into_ptr_const(&cb->text) + start, size);

	Line new_line = line_with_text(new_text);
	new_line.dirty = 1;

	vector_insert(&file->lines, index, &new_line);
}

// helper to append a suffix
static void
append_suffix(File* file, u32string* dst, size_t suffix_index)
{
	u32string* suffix = file_get_line_text(file, suffix_index);

	if (!u32string_is_empty(suffix)) {
		u32string_append_raw(
			dst,
			u32string_into_ptr_const(suffix),
			u32string_size(suffix));
	}
}

static void finish_last_line(
	File* file,
	size_t start,
	size_t last_index,
	const Clipboard* cb,
	Cursor* c)
{
	size_t clipboard_size = u32string_size(&cb->text);

	// there is a last segment to handle
	if (start < clipboard_size) {
		size_t size = clipboard_size - start;

		u32string last_text = u32string_from_raw_copy(
			u32string_into_ptr_const(&cb->text) + start, size);

		c->pos.y = last_index + 1;
		c->pos.x = u32string_size(&last_text);

		Line last_line = line_with_text(last_text);
		last_line.dirty = 1;

		append_suffix(file, &last_line.text, last_index + 1);

		vector_insert(&file->lines, last_index + 1, &last_line);

		vector_remove_and_destroy(&file->lines, last_index + 2);
	}

	// clipboard ends with '\n', so there is no last segment
	// but we still need to deal with the last line inserted by
	// file_insert_newline

	else {
		Line* last_line = vector_get(&file->lines, last_index);

		c->pos.y = last_index + 1;
		c->pos.x = 0;
		last_line->dirty = 1;
	}
}


static int paste_multiline(
	File* file, const Clipboard* cb, Cursor* c, Result* result)
{
	size_t clipboard_size = u32string_size(&cb->text);
	size_t first_line_y = c->pos.y;
	size_t lines_added = 0;
	size_t start = 0;

	if (file_insert_newline(file, c->pos, result) < 0) {
		return EIE_NOT_FATAL_ERROR;
	}

	int first = 1;

	for (size_t i = 0; i < clipboard_size; i++) {
		if (u32string_char(&cb->text, i) == U'\n') {
			size_t size = i - start;

			if (first) {
				insert_first_segment(file, first_line_y, size, cb);

				first = 0;
			}

			// middle lines
			else {
				insert_middle_segment(
					file,
					start,
					first_line_y + lines_added + 1,
					size,
					cb);

				lines_added++;
			}

			start = i + 1;
		}
	}

	finish_last_line(file, start, first_line_y + lines_added, cb, c);

	return EIE_OK;
}


/// --- MONSTER ---
int file_paste_clipboard(
	File* file, const Clipboard* cb, Cursor* c, Result* result)
{
	result_ok(result);

	if (!file || !cb || !c) {
		result_set_error(
			result,
			ERROR_INVALID_ARGUMENT,
			"file_paste_clipboard: file, clipboard or cursor is "
			"NULL");
		return EIE_FATAL_ERROR;
	}

	if (u32string_is_empty(&cb->text)) {
		return EIE_NOT_AN_ERROR;
	}

	size_t nl = clipboard_count_newlines(cb);

	int ret;

	if (nl == 0) {
		ret = paste_inline(file, cb, c, result);

		if (ret < 0) {
			return ret;
		}
	}

	else {
		ret = paste_multiline(file, cb, c, result);

		if (ret < 0) {
			return ret;
		}
	}


	file->dirty = 1;
	file->has_dirty_line = 1;

	result_ok(result);

	return ret;
}


/// --- SELECT ---
int file_select_line(
	const File* file,
	size_t y,
	Selection* sel,
	int select_line_selects_next)
{
	if (y >= file->lines.size) {
		return EIE_NOT_FATAL_ERROR;
	}

	const u32string* line = file_get_line_text_const(file, y);

	sel->active = 1;
	sel->start.y = y;
	sel->start.x = 0;

	size_t lines = file->lines.size;
	int select_after =
		(select_line_selects_next && lines > 1 && y < lines - 1);

	sel->end = (select_after) ? (Position){0, y + 1}
							  : (Position){u32string_size(line), y};

	return EIE_OK;
}

int file_select_all_file(const File* file, Selection* sel)
{
	if (file->lines.size == 0) {
		sel->active = 0;

		return EIE_NOT_AN_ERROR;
	}

	const u32string* last_line_text =
		file_get_line_text_const(file, file->lines.size - 1);

	if (!last_line_text) {
		return EIE_NOT_FATAL_ERROR;
	}

	size_t last_size = u32string_size(last_line_text);

	sel->active = 1;
	sel->start.x = 0;
	sel->end.x = last_size;
	sel->start.y = 0;
	sel->end.y = file->lines.size - 1;

	return EIE_OK;
}
