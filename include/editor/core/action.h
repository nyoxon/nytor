/// @file action.h
///
/// @brief Contains functions that perform an "action" within
/// the Editor
///
/// The idea is to maintain several functions to perform
/// a specific task so that other parts of the program
/// can use them to interact with the editor.
///
/// Following this logic, the public functions provided
/// here that significantly modify the editor's content
/// should have the following signature:
///
/// int editor_some_action(
///		Editor* editor,
///		...,
///		Result* result,
///		int show_error)
///
/// @b result is a optional pointer to a @b Result initialized by
/// the caller of the function that will contain the error,
/// should one occur, within the function
///
/// @b show_error is a flag indicating whether, in the event
/// of an error, it should also appear in the prompt. This value
/// will be considerated only when @b result is non-null
///
/// @subsection pattern_rules Pattern rules
///
/// The name "pattern" is used for some variables/parameters
/// within search or replace functions. These patterns,
/// which are templates to be searched for within the editor,
/// must follow certain rules:
///
/// - They must not contain significant escape characters.
/// It's okay to have literal escape characters, but these
/// will not be treated as having any special meaning. This
/// means, among other things, that a pattern must be contained
/// within a single line.
///
/// @b EXAMPLE:
///
/// Assume the pattern "hello\t\n". The program will attempt
/// to search for this string literally; it will not translate
/// \t into a tab or \n into a newline.
/// This limitation leaves room for potential improvement
/// in the future.
///
/// @author nyoxon
/// @data 2026


#ifndef EDITOR_ACTION_H
#define EDITOR_ACTION_H

#include "editor/editor.h"
#include "editor/core/history.h"


/// @brief Create a PTY in the current session
///
/// @param editor Pointer to a Editor
/// @param result Pointer to a @b Result
/// @param show_error Show error in prompt
///
/// @return Negative indicates failure
///
/// @note Does not change the current selection
int editor_open_terminal(
	Editor* editor, Result* result, int show_error);


/// @brief Update the limits of some things
///
/// @param editor Pointer to a Editor
///
/// @note Does not change the current selection
void editor_update_size(Editor* editor);


/// @brief Suspend the process
///
/// @param editor Pointer to a Editor
///
/// @note Does not change the current selection
void editor_suspend(Editor* editor);


/// @brief Update Editor::view based on the position of Editor::cursor
///
/// @param editor Pointer to a Editor
///
/// @note Should be called everytime the position of the cursor
/// changes
void editor_cursor_update(Editor* editor);


/// @brief Move the cursor to @b Position, then calls
/// @b editor_cursor_update
///
/// @param editor Pointer to a @b Editor
///
/// @note Does not change the current selection
void editor_cursor_move(Editor* editor, Position pos);


/// @brief Change Editor::actual_file
///
/// @param editor Pointer to a @b Editor
/// @param index Index in Editor::files
/// @param result Pointer to a @b Result
/// @param show_error Show error in prompt
///
/// @return Negative indicates failure
///
/// @note Clear the current selection
int editor_change_actual_file(
	Editor* editor, size_t index, Result* result, int show_error);


/// @brief Change to the next file in the buffer
///
/// @param editor Pointer to a @b Editor
/// @param result Pointer to a @b Result
/// @param show_error Show error in prompt
///
/// @return Negative indicates failure
///
/// @note Clear the current selection
int editor_change_next_file(
	Editor* editor, Result* result, int show_error);


/// @brief Change to the previous file in the buffer
///
/// @param editor Pointer to a @b Editor
/// @param result Pointer to a @b Result
/// @param show_error Show error in prompt
///
/// @return Negative indicates failure
///
/// @note Clear the current selection
int editor_change_prev_file(
	Editor* editor, Result* result, int show_error);


/// @brief Set or change the name of a file
///
/// Just set/change the name
///
/// @param editor Pointer to a @b Editor
/// @param name New name
/// @param index Position of the file
/// @param result Pointer to a @b Result
/// @param show_error Show error in prompt
///
/// @return Negative indicates failure
///
/// @note Does not change the current selection
int editor_set_file_name(
	Editor* editor,
	const char* name,
	size_t index,
	Result* result,
	int show_error);


