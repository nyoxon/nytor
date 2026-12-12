/// @file file.h
///
/// @brief Definition of File and related functions
///
/// File must be a logical representation of the file itself.
/// In this implementation, it contains a vector of Lines,
/// but a better implementation should simply have a way
/// to define what constitutes a line in the file.
///
/// @author nyoxon
/// @date 2026


#ifndef FILE_H
#define FILE_H

#include "file/line.h"
#include "util/types/vector.h"
#include "util/debug/error.h"
#include "util/types/u32string.h"
#include "util/types/position.h"
#include "util/types/cursor.h"
#include "util/types/clipboard.h"
#include "util/types/selection.h"
#include "plugins/plugin.h"
#include "plugins/language_syntax.h"


/// @brief A logical representation of a file
///
/// A @b File should be the structure resposible for dealing
/// directly with files, whether they are real/normal, that
/// is, that exist properly in the filesystem, or virtual,
/// that is, files that only exist in memory and
/// that are created by editor.
///
/// A @a virtual file can be @b new or @b internal; the difference
/// is that an @b internal file cannot be saved to disk. Naturally,
/// when a @b new file is saved to disk, it loses its @a new state.
typedef struct {
	char* filename; // display name; must be freed
	char*
		relative; // path relative to the process working directory; must be freed
	char*
		absolute; // absolute path used for identity and I/O; must be freed
	Vector lines; // must be freed


	/*
	The relationship between line.dirty and file.dirty
	isn't that direct:

	line.dirty usually implies file.dirty (except in special cases)

	file.dirty may implies line.dirty */


	int dirty;			// if there are unsaved changes
	int has_dirty_line; // if there is at least one dirty line

	size_t tab_size;
	int use_spaces; // ' ' instead of '\t'
} File;


/// @var File::filename
///
/// Name of the file inside the program.

/// @var File::relative
///
/// Pathname of the file relative to the CWD of the running process

/// @var File::absolute
///
/// Absolute pathname of the file

/// @var File::lines
///
/// A @b Vector of lines

/// @var File::dirty
///
/// Flag that indicates whether the file has unsaved changes

/// @var File::has_dirty_line
///
/// Flag used during retokenization indicating whether
/// the file has a line that should be retokenized

/// @var File::tab_size
///
/// Number of spaces that visually equate to a tab

/// @var File::use_spaces
///
/// Indicates whether Tab inserts spaces instead of a tab.

/// @brief Prepare path fieds for a Fie
///
/// Owned, prepared path fields for a File. Initialize with {0}; prepare leaves
/// the current value unchanged on failure. A NULL path clears the fields; an
/// empty path or a path ending in '/' is rejected. `absolute` is normalized
/// lexically and resolves existing filesystem prefixes. file_set_name_take
/// consumes the prepared fields.
typedef struct {
	char* filename;
	char* relative;
	char* absolute;
} FileName;


/// @brief Indicates what is a word
typedef int (*IsWordChar)(uint32_t c);


/// @brief Init File options
typedef struct {
	const char* path;
	size_t tab_size;
	int use_spaces;
} FileOptions;


/// @brief Init a File with defaults values
void file_init(File* file);


/// @brief Push a Line into File::lines
void file_push(File* file, Line* line);

/// @brief Open or create a File
///
/// @return Negative indicates failure
int file_open(File* file, FileOptions* options, Result* result);


/// @brief Free a File
void file_free(File* file);


/// @brief Prepare path fields
///
/// Prepare path fields without changing a File. `out` must be initialized with
/// {0}; on success its previous value is freed and replaced.
int file_name_prepare(const char* path, FileName* out);


/// @brief Free a FileName
void file_name_free(FileName* name);

/// @brief Transfer a prepared name into a File
///
/// Transfer a prepared name into a File. This operation does not allocate.
void file_set_name_take(File* file, FileName* name);


/// @brief Prepare and set the File's path
///
/// Prepare and set the File's path transactionally. Returns 0 on success and
/// -1 on failure; existing fields remain unchanged on failure.
int file_set_name(File* file, const char* path);

