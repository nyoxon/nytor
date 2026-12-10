/// @file editor.c
/// @brief @b Editor implementation
///
/// Implements the operations declared in editor.h.
///
/// @subsection monitoring File-watching mechanism
///
/// Linux and FreeBSD use different libraries for some
/// of the same operations; the most notable aspect of
/// the program is that Linux uses inotify for
/// its file-watching mechanism, whereas BSD uses kqueue.
///
/// Both rely primarily on maintaining a global fd
/// that acts as an entry point to the mechanism itself,
/// along with individual watchers for the files
/// we wish to monitor. When I say "watcher for file",
/// in nytor, I mean "watcher for the parent directory of
/// the files"; this approach was chosen for its simplicity,
/// given that the editor often deals with files that
/// do not exist on disk, that is, files that cannot
/// have a watcher associated with them.
///
/// In the program's main flow, when poll detects an
/// event on that global fd, aux or callback functions
/// are called with the goal of obtaining and reading
/// a significant portion of the events monitored
/// by the system, and handling those that are
/// of interest to us.


#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <signal.h>
#ifdef __FreeBSD__
#include <sys/event.h>
#include <sys/time.h>
#include <sys/stat.h>
#else
#include <sys/inotify.h>
#endif

#include "editor/editor.h"
#include "plugins/lua_plugin.h"
#include "editor/core/history.h"
#include "util/files.h"
#include "util/types/u32string.h"
#include "terminal/input.h"
#include "terminal/parser.h"

#ifndef __FreeBSD__
/// @brief Size of the event buffer during editor_check_file_watch
#define EVENT_BUF_LEN (1024 * sizeof(struct inotify_event) + 16)
#endif


void editor_prompt_init(Editor* editor);


/// @brief Handle errors in the processing of the configuration file
///
/// The current behavior is to inform the user that something
/// has failed, before initializing other components, and ask
/// whether they wish to continue regardless.
///
/// A message will be displayed containing the error that
/// the program encountered
///
/// Used inside @b editor_load_config
///
/// @param config Pointer to the @b config structure
///
/// @return Negative means that the program should abort
static int handle_config_error(const struct config* config);


/// @brief Check errors in the processing of the keybinds
///
/// Similar to @b handle_config_error, however, the
/// program will abort automatically, without asking
/// the user whether they wish to continue.
///
/// A message containing the problematic keybinds will be displayed
/// potentially accompanied by another message explaining why
/// these keybinds are problematic.
///
/// Actually, a bad keybind is either a keybind that uses
/// the same keys as another keybind, or a keybind
/// that contains a sequence of keys not supported by the
/// editor.
///
/// Used inside @b editor_load_config
///
/// @param config Pointer to the @b config structure
///
/// @return Negative means that an error has occurred and
/// that the program must abort
static int check_keybinds(const struct config* config);


/// @brief Obtain the configuration presented in the
///    configuration file
///
/// Called inside @b editor_init
///
/// @param editor Pointer to the @b editor structure
///
/// @return Negative means that an error has occurred and
/// that the program must abort
static int editor_load_config(Editor* editor);


/// @brief Destructor callback for the Editor::files vector
static void vector_editor_file_destroy(void* ptr);


/// @brief Check whether there are identical strings within @b filenames
///
/// Used during the processing of the @b filenames within
/// @b editor_init
///
/// @param filenames Array of strings
/// @param count Size of @b filenames
/// @param filename String to verify
///
/// @return Whether @b filenames has a equal filename
static int has_equal_filename(
	char* filenames[], size_t count, const char* filename)
{
	if (!filename) {
		return 0;
	}

	for (size_t i = 0; i < count; i++) {
		if (filenames[i] && strcmp(filename, filenames[i]) == 0) {
			return 1;
		}
	}

	return 0;
}


/// @details
///
/// The structure, or order, of the initialization present in
/// this function is:
///
/// - Handle init options
/// - Open debug log file
/// - Load config
/// - Load language plugins
/// - Open the file-watching fd
/// - Create @b prototypes for every file specified by @filenames
/// - Load the first file in the previous step
/// - Create syntax
/// - Other initilizations...
///
/// Some details about some steps:
///
/// @section initoptions Init options
///
/// During this step, the function checks the integrity
/// of @b eoptions and creates local variables containing
/// its content to facilitate the manipulation of these
/// values within the function.
///
/// @section debug Debug and log file
///
/// The debug mode simply consists of maintaining a log file
/// that contains certain messages deemed important
/// for debugging purposes.
/// If the program is running in debug mode, open the log
/// file specified in @b editor.h and add its fd
/// to the structure.
/// If log initialization fails, the program aborts.
///
/// @section prototypes Create prototypes
///
/// @subsection what What is a prototype?