/// @brief Create a new untitled virtual @b EditorFile
///
/// Every new file created by the editor is virtual
/// until someone saves it to the disk
///
/// @param editor Pointer to a @b Editor
/// @param readonly Suggestion for EditorFile::readonly
/// @param result Pointer to a @b Result
/// @param show_error Show error in prompt
///
/// @return Negative indicates failure
///
/// @note Clear the current selection
int editor_create_new_file(
	Editor* editor, int readonly, Result* result, int show_error);


/// @brief Create new internal @b EditorFile
///
/// @param editor Pointer to a @b Editor
/// @param name Name of the file
/// @param content Initial content added to the file
/// @param result Pointer to a @b Result
/// @param show_error Show error in prompt
///
/// @return Negative indicates failure
///
/// @note @b name may be @b NULL
/// @note @b content may be @b NULL
/// @note Clear the current selection
int editor_create_internal_file(
	Editor* editor,
	const char* name,
	Clipboard* content,
	Result* result,
	int show_error);


/// @brief Open a file
///
/// Creating is not the same thing as opening a file.
/// This function should be used to open a file that
/// exists on disk
///
/// @param editor Pointer to a @b Editor
/// @param filename Name of the file
/// @param readonly EditorFile::readonly
/// @param result Pointer to a @b Result
/// @param show_error Show error in prompt
///
/// @return Negative indicates failure
///
/// @note Clear the current selection
int editor_open_file(
	Editor* editor,
	const char* filename,
	int readonly,
	Result* result,
	int show_error);


/// @brief Forcefully closes a file
///
/// Forcefully means that the editor will not attempt
/// to save any potentially unsaved content from the file
///
/// The current file will be the previous one
///
/// @param editor Pointer to a @b Editor
/// @param index Position in Editor::files
/// @param result Pointer to a @b Result
/// @param show_error Show error in prompt
///
/// @return Negative indicates failure
///
/// @note Clear the current selection
int editor_close_file_forced(
	Editor* editor, size_t index, Result* result, int show_error);


/// @brief Close a file
///
/// The current file will be the previous one
///
/// @param editor Pointer to a @b Editor
/// @param index Position in Editor::files
/// @param result Pointer to a @b Result
/// @param show_error Show error in prompt
///
/// @return Negative indicates failure
///
/// @note Clear the current selection
int editor_close_file(
	Editor* editor, size_t index, Result* result, int show_error);


/// @brief Function called when the file is deleted
///
/// @param editor Pointer to a @b Editor
void editor_handle_deleted(Editor* editor);


/// @brief Function called when the file is moved_from
///
/// moved_from means that the file has changed directories
///
/// @param editor Pointer to a @b Editor
void editor_handle_moved_from(Editor* editor);


/// @brief Function called when the file is created
///
/// Only relevant when the editor is editing a virtual
/// file and someone creates a file with the same
/// name in the filesystem
///
/// @param editor Pointer to a @b Editor
void editor_handle_created(Editor* editor);


/// @brief Function called when the file is modified
///
/// @param editor Pointer to a @b Editor
void editor_handle_modified(Editor* editor);


/// @brief Function called when the permissions of the file change
///
/// @param editor Pointer to a @b Editor
void editor_handle_attrib_changed(Editor* editor);


/// @brief Save a file on the disk
///
/// @param editor Pointer to a @b Editor
/// @param index Position in Editor::files
/// @param result Pointer to a @b Result
/// @param show_error Show error in prompt
///
/// @return Negative indicates failure
///
/// @note Does not change the current selection
int editor_save_file(
	Editor* editor, size_t index, Result* result, int show_error);


/// @brief Request the termination of the program
///
/// "Request" means that this is not the function that will
/// actually terminate the program in the sense of
/// deallocating resources
///
/// @param editor Pointer to a @b Editor
/// @param result Pointer to a @b Result
/// @param show_error Show error in prompt
///
/// @return 0 means that the program should terminate. The
/// returned value must be interpreted as
/// "should_the_program_continue_running?"
int editor_quit(Editor* editor, Result* result, int show_error);


