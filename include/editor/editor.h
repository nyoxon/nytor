/// @file editor.h
/// @brief Declares the @b Editor type and some of its fundamental functions
///
/// The @b Editor is a "global structure" that contains virtually
/// all instances of other types/structures used in the program.
/// It is responsible for allocating and deallocating almost
/// everything the program uses and it is the first and last
/// thing that the program's main execution flow allocates
/// and deallocates. In addition to containing configuration
/// variables, keybinds, and practically everything else.
///
/// @author nyoxon
/// @date 2026

#ifndef EDITOR_H
#define EDITOR_H

#include <sys/types.h>

#include "file/file.h"
#include "editor/core/scroll.h"
#include "editor/core/config.h"
#include "editor/core/prompt.h"
#include "editor/core/editor_file.h"
#include "window/window.h"
#include "util/types/clipboard.h"
#include "util/types/stack.h"
#include "util/debug/error.h"
#include "util/debug/debug.h"
#include "terminal/style.h"
#include "terminal/input.h"
#include "plugins/plugin.h"


/// @brief Horizontal scroll offset
///
/// Offset used when scrolling horizontally
///
/// @warn Put this macro in action.h
#define HORIZONTAL_SCROLL_OVERLAP 8


/// @brief Filename of log file
///
/// Filename of the log file used when debug mode
#define DEBUG_FILE "debug.ny"


/// @brief Contains program startup settings
///
/// It is used only during program initialization, unlike
/// @b EditorFileOptions which is used to initialize
/// each instance of an EditorFile
///
/// Created manually by the main flow, destroyed statically
typedef struct {
	char** filenames;
	size_t filename_count;

	int debug_mode;
	int start_readonly;
	int open_config;
} EditorOptions;


/// @var EditorOptions::filenames
/// Filenames passed via command line

/// @var EditorOptions::filename_count
/// Size of @b filenames vareter

/// @var EditorOptions::debug_mode
/// Indicates whether the program will
///     run with debug options

/// @var EditorOptions::start_readonly
/// Indicates whether the program will start
///     by settings all files specified by @b filenames to readonly

/// @var EditorOptions::open_config
/// Indicates whether the first file opened
///     by the editor will be the configuration file


/// @brief The @b Editor struct represents the program itself
///
/// It contains virtually everything that is used during the
/// execution of the program. It is the first and last thing
/// that the program's main flow deals with.
///
/// Created by @b editor_init, destroyed by @b editor_free
///
/// @section responsible Who is resposible?
///
/// The program's main flow is the responsible for the memory
/// allocated within this struct.
typedef struct {
	Vector files;
	size_t actual_file_index;

	int file_watch_fd;

	struct config config;

	Cursor cursor;

	View view;
	TerminalSize tsize;

	Selection sel;

	Clipboard cb;

	int suspend;

	int selecting;
	int debug_mode;

	Log log;

	Prompt status_bar;

	Vector lang_plugins_data;

	int has_window;
	Window window;
	int autocomp_prompt_type;
	size_t autocomp_prompt_prefix_start;

	void* lua_window_state;
	void* lua_window_api;
	int lua_window_callback_ref;
} Editor;


/// @var Editor::files
/// Vector of the @b files being used by the program.
/// Acts as a circular buffer

/// @var Editor::actual_file_index
/// Position of the currently highlighted file in @b files.
/// This is the single source of truth for the current file;
/// use @b editor_get_actual_file to obtain its address.

/// @var Editor::file_watch_fd
/// FD used by the file-watching mechanism

/// @var Editor::config
/// A struct containing all the program's settings

/// @var Editor::cursor
/// A struct containing the current position of the
///     logical cursor used in the current file. This position
///     refers to the lines within a file, not to the screen.
///     To obtain the cursor's position relative to the screen,
///     the @b cursor.h file provides some useful functions

/// @var Editor::view
/// A struct containing the editor's "visible window"

/// @var Editor::tsize
/// A struct containing the terminal's size

/// @var Editor::sel
/// A struct that represents a selection of text inside
///     the program

/// @var Editor::cb
/// A struct containing the logical clipboard used
///     inside the program. It operates only internally,
///     unless there is a backend that enables it to
///     function in conjuction with a graphical session (X11 or Wayland)

/// @var Editor::suspend
/// Indicates whether the program should suspend
///     itself

