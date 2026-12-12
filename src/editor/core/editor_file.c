/// @file editor_file.c
///
/// @brief Implementation of @b EditorFile
///
/// Contains some documentation about static functions
/// and details about the implementation of some public functions
///
/// @subsection null About preconditions
///
/// Since most of the functions require the pointers passed
/// to them to be non-null, i'll add preconditions only to
/// to those that allow one or more of their arguments to
/// be null.
///
/// @subsection a About monitoring handlers
///
/// The handlers/callback that are invoked when a monitoring
/// event occurs should only change the @b EditorFile's internal
/// externally_* flags. Other changes should take place
/// in higher-level functions.
///
/// @author nyoxon
/// @date 2026


#ifdef __FreeBSD__
#include <sys/event.h>
#include <sys/time.h>
#include <libgen.h>
#else
#include <sys/inotify.h>
#endif
#include <sys/stat.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <fcntl.h>
#include <assert.h>
#include <ctype.h>

#include "editor/core/editor_file.h"
#include "editor/core/history.h"
#include "util/debug/error.h"
#include "util/types/vector.h"
#include "util/files.h"


/// @brief Check if the given filename has a known extension
///
/// Iterates over the Editor::lang_plugins_data, more
/// specifically regarding the @b language_rules in
/// EditorFile::language, and stop when finding the
/// first language that encompasses the extension present
/// in filename.
///
/// The order in which the languages appear within the
/// @b Vector is not necessarily arbritary, rather it
/// follows the order present in the configuration file.
///
/// Depends on a function implemented in files.c which
/// does the dirty work of fetching an extension
/// inside a string and comparing it to the extensions
/// defines inside the language_rules.
///
/// Called by @b editor_file_set_lang_plugin
///
/// @param filename A filename, which may or may not
/// contain an extension
///
/// @param lang_plugins_data Editor::lang_plugins_data
///
/// @return The position, inside Editor::lang_plugins_data,
/// of the first language found or a negative value if
/// no language emcompasses the extension or the filename
/// does not actually have an extension
static ssize_t check_has_extension(
	const char* filename, const Vector* lang_plugins_data);


/// @brief Check if the given filename has a know reserved name
///
/// Iterates over the Editor::lang_plugins_data, more
/// specifically regarding the @b language_rules in
/// EditorFile::language, and stop when finding the
/// first language that encompasses the reserved name present
/// in filename.
///
/// The order in which the languages appear within the
/// @b Vector is not necessarily arbritary, rather it
/// follows the order present in the configuration file.
///
/// Called by @b editor_file_set_lang_plugin
///
/// @param filename A filename
///
/// @param lang_plugins_data Editor::lang_plugins_data
///
/// @return The position, inside Editor::lang_plugins_data,
/// of the first language found or a negative value if
/// no language considers the name as a reserved one
static ssize_t check_has_reserved_filename(
	const char* filename, const Vector* lang_plugins_data);


/// @details Crashes the program if the options is a null pointer
EditorFile editor_file_prototype(const EditorFileOptions* options)
{
	assert(options != NULL);

	EditorFile ef = {0};

	ef.type = EDITOR_FILE_PROTOTYPE;
	ef.proto_data = (EditorFilePrototypeData){*options};

	return ef;
}