/// @brief Start a selection
///
/// Starts a selection and clears the previous one if
/// it exists
///
/// @param editor Pointer to a @b Editor
///
/// @note Set Editor::selecting to 1
void editor_start_and_create_selection(Editor* editor);


/// @brief Clear the current selection
///
/// This function is a wrapper for selection_clear. This
/// last function is not called directly as there
/// are other flags that must change when a selection
/// disappears.
///
/// @param editor Pointer to a @b Editor
///
/// @note Set Editor::selection to 0
void editor_selection_clear(Editor* editor);


/// @brief Complete the current selection
///
/// Changes the selection limits in such a way that
/// adjusts the selection boundaries so that
/// the start and the end of the selection
/// coincide with the beginning of the first line and
/// the end of the last line over which the selection
/// spans, respectively.
///
/// The program currently calls this function when
/// the user triggers the command to select the current line
/// while a selection is already active.
///
/// @param editor Pointer to a @b Editor
/// @param editor Select the beginning of the next line
///
/// @note Set Editor::selecting to 0
void editor_selection_complete(Editor* editor, int select_next);


/// @brief Select the current line
///
/// If an active selection already exists, it will be
/// deleted
///
/// @param editor Pointer to a @b Editor
/// @param editor Select the beginning of the next line
///
/// @note Set Editor::selecting to 0
void editor_select_line(Editor* editor, int select_next);


/// @brief Select the entire file
///
/// If an active selection already exists, it will be
/// deleted
///
/// @param editor Pointer to a @b Editor
///
/// @note Set Editor::selecting to 0
void editor_select_all_file(Editor* editor);


/// @brief Select a word
///
/// A word is defined by the IsWordChar function defined
/// by the language plugin. If a language plugin does
/// not exist, a generic function will be used
///
/// @param editor Pointer to a @b Editor
///
/// @note Set Editor::selecting to 0
void editor_select_word(Editor* editor);


/// @brief Copy the selection into Editor::cb
///
/// @param editor Pointer to a @b Editor
/// @param result Pointer to a @b Result
/// @param show_error Show error in prompt
///
/// @return Negative indicates failure
///
/// @note Set Editor::selecting to 0
int editor_copy_selection(
	Editor* editor, Result* result, int show_error);


/// @brief Insert the content of a clipboard into the file
///
/// The insertion occurs at the current cursor position.
///
/// Perhaps this function should be called @b editor_insert_content.
/// However, the term "clipboard" is used to indicate that the
/// operation depends on it.
///
/// Even though, logically, the @b Clipboard has nothing to
/// do with this operation, the implementation of
/// @b file_paste_clipboard already does the dirty work
/// of adding a string that can contain newlines within the
/// editor. In addition, that implementation is ridiculously
/// complex and it should be used here, both for the
/// sake of simplicity and as a kind of tribute.
///
/// @param editor Pointer to a @b Editor
/// @param cb Pointer to a @b Clipboard
/// @param result Pointer to a @b Result
/// @param show_error Show error in prompt
///
/// @return Negative indicates failure
///
/// @note A selection is created selecting the inserted
/// content
///
/// @note undo/redoable action
int editor_insert_clipboard(
	Editor* editor,
	const Clipboard* cb,
	Result* result,
	int show_error);


/// @brief Paste the content of Editor::cb into the file
///
/// @param editor Pointer to a @b Editor
/// @param result Pointer to a @b Result
/// @param show_error Show error in prompt
///
/// @return Negative indicates failure
///
/// @note A selection is create selecting the content
/// of the inserted content
///
/// @note undo/redoable action
int editor_paste_clipboard(
	Editor* editor, Result* result, int show_error);


/// @brief Move the cursor to the right
///
/// @param editor Pointer to a @b Editor
///
/// @note Changes the current selection based on
/// Editor::selecting
void editor_move_cursor_right(Editor* editor);


/// @brief Move the cursor to the left
///
/// @param editor Pointer to a @b Editor
///
/// @note Changes the current selection based on
/// Editor::selecting
void editor_move_cursor_left(Editor* editor);