/// @brief Create the tokens for the first time
void file_create_tokens(File* file, struct lexer* lexer);


/// @brief Recreate the tokens
void file_recalculate_tokens(
	File* file,
	struct lexer* lexer,
	ssize_t* start, // only for debug
	ssize_t* end	// only for debug
);


/// @brief Tokenize a single line on demand
///
/// Tokenize a single line on demand (no storage). Prepares lexer hidden context
/// for the line's state_in (reset + prepare_resume) so it is safe to call for
/// arbitrary lines (used by search). Returns number of tokens.
size_t file_tokenize_line(
	File* file,
	struct lexer* lexer,
	size_t y,
	struct token* tokens,
	size_t max_tokens);


/// @brief Prepare lexer to tokenize a visible range
///
/// Prepare lexer to tokenize a visible range starting at `start_y` in sequence.
/// Call once, then tokenize lines start_y..end sequentially with
/// file_tokenize_line_prepared() without resetting between them.
void file_prepare_tokenize_range(
	File* file, struct lexer* lexer, size_t start_y);


/// @brief Tokenize a line assuming lexer is already prepared
///
/// Tokenize a line assuming lexer is already positioned/prepared for this line's
/// state_in (sequential visible-range rendering). Does not reset lexer.
size_t file_tokenize_line_prepared(
	File* file,
	struct lexer* lexer,
	size_t y,
	struct token* tokens,
	size_t max_tokens);


/// @brief Synchonizes the file's content
int file_sync(File* file, Result* result);


void file_convert_spaces_to_tabs(File* file);
void file_convert_tabs_to_spaces(File* file);

/// @brief Save a File
int file_save(File* file, Result* result);

/// @brief Insert a char at (pos.x, pos.y)
int file_insert_char(File* file, const Position pos, uint32_t c);


/// @brief Delete a char at (pos.x, pos.y)
int file_delete_char(File* file, const Position pos);

/// @brief Insert a newline at (pos.x, pos.y)
int file_insert_newline(
	File* file, const Position pos, Result* result);


/// @brief Move a line up
int file_move_line_down(File* file, size_t y, Result* result);


/// @brief Move a line down
int file_move_line_up(File* file, size_t y, Result* result);


/// @brief Merge two lines
int file_merge_lines(File* file, size_t y, Result* result);


int file_indent_a_line(File* file, size_t y, Result* result);

int file_indent_selection(File* file, Selection* sel, Result* result);

int file_unindent_a_line(File* file, size_t y, Result* result);

int file_unindent_selection(
	File* file, Selection* sel, Result* result);


/// @param move_cursor Indicates how much the cursor should move
int file_comment_line(
	File* file,
	size_t y,
	const char* comment_fmt,
	ssize_t* move_cursor);

/// @param move_cursor Indicates how much the cursor should move
/// @param cursor_y The y component of the cursor's position
int file_comment_selection(
	File* file,
	Selection* sel,
	const char* comment_fmt,
	size_t cursor_y,
	ssize_t* move_cursor);


int file_delete_selection(File* file, Selection* sel, Result* result);


int file_copy_selection(
	const File* file,
	Clipboard* cb,
	const Selection* sel,
	Result* result);


/// @param c Where the clipboard will be pasted
int file_paste_clipboard(
	File* file, const Clipboard* cb, Cursor* c, Result* result);


/// @param select_line_selects_next If true, the selection end
/// will be (0, y + 1); otherwise, it will be (size(line[y]), y)
int file_select_line(
	const File* file,
	size_t y,
	Selection* sel,
	int select_line_selects_next);


int file_select_all_file(const File* file, Selection* sel);

u32string* file_get_line_text(File* file, size_t y);
const u32string* file_get_line_text_const(const File* file, size_t y);

Line* file_get_line(File* file, size_t y);

void file_set_line_dirty(File* file, size_t y);
void file_set_has_dirty_line(File* file);


size_t file_num_lines(const File* file);


size_t file_size_line(const File* file, size_t y);

void file_set_all_lines_dirty(File* file);


#endif