/// @details
///
/// The execution of this function occurs in the following way:
///
/// - Checks whether the passed @b ef is a prototype and
/// creates local variables containing the contents
/// of EditorFilePrototypeData::options for convenience.
/// If the file is not a prototype, the program crashes.
///
/// - Creates an @b FileOptions and calls @b file_open
/// in order to initialize the file. If the calling
/// of @b file_open fails, the function propagates the error
/// returned by the function (and set the reason in @b Result)
///
/// - Tries associating a language plugin with the file.
/// This happens using the filename found in the initialization
/// settings, specifically by using the extensions and
/// reserved names defined by the plugin. Obviously, the
/// user can change the language that the file uses, but this
/// association occurs in initialization-time for convenience.
/// If any association occurs, the file's tokens are
/// created for the first time.
/// No errors can occur at this stage.
///
/// - Tries associating a watcher, from the file-watching
/// mechanism, to the file, in addition to acquiring the
/// file's metadata for the first time.
/// No errors can occur at this stage.
///
/// - Set the EditorFile::readonly property of the file.
/// Basically, if the init config says that the file
/// should be readonly, the file will be readonly.
/// However, additions verifications must be done
/// in order to set a file as writeable, given that
/// the user might not have write permissions over
/// the file in the filesystem. This approach was chosen
/// to maintain consistency with the user's filesystem,
/// but another approach
/// would be to allow the user to edit the file,
/// but without letting them save its contents, in other words,
/// creating an internal file.
///
/// At one point, I considered creating a "clone" cmd command
/// which would create a clone file of the actual one,
/// and setting this new file as writeable, but
/// it would be overkill to build a command for this when
/// the user can simply copy the file's contents and create a
/// new one with that content (says the same guy who created
/// quit, quits and quit!).
///
/// And what if the user does not have read permission? Well,
/// since this step occurs after the file has been initialized,
/// which involves reading the file, if the functions
/// execution flow reaches this point, then the user
/// must have read permission, given that @b file_open fails
/// if the user does not have read permission.
/// No errors can occurs at this stage.
///
/// - Initializes the undo/redo stacks if and only if the
/// file is not readonly
/// The program will crash if the stacks initialization fails.
///
/// - Final initialization: set the type of the file
/// to loaded and other stuff
/// No errors.
int editor_file_open(
	EditorFile* ef, // a prototype
	const Vector* lang_plugins_data,
	Result* result)
{
	result_ok(result);
	// you must check the type before calling this function
	assert(ef->type == EDITOR_FILE_PROTOTYPE);

	EditorFileOptions options = ef->proto_data.options;

	const char* path = options.path;
	size_t tab_size = options.default_tab_size;
	int use_spaces = options.default_use_spaces;
	int readonly = options.readonly;

	ef->watch_descriptor = -1;
	ef->watch_file_descriptor = -1;

	int file_watch_fd = options.file_watch_fd;
	ef->file_watch_fd = file_watch_fd;


	// --- FILE_OPEN ---
	FileOptions foptions = {
		.path = path, .use_spaces = use_spaces, .tab_size = tab_size};

	if (file_open(&ef->file, &foptions, result) < 0) {
		return -1;
	}


	ef->lexer = NULL;
	ef->language = NULL;
	ef->tokenized = 0;

	{
		char filename[PATH_MAX_LENGTH];

		if (path) {
			get_filename_after_last_slash(filename, path);
		}

		// --- LOAD PLUGINS ---
		editor_file_set_lang_plugin(
			ef, (path) ? filename : path, lang_plugins_data);
	}


	// --- FILE WATCH ---
	if (path != NULL) {
		editor_file_set_watcher(ef, path, file_watch_fd);

		int exists = file_exists(path);

		if (exists) {
			editor_file_update_metadata(ef);

			ef->internal = 0;
		}

		else {
			ef->new_file = 1;
			ef->metadata = (FileMetadata){0};
		}
	}

	else {
		ef->new_file = 1;
		ef->watch_descriptor = -1;
		ef->metadata = (FileMetadata){0};
	}


	// --- READONLY ---

	// there is at least read permission, otherwise
	// the function would have returned at file_open
	if (!ef->new_file) {
		int fd = open(path, O_WRONLY);

		if (fd < 0) {
			ef->readonly = 1;
		}

		else {
			ef->readonly = readonly;
			close(fd);
		}
	}

	else {
		ef->readonly = readonly;
	}


	// --- UNDO/REDO STACKS ---

	size_t capacity = (ef->readonly) ? 0 : HISTORY_CAPACITY;

	stack_init(
		&ef->undo,
		capacity,
		sizeof(Operation),
		vector_operation_destroy);

	stack_init(
		&ef->redo,
		capacity,
		sizeof(Operation),
		vector_operation_destroy);


	// --- OTHER INIT ---
	ef->type = EDITOR_FILE_LOADED;

	ef->cursor = (Cursor){POS_ZERO, 0};
	ef->view = (View){0, 0};

	ef->replace_pattern = u32string_new();
	ef->replace_text = u32string_new();
	ef->replace = 0;

	ef->externally_modified = 0;
	ef->externally_deleted = 0;
	ef->externally_moved_from = 0;
	ef->externally_attrib_changed = 0;

	return 0;
}