/// @brief Move the cursor up
///
/// @param editor Pointer to a @b Editor
///
/// @note Changes the current selection based on
/// Editor::selecting
void editor_move_cursor_up(Editor* editor);


/// @brief Move the cursor down
///
/// @param editor Pointer to a @b Editor
///
/// @note Changes the current selection based on
/// Editor::selecting
void editor_move_cursor_down(Editor* editor);


/// @brief Move the cursor to the beginning of the current
/// line
///
/// @param editor Pointer to a @b Editor
///
/// @note Changes the current selection based on
/// Editor::selecting
void editor_move_cursor_beginning_line(Editor* editor);


/// @brief Move the cursor to the end of the current line
///
/// @param editor Pointer to a @b Editor
///
/// @note Changes the current selection based on
/// Editor::selecting
void editor_move_cursor_end_line(Editor* editor);


/// @brief Scroll right
///
/// Use config::cursor_follow_scroll
///
/// @param editor Pointer to a @b Editor
///
/// @note Does not change the current selection
void editor_scroll_right(Editor* editor);


/// @brief Scroll left
///
/// Use config::cursor_follow_scroll
///
/// @param editor Pointer to a @b Editor
///
/// @note Does not change the current selection
void editor_scroll_left(Editor* editor);


/// @brief Scroll up
///
/// Use config::cursor_follow_scroll
///
/// @param editor Pointer to a @b Editor
///
/// @note Does not change the current selection
void editor_scroll_up(Editor* editor);


/// @brief Scroll down
///
/// Use config::cursor_follow_scroll
///
/// @param editor Pointer to a @b Editor
///
/// @note Does not change the current selection
void editor_scroll_down(Editor* editor);


/// @brief Scroll up the terminal size
///
/// Use config::cursor_follow_scroll
///
/// @param editor Pointer to a @b Editor
///
/// @note Does not change the current selection
void editor_scroll_up_terminal_size(Editor* editor);


/// @brief Scroll down the terminal size
///
/// Use config::cursor_follow_scroll
///
/// @param editor Pointer to a @b Editor
///
/// @note Does not change the current selection
void editor_scroll_down_terminal_size(Editor* editor);


/// @brief Move the cursor right between words
///
/// A word is defined by the IsWordChar function defined
/// by the language plugin. If a language plugin does
/// not exist, a generic function will be used
///
/// @param editor Pointer to a @b Editor
/// @param fullword Whether the function should consider
/// fullwords. A fullword is a word defined by the most
/// generic function previously cited
///
/// @note Changes the current selection based on
/// Editor::selecting
void editor_move_between_words_right(Editor* editor, int fullword);


/// @brief Move the cursor left between words
///
/// A word is defined by the IsWordChar function defined
/// by the language plugin. If a language plugin does
/// not exist, a generic function will be used
///
/// @param editor Pointer to a @b Editor
/// @param fullword Whether the function should consider
/// fullwords. A fullword is a word defined by the most
/// generic function previously cited
///
/// @note Changes the current selection based on
/// Editor::selecting
void editor_move_between_words_left(Editor* editor, int fullword);


/// @brief Insert the text inside a insert operation
///
/// @param editor Pointer to a @b Editor
/// @param op Pointer to the @b Operation
///
/// @note Creates a new selection for the inserted text
void editor_operation_insert(Editor* editor, const Operation* op);


/// @brief Remove the text delimited by a remove operation
///
/// @param editor Pointer to a @b Editor
/// @param op Pointer to the @b Operation
///
/// @note Clears the current selection
void editor_operation_remove(Editor* editor, const Operation* op);


/// @brief Indent the text delimited by the indent operation
///
/// @param editor Pointer to a @b Editor
/// @param op Pointer to the @b Operation
///
/// @note Creates a new selection for the affected lines
void editor_operation_indent(Editor* editor, const Operation* op);


/// @brief Unindent the text delimited by the unindent operation
///
/// @param editor Pointer to a @b Editor
/// @param op Pointer to the @b Operation
///
/// @note Creates a new selection for the affected lines
void editor_operation_unindent(Editor* editor, const Operation* op);


