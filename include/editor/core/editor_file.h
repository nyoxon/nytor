/// @file editor_file.h
///
/// @brief Declares the @b EditorFile type and some fundamental functions
///
/// An @b EditorFile should be an even higher-level abstraction
/// of a file. It should contain information that a @b File
/// on its own arguably shouldn't need to known, such
/// as whether it is an internal file, or which language
/// lexer it uses.
///
/// An @b EditorFile will be @b Loaded or @b Prototype.
/// Furthermore, an loaded @b EditorFile will be a
/// virtual file or a normal file.
///
/// @subsection internalxprototype Loaded and Prototype
///
/// A @b prototype file is a file which does not have
/// its content loaded into memory, but whose
/// containing @b EditorFile structure holds only
/// information that will be used during its future initialization.
/// Given its nature, it's responsability of whoever deals
/// with EditorFile, given that they lack information that
/// only becomes available once the file has been initialized.
///
/// A @b loaded file is a initialized file
///
/// @subsection virtual and normal
///
/// A @b virtual file is a file that its content belongs
/// solely to the processs memory associated with the
/// program.
/// A virtual file can be:
///
/// - @b new, which is a file that is created by the
/// editor itself and that can (and should) be saved
/// on disk
///
/// - @b internal, which is a file that is created by
/// the editor itsef and that cannot be saved on disk.
/// Its use appears primarly in the creation of help
/// files for prompt commands and for executing Lua
/// scripts without the need for the script to be loaded
/// onto the disk
///
/// A @b normal file is a file that its content
/// exists on the disk
///
/// Inside the program, every single @b EditorFile will
/// be created as a prototype first, then initialized
/// in order to be a loaded file.


#ifndef EDITOR_FILE_H
#define EDITOR_FILE_H

#include <sys/types.h>
#include <sys/stat.h>
#include <time.h>

#include "util/types/stack.h"
#include "util/types/position.h"
#include "util/types/u32string.h"
#include "util/types/hash.h"
#include "editor/core/scroll.h"
#include "file/file.h"
#include "plugins/plugin.h"


/// @brief undo/redo stack buffer size
///
/// Used by the undo/redo mechanism
#define HISTORY_CAPACITY 200


/// @brief Some metadata associated with a file
///
/// It's necessary because when the program saves
/// a file, the file-watching mechanism will count this
/// change, even though it's internal, as a change, and
/// therefore it will notify us that it has occured.

/// Therefore, this struct stores useful file metadata
/// whenever the program saves the file. When the notification
/// that the file has been modified arrives, we compare
/// the file's current metadata with metadata present here: if
/// they differ, it means the file has indeed been changed
/// externally.
///
/// Created and destroyed statically
typedef struct {
	ino_t inode;
	struct timespec mtime;
	off_t size;
} FileMetadata;


/// @var FileMetadata:inode
/// Inode (different in BSD) associated with the file

/// @var FileMetadata:mtime
/// Last time the file has been modified

/// @var FileMetadata:size
/// Last known file size


/// @brief Options for the initialization of a @b EditorFile
///
/// A structure that contains some information used
/// to initialize a @b EditorFile.
/// Must be created manually in order to pass to
/// @b editor_file_open
///
/// Created and destroyed statically
typedef struct {
	const char* path;
	int readonly;

	size_t default_tab_size;
	int default_use_spaces;

	int file_watch_fd;
} EditorFileOptions;


/// @var EditorFileOptions::path
/// Pathname to the file
///
/// The pathname, if relative, is relative to the
/// process PWD

/// @var EditorFileOptions::readonly
/// If the file should be created as readonly.
///
/// readonly = 0 means "i would really like to be able
/// to modify the file", but the file might end up
/// being created as readonly (see EditorFile::readonly)

/// @var EditorFileOptions::default_tab_size
/// The tab_size that will be used for this file

/// @var EditorFileOptions::default_use_spaces
/// If this file should use spaces as indentation

/// @var EditorFileOptions::file_watch_fd
/// Global fd of the file-watching mechanism (Editor::file_watch_fd)


/// @brief Type of a @b EditorFile
///
/// See the documentation of editor_file.c for more information
typedef enum {
	EDITOR_FILE_LOADED,
	EDITOR_FILE_PROTOTYPE,
} EditorFileType;


/// @brief Only known data of a prototype @b EditorFile
typedef struct {
	EditorFileOptions options;
} EditorFilePrototypeData;


/// @var EditorFilePrototypeData::options
/// Literally a @b EditorFileOptions