/// The program uses something akin to lazy evaluation
/// during the initialization of files passed via
/// the command line.
///
/// A @b prototype @b EditorFile is a file which contains
/// information used for its future initialization, but
/// does not contain the actual file itself in memory.
/// A @b loaded @b EditorFile is a file that the program
/// actually loaded the file into memory.
///
/// It is responsibility of any function that interacts
/// with @b EditorFile 's to handle prototypes correctly,
/// provided that the function's purpose is to read
/// or modify a value that would only exist if the
/// file were actually loaded into memory.
/// The program considers it a programming error to
/// use a prototype when a @b loaded should have been
/// used instead; the program's actual behavior is
/// to abort immediately if this occurs.
///
/// @subsection inside Prototypes inside editor_init
///
/// @b editor_init creates a @b prototype for every single
/// file specified in @b filenames and then loads
/// the first file from the array, which will be considered
/// the program's initial @b actual_file
///
/// @section other Other init...
///
/// Just set some default values for other members
/// of the @b Editor struct.
///
/// @note Since this is the program's entry point
/// any error within this function @b MUST be considered fatal
int editor_init(
	Editor* editor, const EditorOptions* eoptions, Result* result)
{
	if (!editor || !eoptions) {
		result_set_error(
			result,
			ERROR_INVALID_ARGUMENT,
			"editor_init: editor or options is NULL");

		return EIE_FATAL_ERROR;
	}

	result_ok(result);

	editor->debug_mode = eoptions->debug_mode;
	int start_readonly = eoptions->start_readonly;
	char** filenames = eoptions->filenames;
	size_t filename_count = filenames ? eoptions->filename_count : 0;

	if (editor->debug_mode) {
		log_init(&editor->log, DEBUG_FILE);

		if (editor->log.fd < 0) {
			result_set_error(
				result,
				ERROR_FILE_HANDLE,
				"editor_init: failed to start log file");

			return EIE_FATAL_ERROR;
		}
	}

	else {
		editor->log.fd = -1;
	}

	if (editor_load_config(editor) < 0) {
		if (editor->log.fd > 0) {
			close(editor->log.fd);
		}

		result_set_error(
			result,
			ERROR_CONFIG,
			"editor_init: configuration loading was rejected or "
			"failed");

		return EIE_FATAL_ERROR;
	}

	if (load_lang_plugins(
			&editor->lang_plugins_data,
			&editor->config.language_plugins) < 0)
	{
		if (editor->log.fd > 0) {
			close(editor->log.fd);
		}

		result_set_error(
			result,
			ERROR_PLUGIN_LOAD,
			"editor_init: language plugin loading was rejected or "
			"failed");

		return EIE_FATAL_ERROR;
	}

	vector_init(
		&editor->files,
		sizeof(EditorFile),
		vector_editor_file_destroy);


#ifdef __FreeBSD__
	editor->file_watch_fd = kqueue(); // :D
#else
	editor->file_watch_fd = inotify_init();
#endif

	char config_path[PATH_MAX_LENGTH];

	// --- CREATE PROTOTYPES ---
	if (!filenames && !eoptions->open_config) {
		// start with a empty buffer
		EditorFileOptions efoptions = {
			.path = NULL,
			.readonly = 0,
			.default_tab_size = editor->config.tab_size,
			.default_use_spaces = editor->config.use_spaces,
			.file_watch_fd = editor->file_watch_fd};

		EditorFile ef = editor_file_prototype(&efoptions);

		editor_files_push(editor, &ef);
	}

	else {
		if (eoptions->open_config) {
			// the first loaded file will be the config
			// file
			if (make_config_path(config_path, sizeof(config_path)) <
				0)
			{
				editor_files_free(editor);
				destroy_lang_plugins(&editor->lang_plugins_data);

				result_set_error(
					result,
					ERROR_CONFIG,
					"editor_init: failed to create config file path");

				return EIE_FATAL_ERROR;
			}

			EditorFileOptions efoptions = {
				.path = config_path,
				.readonly = start_readonly,
				.default_tab_size = editor->config.tab_size,
				.default_use_spaces = editor->config.use_spaces,
				.file_watch_fd = editor->file_watch_fd};

			EditorFile ef = editor_file_prototype(&efoptions);

			editor_files_push(editor, &ef);
		}

		for (size_t i = 0; i < filename_count; i++) {
			if (i > 0 &&
				has_equal_filename(filenames, i - 1, filenames[i]))
			{
				continue;
			}

			EditorFileOptions efoptions = {
				.path = filenames[i],
				.readonly = start_readonly,
				.default_tab_size = editor->config.tab_size,
				.default_use_spaces = editor->config.use_spaces,
				.file_watch_fd = editor->file_watch_fd};

			EditorFile ef = editor_file_prototype(&efoptions);

			editor_files_push(editor, &ef);
		}
	}


	// --- THE FIRST LOADED FILE ---
	editor->actual_file_index = 0;

	int ret = editor_file_open(
		editor_get_actual_file(editor),
		&editor->lang_plugins_data,
		result);

	if (ret < 0) {
		if (editor->log.fd > 0) {
			close(editor->log.fd);
		}

		editor_files_free(editor);
		destroy_lang_plugins(&editor->lang_plugins_data);

		return ret;
	}

	editor_create_syntax(editor);

	update_terminal_size(&editor->tsize);

	editor->status_bar =
		prompt_new(editor->tsize); // called here once and never again
	editor_prompt_init(editor);

	editor->cb.text = u32string_new();

	editor->suspend = 0;

	editor->cursor.pos = POS_ZERO;
	editor->cursor.preferred_column = 0;

	editor->view.row_offset = 0;
	editor->view.col_offset = 0;

	selection_clear(&editor->sel);
	editor->selecting = 0;

	editor->has_window = 0;
	editor->lua_window_state = NULL;
	editor->lua_window_api = NULL;
	editor->lua_window_callback_ref = -1;

	return 0;
}