/// @brief Toggle the comment of the text delimited by the comment
/// operation
///
/// @param editor Pointer to a @b Editor
/// @param op Pointer to a @b Operation
///
/// @note Creates a new selection for the affected lines
void editor_operation_comment(Editor* editor, const Operation* op);


/// @brief Replace the patterns/texts inside the replace operation
///
/// @param editor Pointer to a @b Editor
/// @param op Pointer to a @b Operation
///
/// @note Creates a new selection for one replacement
void editor_operation_replace(Editor* editor, Operation* op);


/// @brief Move the lines indicate by the linemove operation
/// up or down
///
/// @param editor Pointer to a @b Editor
/// @param op Pointer to a @b Operation
///
/// @note Creates a new selection for the moved lines
void editor_operation_linemove(Editor* editor, Operation* op);


/// @brief Insert a character at the cursor position
///
/// @param editor Pointer to a @b Result
/// @param c Character to be inserted
/// @param result Pointer to a @b Result
/// @param show_error Show error in prompt
///
/// @return Negative indicates failure
///
/// @note Clear the current selection
///
/// @note Mergeable operation
///
/// @note Undo/redoable action
int editor_insert_char(
	Editor* editor, uint32_t c, Result* result, int show_error);


/// @brief Insert a tab at the cursor position
///
/// @param editor Pointer to a @b Editor
/// @param result Pointer to a @b Result
/// @param show_error Show error in prompt
///
/// @return Negative indicates failure
///
/// @note Clear the current selection
///
/// @note Undo/redoable action
int editor_insert_tab(Editor* editor, Result* result, int show_error);


/// @brief Insert a newline at the cursor position
///
/// @param editor Pointer to a @b Editor
/// @param ignore_auto_indent Indicates whether the insert
///     should ignore the auto_indent setting of the language plugin
/// @param result Pointer to a @b Result
/// @param show_error Show error in prompt
///
/// @return Negative indicates failure
///
/// @note Clear the current selection
///
/// @note Undo/redoable action
int editor_insert_newline(
	Editor* editor,
	int ignore_auto_indent,
	Result* result,
	int show_error);


/// @brief Delete a single char or the text delimited by
/// an active selection
///
/// @param editor Pointer to a @b Editor
/// @param prev Immediately previous character
/// @param current Current character
/// @param result Pointer to a @b Result
/// @param show_error Show error in prompt
///
/// @return Negative indicates failure
///
/// @note Clear the current selection
///
/// @note @b prev and @b current are actually read
/// only if there is no active selection
///
/// @note Undo/redoable action
int editor_delete_char_or_selection(
	Editor* editor,
	char prev, // used only if !editor->sel.active
	char current,
	Result* result,
	int show_error);


/// @brief Delete the content of the line to the left of
/// the cursor
///
/// @param editor Pointer to a @b Editor
/// @param editor Pointer to a @b Result
/// @param show_error Show error in prompt
///
/// @return Negative indicates failure
///
/// @note Clear the current selection
///
/// @note Undo/redoable action
int editor_del_from_cursor_left(
	Editor* editor, Result* result, int show_error);


/// @brief Delete the content of the line to the right of
/// the cursor
///
/// @param editor Pointer to a @b Editor
/// @param editor Pointer to a @b Result
/// @param show_error Show error in prompt
///
/// @return Negative indicates failure
///
/// @note Clear the current selection
///
/// @note Undo/redoable action
int editor_del_from_cursor_right(
	Editor* editor, Result* result, int show_error);


/// @brief Indent a line or a selection
///
/// Which operation will be performed depends on
/// Editor::selection::active
///
/// @param editor Pointer to a @b Editor
/// @param editor Pointer to a @b Result
/// @param show_error Show error in prompt
///
/// @return Negative indicates failure
///
/// @note Change the current selection
///
/// @note Undo/redoable action
int editor_indent_selection_or_line(
	Editor* editor, Result* result, int show_error);


/// @brief Unindent a line or a selection
///
/// Which operation will be performed depends on
/// Editor::selection::active
///
/// @param editor Pointer to a @b Editor
/// @param editor Pointer to a @b Result
/// @param show_error Show error in prompt
///
/// @return Negative indicates failure
///
/// @note Change the current selection
///
/// @note Undo/redoable action
int editor_unindent_selection_or_line(
	Editor* editor, Result* result, int show_error);