void editor_file_free(EditorFile* ef)
{
	if (!ef || ef->type == EDITOR_FILE_PROTOTYPE) {
		return;
	}

	if (ef->watch_descriptor >= 0 && ef->file_watch_fd >= 0) {
		editor_file_del_watcher(ef, ef->file_watch_fd);
	}

	file_free(&ef->file);
	stack_free(&ef->undo);
	stack_free(&ef->redo);

	if (ef->replace) {
		u32string_free(&ef->replace_text);
		u32string_free(&ef->replace_pattern);
	}
}


static ssize_t check_has_extension(
	const char* filename, const Vector* lang_plugins_data)
{
	if (!filename) {
		return -1;
	}

	for (size_t i = 0; i < lang_plugins_data->size; i++) {
		const LangPluginData* data =
			vector_get_const(lang_plugins_data, i);

		for (size_t j = 0; j < data->language->extension_count; j++) {
			if (has_extension(
					filename, data->language->extensions[j]))
			{
				return i;
			}
		}
	}

	return -1;
}


static ssize_t check_has_reserved_filename(
	const char* filename, const Vector* lang_plugins_data)
{
	if (!filename) {
		return -1;
	}

	for (size_t i = 0; i < lang_plugins_data->size; i++) {
		const LangPluginData* data =
			vector_get_const(lang_plugins_data, i);

		if (!data->language->reserved_filenames ||
			data->language->reserved_filename_count == 0)
		{
			continue;
		}

		for (size_t j = 0;
			 j < data->language->reserved_filename_count;
			 j++)
		{
			if (strcmp(
					filename,
					data->language->reserved_filenames[j]) == 0)
			{
				return i;
			}
		}
	}

	return -1;
}


/// @details First look for extensions, then for
/// reserved names
void editor_file_set_lang_plugin(
	EditorFile* ef,
	const char* filename,
	const Vector* lang_plugins_data)
{
	if (filename && lang_plugins_data) {
		ssize_t index =
			check_has_extension(filename, lang_plugins_data);


		if (index >= 0) {
			const LangPluginData* data =
				vector_get_const(lang_plugins_data, index);

			ef->lexer = data->lexer;
			ef->language = data->language;
			ef->tokenized = 0;

			file_set_has_dirty_line(&ef->file);
			file_set_all_lines_dirty(&ef->file);

			return;
		}

		index =
			check_has_reserved_filename(filename, lang_plugins_data);

		if (index >= 0) {
			const LangPluginData* data =
				vector_get_const(lang_plugins_data, index);

			ef->lexer = data->lexer;
			ef->language = data->language;
			ef->tokenized = 0;

			file_set_has_dirty_line(&ef->file);
			file_set_all_lines_dirty(&ef->file);

			return;
		}
	}
}


/// @details The tokens are not recreated here; the function
/// simply modifies the state variables within @b EditorFile::file
/// so that the tokens are subsequently created in the
/// natural course of events
int editor_file_change_lang(
	EditorFile* ef,
	const char* lang_name,
	const Vector* lang_plugins_data)
{
	if (lang_name && lang_plugins_data) {
		for (size_t i = 0; i < lang_plugins_data->size; i++) {
			const LangPluginData* data =
				vector_get_const(lang_plugins_data, i);

			if (data->language &&
				strcmp(lang_name, data->language->name) == 0)
			{
				ef->language = data->language;
				ef->lexer = data->lexer;
				ef->tokenized = 0;

				file_set_has_dirty_line(&ef->file);
				file_set_all_lines_dirty(&ef->file);

				return 0;
			}
		}
	}

	return -1;
}


