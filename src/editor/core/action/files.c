/// @file files.c
///
/// @brief Implementation of the actions
///
/// @subsection Warning
///
/// Care must be taken if there is a pointer within a
/// function that refers to some @b EditorFile within
/// Editor::files and this function modifies that same
/// vector in some way, because altering the @b Vector
/// means potentially reallocating the memory
/// location to which Vector::data points to a different
/// location, and consequently, that pointer inside the
/// function now points to god only knows what.
///
/// For example, if you have a pointer to files[1] before
/// calling, for example, @b vector_push, you'll need to
/// update the pointer after it or the world will explode
///
/// The truth is that I figured this out the hard way :D


#include <fcntl.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
#include <errno.h>

#include "editor/core/action.h"
#include "util/files.h"

static void clean(Editor* editor)
{
	editor_selection_clear(editor);

	if (editor->debug_mode) {
		log_write(&editor->log, "clean: SUCCESS");
	}
}


// --- EDITOR FILE ---

/// @details First check the index and then
/// get the EditorFile in that position
///
/// If the EditorFile is a prototype, the file
/// is initialized.
///
/// Returns silently if index = Editor::actual_file_index
int editor_change_actual_file(
	Editor* editor, size_t index, Result* result, int show_error)
{
	result_ok(result);
	size_t files = editor->files.size;

	if (index >= files || index == editor->actual_file_index) {
		if (index >= files) {
			result_set_error(
				result,
				ERROR_INDEX_OUT_OF_BOUNDS,
				"editor_change_actual_file: "
				"index is out of bonds");

			return EIE_NOT_FATAL_ERROR;
		}

		if (editor->debug_mode) {
			log_write(
				&editor->log, "editor_change_actual_file: SUCCESS");
		}

		return EIE_OK;
	}

	EditorFile* ef = vector_get(&editor->files, index);

	if (!ef) {
		result_set_error(
			result,
			ERROR_NULL_POINTER,
			"editor_change_actual_file: "
			"ef is null");

		if (editor->debug_mode) {
			log_write(
				&editor->log,
				"editor_change_actual_file: ef is NULL");
		}

		return EIE_NOT_FATAL_ERROR;
	}

	if (ef->type == EDITOR_FILE_PROTOTYPE) {
		int ret =
			editor_file_open(ef, &editor->lang_plugins_data, result);

		if (ret < 0) {
			if (editor->debug_mode) {
				log_write(
					&editor->log,
					"editor_change_actual_file: %s",
					result_reason(result));
			}

			if (show_error && result) {
				prompt_init(
					&editor->status_bar,
					result_reason(result),
					PT_INFO);
			}

			return ret;
		}
	}

	// --- SAVING USEFUL DATA AND RESETING OTHERS ---

	clean(editor);
	editor_get_actual_file(editor)->cursor = editor->cursor;
	editor_get_actual_file(editor)->view = editor->view;

	// --- CHANGING ---

	editor->actual_file_index = index;

	editor->cursor = editor_get_actual_file(editor)->cursor;
	editor->view = editor_get_actual_file(editor)->view;
	// editor_cursor_update(editor);

	editor_prompt_init(editor);

	editor_create_syntax(editor);

	if (editor->debug_mode) {
		log_write(
			&editor->log,
			"editor_change_actual_file: changed to %zu",
			index);
	}

	return EIE_OK;
}


/// @details Just calls @b editor_change_actual_file
/// passing Editor::actual_file_index + 1
int editor_change_next_file(
	Editor* editor, Result* result, int show_error)
{
	if (editor->files.size <= 1) {
		result_ok(result);
		return EIE_NOT_AN_ERROR;
	}

	size_t index = editor->actual_file_index;

	if (index >= editor->files.size - 1) {
		index = 0;
	}

	else {
		index++;
	}

	return editor_change_actual_file(
		editor, index, result, show_error);
}


/// @details Just calls @b editor_change_actual_file
/// passing Editor::actual_file_index - 1
int editor_change_prev_file(
	Editor* editor, Result* result, int show_error)
{
	if (editor->files.size <= 1) {
		result_ok(result);
		return EIE_NOT_AN_ERROR;
	}

	size_t index = editor->actual_file_index;

	if (index == 0) {
		index = editor->files.size - 1;
	}

	else {
		index--;
	}

	return editor_change_actual_file(
		editor, index, result, show_error);
}