EditorFile* editor_get_actual_file(Editor* editor)
{
	assert(editor != NULL);
	assert(editor->files.size > 0);
	assert(editor->actual_file_index < editor->files.size);

	return vector_get(&editor->files, editor->actual_file_index);
}


const EditorFile* editor_get_actual_file_const(const Editor* editor)
{
	assert(editor != NULL);
	assert(editor->files.size > 0);
	assert(editor->actual_file_index < editor->files.size);

	return vector_get_const(
		&editor->files, editor->actual_file_index);
}


void editor_files_push(Editor* editor, EditorFile* ef)
{
	assert(editor != NULL);
	assert(ef != NULL);

	vector_push(&editor->files, ef);
}


void editor_files_insert(Editor* editor, size_t index, EditorFile* ef)
{
	assert(editor != NULL);
	assert(ef != NULL);
	assert(index <= editor->files.size);

	size_t old_size = editor->files.size;

	vector_insert(&editor->files, index, ef);

	if (old_size == 0) {
		editor->actual_file_index = 0;
	}

	else if (index <= editor->actual_file_index) {
		editor->actual_file_index++;
	}
}


void editor_files_remove_at(Editor* editor, size_t index)
{
	assert(editor != NULL);
	assert(index < editor->files.size);

	int was_before = index < editor->actual_file_index;

	vector_remove_and_destroy(&editor->files, index);

	if (was_before) {
		editor->actual_file_index--;
	}

	else if (index == editor->actual_file_index) {
		if (editor->files.size == 0) {
			editor->actual_file_index = 0;
		}

		else if (editor->actual_file_index >= editor->files.size) {
			editor->actual_file_index = editor->files.size - 1;
		}
	}
}


void editor_files_free(Editor* editor)
{
	assert(editor != NULL);

	vector_free(&editor->files);
	editor->actual_file_index = 0;
}


void editor_free(Editor* editor)
{
	if (!editor) {
		return;
	}

	clipboard_free(&editor->cb);
	editor_files_free(editor);

	u32string_free(&editor->status_bar.label);
	u32string_free(&editor->status_bar.buf);

	if (editor->log.fd > 0) {
		close(editor->log.fd);
	}

	editor_close_window(editor);

	if (editor->file_watch_fd >= 0) {
		close(editor->file_watch_fd);
	}

	destroy_lang_plugins(&editor->lang_plugins_data);
	config_free(&editor->config);
}