void editor_file_set_watcher(
	EditorFile* ef, const char* filename, int file_watch_fd)
{
	if (!filename || file_watch_fd < 0) {
		return;
	}

	// the watcher is placed on the parent directory because
	// the editor may handle files that do not yet exist,
	// and in that case, it's not possible to place a watcher
	// on a non-existent file.
#ifdef __FreeBSD__
	struct kevent change;

	if (ef->watch_descriptor < 0) {
		char* absolute = absolute_parent_directory(filename);

		if (!absolute) {
			return;
		}

		int dirfd = open(absolute, O_RDONLY | O_DIRECTORY);

		free(absolute);

		if (dirfd < 0) {
			return;
		}

		EV_SET(
			&change,
			dirfd,
			EVFILT_VNODE,
			EV_ADD | EV_CLEAR,
			NOTE_WRITE | NOTE_DELETE | NOTE_RENAME | NOTE_ATTRIB,
			0,
			NULL);

		if (kevent(file_watch_fd, &change, 1, NULL, 0, NULL) < 0) {
			close(dirfd);

			return;
		}

		ef->watch_descriptor = dirfd;
	}

	if (ef->watch_file_descriptor < 0) {
		int filefd = open(filename, O_RDONLY);

		if (filefd < 0) {
			return;
		}

		EV_SET(
			&change,
			filefd,
			EVFILT_VNODE,
			EV_ADD | EV_CLEAR,
			NOTE_WRITE | NOTE_DELETE | NOTE_RENAME | NOTE_ATTRIB,
			0,
			NULL);

		if (kevent(file_watch_fd, &change, 1, NULL, 0, NULL) == 0) {
			ef->watch_file_descriptor = filefd;
		}

		else {
			close(filefd);
		}
	}
#else
	char* absolute = absolute_parent_directory(filename);

	ef->watch_descriptor = inotify_add_watch(
		file_watch_fd,
		absolute,
		IN_CREATE |			 // a file with the same name was created
			IN_MOVED_TO |	 // someone did "mv something actual_file"
			IN_MOVED_FROM |	 // someone did "mv actual_file somewhere"
			IN_CLOSE_WRITE | // the file was modified
			IN_DELETE |		 // the file was deleted
			IN_ATTRIB |		 // the rw permissions were changed
			IN_MODIFY);

	free(absolute);
#endif
}


void editor_file_refresh_file_watcher(
	EditorFile* ef, int file_watch_fd)
{
#ifdef __FreeBSD__
	if (!ef || file_watch_fd < 0) {
		return;
	}

	if (ef->watch_file_descriptor >= 0) {
		struct kevent change;

		EV_SET(
			&change,
			ef->watch_file_descriptor,
			EVFILT_VNODE,
			EV_DELETE,
			0,
			0,
			NULL);

		kevent(file_watch_fd, &change, 1, NULL, 0, NULL);
		close(ef->watch_file_descriptor);

		ef->watch_file_descriptor = -1;
	}

	if (ef->watch_descriptor >= 0) {
		editor_file_set_watcher(ef, ef->file.absolute, file_watch_fd);
	}
#else
	(void)ef;
	(void)file_watch_fd;
#endif
}


void editor_file_del_watcher(EditorFile* ef, int file_watch_fd)
{
	if (ef->watch_descriptor < 0 || file_watch_fd < 0) {
		return;
	}

#ifdef __FreeBSD__
	struct kevent change;

	EV_SET(
		&change,
		ef->watch_descriptor,
		EVFILT_VNODE,
		EV_DELETE,
		0,
		0,
		NULL);

	kevent(file_watch_fd, &change, 1, NULL, 0, NULL);
	close(ef->watch_descriptor);

	if (ef->watch_file_descriptor >= 0) {
		EV_SET(
			&change,
			ef->watch_file_descriptor,
			EVFILT_VNODE,
			EV_DELETE,
			0,
			0,
			NULL);

		kevent(file_watch_fd, &change, 1, NULL, 0, NULL);
		close(ef->watch_file_descriptor);

		ef->watch_file_descriptor = -1;
	}
#else
	inotify_rm_watch(file_watch_fd, ef->watch_descriptor);
#endif
	ef->watch_descriptor = -1; // important
}


/// @details The function fails silently if the
/// stat syscall fails
void editor_file_update_metadata(EditorFile* ef)
{
	struct stat st;

	if (stat(ef->file.absolute, &st) == 0) {
		ef->metadata.inode = st.st_ino;
		ef->metadata.mtime = st.st_mtim;
		ef->metadata.size = st.st_size;
	}
}