/// @details
///
/// The function first checks whether a file with the
/// same name is already open
///
/// If it does exist, the tokens are destroyed if the
/// do exist, and the plugins are set to @b NULL
///
/// This function does not try to associate a new
/// language plugin to the file
int editor_set_file_name(
	Editor* editor,
	const char* name,
	size_t index,
	Result* result,
	int show_error)
{
	result_ok(result);

	if (!name || *name == '\0') {
		result_set_error(
			result,
			ERROR_INVALID_ARGUMENT,
			"editor_set_file_name: name is NULL or empty");

		if (show_error && result) {
			prompt_init(
				&editor->status_bar, result_reason(result), PT_INFO);
		}

		return EIE_NOT_FATAL_ERROR;
	}

	if (index >= editor->files.size) {
		result_set_error(
			result,
			ERROR_INDEX_OUT_OF_BOUNDS,
			"editor_set_file_name: index out of bounds");

		if (show_error && result) {
			prompt_init(
				&editor->status_bar, result_reason(result), PT_INFO);
		}

		return EIE_NOT_FATAL_ERROR;
	}

	FileName prepared_name = {0};
	if (file_name_prepare(name, &prepared_name) < 0) {
		int saved_errno = errno;
		result_set_error(
			result,
			saved_errno == ENOMEM ? ERROR_MALLOC
								  : ERROR_INVALID_ARGUMENT,
			strerror(saved_errno));
		if (show_error && result) {
			prompt_init(
				&editor->status_bar, result_reason(result), PT_INFO);
		}
		return EIE_NOT_FATAL_ERROR;
	}

	ssize_t existing_index;
	if (editor_find_file(editor, name, &existing_index) < 0) {
		int saved_errno = errno;
		file_name_free(&prepared_name);
		result_set_error(
			result,
			saved_errno == ENOMEM ? ERROR_MALLOC
								  : ERROR_INVALID_ARGUMENT,
			strerror(saved_errno));
		if (show_error && result) {
			prompt_init(
				&editor->status_bar, result_reason(result), PT_INFO);
		}
		return EIE_NOT_FATAL_ERROR;
	}

	if (existing_index >= 0 && (size_t)existing_index != index) {
		file_name_free(&prepared_name);
		result_set_error(
			result,
			ERROR_INVALID_ARGUMENT,
			"editor_set_file_name: name is already opened");

		if (show_error && result) {
			prompt_init(
				&editor->status_bar, result_reason(result), PT_INFO);
		}

		return EIE_NOT_FATAL_ERROR;
	}

	EditorFile* ef = vector_get(&editor->files, index);
	const char* actual_name = ef->file.absolute;

	if (actual_name && file_exists(actual_name)) {
		// rename a file is a event
		editor_file_del_watcher(ef, editor->file_watch_fd);

		int ret = rename(actual_name, prepared_name.absolute);

		if (ret != 0) {
			int saved_errno = errno;
			editor_file_set_watcher(
				ef, actual_name, editor->file_watch_fd);
			file_name_free(&prepared_name);
			result_set_error(
				result, ERROR_FILE_HANDLE, strerror(saved_errno));

			if (show_error && result) {
				prompt_init(
					&editor->status_bar,
					result_reason(result),
					PT_INFO);
			}

			return EIE_NOT_FATAL_ERROR;
		}
	}

	file_set_name_take(&ef->file, &prepared_name);

	if (ef->file.absolute && file_exists(ef->file.absolute)) {
		editor_file_set_watcher(
			ef, ef->file.absolute, editor->file_watch_fd);
	}

	return EIE_OK;
}