/// TODO: REMOVE THIS ENUM
typedef enum {
	INSERTAT_CURSOR,
	INSERTAT_END,
	INSERTAT_START,
} InsertAtType;


/// TODO: REMOVE THIS FUNCTION
/// MOVE THIS OPERATION TO A LUA SCRIPT
int editor_insert_pattern_at(
	Editor* editor,
	const u32string* pattern,
	InsertAtType type,
	Result* result,
	int show_error);


/// TODO: REMOVE THIS FUNCTION
/// MOVE THIS OPERATION TO A LUA SCRIPT
int editor_prepend_pattern(
	Editor* editor,
	const u32string* pattern,
	Result* result,
	int show_error);


/// TODO: REMOVE THIS FUNCTION
/// MOVE THIS OPERATION TO A LUA SCRIPT
int editor_append_pattern(
	Editor* editor,
	const u32string* pattern,
	Result* result,
	int show_error);


/// @brief Comment a line or a selection
///
/// The kind of operation depends on Editor::selecting
///
/// @param editor Pointer to a @b Editor
/// @param result Pointer to a @b Result
/// @param show_error Show error in prompt
///
/// @return Negative indicates failure
int editor_comment_line_or_selection(
	Editor* editor, Result* result, int show_error);


/// @brief Move a line or a selection up
///
/// Which operation will be performed depends on
/// Editor::selection::active
///
/// @param editor Pointer to a @b Editor
/// @param result Pointer to a @b Result
/// @param show_error Show error in prompt
///
/// @return Negative indicates failure
///
/// @note Change the current selection
///
/// @note Undo/redoable action
int editor_move_line_or_selection_up(
	Editor* editor, Result* result, int show_error);


/// @brief Move a line or a selection down
///
/// Which operation will be performed depends on
/// Editor::selection::active
///
/// @param editor Pointer to a @b Editor
/// @param result Pointer to a @b Result
/// @param show_error Show error in prompt
///
/// @return Negative indicates failure
///
/// @note Change the current selection
///
/// @note Undo/redoable action
int editor_move_line_or_selection_down(
	Editor* editor, Result* result, int show_error);

// Replace a pattern in the whole file or, when within_selection is nonzero,
// only inside the active selection. result is optional diagnostic output;
// show_error controls whether a failure is also displayed in the prompt.
int editor_replace(
	Editor* editor,
	const u32string* pattern,
	const u32string* text,
	int within_selection,
	Result* result,
	int show_error);

// replace a pattern considering all the file
int editor_replace_pattern(
	Editor* editor,
	const u32string* pattern,
	const u32string* text,
	Result* result,
	int show_error);

// replace a pattern just considering a selection
int editor_replace_within_selection(
	Editor* editor,
	const u32string* pattern,
	const u32string* text,
	Result* result,
	int show_error);


/// @brief Find the next occurence of a pattern
///
/// Starts from @b start and searches for the next
/// occurence until it returns to the initial position.
/// This means that if the search reaches the end of
/// the file, it can go back to the beginning.
///
/// @param editor Pointer to a @b Editor
/// @param start Where to start looking
/// @param pattern Pattern to be found
/// @param select_if_find Whether the pattern
///     should be selected when it is found
///
/// @return 1 means that the pattern has been found.
/// 0 means that it has not been found or that an error
/// has occurred
///
/// @note Change the current selection
///
/// @warn @b pattern must follow \ref pattern_rules
int editor_find_next_pattern_match(
	Editor* editor,
	Position start,
	const u32string* pattern,
	int select_if_find);

int editor_find_next_pattern_within_selection(
	Editor* editor, const u32string* pattern, int select_if_find);

int editor_find_actual_block(Editor* editor);

void editor_match(Editor* editor);


int editor_undo(Editor* editor, Result* result, int show_error);
int editor_redo(Editor* editor, Result* result, int show_error);

int editor_open_config_file(
	Editor* editor, Result* result, int show_error);

int editor_clone(
	Editor* editor, size_t index, Result* result, int show_error);

#endif