/// @brief A high-level abstraction of a file
///
/// Must contain some information that the
/// @b File on its own should not known.
/// Unfortunatey, this "should not known" is not very
/// consistent across some parts of the code.
///
/// See the documentation of editor_file.h itself for more
/// information
///
/// @subsection responsible Who is responsible?
///
/// The @b Editor structure is responsible for
/// the memory allocated within this structure
typedef struct {
	File file;
	int new_file;
	int tokenized; // the file was tokenized at least 1 time

	EditorFileType type;

	// should only be used when type = EDITOR_FILE_PROTOTYPE
	EditorFilePrototypeData proto_data;

	int internal;
	int readonly;

	struct lexer* lexer;
	const struct language_plugin* language;

	Cursor cursor;
	View view;

	Stack undo;
	Stack redo;

	u32string replace_pattern;
	u32string replace_text;
	int replace;

	int watch_descriptor;
	int watch_file_descriptor;
	int file_watch_fd;

	FileMetadata metadata;

	int externally_modified;
	int externally_deleted;
	int externally_moved_from;
	int externally_attrib_changed;
} EditorFile;


/// @var EditorFile::file
/// A @b file structure

/// @var EditorFile::new_file
/// If it is a new file
///
/// A new file is a virtual file created by the editor itself

/// @var EditorFile::internal
/// If it is an internal file
///
/// A internal file is a virtual file created by the editor
/// itself that cannot be saved on disk

/// @var EditorFile::readonly
/// If it is an readonly file.
///
/// A readonly file inside the editor itself is just
/// a file that the user cannot write on it, not a file
/// that they don't have the permission, inside the filesystem,
/// to write on it, even though both things may coincide.
/// A readonly file also does not contain
/// an undo/redo stack, which saves memory.
///
/// @note There is a known issue where the editor could
/// crashes with a Floating Point Exception when
/// handling readonly files. This happens when an operation
/// that modifies the file takes place (which shouldn't happen
/// given its readonly nature). The error occurs because
/// the modification operation will likely attempt to create
/// an entry in the stack undo/redo, which does not exist
/// (has not been initialized) as the file is readonly
///
/// It is possible to change this using the "set perm" command
/// inside the prompt. However, this will not be permitted
/// if the user actually does not have read/write permissions
/// for the file within the filesystem.

/// @var EditorFile::tokenized
/// Indicates whether the tokens of the lexer have already
/// been created at least once.
///
/// The need for this value arises from the mechanism
/// for updating the tokens in the file.
/// The creation of the tokens should take place during
/// file initialization while the update should occur
/// whenever necessary

/// @var EditorFile::type
/// Indicates if the file is loaded or a prototype
///
/// See the documentation of the editor_file.c itself

/// @var EditorFile::proto_data
/// The only data that should be used when the
/// file is a prototype

/// @var EditorFile::cursor
/// Logic representation of the cursor inside this file.
///
/// This is necessary (along with Editor::cursor) to
/// return the cursor to where it was when the current
/// file changes. This means that the cursor actually
/// used when editing a file is the Editor::cursor, while
/// this cursor is just a `backup` or something similar

/// @var EditorFile::view
/// A struct containing the visible window inside the file.
///
/// In a similar way as informed in EditorFile::cursor, this value acts as
/// a backup, while the value actually used is Editor::view

/// @var EditorFile::replace
/// Indicates whether the editor is performing a replacement operation and
/// that EditorFile::replace_pattern and EditorFile::replace_text
/// can be used.
///
/// It is the responsibility of the replacement function to
/// synchronize the three values.

/// @var EditorFile::replace_pattern
/// Used during a replacement operation to store the pattern
/// to be replaced. Must be used only when EditorFile::replace = 1

/// @var EditorFile::replace_text
/// Used during a replacement operation to store the text
/// to be inserted. Must be used only when EditorFile::replace = 1

/// @var EditorFile::undo
/// Stack containing the lastest @b UNDOABLE operations performed
/// on the file.
///
/// The memory should be initialized only when the file is not
/// readonly.
///
/// It is the responsibility of any function that modifies the
/// editor in an undoable way to create an entry in the undo stack.
/// The file action.c already has some useful generic functions
/// that do that.
///
/// Whenever an undo occurs, an entry must be created at the
/// redo stack containing a @b READOABLE operation.

/// @var EditorFile::redo
/// Stack containing the lastest @b READOABLE operations performed
/// on the file
///
/// It is the reponsibility of any undo action to
/// create an entry in the redo stack.
///
/// Whenever and redo occurs, an entry must be created at
/// the undo stack containing a @b UNDOABLE operation