/// @details
///
/// Use the tab_size and use_spaces settings
/// from the config file when creating the file
///
/// The position of the new created file inside Editor::files
/// depends on the Editor::actual_file_index when this
/// function was called
int editor_create_new_file(
	Editor* editor, int readonly, Result* result, int show_error)
{
	result_ok(result);
	EditorFileOptions options = {
		.path = NULL,
		.readonly = readonly,
		.default_tab_size = editor->config.tab_size,
		.default_use_spaces = editor->config.use_spaces,
		.file_watch_fd = -1 // virtual file
	};

	EditorFile new_file = editor_file_prototype(&options);

	int ret = editor_file_open(&new_file, NULL, result);

	if (ret < 0) {
		if (editor->debug_mode) {
			log_write(
				&editor->log,
				"editor_create_new_file: %s",
				result_reason(result));
		}

		if (show_error && result) {
			prompt_init(
				&editor->status_bar, result_reason(result), PT_INFO);
		}

		return ret;
	}

	if (editor->files.size == 0) {
		clean(editor);
		editor_files_push(editor, &new_file);

		editor->actual_file_index = 0;
		editor->cursor.pos = POS_ZERO;

		editor_cursor_update(editor);

		editor_prompt_init(editor);
	}

	else {
		size_t index = editor->actual_file_index;

		editor_files_insert(editor, index + 1, &new_file);

		ret = editor_change_actual_file(
			editor, index + 1, result, show_error);

		if (ret < 0) {
			return ret;
		}
	}

	if (editor->debug_mode) {
		log_write(&editor->log, "editor_create_new_file: SUCCESS");
	}

	return EIE_OK;
}


/// @details Use the tab_size and use_spaces settings
/// from the config file when creating the file
///
/// There cannot be a file within the editor that is
/// already named @b name
///
/// The position of the new created file inside Editor::files
/// depends on the Editor::actual_file_index when this
/// function was called
int editor_create_internal_file(
	Editor* editor,
	const char* name,
	Clipboard* content,
	Result* result,
	int show_error)
{
	result_ok(result);

	FileName prepared_name = {0};
	if (name) {
		if (file_name_prepare(name, &prepared_name) < 0) {
			int saved_errno = errno;
			result_set_error(
				result,
				saved_errno == ENOMEM ? ERROR_MALLOC
									  : ERROR_INVALID_ARGUMENT,
				strerror(saved_errno));
			return EIE_NOT_FATAL_ERROR;
		}

		ssize_t existing_index;
		if (editor_find_file(editor, name, &existing_index) < 0) {
			int saved_errno = errno;
			file_name_free(&prepared_name);
			result_set_error(
				result,
				saved_errno == ENOMEM ? ERROR_MALLOC
									  : ERROR_INVALID_ARGUMENT,
				strerror(saved_errno));
			return EIE_NOT_FATAL_ERROR;
		}

		if (existing_index >= 0) {
			file_name_free(&prepared_name);
			result_set_error(
				result,
				ERROR_INVALID_ARGUMENT,
				"editor_create_internal_file: file already exists");
			return EIE_NOT_FATAL_ERROR;
		}
	}

	int readonly = (content) ? 1 : 0;

	int ret =
		editor_create_new_file(editor, readonly, result, show_error);

	if (ret < 0) {
		file_name_free(&prepared_name);
		return ret;
	}

	if (content) {
		ret = file_paste_clipboard(
			&editor_get_actual_file(editor)->file,
			content,
			&editor->cursor,
			result);

		if (ret < 0) {
			file_name_free(&prepared_name);
			if (editor->debug_mode) {
				log_write(
					&editor->log,
					"editor_create_internal_file: %s",
					result_reason(result));
			}

			if (show_error && result) {
				prompt_init(
					&editor->status_bar,
					result_reason(result),
					PT_INFO);
			}

			return ret;
		}
	}

	editor_cursor_move(editor, POS_ZERO);

	editor_get_actual_file(editor)->file.dirty = 1;

	if (name) {
		file_set_name_take(
			&editor_get_actual_file(editor)->file, &prepared_name);
	}

	editor_get_actual_file(editor)->new_file = 0;
	editor_get_actual_file(editor)->internal = 1;

	if (name) {
		editor_prompt_init(editor);
	}

	if (editor->debug_mode) {
		log_write(
			&editor->log, "editor_create_internal_file: SUCCESS");
	}

	return EIE_OK;
}