/// @var Editor::selecting
/// Indicates whether the program is selecting
///     some text. While @b sel.active indicates whether a
///     selection exists, @b selecting indicates whether the
///     program is currently selecting (or willing to select) more text.
///     For example, if @b selecting is true and the user moves the
///     cursor, the selection boundaries will be updated; otherwise,
///     the current selection will be discarded

/// @var Editor::debug_mode
/// Indicates whether the program is in debug mode

/// @var Editor::log
/// A struct that represents the log file used while
///     in debug mode

/// @var Editor::status_bar
/// A struct that represents the prompt/statusbar

/// @var Editor::lang_plugins_data
/// A vector containing data about language
///     plugins

/// @var Editor::has_window
/// Indicates whether the program has an active
///    window

/// @var Editor::window
/// A struct containing the actual window


// --- EDITOR FUNCTIONS ---


/// @brief Create a @b Editor
///
/// @param[out] editor Pointer to where the editor will be created
/// @param[in] eoptions Pointer to the initialization options structure
/// @param[out] result Pointer to a Result structure
///
/// @return A negative value indicates that initialization failed
/// and that the program should abort. Any other value indicates
/// success
///
/// @note Called by main
///
/// @note Allocates dynamic memory
int editor_init(
	Editor* editor, const EditorOptions* eoptions, Result* result);


/// @brief Destroy a @b Editor
///
/// @param editor Pointer to the @b Editor structure
///
/// @note Must be called by the program's main flow
void editor_free(Editor* editor);


/// @brief Activate a prompt containing the current file name
///
/// A prompt will be activate containing the actual_file's filename
/// (or pathname) or "untitled" if the actual_file is untitled.
/// Tipically used when changing the current file in order to
/// show which file the user is editing
///
/// @param editor Pointer to the @b Editor structure
///
/// @pre The actual file must be a loaded @b EditorFile
///
/// @note Allocates dynamic memory
///
/// @note Called when switching the Editor::actual_file
void editor_prompt_init(Editor* editor);


/// @brief Check if there have been any external modifications to the file
///
/// The program calls this function when the file-watching
/// mechanism indicates that an external modification has occurred
/// to the current file.
/// The program does not concern itself with potential changes
/// to a file until that file becomes (or already is) the current
/// file
///
/// @param editor Pointer to the @b Editor structure
///
/// @note Called when the filewatching mechanism signals
/// that an event has been received
void editor_check_file_watch(Editor* editor);


/// @brief Check if the editor already has a file with that filename
///
/// Used to indicate to certain functions whether a file should be
/// presented using its filename (provided no other file shares
/// the same name) or its pathname
///
/// @param editor Pointer to the @b Editor structure
/// @param filename Filename to check
/// @param index Index of a file, in editor->files, that
///    will not be taken into account during the search
///
/// @return If negative, there is no other file with that name.
/// Otherwise, the index of the file.
ssize_t editor_has_equal_filename(
	const Editor* editor, const char* filename, size_t index);


/// @brief Check if the editor already has a file with that pathname
///
/// Find an open file by normalized path. A NULL path searches for an unnamed
/// loaded file. Returns 0 on successful search (including no match) and -1
/// when the path cannot be prepared; `index` is -1 when no match was found.
int editor_find_file(
	const Editor* editor, const char* path, ssize_t* index);


/// @brief Return the currently highlighted file
///
/// The pointer is derived from @b Editor::actual_file_index on every
/// call. Do not keep the returned pointer across operations that mutate
/// @b Editor::files.
///
/// @param editor Pointer to the @b Editor structure
///
/// @pre @b Editor::files must not be empty
/// @pre @b Editor::actual_file_index must be a valid index
EditorFile* editor_get_actual_file(Editor* editor);


/// @brief Return the currently highlighted file (const version)
///
/// @param editor Pointer to the @b Editor structure
///
/// @pre @b Editor::files must not be empty
/// @pre @b Editor::actual_file_index must be a valid index
const EditorFile* editor_get_actual_file_const(const Editor* editor);


/// @brief Append a file to @b Editor::files
///
/// @param editor Pointer to the @b Editor structure
/// @param ef Pointer to the file to append
void editor_files_push(Editor* editor, EditorFile* ef);


/// @brief Insert a file into @b Editor::files
///
/// If the insertion happens at or before the current file, the
/// @b Editor::actual_file_index is incremented so the current file
/// remains the same. If @b Editor::files is empty, the inserted file
/// becomes the current one.
///
/// @param editor Pointer to the @b Editor structure
/// @param index Position of the new file
/// @param ef Pointer to the file to insert
///
/// @pre @b index must not be greater than @b Editor::files.size
void editor_files_insert(
	Editor* editor, size_t index, EditorFile* ef);


