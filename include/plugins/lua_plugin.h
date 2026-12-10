/// @file lua_plugin.h
///
/// @brief Public functions for handling Lua scripts
///
/// The editor will make a global @b nyt table available
/// to Lua scripts, containing various functions
///
/// @author nyoxon
/// @date 2026


#ifndef LUA_PLUGIN_H
#define LUA_PLUGIN_H

#include "editor/editor.h"
#include "window/window.h"


/// @brief Run a script calling dofile
///
/// @param editor Pointer to a @b Editor
/// @param path Path to the script
/// @param argc Number of passed arguments to the script
/// @param argv Arguments passed to the script
/// @param error A possible error message
/// @param error_size Size of the error message
///
/// @return Negative indicates failure
int lua_plugin_run(
	Editor* editor,
	const char* path,
	int argc,
	char** argv,
	char* error,
	size_t error_size);


/// @brief Run a script calling dostring
///
/// @param editor Pointer to a @b Editor
/// @param path Source of the script
/// @param argc Number of passed arguments to the script
/// @param argv Arguments passed to the script
/// @param error A possible error message
/// @param error_size Size of the error message
///
/// @return Negative indicates failure
int lua_plugin_run_string(
	Editor* editor,
	const char* source,
	int argc,
	char** argv,
	char* error,
	size_t error_size);


/// @brief Find a script
///
/// @param name Name of the script
/// @param path Where to start looking
/// @param path_size Size of the path
///
/// @return Negative indicates failure
int lua_plugin_find(const char* name, char* path, size_t path_size);


/// @brief Find the scripts candidates given a @b prefix
///
/// @param[out] candidates Pointer to a @b Vector
/// @param prefix Prefix to consider
void lua_plugin_candidates(
	Vector* candidates, const u32string* prefix);


/// @brief Window callback for Lua scripts
///
/// @param userdata Pointer to data used by the callback
///
/// @return What to do when finishing the callback
WindowResult lua_plugin_window_on_select(void* userdata);


/// @brief Release Lua runtime state
///
/// Kept alive for an active Lua-created window
///
/// @param Pointer to a @b Editor
void lua_plugin_window_cleanup(Editor* editor);


/// @brief Show the error occured in a script
///
/// @param editor Pointer to @b Editor
/// @param error Error message
void lua_plugin_show_error(Editor* editor, const char* error);

#endif