int editor_open_file(
	Editor* editor,
	const char* path,
	int readonly,
	Result* result,
	int show_error)
{
	result_ok(result);
	ssize_t index;
	if (editor_find_file(editor, path, &index) < 0) {
		int saved_errno = errno;
		result_set_error(
			result,
			saved_errno == ENOMEM ? ERROR_MALLOC
								  : ERROR_INVALID_ARGUMENT,
			strerror(saved_errno));
		if (show_error && result) {
			prompt_init(
				&editor->status_bar, result_reason(result), PT_INFO);
		}
		return EIE_NOT_FATAL_ERROR;
	}

	if (index >= 0) {
		(void)editor_change_actual_file(
			editor, index, result, show_error);

		return EIE_NOT_AN_ERROR;
	}

	if (!file_exists(path)) {
		result_set_error(
			result,
			ERROR_INVALID_ARGUMENT,
			"editor_file_open: file does not exist");

		return EIE_NOT_FATAL_ERROR;
	}

	EditorFileOptions options = {
		.path = path,
		.readonly = readonly,
		.default_tab_size = editor->config.tab_size,
		.default_use_spaces = editor->config.use_spaces,
		.file_watch_fd = editor->file_watch_fd};

	EditorFile ef = editor_file_prototype(&options);

	int ret =
		editor_file_open(&ef, &editor->lang_plugins_data, result);

	if (ret < 0) {
		if (editor->debug_mode) {
			log_write(
				&editor->log,
				"editor_open_file: %s",
				result_reason(result));
		}

		if (show_error && result) {
			prompt_init(
				&editor->status_bar, result_reason(result), PT_INFO);
		}

		return ret;
	}

	editor_files_insert(editor, editor->actual_file_index + 1, &ef);

	ret = editor_change_actual_file(
		editor, editor->actual_file_index + 1, result, show_error);

	return ret;
}


/// @details
///
/// If the file to be closed is a prototype, it is always
/// true that at least one other file will exist in the
/// editor. This happens because the current file is
/// (or should be) always a loaded one; therefore,
/// if the file to be closed is a prototype, that means
/// that it is not the current one and therefore there
/// is at least another file (the current one).
///
/// If the only remaining file in the editor is
/// untitled and empty, it will not be closed
///
/// When closing the last file, a new untitled and empty
/// file will be created. This means that it is always
/// true that Editor::files.size >= 1
///
/// The function changes the current file before closing
/// the requested one. This is necessary due to the way
/// @b editor_change_prev_file is implemented and the
/// existence of prototypes
static int close_file_impl(
	Editor* editor,
	size_t index,
	Result* result,
	int show_error,
	int force)
{
	result_ok(result);

	if (index >= editor->files.size) {
		result_set_error(
			result,
			ERROR_INDEX_OUT_OF_BOUNDS,
			"editor_close_file: file index "
			"is outside the editor");

		if (show_error && result) {
			prompt_init(
				&editor->status_bar, result_reason(result), PT_INFO);
		}

		return EIE_NOT_FATAL_ERROR;
	}

	EditorFile* ef = vector_get(&editor->files, index);

	if (ef->type == EDITOR_FILE_PROTOTYPE) {
		editor_files_remove_at(editor, index);

		if (editor->debug_mode) {
			log_write(
				&editor->log,
				"editor_close_file: (prototype) SUCCESS");
		}

		return EIE_OK;
	}

	int untitled_empty = !ef->file.filename &&
		file_num_lines(&ef->file) == 1 &&
		file_size_line(&ef->file, 0) == 0;

	if (untitled_empty && editor->files.size == 1) {
		if (editor->debug_mode) {
			log_write(
				&editor->log,
				"editor_close_file: untitled file with nothing");
		}

		return EIE_NOT_AN_ERROR;
	}

	if (!force && !ef->internal && !untitled_empty && ef->file.dirty)
	{
		result_set_error(
			result,
			ERROR_FILE_HANDLE,
			"editor_close_file: file has unsaved changes");

		if (show_error && result) {
			prompt_init(
				&editor->status_bar,
				PROMPT_FILE_UNSAVED_CHANGES,
				PT_INFO);
		}

		editor->status_bar.invert_color = 1;
		return EIE_NOT_FATAL_ERROR;
	}

	int closing_actual = index == editor->actual_file_index;

	if (closing_actual && editor->files.size > 1) {
		int ret = editor_change_prev_file(editor, result, show_error);
		if (ret < 0) {
			return ret;
		}
	}

	editor_file_del_watcher(ef, editor->file_watch_fd);

	editor_files_remove_at(editor, index);

	if (editor->files.size == 0) {
		int ret =
			editor_create_new_file(editor, 0, result, show_error);

		if (ret < 0) {
			return ret;
		}
	}

	if (editor->debug_mode) {
		log_write(
			&editor->log, "editor_close_file: (loaded) SUCCESS");
	}

	return EIE_OK;
}