/// @var EditorFile::lexer
/// A pointer to the lexer structure inside the language
/// plugin.
///
/// If the pointer is @b NULL, the file is not using a lexer

/// @var EditorFile::language
/// A pointer to the language structure inside the
/// language plugin
///
/// If the pointer is @b NULL, the file is not using a language

/// @var EditorFile::file_watch_fd
/// The global fd used by the file-watching mechanism, ie,
/// the fd that represents the instance created by the
/// engine's initialization function
///
/// file_watch_fd < 0 means that the file is not being
/// watched

/// @var EditorFile::watch_descriptor
/// The watch descriptor associated with this file
///
/// Actually, the watcher is associated with the parent
/// directory of the file
///
/// file_watch_fd < 0 means that the file is not being
/// watched

/// @var EditorFile::watch_file_descriptor
/// Used by the kqueue mechanism

/// @var EditorFile::externally_modified
/// Indicates whether the file has been externally modified

/// @var EditorFile::externally_deleted
/// Indicates whether the file has been externally deleted

/// @var EditorFile::externally_moved_from
/// Indicates whether the file has been moved from
/// its current directory

/// @var EditorFile::externally_attrib_changed
/// Indicates whether the file permissions, inside
/// the filesystem, of the file has been changed


/// @brief Create a prototype @b EditorFile
///
/// Create and return a @b EditorFile with
/// EditorFile::type == EDITOR_FILE_PROTOTYPE and
/// EditorFile::proto_data = *options.
/// All other member are initialized to 0 (or NULL) and
/// must not be read or written until the file is
/// initialized.
///
/// @param A pointer to an @b EditorFileOptions structure
///
/// @return A prototype @b EditorFile
///
/// @pre Options must be a non-null pointer
///
/// @note A prototype must contain the information
/// necessary for the initialization of a normal file.
/// For this reason, options->filename should be @b NULL
/// only if the @b editor_file_open is called immediately
/// after this function.
///
/// @note The functions returns the value itself because
/// it cannot fails (fails means the program crashing)
EditorFile editor_file_prototype(const EditorFileOptions* options);


/// @brief Create a loaded @b EditorFile
///
/// Create an return a loaded file.
///
/// Create a loaded file means to initialize a prototype one.
///
/// @param[out] ef Pointer to the where the @b EditorFile should
///    be stored
///
/// @param[in] lang_plugins_data Editor::lang_plugins_data
/// @param[in] result A pointer to a @b Result structure, may be NULL
///
/// @return A negative value means that the initialization failed
///
/// @pre The @b ef must point to a prototype @b EditorFile
/// @note Allocates dynamic memory
/// @note EditorFileOptions::path can be null, which means
/// a virtual file will be created
int editor_file_open(
	EditorFile* ef, // a prototype
	const Vector* lang_plugins_data,
	Result* result);


/// @brief Destroy a @b EditorFile
///
/// The function returns immediately if @b ef is
/// a prototype file.
///
/// @param ef Pointer to a @b EditorFile structure
void editor_file_free(EditorFile* ef);


/// @brief Associate a language plugin with a file
///
/// The internal pointer in @b ef that represents
/// the language plugin used by the file will point
/// to the first plugin whose rules encompass the
/// file's extension or custom name @b filename.
/// This function should be used when initializing an
/// @b EditorFile
///
/// @param ef Pointer to the @b EditorFile
/// @param filename Filename of the file inside ef
/// @param lang_plugins_data Editor::lang_plugins_data
///
/// @pre ef must be a loaded @b EditorFile
/// @note It is not an error to pass a NULL filename; the
///    function will simply return immediately
void editor_file_set_lang_plugin(
	EditorFile* ef,
	const char* filename,
	const Vector* lang_plugins_data);


/// @brief Change the language used by the file
///
/// Changes the language of the actual file to the
/// language specified by @b lang_name, if it exists
///
/// @param ef Pointer to a @b EditorFile structure
/// @param lang_name Name of the language
/// @param lang_plugins_data Editor::lang_plugins_data
///
/// @return Negative means that the change has failed
int editor_file_change_lang(
	EditorFile* ef,
	const char* lang_name,
	const Vector* lang_plugins_data);