/// @details The file has been externally modified
/// if the stat syscall fails or if the actual metadata
/// of the file differs from the saved metadata
/// EditorFile::metadata
void handle_file_modified(EditorFile* ef)
{
	struct stat st;

	if (stat(ef->file.absolute, &st) < 0) {
		ef->externally_modified = 1;
		return;
	}

	if (st.st_mtim.tv_sec != ef->metadata.mtime.tv_sec ||
		st.st_mtim.tv_nsec != ef->metadata.mtime.tv_nsec ||
		st.st_size != ef->metadata.size ||
		st.st_ino != ef->metadata.inode)
	{
		ef->externally_modified = 1;
	}
}


/// @details If deleted, the file is set as a new file,
/// however this can be problematic due to race conditions.
/// A file with the same name may be created immediately
/// after the delete notification is processed and before
/// the next iteration
void handle_file_deleted(EditorFile* ef, int file_watch_fd)
{
#ifdef __FreeBSD__
	(void)file_watch_fd;
#endif
	// dunno if removing the watcher here is the best approach

	// given that a user, upon realizing the file has been
	// deleted, might keep an internal file with the same name,
	// it might be worth keeping the watcher alive and only
	// deleting it if the user decides to close the file
#ifndef __FreeBSD__
	editor_file_del_watcher(ef, file_watch_fd);
#endif

	ef->externally_deleted = 1;
}


/// @details If moved from, the file is set as a new file,
/// however this can be problematic due to race conditions
void handle_file_moved_from(EditorFile* ef, int file_watch_fd)
{
#ifdef __FreeBSD__
	(void)file_watch_fd;
#endif
	if (ef->readonly) {
		return;
	}

	// dunno if removing the watcher here is the best approach

	// given that a user, upon realizing the file has been
	// moved, might keep an internal file with the same name,
	// it might be worth keeping the watcher alive and only
	// deleting it if the user decides to close the file
#ifndef __FreeBSD__
	editor_file_del_watcher(ef, file_watch_fd);
#endif

	ef->externally_moved_from = 1;
}


void handle_file_moved_into(EditorFile* ef)
{
	if (ef->readonly) {
		return;
	}

	// The editor itself saves through a rename, which also produces
	// a moved-into notification. Comparing against the metadata
	// stored after the save distinguishes it from an external move.
	handle_file_modified(ef);
}


/// @details I don't recall the exact technique used
/// here, but it is something along the lines
/// "do it now, apologize later".
/// Someone could use the stat syscall in order
/// to find the user permissions over the file,
/// but is much more simply just try to open
/// the file as writeonly or readonly. The problem
/// with this is that the open syscall may return
/// other errors besides that one we desire,
/// although... i don't care :(
void handle_file_attrib_changed(EditorFile* ef)
{
	if (ef->readonly) {
		int fd = open(ef->file.absolute, O_RDONLY);

		if (fd < 0) {
			ef->externally_attrib_changed = 1;

			return;
		}

		close(fd);
	}

	else {
		int fd = open(ef->file.absolute, O_RDONLY);

		if (fd < 0) {
			ef->readonly = 1; // necessary
			ef->externally_attrib_changed = 1;

			return;
		}

		close(fd);

		fd = open(ef->file.absolute, O_WRONLY);

		if (fd < 0) {
			ef->externally_attrib_changed = 1;

			return;
		}

		close(fd);
	}
}


/// @details Just set as externally modified
void handle_file_create(EditorFile* ef, int file_watch_fd)
{
	if (!ef->new_file) {
		return;
	}

	ef->externally_modified = 1;

	if (ef->watch_descriptor < 0) {
		editor_file_set_watcher(ef, ef->file.absolute, file_watch_fd);
	}
}