int editor_close_file_forced(
	Editor* editor, size_t index, Result* result, int show_error)
{
	return close_file_impl(editor, index, result, show_error, 1);
}

int editor_close_file(
	Editor* editor, size_t index, Result* result, int show_error)
{
	return close_file_impl(editor, index, result, show_error, 0);
}


// --- EDITOR CHANGE HANDLERS ---

void editor_handle_deleted(Editor* editor)
{
	editor_get_actual_file(editor)->externally_deleted = 0;

	prompt_init(&editor->status_bar, PROMPT_FILE_DELETED, PT_INFO);

	editor_get_actual_file(editor)->file.dirty = 1;
	editor->status_bar.invert_color = 1;
	editor_get_actual_file(editor)->new_file = 1;
}


void editor_handle_moved_from(Editor* editor)
{
	editor_get_actual_file(editor)->externally_moved_from = 0;

	prompt_init(&editor->status_bar, PROMPT_FILE_MOVED_FROM, PT_INFO);

	editor_get_actual_file(editor)->file.dirty = 1;
	editor->status_bar.invert_color = 1;
	editor_get_actual_file(editor)->new_file = 1;
}


void editor_handle_modified(Editor* editor)
{
	editor_get_actual_file(editor)->externally_modified = 0;

	prompt_init(&editor->status_bar, PROMPT_FILE_MODIFIED, PT_INFO);

	editor_get_actual_file(editor)->file.dirty = 1;
	editor->status_bar.invert_color = 1;
}


/// @details
///
/// If the file was originally writeable and the user
/// lost the write permission, the file is set as readonly.
/// It would be possible to allow the user edit the file
/// anyway, as they would simply encounter an error
/// when attempting to save it. However, I want to try
/// to maintain consistency between the files present
/// in the editor and the user's filesystem.
void editor_handle_attrib_changed(Editor* editor)
{
	editor_get_actual_file(editor)->externally_attrib_changed = 0;

	prompt_init(
		&editor->status_bar, PROMPT_FILE_ATTRIB_CHANGED, PT_INFO);

	int readonly = editor_get_actual_file(editor)->readonly;

	if (!readonly) {
		int fd = open(
			editor_get_actual_file(editor)->file.absolute, O_WRONLY);

		if (fd < 0) {
			editor_get_actual_file(editor)->readonly = 1;
		}

		else {
			close(fd);
		}
	}

	editor_get_actual_file(editor)->file.dirty = 1;
	editor->status_bar.invert_color = 1;
}