/// @brief Create a watcher for the file
///
/// Creates a watcher used by the file-watching
/// mechanism for the specified @b ef.
///
/// If @b ef is a new and untitled file, the watcher
/// will be placed on the parent directory
///
/// @param ef Pointer to a @b EditorFile structure
/// @param filename Filename of the file
/// @param file_watch_fd Editor::file_watch_fd
void editor_file_set_watcher(
	EditorFile* ef, const char* filename, int file_watch_fd);


/// @brief Rebind the file-level watcher to the current inode
///
/// An atomic save replaces the file's inode. On platforms whose
/// file watcher follows the inode (kqueue), the previous watcher
/// must be removed and recreated for the new file. This is a
/// no-op on inotify, where the watcher is on the parent directory.
///
/// @param ef Pointer to a @b EditorFile structure
/// @param file_watch_fd Editor::file_watch_fd
void editor_file_refresh_file_watcher(
	EditorFile* ef, int file_watch_fd);


/// @brief Remove the watcher of the file
///
/// Deletes, if exists, the watcher of the file
///
/// @param ef Pointer to a @b EditorFile structure
/// @param file_watch_fd Editor::file_watch_fd
void editor_file_del_watcher(EditorFile* ef, int file_watch_fd);


/// @brief Update @b EditorFile::metadata
///
/// Should be called after saving the file
///
/// @param ef Pointer to a @b EditorFile structure
void editor_file_update_metadata(EditorFile* ef);


/// @brief Callback on a modified notification
///
/// @param ef Pointer to a @b EditorFile structure
void handle_file_modified(EditorFile* ef);


/// @brief Callback on a deleted notification
///
/// @param ef Pointer to a @b EditorFile structure
/// @param file_watch_fd Editor::file_watch_fd
void handle_file_deleted(EditorFile* ef, int file_watch_fd);


/// @brief Callback on a movedfrom notification
///
/// @param ef Pointer to a @b EditorFile structure
/// @param file_watch_fd Editor::file_watch_fd
void handle_file_moved_from(EditorFile* ef, int file_watch_fd);


/// @brief Callback on moveinto notification
///
/// @param ef Pointer to a @b EditorFile structure
void handle_file_moved_into(EditorFile* ef);


/// @brief Callback on attribchanged notification
///
/// @param ef Pointer to a @b EditorFile structure
void handle_file_attrib_changed(EditorFile* ef);


/// @brief Callback on create notification
///
/// @param ef Pointer to a @b EditorFile structure
/// @param file_watch_fd Editor::file_watch_fd
void handle_file_create(EditorFile* ef, int file_watch_fd);


/// @brief Synchronize the content of the file
///
/// Updates the content of the current file to match
/// the current content of the file on the filesystem
///
/// @param ef Pointer to a @b EditorFile structure
/// @param ef Pointer to a @b Result structure
///
/// @return Negative means a error has occurred
///
/// @pre The file must be normal
int editor_file_sync(EditorFile* ef, Result* result);


/// @brief Indicates whether the file has changed
///
/// Simply returns whether at least one of the
/// externally_* values inside the @b EditorFile
/// is true
///
/// @param ef Pointer to a @b EditorFile structure
///
/// @return 1 means true, 0 false
int editor_file_changed(const EditorFile* ef);


/// @brief Set EditorFile::readonly to 1
///
/// @param ef Pointer to a @b EditorFile structure
void editor_file_set_readonly(EditorFile* ef);


/// @brief Try to set EditorFile::readonly to 0
///
/// It's not possible to change the value to 0 if
/// the user does not have write permissions for
/// the file inside the filesystem
///
/// @param ef Pointer to a @b EditorFile structure
///
/// @return Negative means that an error occurred
int editor_file_set_writeable(EditorFile* ef);

/* Token/highlight helpers (EditorFile owns lexer/tokenization state). */
void editor_file_create_tokens(EditorFile* ef);
void editor_file_recalculate_tokens(
	EditorFile* ef, ssize_t* start, ssize_t* end);
void editor_file_destroy_tokens(EditorFile* ef);

/* Tokenize one line on demand (resets/prepares lexer; safe for random access). */
int editor_file_tokenize_line(
	EditorFile* ef,
	size_t y,
	struct token* tokens,
	size_t max_tokens,
	size_t* ntokens);

/* Prepare lexer for sequential tokenization starting at start_y. */
void editor_file_prepare_tokenize_range(
	EditorFile* ef, size_t start_y);

/* Tokenize one line assuming sequential prepared range (no reset). */
int editor_file_tokenize_line_prepared(
	EditorFile* ef,
	size_t y,
	struct token* tokens,
	size_t max_tokens,
	size_t* ntokens);


#endif