/// @details This function will be called before the terminal
/// configuration in the main flow, so it's necessary
/// to enable and subsequently disable raw mode
static int handle_config_error(const struct config* config)
{
	clean_terminal();
	fprintf(stderr, "failed to load theme: %s\n", config->theme_path);
	fprintf(stderr, "continue and use default theme?\n(y/n)\n");
	enable_raw_mode();

	int ret = 0;

	while (1) {
		struct event event = parser_read_key();

		if (event.type != EVENT_KEY) {
			continue;
		}

		int key = event.key.content;

		if (key == 'y' || key == 'Y') {
			ret = 0;
			break;
		}

		if (key == 'n' || key == 'N') {
			ret = -1;
			break;
		}
	}

	disable_raw_mode();
	return ret;
}

static void vector_editor_file_destroy(void* ptr)
{
	EditorFile* ef = (EditorFile*)ptr;

	editor_file_free(ef);
}

static int check_keybinds(const struct config* config)
{
	int invalid_kb, eqkb1, eqkb2;

	int ret = config_check_valid_keybinds(config, &invalid_kb);
	config_check_equal_keybinds(config, &eqkb1, &eqkb2);

	if (invalid_kb >= 0) {
		char* action = str_action(invalid_kb);
		fprintf(stderr, "invalid keybind: %s\n", action);
		free(action);

		struct normal_key key = config->keybinds[invalid_kb];

		char utf8[4];
		u32_encode(key.content, utf8);

		fprintf(stderr, "content: %s, ", utf8);

		char* modifier = str_modifier(key.modifiers);
		fprintf(stderr, "modifiers: %s\n\n", modifier);
		free(modifier);

		if (ret == 0) {
			fprintf(
				stderr, "reason: the combination of CONTENT and \n");
			fprintf(
				stderr, "MODIFIER produces a special character \n");
			fprintf(
				stderr, "in terminal and cannot be distinguished\n");
		}

		else if (ret == 1) {
			fprintf(
				stderr,
				"reason: the terminal emulator receives\n"
				"the input first and interprets SHIFT + LETTER\n"
				"as capitalizing the letter\n");
		}

		return -1;
	}

	if (eqkb1 >= 0) {
		char* action1 = str_action(eqkb1);
		char* action2 = str_action(eqkb2);

		fprintf(
			stderr,
			"%s and %s keybinds are equal\n",
			action1,
			action2);
		free(action1);
		free(action2);

		return -1;
	}

	size_t script_index = (size_t)-1;
	int action_index = -1;
	int conflict = config_check_script_keybind_conflicts(
		config, &script_index, &action_index);
	if (conflict == 1 &&
		script_index < config->script_keybinds.size &&
		action_index >= 0)
	{
		const struct script_keybind* s =
			vector_get_const(&config->script_keybinds, script_index);
		char* action = str_action(action_index);
		fprintf(
			stderr,
			"script keybind '%s' conflicts with action '%s'\n",
			s->name,
			action);
		free(action);
		return -1;
	}
	if (conflict == 2 &&
		script_index < config->script_keybinds.size &&
		action_index <= -2)
	{
		size_t other = (size_t)(-(action_index + 2));
		if (other < config->script_keybinds.size) {
			const struct script_keybind* s = vector_get_const(
				&config->script_keybinds, script_index);
			const struct script_keybind* o =
				vector_get_const(&config->script_keybinds, other);
			fprintf(
				stderr,
				"script keybinds '%s' and '%s' are equal\n",
				s->name,
				o->name);
			return -1;
		}
	}

	return 0;
}


/// @brief Finds the @b EditorFile associated with a watchfd
///
/// It iterates through editor->files and finds the
/// @b EditorFile associated with @b wd, returning
/// a pointer to it
///
/// @param editor Pointer to the @b Editor structure
/// @param wd Watch FD
///
/// @return A pointer to the corresponding @b EditorFile
///    or @b NULL if none
///
/// @note Since prototypes do not have a watchfd,
///    they are ignored during the search
/// @note Untitled files are ignored during the search
static EditorFile* find_file_by_watch(Editor* editor, int wd)
{
	for (size_t i = 0; i < editor->files.size; i++) {
		EditorFile* ef = vector_get(&editor->files, i);

		if (ef->type == EDITOR_FILE_PROTOTYPE) {
			continue;
		}

		if (!ef->file.filename) {
			continue;
		}

		if (ef->watch_descriptor == wd ||
			ef->watch_file_descriptor == wd)
		{
			return ef;
		}
	}

	return NULL;
}