/// @details
///
/// Simply put, the function opens the fd associated with
/// the file, as writeonly, and saves the content into it.
/// However, this function is not quite that simple, given
/// that it needs to handle a gamma of type of files.
///
/// Here is the behavior of it according to each file type:
///
/// - @b prototype -> simply returns
/// - @b internal -> returns an error
/// - @b readonly -> returns an error
/// - @b new and untitled -> returns an error
/// - @b new and titled -> creates the file and saves the content
/// - @b normal -> opens the file and saves the content
///
/// If the function actually saves the file, it also adds
/// a watcher, if one does not already exist, and updates
/// EditorFile::metadata. This last step is fundamental,
/// because when the file is saved, the monitoring system
/// will detect this and send us an event.
///
/// It may return any error of @b file_save
int editor_save_file(
	Editor* editor, size_t index, Result* result, int show_error)
{
	result_ok(result);

	if (index >= editor->files.size) {
		result_set_error(
			result,
			ERROR_INDEX_OUT_OF_BOUNDS,
			"editor_save_file: file index is outside the editor");

		return EIE_FATAL_ERROR;
	}

	EditorFile* ef = vector_get(&editor->files, index);

	if (!ef) {
		result_set_error(
			result,
			ERROR_INDEX_OUT_OF_BOUNDS,
			"editor_save_file: file index is outside the editor");

		return EIE_FATAL_ERROR;
	}

	if (ef->type == EDITOR_FILE_PROTOTYPE) {
		return EIE_OK;
	}

	if (ef->internal) {
		result_set_error(
			result,
			ERROR_FILE_READ_ONLY,
			"editor_save_file: file is internal");

		if (editor->debug_mode) {
			log_write(
				&editor->log,
				"editor_save_file: tried to save a internal file");
		}

		if (show_error && result) {
			prompt_init(
				&editor->status_bar, PROMPT_INTERNAL, PT_INFO);
		}

		return EIE_NOT_FATAL_ERROR;
	}

	if (ef->readonly) {
		result_set_error(
			result,
			ERROR_FILE_READ_ONLY,
			"editor_save_file: file is read-only");

		if (editor->debug_mode) {
			log_write(
				&editor->log,
				"editor_save_file: tried to save a readonly file");
		}

		if (show_error && result) {
			prompt_init(
				&editor->status_bar, PROMPT_READONLY, PT_INFO);
		}

		return EIE_NOT_FATAL_ERROR;
	}

	if (!ef->file.filename) {
		result_set_error(
			result,
			ERROR_FILE_UNNAMED,
			"editor_save_file: file has no name");

		if (show_error && result) {
			prompt_init(
				&editor->status_bar, PROMPT_FILE_UNTITLED, PT_INFO);
		}

		if (show_error && result) {
			editor->status_bar.invert_color = 1;
		}

		return EIE_NOT_FATAL_ERROR;
	}

	int ret = file_save(&ef->file, result);

	if (ret < 0) {
		if (show_error && result) {
			prompt_init(
				&editor->status_bar, result_reason(result), PT_INFO);
		}

		return ret;
	}

	// // maybe
	// if (ret == 0) {
	// 	prompt_init(&editor->status_bar, "saved", PT_INFO);
	// }

	// An atomic save replaces the inode; the file-level watcher
	// must follow it where the platform watches the inode itself.
	editor_file_refresh_file_watcher(ef, editor->file_watch_fd);

	if (ef->watch_descriptor < 0) {
		editor_file_set_watcher(
			ef, ef->file.absolute, editor->file_watch_fd);
	}

	if (ef->new_file) {
		ef->new_file = 0;
	}

	editor_file_update_metadata(ef);

	if (editor->debug_mode) {
		log_write(&editor->log, "editor_save_file: SUCCESS");
	}

	return ret;
}


// --- QUIT ---


/// @brief Try to save all valid files
///
/// "Try" means that the operation might fail,
/// "valid" means a file that can be saved on disk
/// and is titled, i.e, untitled files will be ignored
///
/// @param editor Pointer to a @b Editor
///
/// @return Negative means that the operation failed
/// for at least one file
static int save_valid_files(Editor* editor)
{
	for (size_t i = 0; i < editor->files.size; i++) {
		EditorFile* ef = vector_get(&editor->files, i);

		if (ef->type == EDITOR_FILE_PROTOTYPE) {
			continue;
		}

		if (ef->internal) {
			continue;
		}

		if (ef->file.dirty && ef->file.filename) {
			int ret = editor_save_file(editor, i, NULL, 0);

			if (ret < 0) {
				return ret;
			}
		}
	}

	return EIE_OK;
}


/// @brief Quit window callback
///
/// @param userdata Pointer to a @b Editor
///
/// @return A @b WindowResult
WindowResult on_select_handle_dirty_program(void* userdata)
{
	assert(userdata != NULL);

	Editor* editor = userdata;

	if (editor->window.cursor.pos.y == 0) {
		return WINDOW_QUIT_PROGRAM;
	}

	else if (editor->window.cursor.pos.y == 1) {
		return (save_valid_files(editor) < 0) ? WINDOW_CLOSE
											  : WINDOW_QUIT_PROGRAM;
	}

	else {
		return WINDOW_CLOSE;
	}
}