/// @details Propagates the error of @b file_sync if any
///
/// All the other operations, as clearing the stacks or
/// setting the cursor to O are necessary because the file
/// might change drastically; while, attempting to maintain
/// consistency with the old values could be desirable,
/// im simply going to ignore that
int editor_file_sync(EditorFile* ef, Result* result)
{
	result_ok(result);

	if (!ef) {
		result_set_error(
			result,
			ERROR_INVALID_ARGUMENT,
			"editor_file_sync: ef is NULL");

		return EIE_FATAL_ERROR;
	}

	if (!ef->file.filename || ef->new_file || ef->internal) {
		return EIE_NOT_AN_ERROR;
	}

	int ret = file_sync(&ef->file, result);

	if (ret < 0) {
		return ret;
	}

	ef->cursor = (Cursor){POS_ZERO, 0};

	stack_clear(&ef->undo);
	stack_clear(&ef->redo);

	editor_file_update_metadata(ef);

	if (ef->lexer) {
		file_create_tokens(&ef->file, ef->lexer);
		ef->tokenized = 1;
	}

	ef->externally_modified = 0;
	ef->externally_moved_from = 0;
	ef->externally_deleted = 0;
	ef->externally_attrib_changed = 0;

	return EIE_OK;
}


int editor_file_changed(const EditorFile* ef)
{
	return ef->externally_deleted || ef->externally_moved_from ||
		ef->externally_modified || ef->externally_attrib_changed;
}


void editor_file_set_readonly(EditorFile* ef)
{
	if (ef->undo.capacity > 0) {
		stack_free(&ef->undo);
		stack_free(&ef->redo);

		stack_init(
			&ef->undo,
			0,
			sizeof(Operation),
			vector_operation_destroy);

		stack_init(
			&ef->redo,
			0,
			sizeof(Operation),
			vector_operation_destroy);
	}

	ef->readonly = 1;
}

int editor_file_set_writeable(EditorFile* ef)
{
	const char* path = ef->file.absolute;

	// i don't know what the use would be, but it is
	// allowed.
	if (!path) {
		ef->readonly = 0;
		goto end;
	}

	else {
		int fd = open(path, O_WRONLY);

		if (fd < 0) {
			return -1;
		}

		else {
			ef->readonly = 0;

			close(fd);
			goto end;
		}
	}

end:
	if (ef->undo.capacity == 0) {
		stack_free(&ef->undo);
		stack_free(&ef->redo);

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
	}

	return 0;
}


void editor_file_create_tokens(EditorFile* ef)
{
	if (!ef || ef->type == EDITOR_FILE_PROTOTYPE || !ef->lexer ||
		ef->tokenized)
	{
		return;
	}
	file_create_tokens(&ef->file, ef->lexer);
	ef->tokenized = 1;
}

void editor_file_recalculate_tokens(
	EditorFile* ef, ssize_t* start, ssize_t* end)
{
	if (!ef || ef->type == EDITOR_FILE_PROTOTYPE || !ef->lexer ||
		!ef->tokenized)
	{
		return;
	}
	file_recalculate_tokens(&ef->file, ef->lexer, start, end);
}

void editor_file_destroy_tokens(EditorFile* ef)
{
	if (!ef || ef->type == EDITOR_FILE_PROTOTYPE) {
		return;
	}
	/* tokens are no longer stored per line; nothing to free */
	ef->tokenized = 0;
}

int editor_file_tokenize_line(
	EditorFile* ef,
	size_t y,
	struct token* tokens,
	size_t max_tokens,
	size_t* ntokens)
{
	if (!ef || ef->type == EDITOR_FILE_PROTOTYPE || !ef->lexer) {
		if (ntokens) {
			*ntokens = 0;
		}
		return 0;
	}
	size_t n = file_tokenize_line(
		&ef->file, ef->lexer, y, tokens, max_tokens);
	if (ntokens) {
		*ntokens = n;
	}
	return 1;
}

void editor_file_prepare_tokenize_range(
	EditorFile* ef, size_t start_y)
{
	if (!ef || ef->type == EDITOR_FILE_PROTOTYPE || !ef->lexer) {
		return;
	}
	file_prepare_tokenize_range(&ef->file, ef->lexer, start_y);
}

int editor_file_tokenize_line_prepared(
	EditorFile* ef,
	size_t y,
	struct token* tokens,
	size_t max_tokens,
	size_t* ntokens)
{
	if (!ef || ef->type == EDITOR_FILE_PROTOTYPE || !ef->lexer) {
		if (ntokens) {
			*ntokens = 0;
		}
		return 0;
	}
	size_t n = file_tokenize_line_prepared(
		&ef->file, ef->lexer, y, tokens, max_tokens);
	if (ntokens) {
		*ntokens = n;
	}
	return 1;
}