/// @details Although Linux and FreeBSD use different
/// file-watching mechanisms, in both cases, the
/// detection of changes relies primarily on a loop.
/// The main difference is that kevent returns the
/// number of events, whereas inotify merely populates
/// a buffer.
///
/// The watcher descriptor that underwent changes is
/// returned by the mechanism and we search for
/// the file that have it.
///
/// Since the watcher is on the parent, and not
/// on the file itself, the program will end up
/// processing events from files that are not
/// open in the editor; however, this would only
/// become problematic if billions (1e9) of events
/// per second occur in the directory containing
/// the file or if the editor is handling millions (1e6)
/// of diffent files.
///
/// The execution on the BSD branch takes place as follows
/// (inodes on BSD may not be the "traditional ones", but
/// i'll call them inodes anyway):
///
/// - Initializes the event buffer and populates it with
/// at most 32 events immediately.
/// Returns if the count of events is zero (0)
///
/// - Tries to find the @b EditorFile that have the
/// returned watcher
///
/// - If the stat syscall fails, the inode of the file
/// is positive and the file is not externally modified, then
/// the file is considered deleted
///
/// - If the notification refers to a new file, then
/// the file has been externally modified. Remember that
/// a new file is a virtual file, which means that it
/// does not exist on disk and therefore any nofitication
/// regarding it indicates that it now exists (or existed
/// for a ridiculously short amount of time) on the disk.
/// In this case, a watcher is created if it does not
/// already exist and the metadata is updated
///
/// - If the notification does not refers to a new file,
/// but the inodes differ, the file has been externally modified.
/// In this case, the watcher is recreated and the metadata is
/// updated.
///
/// - If the notification does not refers to a new file,
/// @b handle_file_modified is called
///
/// - @b handle_file_attrib_changed is called if the kqueue
/// indicates that the permissions of the file has been changed
///
/// The execution in the Linux branch is:
///
/// - Initializes the event buffer and populates it.
/// Returns if no event occurred
///
/// - Iterates over the buffer ignoring IGNORED
/// and zero-sized events. If the event is not ignored
/// and zero-sized, try to find an @b EditorFile
/// that have the watcher.
///
/// - If a file is found via the watcher, it also checks
/// whether it has the filename associated with the event
///
/// - Calls the callback corresponding to the event
void editor_check_file_watch(Editor* editor)
{
	if (editor->file_watch_fd < 0) {
		if (editor->debug_mode) {
			log_write(
				&editor->log, "editor_check_file_watch: invalid fd");
		}

		return;
	}

#ifdef __FreeBSD__
	struct kevent events[32];
	struct timespec timeout = {0, 0};

	int count =
		kevent(editor->file_watch_fd, NULL, 0, events, 32, &timeout);

	if (count < 0) {
		return;
	}

	for (int i = 0; i < count; i++) {
		EditorFile* ef =
			find_file_by_watch(editor, (int)events[i].ident);

		if (!ef || !ef->file.filename) {
			continue;
		}

		struct stat st;

		if (stat(ef->file.absolute, &st) < 0) {
			if (ef->metadata.inode != 0 && !ef->externally_deleted) {
				handle_file_deleted(ef, editor->file_watch_fd);
			}

			continue;
		}

		if (ef->new_file) {
			ef->externally_modified = 1;

			if (ef->watch_file_descriptor < 0) {
				editor_file_set_watcher(
					ef, ef->file.absolute, editor->file_watch_fd);

				editor_file_update_metadata(ef);
			}
		}

		else if (st.st_ino != ef->metadata.inode) {
			ef->externally_modified = 1;

			editor_file_del_watcher(ef, editor->file_watch_fd);

			editor_file_set_watcher(
				ef, ef->file.absolute, editor->file_watch_fd);

			editor_file_update_metadata(ef);
		}

		else {
			handle_file_modified(ef);
		}

		if ((int)events[i].ident == ef->watch_file_descriptor &&
			(events[i].fflags & NOTE_ATTRIB))
		{
			handle_file_attrib_changed(ef);
		}
	}
#else
	char buffer[EVENT_BUF_LEN];

	ssize_t length =
		read(editor->file_watch_fd, buffer, EVENT_BUF_LEN);

	if (length < 0) {
		if (editor->debug_mode) {
			log_write(
				&editor->log, "editor_check_file_watch: length < 0");
		}

		return;
	}

	char* ptr = buffer;

	char filename[PATH_MAX_LENGTH];

	while (ptr < buffer + length) {
		struct inotify_event* event = (struct inotify_event*)ptr;

		if (event->mask & IN_IGNORED) {
			if (editor->debug_mode) {
				log_write(
					&editor->log, "editor_check_file_watch: ignored");
			}

			return;
		}

		if (event->len == 0) {
			if (editor->debug_mode) {
				log_write(
					&editor->log,
					"editor_check_file_watch: event->len == 0");
			}

			return;
		}

		EditorFile* ef = find_file_by_watch(editor, event->wd);

		if (!ef) {
			if (editor->debug_mode) {
				log_write(
					&editor->log,
					"editor_check_file_watch: no corresponding ef");
			}

			return;
		}

		get_filename_after_last_slash(filename, ef->file.filename);

		if (strcmp(event->name, filename) != 0) {
			ptr += sizeof(struct inotify_event) + event->len;

			if (editor->debug_mode) {
				log_write(
					&editor->log,
					"editor_check_file_watch: different file %s",
					event->name);
			}

			continue;
		}

		if (event->mask & IN_MOVED_TO) {
			if (editor->debug_mode) {
				log_write(
					&editor->log,
					"editor_check_file_watch: moved_to");
			}

			handle_file_moved_into(ef);
		}

		if (event->mask & IN_CLOSE_WRITE) {
			if (editor->debug_mode) {
				log_write(
					&editor->log,
					"editor_check_file_watch: close_write");
			}

			handle_file_modified(ef);
		}

		if (event->mask & IN_MODIFY) {
			if (editor->debug_mode) {
				log_write(
					&editor->log, "editor_check_file_watch: modify");
			}

			handle_file_modified(ef);
		}

		if (event->mask & IN_DELETE) {
			if (editor->debug_mode) {
				log_write(
					&editor->log, "editor_check_file_watch: delete");
			}

			handle_file_deleted(ef, editor->file_watch_fd);
		}

		if (event->mask & IN_MOVED_FROM) {
			if (editor->debug_mode) {
				log_write(
					&editor->log,
					"editor_check_file_watch: moved_from");
			}

			handle_file_moved_from(ef, editor->file_watch_fd);
		}

		if (event->mask & IN_ATTRIB) {
			if (editor->debug_mode) {
				log_write(
					&editor->log, "editor_check_file_watch: attrib");
			}

			handle_file_attrib_changed(ef);
		}

		if (event->mask & IN_CREATE) {
			if (editor->debug_mode) {
				log_write(
					&editor->log, "editor_check_file_watch: create");
			}

			handle_file_create(ef, editor->file_watch_fd);
		}

		ptr += sizeof(struct inotify_event) + event->len;
	}

	if (editor->debug_mode) {
		log_write(
			&editor->log, "editor_check_file_watch: reached end");
	}
#endif
}