/// @brief Search for a dirty file and create a window
///
/// If a dirty file is found, open a window to decide how
/// to proceed.
///
/// @param editor Pointer to a @b Editor
///
/// @return 0 means that the program should terminate. The
/// returned value must be interpreted as
/// "should_the_program_continue_running?"
static int handle_dirty_files(Editor* editor)
{
	int any_dirty = 0;

	for (size_t i = 0; i < editor->files.size; i++) {
		EditorFile* ef = vector_get(&editor->files, i);

		if (ef->type == EDITOR_FILE_PROTOTYPE) {
			continue;
		}

		if (ef->internal) {
			continue;
		}

		if (ef->file.dirty) {
			if (!ef->file.filename &&
				file_num_lines(&ef->file) == 1 &&
				file_size_line(&ef->file, 0) == 0)
			{
				continue;
			}

			if (!any_dirty) {
				any_dirty = 1;
				break;
			}
		}
	}

	if (any_dirty) {
		prompt_init(
			&editor->status_bar, PROMPT_UNSAVED_CHANGES, PT_INFO);

		editor->status_bar.invert_color = 1;

		WindowOptions options = {
			.pos_type = WINDOWPOS_CENTRALIZED,
			.sw = 0.3,
			.sh = 0.5,
			.tsize = editor->tsize,
			.tab_size = editor->config.tab_size,
			.on_select = on_select_handle_dirty_program};

		editor->window = window_new(&options);
		editor->has_window = 1;

		u32string quit = u32string_from("quit anyway");
		u32string quits = u32string_from("save and quit");
		u32string try = u32string_from("return");

		vector_push(&editor->window.content, &quit);
		vector_push(&editor->window.content, &quits);
		vector_push(&editor->window.content, &try);

		return 1;
	}

	return 0;
}


/// @details
///
/// This function does a lot of things. It differs from
/// other functions, as the value it returns is interpreted
/// in a different way: @b editor_quit @b cannot @b fail.
/// The return value simply indicates whether or not
/// the program should continue running.
///
/// It checks whether there are any non-internal files
/// that have unsaved changes and, if one exists, it creates
/// a window informing the user that there is a file with
/// unsaved changes. The program does not indicate which
/// files have no saved changes.
///
/// The created window must contain the following content:
///
/// - quit anyway
/// - save all files
/// - return
///
/// Currently, the order of these lines is important.
///
/// - @b quit @b anyway means that the program will not save
/// the files before exiting
/// - @b save @b all @b files means that the program will
/// try to save all the files before exiting
/// - @b return means that the quit operation will be cancelled
///
/// The program has the config::auto_save_quit configuration
/// that simply indicates that the program will always
/// choose the second option of the above ones.
/// Trying to save the files means that this operation might fail;
/// in such a case, it is the user's responsability to attempt
/// to save the file manually, which also means that the program
/// will not be terminated if an error has occured during
/// the auto-saving step
///
/// The responsibilities of this function are divided into
/// other, smaller ones:
///
/// - handle_dirty_files
/// - save_valid_files
int editor_quit(Editor* editor, Result* result, int show_error)
{
	result_ok(result);
	reset_color();

	if (!editor->config.auto_save_quit) {
		if (handle_dirty_files(editor) == 1) {
			return 1;
		}

		else {
			if (editor->debug_mode) {
				log_write(&editor->log, "editor_quit: SUCCESS");
			}

			return 0;
		}
	}

	else {
		if (save_valid_files(editor) < 0) {
			result_set_error(
				result,
				ERROR_FILE_HANDLE,
				"editor_quit: could not save files");

			if (show_error && result) {
				prompt_init(
					&editor->status_bar,
					result_reason(result),
					PT_INFO);
			}

			return 1;
		}
	}

	if (editor->debug_mode) {
		log_write(&editor->log, "editor_quit: SUCCESS");
	}

	return 0;
}


int editor_open_config_file(
	Editor* editor, Result* result, int show_error)
{
	result_ok(result);
	char path[PATH_MAX_LENGTH];

	if (make_config_path(path, PATH_MAX_LENGTH) < 0) {
		result_set_error(
			result,
			ERROR_CONFIG,
			"editor_open_config_file: failed to determine config "
			"path");
		if (show_error && result) {
			prompt_init(
				&editor->status_bar, result_reason(result), PT_INFO);
		}
		return EIE_FATAL_ERROR;
	}

	return editor_open_file(editor, path, 0, result, show_error);
}