/// @brief Remove and destroy a file from @b Editor::files
///
/// The @b Editor::actual_file_index is adjusted when the removed file
/// is before the current one. If the current file itself is removed,
/// the index is clamped to the new size (or zero when the vector becomes
/// empty); callers should normally select the next current file before
/// removing the current one.
///
/// @param editor Pointer to the @b Editor structure
/// @param index Position of the file to remove
///
/// @pre @b index must be a valid index
void editor_files_remove_at(Editor* editor, size_t index);


/// @brief Free @b Editor::files and reset the current index
///
/// @param editor Pointer to the @b Editor structure
void editor_files_free(Editor* editor);


/// @brief Check if the editor has opened the plugin for the
/// specified language
///
/// Used by the Lua API to indicate whether the editor
/// has a specific language
///
/// @param editor Pointer to the @b Editor structure
/// @param name Name of the language
///
/// @return If negative, no such language exists. Otherwise,
/// the index of the associated plugin in editor->lang_plugins_data
ssize_t editor_has_language(const Editor* editor, const char* name);


/// @brief Create the lexer tokens of a file for the first time
///
/// Must be used when initializing the Editor::actual_file
///
/// @param editor Pointer to the @b Editor structure
///
/// @pre The actual_file's tokens must not have been
/// initialized previously
/// @pre The actual_file must be a loaded @b EditorFile
///
/// @note Allocates dynamic memory
void editor_create_syntax(Editor* editor);


/// @brief Update the lexer tokens of a file
///
/// Must be used in order to update the tokens after
/// a operation that modifies the actual_file in some way
///
/// @param editor Pointer to the @b Editor structure
///
/// @pre The actual_files's tokens must have been
/// initialized previously
/// @pre The actual_file must be a loaded @b EditorFile
///
/// @note Allocates dynamic memory
///
/// @note Called by main
void editor_update_syntax(Editor* editor);


/// @brief Translate the logical position of the cursor within
///     the file to is position on the screen
///
/// Simply a helper so you don't have to fetch the current line
/// and call file_to_screen_x manually
///
/// @param editor Pointer to the @b Editor structure
///
/// @pre The actual_file must be loaded @b EditorFile
size_t editor_cursor_screen_x(Editor* editor);


/// @brief Synchronize the preferred_column of the cursor
///
/// Must be called after any operation that modifies the
/// cursor position
///
/// @param editor Pointer to the @b Editor structure
///
/// @pre The actual_file must be a loaded @b EditorFile
void editor_sync_cursor(Editor* editor);


/// @brief Correct the cursor position within the @b view
///
/// Tipically called when @b cursor_follow_scroll is true
///
/// @param editor Pointer to the @b Editor structure
///
/// @pre The actual_file must be a loaded @b EditorFile
void editor_clamp_cursor_to_view(Editor* editor);

/// @brief Close the active window and release any Lua window state.
void editor_close_window(Editor* editor);


/// @brief Calculate the gutter width
///
/// The gutter width is the screen space used to render the
/// line numbers
///
/// @param line_count Number of lines inside the file
///
/// @note You will need to check manually if the
///    @b line_numbers setting is enabled
size_t get_gutter_width(size_t line_count);


/// @brief Return a pointer to the @b language_plugin of the @b actual_file
///
/// @param editor Pointer to the @b Editor structure
///
/// @return A pointer to the @b language_plugin being used
/// by the @b actual_file. NULL if it is not using any.
const struct language_plugin*
editor_get_language(const Editor* editor);


/// @brief Return a pointer to the @b language_rules of the @b actual_file
///
/// @param editor Pointer to the @b Editor structure
///
/// @return A pointer to the @b language_rules being used
/// by the @b actual_file. NULL if it is not using any.
const struct language_rules* editor_get_rules(const Editor* editor);


/// @brief Return a pointer to the @b lexer of the @b actual_file
///
/// @param editor Pointer to the @b Editor structure
///
/// @return A pointer to the @b lexer being used by the @b actual_file.
/// NULL if it is not using any.
const struct lexer* editor_get_lexer(const Editor* editor);


/// @brief Return a pointer to the @b IsWordChar of the @b actual_file
///
/// The @b IsWordChar is defined by a language plugin and indicates
/// what a word is inside that language.
///
/// @return If actual_file does not have a language specified, the returned
/// function will be a generic one.
IsWordChar editor_get_IsWordChar(const Editor* editor);

#endif