int editor_find_file(
	const Editor* editor, const char* path, ssize_t* index)
{
	if (!editor || !index) {
		errno = EINVAL;
		return -1;
	}

	*index = -1;

	FileName probe = {0};
	if (path) {
		if (*path == '\0') {
			errno = EINVAL;
			return -1;
		}

		if (file_name_prepare(path, &probe) < 0) {
			return -1;
		}
	}

	for (size_t i = 0; i < editor->files.size; i++) {
		const EditorFile* ef = vector_get_const(&editor->files, i);
		const char* candidate_path = NULL;
		const char* candidate_absolute = NULL;
		FileName candidate = {0};

		if (ef->type == EDITOR_FILE_PROTOTYPE) {
			candidate_path = ef->proto_data.options.path;
			if (path && candidate_path) {
				if (file_name_prepare(candidate_path, &candidate) < 0)
				{
					int saved_errno = errno;
					file_name_free(&probe);
					errno = saved_errno;
					return -1;
				}
				candidate_absolute = candidate.absolute;
			}
		}
		else {
			candidate_absolute = ef->file.absolute;
		}

		int matches_path = path && probe.absolute &&
			candidate_absolute &&
			strcmp(probe.absolute, candidate_absolute) == 0;
		int matches_unnamed = !path &&
			ef->type == EDITOR_FILE_LOADED && !ef->file.absolute;

		file_name_free(&candidate);

		if (matches_path || matches_unnamed) {
			*index = (ssize_t)i;
			file_name_free(&probe);
			return 0;
		}
	}

	file_name_free(&probe);
	return 0;
}


static int editor_load_config(Editor* editor)
{
	struct config config;
	config_default(&config);

	int config_ret = config_load(&config);

	if (config_ret == -2) {
		if (handle_config_error(&config) < 0) {
			config_free(&config);
			return -1;
		}
	}

	else if (config_ret == 0) {
		if (check_keybinds(&config) < 0) {
			config_free(&config);
			return -1;
		}
	}

	editor->config = config;

	if (editor->debug_mode) {
		log_write(&editor->log, "editor_load_config: SUCCESS");
	}

	return 0;
}


/// @details Responsible for setting tokenized = 1
/// for the first time.
///
/// The function that actually create the syntax
/// is @b file_create_tokens
void editor_create_syntax(Editor* editor)
{
	EditorFile* ef = editor_get_actual_file(editor);
	assert(ef->type != EDITOR_FILE_PROTOTYPE);
	editor_file_create_tokens(ef);

	if (editor->debug_mode && ef->tokenized) {
		log_write(&editor->log, "editor_create_syntax: SUCCESS");
	}
}


/// @details The functions that actually updates
/// the syntax is @b file_recalculate_tokens
void editor_update_syntax(Editor* editor)
{
	EditorFile* ef = editor_get_actual_file(editor);
	assert(ef->type != EDITOR_FILE_PROTOTYPE);

	if (!ef->lexer || !ef->tokenized) {
		return;
	}

	int has_dirty = ef->file.has_dirty_line;

	if (has_dirty && editor->debug_mode) {
		log_write(
			&editor->log, "\neditor_update_syntax: STATES BEFORE:\n");

		for (size_t i = 0; i < file_num_lines(&ef->file); i++) {
			const Line* line = file_get_line(&ef->file, i);
			log_write(
				&editor->log,
				"line %zu: in = %s, out = %s, dirty = %d",
				i + 1,
				(line->state_in == LEX_STATE_NORMAL) ? "normal"
													 : "special",
				(line->state_out == LEX_STATE_NORMAL) ? "normal"
													  : "special",
				line->dirty);
		}
	}

	ssize_t start = -1, end = -1;
	editor_file_recalculate_tokens(ef, &start, &end);

	if (has_dirty && editor->debug_mode) {
		log_write(
			&editor->log, "\neditor_update_syntax: STATES AFTER:\n");

		for (size_t i = 0; i < file_num_lines(&ef->file); i++) {
			const Line* line = file_get_line(&ef->file, i);
			log_write(
				&editor->log,
				"line %zu: in = %s, out = %s, dirty = %d",
				i + 1,
				(line->state_in == LEX_STATE_NORMAL) ? "normal"
													 : "special",
				(line->state_out == LEX_STATE_NORMAL) ? "normal"
													  : "special",
				line->dirty);
		}

		log_write(
			&editor->log,
			"started at %zd, stopped at %zd",
			(start < 0) ? start : start + 1,
			(end < 0) ? end : end + 1);
		log_write(&editor->log, "");
	}
}


size_t get_gutter_width(size_t line_count)
{
	int digits = 1;
	size_t tmp = line_count;

	while (tmp >= 10) {
		tmp /= 10;
		digits++;
	}

	return digits + 1;
}


ssize_t editor_has_equal_filename(
	const Editor* editor, const char* filename, size_t index)
{
	if (!filename) {
		return -1;
	}

	for (size_t i = 0; i < editor->files.size; i++) {
		if (i == index) { // ignored
			continue;
		}

		const EditorFile* ef = vector_get_const(&editor->files, i);

		if (ef->type == EDITOR_FILE_PROTOTYPE) {
			char name[PATH_MAX_LENGTH];

			get_filename_after_last_slash(
				name, ef->proto_data.options.path);

			if (strcmp(name, filename) == 0) {
				return i;
			}
		}

		else {
			if (ef->file.filename &&
				strcmp(ef->file.filename, filename) == 0)
			{
				return i;
			}
		}
	}

	return -1;
}


void editor_prompt_init(Editor* editor)
{
	assert(
		editor_get_actual_file(editor)->type !=
		EDITOR_FILE_PROTOTYPE);

	if (!editor_get_actual_file(editor)->file.filename) {
		prompt_init(&editor->status_bar, "untitled", PT_INFO);
	}

	else {
		ssize_t index = editor_has_equal_filename(
			editor,
			editor_get_actual_file(editor)->file.filename,
			editor->actual_file_index);

		const char* name = (index >= 0)
			? editor_get_actual_file(editor)->file.relative
			: editor_get_actual_file(editor)->file.filename;

		prompt_init(&editor->status_bar, name, PT_INFO);
	}

	if (editor_get_actual_file(editor)->internal) {
		editor->status_bar.invert_color = 1;
	}

	if (editor->debug_mode) {
		log_write(&editor->log, "editor_prompt_init: SUCCESS");
	}
}


size_t editor_cursor_screen_x(Editor* editor)
{
	assert(
		editor_get_actual_file(editor)->type !=
		EDITOR_FILE_PROTOTYPE);

	const u32string* line = file_get_line_text(
		&editor_get_actual_file(editor)->file, editor->cursor.pos.y);

	return file_to_screen_x(
		line,
		editor->cursor.pos.x,
		editor_get_actual_file(editor)->file.tab_size);
}


void editor_sync_cursor(Editor* editor)
{
	assert(
		editor_get_actual_file(editor)->type !=
		EDITOR_FILE_PROTOTYPE);

	const u32string* line = file_get_line_text(
		&editor_get_actual_file(editor)->file, editor->cursor.pos.y);

	editor->cursor.preferred_column = file_to_screen_x(
		line,
		editor->cursor.pos.x,
		editor_get_actual_file(editor)->file.tab_size);

	if (editor->debug_mode) {
		log_write(&editor->log, "editor_sync_cursor: SUCCESS");
	}
}

void editor_clamp_cursor_to_view(Editor* editor)
{
	assert(
		editor_get_actual_file(editor)->type !=
		EDITOR_FILE_PROTOTYPE);

	const u32string* line = file_get_line_text(
		&editor_get_actual_file(editor)->file, editor->cursor.pos.y);

	size_t cursor_screen_x = file_to_screen_x(
		line,
		editor->cursor.pos.x,
		editor_get_actual_file(editor)->file.tab_size);

	size_t left = editor->view.col_offset;
	size_t right = left + editor->tsize.cols - 1;

	if (cursor_screen_x < left) {
		editor->cursor.pos.x = screen_to_file_x(
			line,
			left,
			editor_get_actual_file(editor)->file.tab_size);

		editor_sync_cursor(editor);
	}

	else if (cursor_screen_x > right) {
		editor->cursor.pos.x = screen_to_file_x(
			line,
			right,
			editor_get_actual_file(editor)->file.tab_size);

		editor_sync_cursor(editor);
	}
}


const struct language_plugin*
editor_get_language(const Editor* editor)
{
	assert(
		editor_get_actual_file_const(editor)->type !=
		EDITOR_FILE_PROTOTYPE);

	return editor_get_actual_file_const(editor)->language;
}


const struct lexer* editor_get_lexer(const Editor* editor)
{
	assert(
		editor_get_actual_file_const(editor)->type !=
		EDITOR_FILE_PROTOTYPE);

	return editor_get_actual_file_const(editor)->lexer;
}


const struct language_rules* editor_get_rules(const Editor* editor)
{
	assert(
		editor_get_actual_file_const(editor)->type !=
		EDITOR_FILE_PROTOTYPE);

	if (!editor_get_actual_file_const(editor)->language) {
		return NULL;
	}

	return editor_get_actual_file_const(editor)->language->rules;
}


IsWordChar editor_get_IsWordChar(const Editor* editor)
{
	assert(
		editor_get_actual_file_const(editor)->type !=
		EDITOR_FILE_PROTOTYPE);

	if (!editor_get_rules(editor)) {
		return is_utf_word_char;
	}

	if (!editor_get_actual_file_const(editor)
			 ->language->rules->is_word_char)
	{
		return is_utf_word_char;
	}

	else {
		return editor_get_actual_file_const(editor)
			->language->rules->is_word_char;
	}
}


ssize_t editor_has_language(const Editor* editor, const char* name)
{
	if (!name || editor->lang_plugins_data.size == 0) {
		return -1;
	}

	const Vector* languages = &editor->lang_plugins_data;

	for (size_t i = 0; i < languages->size; i++) {
		const LangPluginData* language_data =
			vector_get_const(languages, i);

		if (!language_data) {
			continue;
		}

		const struct language_plugin* language =
			language_data->language;

		if (!language || !language->name) {
			continue;
		}

		if (strcmp(language->name, name) == 0) {
			return i;
		}
	}

	return -1;
}


void editor_close_window(Editor* editor)
{
	if (!editor) {
		return;
	}

	if (editor->has_window) {
		window_close(&editor->window);
		editor->has_window = 0;
	}

	lua_plugin_window_cleanup(editor);
}
