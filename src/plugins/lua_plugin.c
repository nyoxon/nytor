/// @file lua_plugin.c
///
/// @brief Implementation of the Lua API
///
/// Lua's interpreter is loaded at runtime, so the
/// user don't need it installed in order to use the editor.
///
/// The editor is responsible for validate the params
/// passed by a script.
///
/// The Lua API is fundamentally based on maintaining
/// a Lua state and a context that contains functions and
/// informations that enable
/// communication between C and Lua. This communication
/// primarly takes place via a stack, where either
/// side can push a value onto the top, and the other
/// side is responsible for retreiving that value. There
/// also other specific features, such as the table
/// registry and closures, which will be discussed
/// later on.
///
/// The program registers a function written in C as a closure
/// in Lua. That means that this function has a context
/// associated/captured by it, and which can be
/// retrieved when Lua calls this function. This context
/// contains sufficient information for that C function works
/// properly.
///
/// The program uses single-run scripts; this means
/// that when the execution of a script is requested
/// the interpreter is loaded, the script is executed
/// and immediately afterward, the interpreter is
/// unloaded. There is a special case for creating windows,
/// as the editor needs to maintain an active state/context until
/// the window is closed.
///
/// In short:
///
/// - C loads the .so
/// - C loads the symbols that it will use
/// - C registers the functions that can be called by Lua,
/// passing a context as upvalue, in the global `nyt` table
/// - Lua calls nyt.foo()
/// - The corresponding C functions is called
/// - The context is retrieved
/// - The actions are done
/// - The Lua's side is happy
/// - C free the memory and unloads the .so
/// - The C's side is happy (if a segfault does not occur)
///
/// @subsection cloup Closures and upvalues
///
/// This section does not aim to be a complete documentation,
/// but rather just an introduction to the concepts.
///
/// In Lua, a @b closure is a function which can capture values
/// from the scope in which it was created:
///
/// \code
/// function create_counter()
/// 	local count = 0
///
/// 	return function()
/// 		count = count + 1
/// 		return count
/// 	end
/// end
///
/// local counter = create_counter()
///
/// print(counter()) -- 1
/// print(counter()) -- 2
/// print(counter()) -- 3
/// \endcode
///
/// In this code, the inner function continues to have access
/// to the @b count value even after @a create_counter has
/// finished. This occurs because Lua maintains the necessary
/// environment necessary to preserve the captured variables.
/// That is, a closure is a function + a state/context of
/// values/variables captured by it. These values/variables
/// are called @b upvalues (probably they are named this
/// way because the captured variables are located above
/// the function in question).
///
/// The API enables creating Lua functions using the
/// @b lua_pushcclosure() function.
///
/// For example, consider the following function:
///
/// \code
/// static int counter(lua_State* L) {
/// 	int* count = lua_touserdata(L, lua_upvalueindex(1));
/// 	(*count)++;
/// 	lua_pushinteger(L, *count);
/// 	return 1;
/// }
/// \endcode
///
/// It is possible to registry this function with is own
/// state:
///
/// \code
/// int count = 0;      // upvalue
/// lua_pushlightuserdata(L, &count);
/// lua_pushcclosure(L, counter, 1);
/// lua_setglobal(L, "counter");
/// \endcode
///
/// Now in Lua:
///
/// \code
/// print(counter()) -- 1
/// print(counter()) -- 2
/// print(counter()) -- 3
/// \endcode
///
/// @subsection registry Registry table
///
/// The registry table is a special table maintained by the
/// Lua state. It enables C code to store and retrieve Lua
/// values in a persistent way, without the need of using
/// the normal stack.
///
/// Consider the following code:
///
/// \code
/// lua_newtable(L);
/// lua_pushstring(L, "name");
/// lua_pushstring(L, "nytor");
/// lua_settable(L, -3);
/// \endcode
///
/// You have created the above table and now wants to access it
/// again in another C function. Using the normal stack
/// in this case is not advisable, as it could change
/// drastically in the meantime. The registry resolves this
/// problem.
///
/// The API makes available the LUA_REGISTRYINDEX macro to access
/// the registry table; you use the index as a pseudo-index:
///
/// \code
/// lua_pushstring(L, "hello");
/// lua_setfield(L, LUA_REGISTRYINDEX, "my_key");
/// \endcode
///
/// This stores the "hello" string in the registry, and
/// associates it with the "my_key" key. In order to
/// retrieve it:
///
/// \code
/// lua_getfield(L, LUA_REGISTRYINDEX, "my_key");
/// const char* value = lua_tostring(L, -1);
/// printf("%s\n", value);
/// lua_pop(L, 1);
/// \endcode
///
/// Particularly, in this API, the use of the registry table
/// is important for preserving references to functions.
///
/// Imagine the following window callback:
///
/// \code
/// local ok = function()
/// 	nyt.set_prompt("hello, world!")
/// 	return 1
/// end
/// \endcode
///
/// The editor could use:
///
/// \code
/// luaL_checktype(L, 1, LUA_TFUNCTION);
/// lua_pushvalue(L, 1);
/// int ref = luaL_ref(L, LUA_REGISTRYINDEX);
///
/// ...
///
/// lua_rawgeti(L, LUA_REGISTRYINDEX, ref);
/// lua_call(L, 0, 0)
/// \endcode
///
/// @subsection luadoc Useful documentation
///
/// C closures in Lua: https://cyevgeniy.github.io/luadocs/04_API/ch02.html
///
/// Userdata: https://www.lua.org/pil/28.1.html
///
/// C API: https://www.lua.org/pil/24.html
///
/// @note
///
/// Starting with Lua 5.3, integers are considered a
/// distinct type (separete from floats); these integers
/// have a maximum size of 64 bits (long long) as long
/// the floats (51 precision)
///
/// @author nyoxon
/// @date 2026

#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <pwd.h>

#include "plugins/lua_plugin.h"
#include "editor/core/action.h"
#include "util/files.h"
#include "util/types/u32string.h"
#include "window/window.h"
#include <ctype.h>


// --- TYPE DEFITIONS ---


/// @brief Represent the Lua state
typedef struct lua_State lua_State;


/// @brief Represent a C function
typedef int (*lua_CFunction)(lua_State*);


/// @brief Type defined by the API
///
/// Used to pass a context value between calls from
/// application C and Lua functions. Used by pcallk:
///
/// \code
/// static int continuation(
///     lua_State* L,
///     int status,
///     lua_KContext ctx
/// )
/// {
///     int operation_id = (int)ctx;
///
///     printf("Operation: %d\n", operation_id);
///
///     return 0;
/// }
///
/// ...
///
/// lua_pcallk(
///     L,
///     0,
///     0,
///     0,
///     (lua_KContext)42,
///     continuation
/// );
/// \endcode
///
/// This allows support for @b continuations
typedef long long lua_KContext;


/// @brief Represents a @b continuation function
///
/// A continuation function is a function that allows an
/// operation initiated by a C function to resume its
/// execution after having been suspended, for example.
/// due to a coroutine @b yield:
///
/// \code
/// static int continuation(
///     lua_State* L,
///     int status,
///     lua_KContext ctx
/// )
/// {
///     printf("Operation resumed!\n");
///
///     lua_pushinteger(L, (lua_Integer)ctx);
///
///     return 1;
/// }
///
/// static int my_function(lua_State* L)
/// {
///     lua_KContext ctx = 42;
///
///     return lua_pcallk(
///         L,
///         0,
///         0,
///         0,
///         ctx,
///         continuation
///     );
/// }
///
/// \endcode
/// The @b continuation functions is a function called after
/// my_function has been resumed.
typedef int (*lua_KFunction)(lua_State*, int, lua_KContext);


/// @brief Access C upvalues from the Lua stack
///
/// Lua uses index to access values ​​on the stack; negative
/// value are relative values to the top of the stack.
///
/// Upvalues are not common elements of the stack. For this
/// reason, Lua reserves special place of negative indexes
/// in order to registry upvalues.
#define LUA_UPVALUE_INDEX(i) (-1001000 - (i))


/// @brief Some Lua functions used by the API
typedef struct {
	void* library;

	// sigma based Lua state
	lua_State* (*L_newstate)(void);

	// load some useful Lua libraries
	void (*L_openlibs)(lua_State*);

	// close the Lua state
	void (*close)(lua_State*);

	// load a Lua file
	int (*L_loadfilex)(lua_State*, const char*, const char*);
	int (*L_loadstring)(lua_State*, const char*);


	// call a function in a "safe" manner
	int (*pcallk)(
		lua_State*, int, int, int, lua_KContext, lua_KFunction);


	// create a Lua table
	void (*createtable)(lua_State*, int, int);


	// create a light userdata.
	// a light userdata is like a value in Lua
	// that holds a pointer in C.
	// in this case, the Lua state bears no
	// responsability whatsoever for managing
	// the memory to which the pointer points
	void (*pushlightuserdata)(lua_State*, void*);


	// basically a function defined in C that can
	// be called by Lua
	void (*pushcclosure)(lua_State*, lua_CFunction, int);


	// set a field of a table
	void (*setfield)(lua_State*, int, const char*);
	void (*rawseti)(lua_State*, int, long long);


	// set something as global
	void (*setglobal)(lua_State*, const char*);


	// Lua's tointeger function
	long long (*tointegerx)(lua_State*, int, int*);


	// Lua's toboolean function
	int (*toboolean)(lua_State*, int);


	// pushes an integer onto the top of the stack
	void (*pushinteger)(lua_State*, long long);


	// pushes a bool onto the top of the stack
	void (*pushboolean)(lua_State*, int);

	void (*pushnil)(lua_State*);


	// pushes an string onto the top of the stack
	const char* (*pushstring)(lua_State*, const char*);

	const char* (*pushlstring)(lua_State*, const char*, size_t);


	// Lua's tostring function
	const char* (*tolstring)(lua_State*, int, size_t*);


	// create a userdata
	void* (*touserdata)(lua_State*, int);

	// stack / registry helpers
	int (*gettop)(lua_State*);
	void (*settop)(lua_State*, int);
	void (*pushvalue)(lua_State*, int);
	int (*L_ref)(lua_State*, int);
	void (*L_unref)(lua_State*, int, int);
	int (*rawgeti)(lua_State*, int, long long);
	int (*type)(lua_State*, int);

	int (*absindex)(lua_State*, int);
	long long (*len)(lua_State*, int);
} LuaApi;


/// @var LuaApi::L_newstate
///
/// Create a new Lua state

/// @var LuaApi::library
///
/// Space where the liblua*.so* handle is loaded

/// @var LuaApi::L_openlibs
///
/// Registry some useful functions of the Lua's stardard
/// library as tostring, tointeger etc

/// @var LuaApi::close
///
/// Close the Lua state

/// @var LuaApi::L_loadfilex
///
/// Run a file

/// @var LuaApi::L_loadstring
///
/// Run a string

/// @var LuaApi::pcallk
///
/// Call a function in a safe way

/// @var LuaApi::createtable
///
/// Create a Lua table

/// @var LuaApi::pushlightuserdata
///
/// Push a light_user_data (basically a pointer)

/// @var LuaApi::pushcclosure
///
/// Push a C function

/// @var LuaApi::setfield
///
/// Defines a field of a table using a string key, respecting
/// metamethods

/// @var LuaApi::rawseti
///
/// Defines a field of a table using an integer key, ignoring
/// metamethods

/// @var LuaApi::setglobal
///
/// Set something as global

/// @var LuaApi::tointegerx
///
/// Call tointeger()

/// @var LuaApi::toboolean
///
/// Call toboolean()

/// @var LuaApi::tolstring
///
/// Call tostring()

/// @var LuaApi::pushinteger
///
/// Push a integer onto the stack

/// @var LuaApi::pushboolean
///
/// Push a boolean onto the stack

/// @var LuaApi::pushstring
///
/// Push a string onto the stack

/// @var LuaApi::touserdata
///
/// Create a userdata

/// @var LuaApi::gettop
///
/// Returns the number of values on the stack

/// @var LuaApi::settop
///
/// Set the top of the stack

/// @var LuaApi::pushvalue
///
/// Copy a element of the stack and push it on the top
/// of the stack

/// @var LuaApi::L_ref
///
/// Create a reference to a value on the top of the
/// stack in the registry table

/// @var LuaApi::L_unref
///
/// Release a reference in the registry table

/// @var LuaApi::rawgeti
///
/// Get the value of a table using an integer key, ignoring
/// metamethods

/// @var LuaApi::type
///
/// Call type(). The return values are:
///
/// - LUA_TNONE 0         -  non-existent index
/// - LUA_TNIL  1         -  nil
/// - LUA_TBOOLEAN 2       -  boolean
/// - LUA_TNUMBER 3       -  number
/// - LUA_TSTRING 4       -  string
/// - LUA_TTABLE  5       -  table
/// - LUA_TFUNCTION 6     -  function
/// - LUA_TUSERDATA 7     -  userdata
/// - LUA_TLIGHTUSERDATA -  lightuserdata
/// - LUA_TTHREAD        -  thread


/// @brief Represent a Lua context
///
/// The context contains the information needed
/// for integration in a simple way, without the
/// need for global variables
typedef struct {
	LuaApi* api;
	Editor* editor;
	int window_created;
	int lua_callback_ref;
} LuaContext;


/// @var LuaContext::api
///
/// Pointer to a @b LuaApi

/// @var LuaContext::editor
///
/// Pointer to the @b Editor

/// @var LuaContext::window_created
///
/// Whether a script has created a window

/// @var LuaContext::lua_callback_ref
///
/// Registry ref, -1 if none


/// @brief Global pointer to a @b LuaApi
///
/// Which @b LuaApi is being used
static LuaApi* active_api;


/// @brief State associated with a window
///
/// Some values that the callback and the editor
/// need to know in order to work properly
/// with the window that a script has created
typedef struct {
	LuaApi api;
	LuaContext* ctx;
	lua_State* state;
	int callback_ref;
	int in_callback;
	int pending_cleanup;
} LuaWindowState;


/// @var LuaWindowState::api
///
/// A @b LuaApi structure

/// @var LuaWindowState::ctx
///
/// Pointer to a @b LuaContext

/// @var LuaWindowState::state
///
/// Pointer to a @b lua_State

/// @var callback_ref
///
/// Registry index returned by the registry table
/// insert function

/// @var in_callback
///
/// Indicates whether the flow execution of the program
/// is inside the callback

/// @var pending_cleanup
///
/// Indicates whether there is a pending cleanup
/// in relation to the values that the program
/// must keep alive until the callback is called
/// and the window is finally closed


/// @brief Free the state associated with a window
///
/// @param editor Pointer to @b Editor
///
/// If LuaWindowState::in_callback is true, the function
/// returns and the cleanup is postponed.
///
/// Otherwise, unref the registry entry associated
/// with the callback, close the state and
/// close the Lua interpreter
static void lua_window_state_free(Editor* editor)
{
	LuaWindowState* ws = editor->lua_window_state;
	if (!ws) {
		return;
	}
	if (ws->in_callback) {
		/* deferred: callback is still on the C stack */
		ws->pending_cleanup = 1;
		return;
	}
	if (ws->api.L_unref && ws->state && ws->callback_ref >= 0) {
		/* LUA_REGISTRYINDEX = -1001000 */
		ws->api.L_unref(ws->state, -1001000, ws->callback_ref);
		ws->callback_ref = -1;
	}
	if (ws->state && ws->api.close) {
		ws->api.close(ws->state);
	}
	if (ws->api.library) {
		dlclose(ws->api.library);
	}
	free(ws->ctx);
	free(ws);
	editor->lua_window_state = NULL;
	editor->lua_window_api = NULL;
	editor->lua_window_callback_ref = -1;
}


/// @brief Clean a window
///
/// param editor Pointer to @b Editor
void lua_plugin_window_cleanup(Editor* editor)
{
	if (!editor) {
		return;
	}
	lua_window_state_free(editor);
}


/// @brief Handle to the callback of a created window
///
/// Checks firts whether there is a stored state.
///
/// @param userdata Pointer to a data that will be used
/// by the callback; here it is a @b Editor
///
/// @return What to do when the callback is done
WindowResult lua_plugin_window_on_select(void* userdata)
{
	Editor* editor = userdata;
	LuaWindowState* ws = editor ? editor->lua_window_state : NULL;
	if (!editor || !ws || !ws->state || !ws->api.rawgeti ||
		ws->callback_ref < 0)
	{
		lua_plugin_window_cleanup(editor);
		return WINDOW_CLOSE;
	}

	LuaApi* api = &ws->api;
	lua_State* state = ws->state;
	int top = api->gettop ? api->gettop(state) : 0;
	/* LUA_REGISTRYINDEX = -1001000 */
	api->rawgeti(
		state, -1001000, ws->callback_ref); // callback is on the top
	if (api->type && api->type(state, -1) != 6 /* LUA_TFUNCTION */) {
		if (api->settop) {
			api->settop(state, top); // returns to how it was
		}
		return WINDOW_CLOSE;
	}

	// push the index of the line that has been selected
	api->pushinteger(
		state, (long long)editor->window.cursor.pos.y + 1);
	{ // hello line
		const u32string* line = NULL;
		if (editor->window.content.size > 0 &&
			editor->window.cursor.pos.y < editor->window.content.size)
		{
			line = vector_get_const(
				&editor->window.content, editor->window.cursor.pos.y);
		}
		char* utf8 = line ? u32string_into_u8(line) : NULL;

		// push the line itself
		api->pushstring(state, utf8 ? utf8 : "");
		free(utf8);
	} // bye line

	ws->in_callback = 1; // the callback will be called soon
	active_api = api;
	int ret =
		api->pcallk(state, 2, 1, 0, 0, NULL); // call the callback
	WindowResult result = WINDOW_CLOSE;
	if (ret == 0) {
		int valid = 0;
		long long v = api->tointegerx(state, -1, &valid);
		if (valid) {
			if (v == 0) {
				result = WINDOW_KEEP_OPEN;
			}
			else if (v == 2) {
				result = WINDOW_QUIT_PROGRAM;
			}
			else {
				result = WINDOW_CLOSE;
			}
		}
		/* nil/other => close (default) */
	}
	else {
		/* callback error: close window, report in status bar/buffer */
		const char* msg = api->tolstring(state, -1, NULL);
		lua_plugin_show_error(
			editor, msg ? msg : "lua window callback failed");
	}
	if (api->settop) {
		api->settop(state, top);
	}
	active_api = NULL;
	ws->in_callback = 0;
	if (ws->pending_cleanup) {
		ws->pending_cleanup = 0;
		/* editor already closed the window; free runtime now */
		lua_window_state_free(editor);
	}
	return result;
}


/// @brief Get the plugin directories
///
/// @param directories Array of strings
///
/// @return Number of directories
static size_t
get_plugin_directories(char directories[][PATH_MAX_LENGTH])
{
	char priorities[3][PATH_MAX_LENGTH] = {{0}};
	size_t count = 0;
	const char* home = getenv("HOME");

	if (!home || !*home) {
		struct passwd* pw = getpwuid(getuid());

		if (pw) {
			home = pw->pw_dir;
		}
	}

	if (home && *home) {
		int written = snprintf(
			priorities[count],
			PATH_MAX_LENGTH,
			"%s/.config/nytor/plugins",
			home);

		if (written > 0 && written < PATH_MAX_LENGTH) {
			count++;
		}
	}

	strncpy(
		priorities[count++],
		NYTOR_DATADIR "/plugins",
		PATH_MAX_LENGTH - 1);

	strncpy(
		priorities[count++],
		"/usr/share/nytor/plugins",
		PATH_MAX_LENGTH - 1);

	for (size_t i = 0; i < count; i++) {
		struct stat info;

		if (stat(priorities[i], &info) == 0 && S_ISDIR(info.st_mode))
		{
			memcpy(directories[0], priorities[i], PATH_MAX_LENGTH);

			return 1;
		}
	}

	return 0;
}


/// @brief Create the path of the script based on its name
///
/// @param[out] path Will store the path
/// @param path_size Maxsize of @a path
/// @param directory The directory that will be considered
/// @param name Name of the script
///
/// @return 0 Indicates error
static int make_plugin_path(
	char* path,
	size_t path_size,
	const char* directory,
	const char* name)
{
	int written =
		snprintf(path, path_size, "%s/%s.lua", directory, name);

	if (written < 0 || (size_t)written >= path_size) {
		return 0;
	}

	struct stat info;

	return stat(path, &info) == 0 && S_ISREG(info.st_mode) &&
		access(path, R_OK) == 0;
}


/// @details
///
/// Given a name, the program will look for a script that
/// has that name in the 3 config directories.
int lua_plugin_find(const char* name, char* path, size_t path_size)
{
	if (!name || !*name || !path || path_size == 0 ||
		strchr(name, '/') || strchr(name, '\\') ||
		strcmp(name, ".") == 0 || strcmp(name, "..") == 0)
	{
		return 0;
	}

	char directories[3][PATH_MAX_LENGTH] = {{0}};

	size_t count = get_plugin_directories(directories);

	for (size_t i = 0; i < count; i++) {
		if (make_plugin_path(path, path_size, directories[i], name)) {
			return 1;
		}
	}

	return 0;
}


/// @brief Indicates whether @a name is already in @a candidates
///
/// @param candidates @b Vector of candidates
/// @param name Name of the candidate
///
/// @return 1 indicates true
static int
has_plugin_candidate(const Vector* candidates, const char* name)
{
	for (size_t i = 0; i < candidates->size; i++) {
		const u32string* candidate = vector_get_const(candidates, i);

		char* utf8 = u32string_into_u8(candidate);
		int equal = utf8 && strcmp(utf8, name) == 0;

		free(utf8);

		if (equal) {
			return 1;
		}
	}

	return 0;
}


void lua_plugin_candidates(
	Vector* candidates, const u32string* prefix)
{
	if (!candidates || !prefix) {
		return;
	}

	char directories[3][PATH_MAX_LENGTH] = {{0}};

	size_t directory_count = get_plugin_directories(directories);
	size_t prefix_size = u32string_size(prefix);

	for (size_t i = 0; i < directory_count; i++) {
		DIR* directory = opendir(directories[i]);

		if (!directory) {
			continue;
		}

		struct dirent* entry;

		while ((entry = readdir(directory)) != NULL) {
			size_t len = strlen(entry->d_name);

			if (len <= 4 || len >= PATH_MAX_LENGTH ||
				strcmp(entry->d_name + len - 4, ".lua") != 0)
			{
				continue;
			}

			char plugin_name[PATH_MAX_LENGTH];
			memcpy(plugin_name, entry->d_name, len - 4);
			plugin_name[len - 4] = '\0';

			char plugin_path[PATH_MAX_LENGTH];

			if (!make_plugin_path(
					plugin_path,
					sizeof(plugin_path),
					directories[i],
					plugin_name))
			{
				continue;
			}

			if (has_plugin_candidate(candidates, plugin_name) ||
				!u32string_equalnu8(prefix, plugin_name, prefix_size))
			{
				continue;
			}

			u32string candidate = u32string_from(plugin_name);
			vector_push(candidates, &candidate);
		}

		closedir(directory);
	}
}


// --- SYSTEM FUNCTIONS ---


/// @brief Load a symbol from the liblua*.so* handle
///
/// @param library liblua*.so* handle
/// @param name Name of the symbol
///
/// @return Pointer to the symbol, or @b NULL if it
/// does not exist
static void* load_symbol(void* library, const char* name)
{
	return dlsym(library, name);
}


/// @brief Encapsulate the @a load_symbol function
#define LOAD(member, symbol)                                         \
	do {                                                             \
		*(void**)(&api->member) = load_symbol(api->library, symbol); \
		if (!api->member)                                            \
			return -1;                                               \
	} while (0)


/// @brief Load all necessary functions from the API
///
/// @param api Pointer to the @b LuaApi
///
/// @return Negative indicates failure
static int lua_api_load(LuaApi* api)
{
	static const char* libraries[] = {
		"liblua-5.4.so.0",
		"liblua-5.3.so.0",
		"liblua-5.2.so.0",
		"liblua-5.4.so",
		"liblua-5.3.so",
		"liblua-5.2.so",
		"liblua5.4.so.0",
		"liblua5.3.so.0",
		"liblua5.2.so.0",
		"liblua.so.5.4",
		"liblua.so.5.3",
		"liblua.so"};

	memset(api, 0, sizeof(*api));

	for (size_t i = 0; i < ARRAY_SIZE(libraries); i++) {
		api->library = dlopen(libraries[i], RTLD_NOW | RTLD_LOCAL);

		if (api->library) {
			break;
		}
	}

	if (!api->library) {
		return -1;
	}

	LOAD(L_newstate, "luaL_newstate");
	LOAD(L_openlibs, "luaL_openlibs");
	LOAD(close, "lua_close");
	LOAD(L_loadfilex, "luaL_loadfilex");
	LOAD(L_loadstring, "luaL_loadstring");
	LOAD(pcallk, "lua_pcallk");
	LOAD(createtable, "lua_createtable");
	LOAD(pushlightuserdata, "lua_pushlightuserdata");
	LOAD(pushcclosure, "lua_pushcclosure");
	LOAD(setfield, "lua_setfield");
	LOAD(rawseti, "lua_rawseti");
	LOAD(setglobal, "lua_setglobal");
	LOAD(tointegerx, "lua_tointegerx");
	LOAD(toboolean, "lua_toboolean");
	LOAD(pushinteger, "lua_pushinteger");
	LOAD(pushboolean, "lua_pushboolean");
	LOAD(pushstring, "lua_pushstring");
	LOAD(pushnil, "lua_pushnil");
	LOAD(pushlstring, "lua_pushlstring");
	LOAD(tolstring, "lua_tolstring");
	LOAD(touserdata, "lua_touserdata");
	LOAD(absindex, "lua_absindex");
	LOAD(len, "luaL_len");
	// optional: needed for Lua-created windows (callbacks kept in registry)
	*(void**)(&api->gettop) = load_symbol(api->library, "lua_gettop");
	*(void**)(&api->settop) = load_symbol(api->library, "lua_settop");
	*(void**)(&api->pushvalue) =
		load_symbol(api->library, "lua_pushvalue");
	*(void**)(&api->L_ref) = load_symbol(api->library, "luaL_ref");
	*(void**)(&api->L_unref) =
		load_symbol(api->library, "luaL_unref");
	*(void**)(&api->rawgeti) =
		load_symbol(api->library, "lua_rawgeti");
	*(void**)(&api->type) = load_symbol(api->library, "lua_type");

	return 0;
}


/// @brief Return the context stored as upvalue
///
/// @param state Pointer to @b lua_State
///
/// @return Pointer to a @b LuaContext
static LuaContext* context(lua_State* state)
{
	return active_api->touserdata(state, LUA_UPVALUE_INDEX(1));
}


// --- HELPER FUNCTIONS ---


/// @brief Get a value on the stack as integer
///
/// @param ctx Pointer to @b LuaContext
/// @param state Pointer to @b lua_State
/// @param index Position on the stack
/// @param valid If the tointeger functions has succeed
///
/// @return The value as a integer
static long long
integer_arg(LuaContext* ctx, lua_State* state, int index, int* valid)
{
	return ctx->api->tointegerx(state, index, valid);
}


/// @brief Get a value on the stack as string
///
/// @param ctx Pointer to @b LuaContext
/// @param state Pointer to @b lua_State
/// @param index Position on the stack
///
/// @return The value as a string
static const char*
string_arg(LuaContext* ctx, lua_State* state, int index)
{
	return ctx->api->tolstring(state, index, NULL);
}


/// @brief Get a value on the stack as boolean
///
/// @param ctx Pointer to @b LuaContext
/// @param state Pointer to @b lua_State
/// @param index Position on the stack
///
/// @return The value as a boolean
static int boolean_arg(LuaContext* ctx, lua_State* state, int index)
{
	return ctx->api->toboolean(state, index);
}


/// @brief Push a integer onto the top of the stack
///
/// @param ctx Pointer to a @b LuaContext
/// @param state Pointer to a @b lua_State
/// @param result Integer to be pushed
///
/// @return 1
static int push_result(LuaContext* ctx, lua_State* state, int result)
{
	ctx->api->pushinteger(state, result);
	return 1;
}


/// @brief Get a Lua table and return a clipboard-like
/// string
///
/// @param index Index of the table on the stac
///
/// @return A null terminated and clipboard-like
/// string allocated on the heap.
static char*
lua_join_lines(lua_State* state, LuaContext* ctx, int index)
{
	index = ctx->api->absindex(state, index);

	long long n = ctx->api->len(state, index);
	size_t cap = 64, len = 0;

	char* out = malloc(cap);

	if (!out) {
		return NULL;
	}

	for (long long i = 1; i <= n; i++) {
		ctx->api->rawgeti(state, index, i);

		size_t slen;
		const char* s = ctx->api->tolstring(state, -1, &slen);

		if (!s) {
			ctx->api->settop(state, -2);
			free(out);
			return NULL;
		}

		size_t need = len + slen + 2; // \n + \0

		if (need > cap) {
			while (cap < need) {
				cap *= 2;
			}

			char* tmp = realloc(out, cap);

			if (!tmp) {
				ctx->api->settop(state, -2);
				free(out);
				return NULL;
			}

			out = tmp;
		}

		memcpy(out + len, s, slen);
		len += slen;

		if (i < n) {
			out[len++] = '\n';
		}

		ctx->api->settop(state, -2);
	}

	out[len] = '\0';
	return out;
}

// --- API FUNCTIONS ---

// -- DETAILS --

/// @brief Return the prompt's content
///
/// \code
/// prompt(void) -> string
/// \endcode
static int api_prompt(lua_State* state)
{
	LuaContext* ctx = context(state);

	char* utf8 = u32string_into_u8(&ctx->editor->status_bar.buf);

	ctx->api->pushstring(state, utf8 ? utf8 : "");

	free(utf8);
	return 1;
}


/// @brief Return the cursor's position
///
/// \code
/// cursor(void) -> (integer, integer)
/// \endcode
static int api_cursor(lua_State* state)
{
	LuaContext* ctx = context(state);

	ctx->api->pushinteger(
		state, (long long)ctx->editor->cursor.pos.x + 1);

	ctx->api->pushinteger(
		state, (long long)ctx->editor->cursor.pos.y + 1);

	return 2;
}


/// @brief Set the cursor's position
///
/// \code
/// set_cursor(x: integer, y: integer) -> void
/// \endcode
static int api_set_cursor(lua_State* state)
{
	LuaContext* ctx = context(state);
	int valid_x = 0, valid_y = 0;

	long long x = ctx->api->tointegerx(state, 1, &valid_x);
	long long y = ctx->api->tointegerx(state, 2, &valid_y);

	if (valid_x && valid_y && x > 0 && y > 0) {
		editor_cursor_move(
			ctx->editor,
			(Position){.x = (size_t)x - 1, .y = (size_t)y - 1});
	}

	return 0;
}


/// @brief Updates the cursor's position
///
/// \code
/// cursor_update(void) -> void
/// \endcode
static int api_cursor_update(lua_State* state)
{
	LuaContext* ctx = context(state);

	editor_cursor_update(ctx->editor);
	return 0;
}


/// @brief Moves the cursor's position to a named position
///
/// \code
/// move_cursor(position: string (right|left|up|down|line_start|line_end)) -> integer
/// \endcode
static int api_move_cursor(lua_State* state)
{
	LuaContext* ctx = context(state);
	const char* direction = string_arg(ctx, state, 1);

	if (!direction) {
		return push_result(ctx, state, -1);
	}

	if (strcmp(direction, "right") == 0) {
		editor_move_cursor_right(ctx->editor);
	}

	else if (strcmp(direction, "left") == 0) {
		editor_move_cursor_left(ctx->editor);
	}

	else if (strcmp(direction, "up") == 0) {
		editor_move_cursor_up(ctx->editor);
	}

	else if (strcmp(direction, "down") == 0) {
		editor_move_cursor_down(ctx->editor);
	}

	else if (strcmp(direction, "line_start") == 0) {
		editor_move_cursor_beginning_line(ctx->editor);
	}

	else if (strcmp(direction, "line_end") == 0) {
		editor_move_cursor_end_line(ctx->editor);
	}

	else {
		return push_result(ctx, state, -1);
	}

	return push_result(ctx, state, 0);
}


/// @brief Return the terminal size
///
/// \code
/// terminal_size(void) -> (integer, integer)
/// \endcode
static int api_terminal_size(lua_State* state)
{
	LuaContext* ctx = context(state);

	ctx->api->pushinteger(state, (long long)ctx->editor->tsize.cols);

	ctx->api->pushinteger(state, (long long)ctx->editor->tsize.rows);

	return 2;
}


/// @brief Open a pty
///
/// \code
/// open_terminal(void) -> integer
/// \endcode
static int api_open_terminal(lua_State* state)
{
	LuaContext* ctx = context(state);

	push_result(ctx, state, editor_open_terminal(ctx->editor, NULL));

	return 1;
}


/// @brief Suspend the program
///
/// \code
/// suspend(void) -> void
/// \endcode
static int api_suspend(lua_State* state)
{
	LuaContext* ctx = context(state);

	editor_suspend(ctx->editor);
	return 0;
}


/// @brief Update the editor inner limits
///
/// \code
/// update_size(void) -> void
/// \endcode
static int api_update_size(lua_State* state)
{
	LuaContext* ctx = context(state);

	editor_update_size(ctx->editor);
	return 0;
}


/// @brief Change to next file
///
/// \code
/// next_file(void) -> integer
/// \endcode
static int api_next_file(lua_State* state)
{
	LuaContext* ctx = context(state);

	push_result(
		ctx, state, editor_change_next_file(ctx->editor, NULL));

	return 1;
}


/// @brief Change to the prev file
///
/// \code
/// prev_file(void) -> integer
/// \endcode
static int api_prev_file(lua_State* state)
{
	LuaContext* ctx = context(state);

	push_result(
		ctx, state, editor_change_prev_file(ctx->editor, NULL));

	return 1;
}


/// @brief Create a new untitled file
///
/// \code
/// new_file(internal: bool) -> integer
/// \endcode
static int api_new_file(lua_State* state)
{
	LuaContext* ctx = context(state);

	push_result(
		ctx,
		state,
		editor_create_new_file(
			ctx->editor,
			boolean_arg(ctx, state, 1) // internal
			,
			NULL));

	return 1;
}


/// @brief Create a internal file
///
/// \code
/// internal_file(name: string, content: string) -> integer
/// \endcode
static int api_internal_file(lua_State* state)
{
	LuaContext* ctx = context(state);

	const char* name = string_arg(ctx, state, 1);
	int type = ctx->api->type(state, 2);
	char* contents = NULL;

	if (type == 5) { // table
		contents = lua_join_lines(state, ctx, 2);
	}

	else {
		contents = (char*)string_arg(ctx, state, 2);
	}

	Clipboard clipboard = clipboard_new();

	if (contents) {
		clipboard.text = u32string_from(contents);
	}

	if (type == 5) {
		free(contents);
	}

	int ret = editor_create_internal_file(
		ctx->editor, name, &clipboard, NULL);

	clipboard_free(&clipboard);
	return push_result(ctx, state, ret);
}


/// @brief Open a file
///
/// \code
/// open_file(filename: string, readonly: bool) -> integer
/// \endcode
static int api_open_file(lua_State* state)
{
	LuaContext* ctx = context(state);
	const char* path = string_arg(ctx, state, 1);

	if (!path) {
		return push_result(ctx, state, -1);
	}

	int ret = editor_open_file(
		ctx->editor, path, boolean_arg(ctx, state, 2), NULL);

	return push_result(ctx, state, ret < 0 ? ret : 0);
}


/// @brief Close a file
///
/// \code
/// close_file(index: integer, forced: bool) -> integer
/// \endcode
static int api_close_file(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long index = integer_arg(ctx, state, 1, &valid);
	int force = boolean_arg(ctx, state, 2);

	if (!valid || index < 1 ||
		(unsigned long long)index > ctx->editor->files.size)
	{
		return push_result(ctx, state, -1);
	}

	int ret = 0;

	if (force) {
		ret = editor_close_file_forced(
			ctx->editor, (size_t)index - 1, NULL);
	}
	else {
		ret = editor_close_file(ctx->editor, (size_t)index - 1, NULL);
	}

	return push_result(ctx, state, ret < 0 ? -1 : 0);
}


/// @brief Close actual file
///
/// \code
/// close_actual_file(void) -> integer
/// \endcode
static int api_close_actual_file(lua_State* state)
{
	LuaContext* ctx = context(state);
	int ret = editor_close_file(
		ctx->editor, ctx->editor->actual_file_index, NULL);

	return push_result(ctx, state, ret < 0 ? -1 : 0);
}


/// @brief Save a file
///
/// \code
/// save_file(index: integer) -> integer
/// \endcode
static int api_save_file(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long index = integer_arg(ctx, state, 1, &valid);

	size_t file_index = (valid)
		? (size_t)((index > 0) ? index - 1 : 0)
		: ctx->editor->actual_file_index;

	if (index < 1 && valid) {
		return push_result(ctx, state, -1);
	}

	if (file_index >= ctx->editor->files.size) {
		return push_result(ctx, state, -1);
	}

	return push_result(
		ctx, state, editor_save_file(ctx->editor, file_index, NULL));
}


/// @brief Save the actual file
///
/// \code
/// save_actual_file(void) -> integer
/// \endcode
static int api_save_actual_file(lua_State* state)
{
	LuaContext* ctx = context(state);

	return push_result(
		ctx,
		state,
		editor_save_file(
			ctx->editor, ctx->editor->actual_file_index, NULL));
}


/// @brief Change actual file
///
/// \code
/// change_file(index: integer) -> integer
/// \endcode
static int api_change_file(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long index = integer_arg(ctx, state, 1, &valid);

	if (!valid || index < 1 ||
		(unsigned long long)index > ctx->editor->files.size)
	{
		return push_result(ctx, state, -1);
	}

	int ret = editor_change_actual_file(
		ctx->editor, (size_t)index - 1, NULL);

	return push_result(ctx, state, ret < 0 ? -1 : 0);
}


/// @brief Number of files
///
/// \code
/// file_count(void) -> integer
/// \endcode
static int api_file_count(lua_State* state)
{
	LuaContext* ctx = context(state);

	ctx->api->pushinteger(state, (long long)ctx->editor->files.size);

	return 1;
}


/// @brief Index of the actual file
///
/// \code
/// actual_file_index(void) -> integer
/// \endcode
static int api_actual_file_index(lua_State* state)
{
	LuaContext* ctx = context(state);

	ctx->api->pushinteger(
		state, (long long)ctx->editor->actual_file_index + 1);

	return 1;
}

/// @brief Select a range
///
/// \code
/// select_range(start_x: integer, start_y: integer,
///				end_x: integer, end_y: integer) -> integer
/// \endcode
static int api_select_range(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid[4] = {0};
	long long values[4];

	for (int i = 0; i < 4; i++) {
		values[i] = integer_arg(ctx, state, i + 1, &valid[i]);
	}

	for (int i = 0; i < 4; i++) {
		if (!valid[i] || values[i] < 1) {
			return push_result(ctx, state, -1);
		}
	}

	File* file = &editor_get_actual_file(ctx->editor)->file;

	if ((unsigned long long)values[1] > file->lines.size ||
		(unsigned long long)values[3] > file->lines.size)
	{
		return push_result(ctx, state, -1);
	}

	Position start = {(size_t)values[0] - 1, (size_t)values[1] - 1};

	Position end = {(size_t)values[2] - 1, (size_t)values[3] - 1};

	if (start.x > file_size_line(file, start.y) ||
		end.x > file_size_line(file, end.y))
	{
		return push_result(ctx, state, -1);
	}

	selection_start(&ctx->editor->sel, start);
	selection_update(&ctx->editor->sel, end);

	ctx->editor->selecting = 0;

	editor_cursor_move(ctx->editor, end);

	return push_result(ctx, state, 0);
}


/// @brief Start a selection
///
/// \code
/// selection_start(void) -> void
/// \endcode
static int api_selection_start(lua_State* state)
{
	LuaContext* ctx = context(state);
	if (!ctx->editor->sel.active) {
		editor_start_and_create_selection(ctx->editor);
	}
	return 0;
}

/// @brief Clear a selection
///
/// \code
/// selection_clear(void) -> void
/// \endcode
static int api_selection_clear(lua_State* state)
{
	LuaContext* ctx = context(state);
	editor_selection_clear(ctx->editor);
	return 0;
}


/// @brief Complete a selection
///
/// \code
/// selection_complete(select_next: bool) -> void
/// \endcode
static int api_selection_complete(lua_State* state)
{
	LuaContext* ctx = context(state);

	editor_selection_complete(
		ctx->editor, boolean_arg(ctx, state, 1));
	return 0;
}


/// @brief Select the actual line
///
/// \code
/// select_line(select_next: bool) -> void
/// \endcode
static int api_select_line(lua_State* state)
{
	LuaContext* ctx = context(state);

	editor_select_line(ctx->editor, boolean_arg(ctx, state, 1));

	return 0;
}


/// @brief Select all file
///
/// \code
/// select_all(void) -> void
/// \endcode
static int api_select_all(lua_State* state)
{
	LuaContext* ctx = context(state);

	editor_select_all_file(ctx->editor);

	return 0;
}


/// @brief Select a word
///
/// \code
/// select_word(void) -> void
/// \endcode
static int api_select_word(lua_State* state)
{
	LuaContext* ctx = context(state);

	if (file_size_line(
			&editor_get_actual_file(ctx->editor)->file,
			ctx->editor->cursor.pos.y) > 0)
	{
		editor_select_word(ctx->editor);
	}

	return 0;
}

/// @brief Copy a selection into the clipboard
///
/// \code
/// copy(void) -> integer
/// \endcode
static int api_copy(lua_State* state)
{
	LuaContext* ctx = context(state);

	return push_result(
		ctx, state, editor_copy_selection(ctx->editor, NULL));
}

/// @brief Paste the clipboard at the cursor's position
///
/// \code
/// paste(void) -> integer
/// \endcode
static int api_paste(lua_State* state)
{
	LuaContext* ctx = context(state);

	return push_result(
		ctx, state, editor_paste_clipboard(ctx->editor, NULL));
}

/// @brief Delete a char or a selection
///
/// \code
/// delete(void) -> integer
/// \endcode
static int api_delete(lua_State* state)
{
	LuaContext* ctx = context(state);

	return push_result(
		ctx,
		state,
		editor_delete_char_or_selection(ctx->editor, 0, 0, NULL));
}


/// @brief Delete the content from the left of the cursor's position
///
/// \code
/// delete_left(void) -> void
/// \endcode
static int api_delete_left(lua_State* state)
{
	LuaContext* ctx = context(state);

	push_result(
		ctx, state, editor_del_from_cursor_left(ctx->editor, NULL));

	return 1;
}


/// @brief Delete the content from the right of the cursor's position
///
/// \code
/// delete_right(void) -> integer
/// \endcode
static int api_delete_right(lua_State* state)
{
	LuaContext* ctx = context(state);

	push_result(
		ctx, state, editor_del_from_cursor_right(ctx->editor, NULL));

	return 1;
}


/// @brief Insert a newline at the cursor's position
///
/// \code
/// insert_newline(ignore_auto_indent: bool) -> integer
/// \endcode
static int api_insert_newline(lua_State* state)
{
	LuaContext* ctx = context(state);

	int ignore = boolean_arg(ctx, state, 1);

	return push_result(
		ctx, state, editor_insert_newline(ctx->editor, ignore, NULL));
}


/// @brief Indent the actual line or selection
///
/// \code
/// indent(void) -> integer
/// \endcode
static int api_indent(lua_State* state)
{
	LuaContext* ctx = context(state);

	return push_result(
		ctx,
		state,
		editor_indent_selection_or_line(ctx->editor, NULL));
}


/// @brief Unindent the actual line or selection
///
/// \code
/// unindent(void) -> integer
/// \endcode
static int api_unindent(lua_State* state)
{
	LuaContext* ctx = context(state);

	return push_result(
		ctx,
		state,
		editor_unindent_selection_or_line(ctx->editor, NULL));
}


/// @brief Comment or remove a comment prefix of the actual line or selection
///
/// \code
/// comment(void) -> integer
/// \endcode
static int api_comment(lua_State* state)
{
	LuaContext* ctx = context(state);

	return push_result(
		ctx,
		state,
		editor_comment_line_or_selection(ctx->editor, NULL));
}


/// @brief Move the actual line or selection up
///
/// \code
/// move_up(void) -> integer
/// \endcode
static int api_move_up(lua_State* state)
{
	LuaContext* ctx = context(state);

	return push_result(
		ctx,
		state,
		editor_move_line_or_selection_up(ctx->editor, NULL));
}


/// @brief Move the actual line or selection down
///
/// \code
/// move_down(void) -> integer
/// \endcode
static int api_move_down(lua_State* state)
{
	LuaContext* ctx = context(state);

	return push_result(
		ctx,
		state,
		editor_move_line_or_selection_down(ctx->editor, NULL));
}


/// @brief Undo the last undoable action
///
/// \code
/// undo(void) -> integer
/// \endcode
static int api_undo(lua_State* state)
{
	LuaContext* ctx = context(state);

	push_result(ctx, state, editor_undo(ctx->editor, NULL));

	return 1;
}


/// @brief Redo the last redoable action
///
/// \code
/// redo(void) -> void
/// \endcode
static int api_redo(lua_State* state)
{
	LuaContext* ctx = context(state);

	return push_result(ctx, state, editor_redo(ctx->editor, NULL));
}

/// @brief Indicates whether the codepoint is a word char
///
/// \code
/// is_word_char(codepoint: integer) -> boolean
/// \endcode
static int api_is_word_char(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long codepoint = integer_arg(ctx, state, 1, &valid);

	IsWordChar is_word = editor_get_IsWordChar(ctx->editor);

	return push_result(
		ctx,
		state,
		(valid && codepoint >= 0 && codepoint <= UINT32_MAX &&
		 is_word)
			? is_word((uint32_t)codepoint)
			: 0);
}


/// @brief Find a pattern from the beginning of the file
///
/// \code
/// find(pattern: string) -> boolean
/// \endcode
static int api_find(lua_State* state)
{
	LuaContext* ctx = context(state);

	const char* value = string_arg(ctx, state, 1);

	if (!value) {
		return push_result(ctx, state, 0);
	}

	u32string pattern = u32string_from(value);

	int found = editor_find_next_pattern_match(
		ctx->editor, ctx->editor->cursor.pos, &pattern, 1);

	u32string_free(&pattern);

	return push_result(ctx, state, found);
}

/// @brief Replace a pattern
///
/// \code
/// replace(oldtext: string, newtext: string) -> integer
/// \endcode
static int api_replace(lua_State* state)
{
	LuaContext* ctx = context(state);

	const char* pattern_value = string_arg(ctx, state, 1);
	const char* text_value = string_arg(ctx, state, 2);

	if (!pattern_value || !text_value) {
		return push_result(ctx, state, -1);
	}

	u32string pattern = u32string_from(pattern_value);
	u32string text = u32string_from(text_value);

	if (boolean_arg(ctx, state, 3)) {
		editor_replace_within_selection(
			ctx->editor, &pattern, &text, NULL);
	}

	else {
		editor_replace_pattern(ctx->editor, &pattern, &text, NULL);
	}

	u32string_free(&pattern);
	u32string_free(&text);

	return push_result(ctx, state, 0);
}

/// @brief Scroll the view
///
/// \code
/// scroll(direction: string (up|down|right|left|page_up|page_down)) -> integer
/// \endcode
static int api_scroll(lua_State* state)
{
	LuaContext* ctx = context(state);

	const char* direction = string_arg(ctx, state, 1);

	if (!direction) {
		return push_result(ctx, state, -1);
	}

	if (strcmp(direction, "up") == 0) {
		editor_scroll_up(ctx->editor);
	}

	else if (strcmp(direction, "down") == 0) {
		editor_scroll_down(ctx->editor);
	}

	else if (strcmp(direction, "left") == 0) {
		editor_scroll_left(ctx->editor);
	}

	else if (strcmp(direction, "right") == 0) {
		editor_scroll_right(ctx->editor);
	}

	else if (strcmp(direction, "page_up") == 0) {
		editor_scroll_up_terminal_size(ctx->editor);
	}

	else if (strcmp(direction, "page_down") == 0) {
		editor_scroll_down_terminal_size(ctx->editor);
	}

	else {
		return push_result(ctx, state, -1);
	}

	return push_result(ctx, state, 0);
}


/// @brief Number of lines of a file
///
/// \code
/// line_count(index: integer) -> integer
/// \endcode
static int api_line_count(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* files = &ctx->editor->files;

	if (!valid || number < 1 ||
		(unsigned long long)number > files->size)
	{
		ctx->api->pushinteger(state, -1);

		return 1;
	}

	const EditorFile* ef = vector_get_const(files, number - 1);

	if (ef->type == EDITOR_FILE_PROTOTYPE) {
		ctx->api->pushinteger(state, -1);

		return 1;
	}

	ctx->api->pushinteger(state, (long long)ef->file.lines.size);

	return 1;
}


/// @brief Number of lines of the actual file
///
/// \code
/// actual_line_count(void) -> integer
/// \endcode
static int api_actual_line_count(lua_State* state)
{
	LuaContext* ctx = context(state);

	ctx->api->pushinteger(
		state,
		(long long)editor_get_actual_file(ctx->editor)
			->file.lines.size);

	return 1;
}

/// @brief Return the content of a line
///
/// \code
/// line(index: integer) -> (integer, string)
/// \endcode
static int api_line(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* lines = &editor_get_actual_file(ctx->editor)->file.lines;

	if (!valid || number < 1 ||
		(unsigned long long)number > lines->size)
	{
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	Line* line = vector_get(lines, (size_t)number - 1);
	char* utf8 = u32string_into_u8(&line->text);

	ctx->api->pushinteger(state, 0);
	ctx->api->pushstring(state, utf8 ? utf8 : "");

	free(utf8);
	return 2;
}


/// @brief Return the size of a line
///
/// \code
/// line_size(index: integer) -> integer
/// \endcode
static int api_line_size(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* lines = &editor_get_actual_file(ctx->editor)->file.lines;

	if (!valid || number < 1 ||
		(unsigned long long)number > lines->size)
	{
		ctx->api->pushinteger(state, -1);

		return 1;
	}

	Line* line = vector_get(lines, (size_t)number - 1);

	ctx->api->pushinteger(
		state, (long long)u32string_size(&line->text));

	return 1;
}

/// @brief Set the prompt's content as PT_INFO
///
/// \code
/// set_prompt(content: string, invert_color: boolean) -> integer
/// \endcode
static int api_set_prompt(lua_State* state)
{
	LuaContext* ctx = context(state);

	const char* value = ctx->api->tolstring(state, 1, NULL);

	if (value) {
		prompt_init(&ctx->editor->status_bar, value, PT_INFO);

		if (boolean_arg(ctx, state, 2)) {
			ctx->editor->status_bar.invert_color = 1;
		}

		ctx->api->pushinteger(state, 0);
	}

	else {
		ctx->api->pushinteger(state, -1);
	}

	return 1;
}

/// @brief Insert a string into the file at the cursor's position
///
/// \code
/// insert(content: string) -> integer
/// \endcode
static int api_insert(lua_State* state)
{
	LuaContext* ctx = context(state);

	int type = ctx->api->type(state, 1);
	char* value = NULL;

	if (type == 5) { // table
		value = lua_join_lines(state, ctx, 1);
	}

	else {
		value = (char*)ctx->api->tolstring(state, 1, NULL);
	}

	if (!value) {
		if (type == 5) {
			free(value);
		}

		return push_result(ctx, state, -1);
	}

	if (*value == '\0') {
		if (type == 5) {
			free(value);
		}

		return push_result(ctx, state, 0);
	}

	Editor* editor = ctx->editor;

	Clipboard cb = clipboard_new();
	cb.text = u32string_from(value);

	if (type == 5) {
		free(value);
	}

	int ret = editor_insert_clipboard(editor, &cb, NULL);

	clipboard_free(&cb);

	return push_result(ctx, state, ret);
}

/// @brief Return the filename of a file
///
/// \code
/// filename(index: integer) -> (integer, string)
/// \endcode
static int api_filename(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* files = &ctx->editor->files;

	if (!valid || number < 1 ||
		(unsigned long long)number > files->size)
	{
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	const EditorFile* ef = vector_get_const(files, number - 1);

	if (ef->type == EDITOR_FILE_PROTOTYPE) {
		FileName name = {0};
		const char* pathname = ef->proto_data.options.path;

		if (file_name_prepare(pathname, &name) < 0) {
			ctx->api->pushinteger(state, -1);
			ctx->api->pushnil(state);

			return 2;
		}

		ctx->api->pushinteger(state, 0);
		ctx->api->pushstring(
			state, (name.filename) ? name.filename : "");

		free(name.filename);
		free(name.relative);
		free(name.absolute);

		return 2;
	}

	const char* filename = ef->file.filename;

	ctx->api->pushinteger(state, 0);
	ctx->api->pushstring(state, filename ? filename : "");

	return 2;
}


/// @brief Return the filename of the actual file
///
/// \code
/// actual_filename(void) -> string
/// \endcode
static int api_actual_filename(lua_State* state)
{
	LuaContext* ctx = context(state);

	const EditorFile* actual_file =
		editor_get_actual_file(ctx->editor);

	ctx->api->pushstring(
		state,
		(actual_file->file.filename) ? actual_file->file.filename
									 : "");

	return 1;
}


/// @brief Return the relative pathname of a file
///
/// The returned integer indicates error or success
///
/// \code
/// relative(index: integer) -> (integer, string)
/// \endcode
static int api_relative(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* files = &ctx->editor->files;

	if (!valid || number < 1 ||
		(unsigned long long)number > files->size)
	{
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	const EditorFile* ef = vector_get_const(files, number - 1);

	if (ef->type == EDITOR_FILE_PROTOTYPE) {
		FileName name = {0};
		const char* pathname = ef->proto_data.options.path;

		if (file_name_prepare(pathname, &name) < 0) {
			ctx->api->pushinteger(state, -1);
			ctx->api->pushnil(state);

			return 2;
		}

		ctx->api->pushinteger(state, 0);
		ctx->api->pushstring(
			state, (name.relative) ? name.relative : "");

		free(name.filename);
		free(name.relative);
		free(name.absolute);

		return 2;
	}

	const char* path = ef->file.relative;

	ctx->api->pushinteger(state, 0);
	ctx->api->pushstring(state, path ? path : "");

	return 2;
}


/// @brief Return the relative pathname of the actual file
///
/// \code
/// actual_relative(void) -> string
/// \endcode
static int api_actual_relative(lua_State* state)
{
	LuaContext* ctx = context(state);

	const EditorFile* actual_file =
		editor_get_actual_file(ctx->editor);

	ctx->api->pushstring(
		state,
		(actual_file->file.relative) ? actual_file->file.relative
									 : "");

	return 1;
}


/// @brief Return the absolute pathname of a file
///
/// The returned integer indicates error or success
///
/// \code
/// absolute(index: integer) -> (integer, string)
/// \endcode
static int api_absolute(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* files = &ctx->editor->files;

	if (!valid || number < 1 ||
		(unsigned long long)number > files->size)
	{
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	const EditorFile* ef = vector_get_const(files, number - 1);

	if (ef->type == EDITOR_FILE_PROTOTYPE) {
		FileName name = {0};
		const char* pathname = ef->proto_data.options.path;

		if (file_name_prepare(pathname, &name) < 0) {
			ctx->api->pushinteger(state, -1);
			ctx->api->pushnil(state);

			return 2;
		}

		ctx->api->pushinteger(state, 0);
		ctx->api->pushstring(
			state, (name.absolute) ? name.absolute : "");

		free(name.filename);
		free(name.relative);
		free(name.absolute);

		return 2;
	}

	const char* path = ef->file.absolute;

	ctx->api->pushinteger(state, 0);
	ctx->api->pushstring(state, path ? path : "");

	return 2;
}


/// @brief Return the absolute pathname of the actual file
///
/// \code
/// actual_absolute(void) -> string
/// \endcode
static int api_actual_absolute(lua_State* state)
{
	LuaContext* ctx = context(state);

	const EditorFile* actual_file =
		editor_get_actual_file(ctx->editor);

	ctx->api->pushstring(
		state,
		(actual_file->file.absolute) ? actual_file->file.absolute
									 : "");

	return 1;
}


/// @brief Return the cwd of the process
///
/// The return integer indicates error (-1) or success (0)
///
/// \code
/// getcwd(void) -> (integer, string)
/// \endcode
static int api_getcwd(lua_State* state)
{
	LuaContext* ctx = context(state);

	char cwd[PATH_MAX_LENGTH];

	if (!getcwd(cwd, sizeof(cwd))) {
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	ctx->api->pushinteger(state, 0);
	ctx->api->pushstring(state, cwd);

	return 2;
}


/// @brief Return whether the file is empty
///
/// The returned integer indicates error or success
///
/// \code
/// is_empty(index: integer) -> (integer, bool)
/// \endcode
static int api_is_empty(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* files = &ctx->editor->files;

	if (!valid || number < 1 ||
		(unsigned long long)number > files->size)
	{
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	const EditorFile* ef = vector_get_const(files, number - 1);

	if (ef->type == EDITOR_FILE_PROTOTYPE) {
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	ctx->api->pushinteger(state, 0);

	size_t line_count = file_num_lines(&ef->file);

	int is_empty = (line_count == 0);

	if (is_empty) {
		ctx->api->pushboolean(state, 1);

		return 2;
	}

	size_t first_line_size = file_size_line(&ef->file, 0);

	is_empty = (line_count == 1 && first_line_size == 0);

	ctx->api->pushboolean(state, is_empty);

	return 2;
}


/// @brief Return whether the actual file is empty
///
/// \code
/// is_actual_empty(void) -> bool
/// \endcode
static int api_is_actual_empty(lua_State* state)
{
	LuaContext* ctx = context(state);

	const EditorFile* ef = editor_get_actual_file(ctx->editor);

	size_t line_count = file_num_lines(&ef->file);

	int is_empty = (line_count == 0);

	if (is_empty) {
		ctx->api->pushboolean(state, 1);

		return 1;
	}

	size_t first_line_size = file_size_line(&ef->file, 0);

	is_empty = (line_count == 1 && first_line_size == 0);

	ctx->api->pushboolean(state, is_empty);

	return 1;
}

/// @brief Return whether a file is a loaded file
///
/// The returned integer indicates error or success
///
/// \code
/// is_loaded(index: integer) -> (integer, bool)
///
/// is_loaded(actual_file_index) -> always true
/// \endcode
static int api_is_loaded(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* files = &ctx->editor->files;

	if (!valid || number < 1 ||
		(unsigned long long)number > files->size)
	{
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	const EditorFile* ef = vector_get_const(files, number - 1);

	ctx->api->pushinteger(state, 0);
	ctx->api->pushboolean(state, ef->type == EDITOR_FILE_LOADED);

	return 2;
}


/// @brief Return whether a file is a prototype
///
/// The returned integer indicates error or success
///
/// \code
/// is_prototype(index: integer) -> (integer, bool)
///
/// is_prototype(actual_file_index) -> always false
/// \endcode
static int api_is_prototype(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* files = &ctx->editor->files;

	if (!valid || number < 1 ||
		(unsigned long long)number > files->size)
	{
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	const EditorFile* ef = vector_get_const(files, number - 1);

	ctx->api->pushinteger(state, 0);
	ctx->api->pushboolean(state, ef->type == EDITOR_FILE_PROTOTYPE);

	return 2;
}

/// @brief Return whether a file is internal
///
/// \code
/// is_internal(index: integer) -> (integer, bool)
/// \endcode
static int api_is_internal(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* files = &ctx->editor->files;

	if (!valid || number < 1 ||
		(unsigned long long)number > files->size)
	{
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	const EditorFile* ef = vector_get_const(files, number - 1);

	if (ef->type == EDITOR_FILE_PROTOTYPE) {
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	ctx->api->pushinteger(state, 0);
	ctx->api->pushboolean(state, ef->internal);

	return 2;
}


/// @brief Return whether the actual file is internal
///
/// \code
/// is_actual_internal(void) -> bool
/// \endcode
static int api_is_actual_internal(lua_State* state)
{
	LuaContext* ctx = context(state);

	const EditorFile* ef = editor_get_actual_file_const(ctx->editor);

	ctx->api->pushboolean(state, ef->internal);

	return 1;
}

/// @brief Return whether a file is new
///
/// \code
/// is_new(index: integer) -> (integer, bool)
/// \endcode
static int api_is_new(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* files = &ctx->editor->files;

	if (!valid || number < 1 ||
		(unsigned long long)number > files->size)
	{
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	const EditorFile* ef = vector_get_const(files, number - 1);

	if (ef->type == EDITOR_FILE_PROTOTYPE) {
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	ctx->api->pushinteger(state, 0);
	ctx->api->pushboolean(state, ef->new_file);

	return 2;
}


/// @brief Return whether the actual file is new
///
/// \code
/// is_actual_new(void) -> bool
/// \endcode
static int api_is_actual_new(lua_State* state)
{
	LuaContext* ctx = context(state);

	const EditorFile* ef = editor_get_actual_file_const(ctx->editor);

	ctx->api->pushboolean(state, ef->new_file);

	return 1;
}


/// @brief Return whether a file is readonly
///
/// \code
/// is_readonly(index: integer) -> (integer, bool)
/// \endcode
static int api_is_readonly(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* files = &ctx->editor->files;

	if (!valid || number < 1 ||
		(unsigned long long)number > files->size)
	{
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	const EditorFile* ef = vector_get_const(files, number - 1);

	if (ef->type == EDITOR_FILE_PROTOTYPE) {
		ctx->api->pushinteger(state, 0);
		ctx->api->pushboolean(state, ef->proto_data.options.readonly);

		return 2;
	}

	ctx->api->pushinteger(state, 0);
	ctx->api->pushboolean(state, ef->readonly);

	return 2;
}


/// @brief Return whether the actual file is readonly
///
/// \code
/// is_actual_readonly(void) -> bool
/// \endcode
static int api_is_actual_readonly(lua_State* state)
{
	LuaContext* ctx = context(state);

	const EditorFile* ef = editor_get_actual_file_const(ctx->editor);

	ctx->api->pushboolean(state, ef->readonly);

	return 1;
}

/// @brief Return whether a file was externally modified
///
/// \code
/// is_ext_modified(index: integer) -> (integer, bool)
/// \endcode
static int api_is_ext_modified(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* files = &ctx->editor->files;

	if (!valid || number < 1 ||
		(unsigned long long)number > files->size)
	{
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	const EditorFile* ef = vector_get_const(files, number - 1);

	if (ef->type == EDITOR_FILE_PROTOTYPE) {
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	ctx->api->pushinteger(state, 0);
	ctx->api->pushboolean(state, ef->externally_modified);

	return 2;
}


/// @brief Return whether the actual file was externally modified
///
/// \code
/// is_actual_ext_modified(void) -> bool
/// \endcode
static int api_is_actual_ext_modified(lua_State* state)
{
	LuaContext* ctx = context(state);

	const EditorFile* ef = editor_get_actual_file_const(ctx->editor);

	ctx->api->pushboolean(state, ef->externally_modified);

	return 1;
}

/// @brief Return whether the file was externally deleted
///
/// \code
/// is_ext_deleted(index: integer) -> (index, bool)
/// \endcode
static int api_is_ext_deleted(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* files = &ctx->editor->files;

	if (!valid || number < 1 ||
		(unsigned long long)number > files->size)
	{
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	const EditorFile* ef = vector_get_const(files, number - 1);

	if (ef->type == EDITOR_FILE_PROTOTYPE) {
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	ctx->api->pushinteger(state, 0);
	ctx->api->pushboolean(state, ef->externally_deleted);

	return 2;
}


/// @brief Return whether the actual file was externally deleted
///
/// \code
/// is_actual_ext_deleted(void) -> bool
/// \endcode
static int api_is_actual_ext_deleted(lua_State* state)
{
	LuaContext* ctx = context(state);

	const EditorFile* ef = editor_get_actual_file_const(ctx->editor);

	ctx->api->pushboolean(state, ef->externally_deleted);

	return 1;
}


/// @brief Return whether a file was externally moved from
///
/// \code
/// is_ext_movedfrom(index: integer) -> (integer, bool)
/// \endcode
static int api_is_ext_movedfrom(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* files = &ctx->editor->files;

	if (!valid || number < 1 ||
		(unsigned long long)number > files->size)
	{
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	const EditorFile* ef = vector_get_const(files, number - 1);

	if (ef->type == EDITOR_FILE_PROTOTYPE) {
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	ctx->api->pushinteger(state, 0);
	ctx->api->pushboolean(state, ef->externally_moved_from);

	return 2;
}


/// @brief Return whether the actual file was externally moved from
///
/// \code
/// is_actual_ext_movedfrom(void) -> bool
/// \endcode
static int api_is_actual_ext_movedfrom(lua_State* state)
{
	LuaContext* ctx = context(state);

	const EditorFile* ef = editor_get_actual_file_const(ctx->editor);

	ctx->api->pushboolean(state, ef->externally_moved_from);

	return 1;
}


/// @brief Return whether the file permission have changed
///
/// \code
/// is_ext_attrib_changed(index: integer) -> (integer, bool)
/// \endcode
static int api_is_ext_attrib_changed(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* files = &ctx->editor->files;

	if (!valid || number < 1 ||
		(unsigned long long)number > files->size)
	{
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	const EditorFile* ef = vector_get_const(files, number - 1);

	if (ef->type == EDITOR_FILE_PROTOTYPE) {
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	ctx->api->pushinteger(state, 0);
	ctx->api->pushboolean(state, ef->externally_attrib_changed);

	return 2;
}


/// @brief Return whether the actual file permission have changed
///
/// \code
/// is_actual_ext_attrib_changed(void) -> bool
/// \endcode
static int api_is_actual_ext_attrib_changed(lua_State* state)
{
	LuaContext* ctx = context(state);

	const EditorFile* ef = editor_get_actual_file_const(ctx->editor);

	ctx->api->pushboolean(state, ef->externally_attrib_changed);

	return 1;
}

/// @brief Return whether a file is dirty
///
/// \code
/// is_dirty(index: integer) -> (index, bool)
/// \endcode
static int api_is_dirty(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* files = &ctx->editor->files;

	if (!valid || number < 1 ||
		(unsigned long long)number > files->size)
	{
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	const EditorFile* ef = vector_get_const(files, number - 1);

	if (ef->type == EDITOR_FILE_PROTOTYPE) {
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	ctx->api->pushinteger(state, 0);
	ctx->api->pushboolean(state, ef->file.dirty);

	return 2;
}


/// @brief Return whether the actual file is dirty
///
/// \code
/// is_actual_dirty(void) -> bool
/// \endcode
static int api_is_actual_dirty(lua_State* state)
{
	LuaContext* ctx = context(state);

	const EditorFile* ef = editor_get_actual_file_const(ctx->editor);

	ctx->api->pushboolean(state, ef->file.dirty);

	return 1;
}

/// @brief Return the file's tab_size
///
/// \code
/// tab_size(index: integer) -> integer
/// \endcode
static int api_tab_size(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* files = &ctx->editor->files;

	if (!valid || number < 1 ||
		(unsigned long long)number > files->size)
	{
		ctx->api->pushinteger(state, -1);

		return 1;
	}

	const EditorFile* ef = vector_get_const(files, number - 1);

	if (ef->type == EDITOR_FILE_PROTOTYPE) {
		ctx->api->pushinteger(
			state, ef->proto_data.options.default_tab_size);

		return 1;
	}

	ctx->api->pushinteger(state, ef->file.tab_size);

	return 1;
}

/// @brief Return the actual file's tab_size
///
/// \code
/// actual_tab_size(void) -> integer
/// \endcode
static int api_actual_tab_size(lua_State* state)
{
	LuaContext* ctx = context(state);

	const EditorFile* ef = editor_get_actual_file_const(ctx->editor);

	ctx->api->pushinteger(state, ef->file.tab_size);

	return 1;
}


/// @brief Return the file's use_spaces
///
/// \code
/// use_spaces(index: integer) -> (integer, bool)
/// \endcode
static int api_use_spaces(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* files = &ctx->editor->files;

	if (!valid || number < 1 ||
		(unsigned long long)number > files->size)
	{
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	const EditorFile* ef = vector_get_const(files, number - 1);

	if (ef->type == EDITOR_FILE_PROTOTYPE) {
		ctx->api->pushinteger(state, 0);
		ctx->api->pushboolean(
			state, ef->proto_data.options.default_use_spaces);

		return 2;
	}

	ctx->api->pushinteger(state, 0);
	ctx->api->pushboolean(state, ef->file.use_spaces);

	return 2;
}

/// @brief Return the actual file's use_spaces
///
/// \code
/// actual_use_spaces(void) -> bool
/// \endcode
static int api_actual_use_spaces(lua_State* state)
{
	LuaContext* ctx = context(state);

	const EditorFile* ef = editor_get_actual_file_const(ctx->editor);

	ctx->api->pushboolean(state, ef->file.use_spaces);

	return 1;
}

/// @brief Set the file as readonly
///
/// \code
/// set_readonly(index: integer) -> integer
/// \endcode
static int api_set_readonly(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* files = &ctx->editor->files;

	if (!valid || number < 1 ||
		(unsigned long long)number > files->size)
	{
		ctx->api->pushinteger(state, -1);

		return 1;
	}

	EditorFile* ef = vector_get(files, number - 1);

	editor_file_set_readonly(ef);

	ctx->api->pushinteger(state, 0);
	return 1;
}


/// @brief Set the actual file as readonly
///
/// \code
/// set_actual_readonly(void) -> void
/// \endcode
static int api_set_actual_readonly(lua_State* state)
{
	LuaContext* ctx = context(state);

	EditorFile* ef = editor_get_actual_file(ctx->editor);

	editor_file_set_readonly(ef);

	return 0;
}

/// @brief Set the file as writeable
///
/// \code
/// set_writeable(index: integer) -> integer
/// \endcode
static int api_set_writeable(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* files = &ctx->editor->files;

	if (!valid || number < 1 ||
		(unsigned long long)number > files->size)
	{
		ctx->api->pushinteger(state, -1);

		return 1;
	}

	EditorFile* ef = vector_get(files, number - 1);

	return push_result(ctx, state, editor_file_set_writeable(ef));
}

/// @brief Set the actual file as writeable
///
/// \code
/// set_actual_writeable(void) -> integer
/// \endcode
static int api_set_actual_writeable(lua_State* state)
{
	LuaContext* ctx = context(state);

	EditorFile* ef = editor_get_actual_file(ctx->editor);

	return push_result(ctx, state, editor_file_set_writeable(ef));
}


/// @brief Set the file's tab_size
///
/// \code
/// set_tab_size(index: integer, tab_size: integer) -> integer
/// \endcode
static int api_set_tab_size(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* files = &ctx->editor->files;

	if (!valid || number < 1 ||
		(unsigned long long)number > files->size)
	{
		ctx->api->pushinteger(state, -1);

		return 1;
	}

	valid = 0;
	long long tab_size = integer_arg(ctx, state, 2, &valid);

	if (!valid || number <= 0) {
		ctx->api->pushinteger(state, -1);

		return 1;
	}

	EditorFile* ef = vector_get(files, number - 1);

	ef->file.tab_size = tab_size;

	ctx->api->pushinteger(state, 0);
	return 1;
}

/// @brief Set the actual file's tab_size
///
/// \code
/// set_actual_tab_size(tab_size: integer) -> integer
/// \endcode
static int api_set_actual_tab_size(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long tab_size = integer_arg(ctx, state, 1, &valid);

	if (!valid || tab_size <= 0) {
		ctx->api->pushinteger(state, -1);

		return 1;
	}

	EditorFile* ef = editor_get_actual_file(ctx->editor);

	ctx->api->pushinteger(state, 0);
	ef->file.tab_size = tab_size;

	return 1;
}


/// @brief Set the file's use_spaces
///
/// \code
/// set_use_spaces(index: integer, value: boolean) -> integer
/// \endcode
static int api_set_use_spaces(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* files = &ctx->editor->files;

	if (!valid || number < 1 ||
		(unsigned long long)number > files->size)
	{
		ctx->api->pushinteger(state, -1);

		return 1;
	}

	int value = boolean_arg(ctx, state, 2);

	EditorFile* ef = vector_get(files, number - 1);

	ef->file.use_spaces = value;

	ctx->api->pushinteger(state, 0);
	return 1;
}

/// @brief Set the actual files's use_spaces
///
/// \code
/// set_actual_use_spaces(value: boolean) -> void
/// \endcode
static int api_set_actual_use_spaces(lua_State* state)
{
	LuaContext* ctx = context(state);

	EditorFile* ef = editor_get_actual_file(ctx->editor);

	ef->file.use_spaces = boolean_arg(ctx, state, 1);

	return 0;
}

/// @brief Return a line's indent
///
/// \code
/// get_indent(index: integer) -> integer
/// \endcode
static int api_get_indent(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	File* file = &editor_get_actual_file(ctx->editor)->file;
	Vector* lines = &file->lines;

	if (!valid || number < 1 ||
		(unsigned long long)number > lines->size)
	{
		ctx->api->pushinteger(state, -1);

		return 1;
	}

	u32string* line = file_get_line_text(
		&editor_get_actual_file(ctx->editor)->file, number - 1);

	ctx->api->pushinteger(
		state, u32string_get_indent(line, file->tab_size));

	return 1;
}


/// @brief Set or change the file's name
///
/// \code
/// set_name(index: integer, name: string) -> integer
/// \endcode
static int api_set_name(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;

	long long index = integer_arg(ctx, state, 1, &valid);

	if (!valid || index < 1 ||
		(unsigned long long)index > ctx->editor->files.size)
	{
		ctx->api->pushinteger(state, -1);

		return 1;
	}

	const char* string = string_arg(ctx, state, 2);

	if (!string || *string == '\0') {
		ctx->api->pushinteger(state, -1);

		return 1;
	}

	int ret =
		editor_set_file_name(ctx->editor, string, index - 1, NULL);

	if (ret == 0) {
		editor_prompt_init(ctx->editor);
	}

	ctx->api->pushinteger(state, ret);

	return 1;
}


/// @brief Set or change the actual file's name
///
/// \code
/// set_actual_name(name: string) -> integer
/// \endcode
static int api_set_actual_name(lua_State* state)
{
	LuaContext* ctx = context(state);

	const char* string = string_arg(ctx, state, 1);

	if (!string || *string == '\0') {
		ctx->api->pushinteger(state, -1);

		return 1;
	}

	int ret = editor_set_file_name(
		ctx->editor, string, ctx->editor->actual_file_index, NULL);

	if (ret == 0) {
		editor_prompt_init(ctx->editor);
	}

	ctx->api->pushinteger(state, ret);

	return 1;
}

/// @brief Return whether the file has lexer
///
/// \code
/// has_lexer(index: integer) -> (integer, bool)
/// \endcode
static int api_has_lexer(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* files = &ctx->editor->files;

	if (!valid || number < 1 ||
		(unsigned long long)number > files->size)
	{
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	EditorFile* ef = vector_get(files, number - 1);

	if (ef->type == EDITOR_FILE_PROTOTYPE) {
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	ctx->api->pushinteger(state, 0);
	ctx->api->pushboolean(state, ef->lexer != NULL);

	return 2;
}


/// @brief Return whether the actual file has lexer
///
/// \code
/// actual_has_lexer(void) -> bool
/// \endcode
static int api_actual_has_lexer(lua_State* state)
{
	LuaContext* ctx = context(state);

	const EditorFile* ef = editor_get_actual_file_const(ctx->editor);

	ctx->api->pushboolean(state, ef->lexer != NULL);

	return 1;
}

/// @brief Return whether the file has a language
///
/// \code
/// file_has_language(index: integer) -> (integer, bool)
/// \endcode
static int api_file_has_language(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* files = &ctx->editor->files;

	if (!valid || number < 1 ||
		(unsigned long long)number > files->size)
	{
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	EditorFile* ef = vector_get(files, number - 1);

	if (ef->type == EDITOR_FILE_PROTOTYPE) {
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	ctx->api->pushinteger(state, 0);
	ctx->api->pushboolean(state, ef->language != NULL);

	return 2;
}

/// @brief Return whether the actual file has a language
///
/// \code
/// actual_has_language(void) -> bool
/// \endcode
static int api_actual_has_language(lua_State* state)
{
	LuaContext* ctx = context(state);

	const EditorFile* ef = editor_get_actual_file_const(ctx->editor);

	ctx->api->pushboolean(state, ef->language != NULL);

	return 1;
}

/// @brief Return whether the editor has the passed language
///
/// \code
/// editor_has_language(name: string) -> bool
/// \endcode
static int api_editor_has_language(lua_State* state)
{
	LuaContext* ctx = context(state);
	const char* name = string_arg(ctx, state, 1);

	if (!name || *name == '\0') {
		ctx->api->pushboolean(state, 0);

		return 1;
	}

	ctx->api->pushboolean(
		state, editor_has_language(ctx->editor, name) >= 0);

	return 1;
}


static void lua_push_pair(
	lua_State* state, LuaContext* ctx, const struct pair* pair)
{
	ctx->api->createtable(state, 0, 4);

	ctx->api->pushlstring(state, &pair->open, 1);
	ctx->api->setfield(state, -2, "open");

	ctx->api->pushlstring(state, &pair->close, 1);
	ctx->api->setfield(state, -2, "close");

	ctx->api->pushboolean(state, pair->auto_indent);
	ctx->api->setfield(state, -2, "auto_indent");

	ctx->api->pushboolean(state, pair->auto_complete);
	ctx->api->setfield(state, -2, "auto_complete");
}

/// @brief Return a table containing the language rules
///
/// \code
/// get_rules(language: string) -> (integer, table)
/// \endcode
static int api_get_rules(lua_State* state)
{
	LuaContext* ctx = context(state);
	const char* name = string_arg(ctx, state, 1);

	if (!name || *name == '\0') {
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 1;
	}

	ssize_t ok = editor_has_language(ctx->editor, name);

	if (ok < 0) {
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 1;
	}

	size_t index = (size_t)ok;

	const LangPluginData* langdata =
		vector_get_const(&ctx->editor->lang_plugins_data, index);

	if (!langdata) {
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);
		return 1;
	}

	const struct language_rules* rules = langdata->language->rules;

	if (!rules) {
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);
		return 1;
	}

	ctx->api->pushinteger(state, 0);
	ctx->api->createtable(state, 0, 3);

	ctx->api->pushstring(
		state, (rules->comment_fmt) ? rules->comment_fmt : "");
	ctx->api->setfield(state, -2, "comment_fmt");

	ctx->api->pushboolean(state, rules->auto_indent);
	ctx->api->setfield(state, -2, "auto_indent");

	ctx->api->createtable(state, rules->pair_count, 0);

	for (size_t i = 0; i < rules->pair_count; i++) {
		lua_push_pair(state, ctx, &rules->pairs[i]);
		ctx->api->rawseti(state, -2, i + 1);
	}

	ctx->api->setfield(state, -2, "pairs");

	return 2;
}


/// @brief Change or set the language of the file
///
/// \code
/// set_language(index: integer, name: string) -> integer
/// \endcode
static int api_set_language(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* files = &ctx->editor->files;

	if (!valid || number < 1 ||
		(unsigned long long)number > files->size)
	{
		ctx->api->pushinteger(state, -1);

		return 1;
	}

	const char* name = string_arg(ctx, state, 2);

	if (!name || *name == '\0') {
		ctx->api->pushinteger(state, -1);

		return 1;
	}

	EditorFile* ef = vector_get(files, number - 1);

	return push_result(
		ctx,
		state,
		editor_file_change_lang(
			ef, name, &ctx->editor->lang_plugins_data));
}


/// @brief Change or set the language of the actual file
///
/// \code
/// set_actual_language(name: string) -> integer
/// \endcode
static int api_set_actual_language(lua_State* state)
{
	LuaContext* ctx = context(state);

	const char* name = string_arg(ctx, state, 1);

	if (!name || *name == '\0') {
		ctx->api->pushinteger(state, -1);

		return 1;
	}

	EditorFile* ef = editor_get_actual_file(ctx->editor);

	return push_result(
		ctx,
		state,
		editor_file_change_lang(
			ef, name, &ctx->editor->lang_plugins_data));
}

/// @brief Return the language of the file
///
/// \code
/// language(index: integer) -> integer, string
/// \endcode
static int api_language(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* files = &ctx->editor->files;

	if (!valid || number < 1 ||
		(unsigned long long)number > files->size)
	{
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	EditorFile* ef = vector_get(files, number - 1);

	const char* language = (ef->language)
		? (ef->language->rules) ? ef->language->name : NULL
		: NULL;

	if (!language) {
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	ctx->api->pushinteger(state, 0);
	ctx->api->pushstring(state, language ? language : "");

	return 2;
}


/// @brief Return the language of the actual file
///
/// \code
/// actual_language() -> integer, string
/// \endcode
static int api_actual_language(lua_State* state)
{
	LuaContext* ctx = context(state);

	const EditorFile* ef = editor_get_actual_file(ctx->editor);

	const char* language = (ef->language)
		? (ef->language->rules) ? ef->language->name : NULL
		: NULL;

	if (!language) {
		ctx->api->pushinteger(state, -1);
		ctx->api->pushnil(state);

		return 2;
	}

	ctx->api->pushinteger(state, 0);
	ctx->api->pushstring(state, language ? language : "");

	return 2;
}

/// @brief Return whether the editor has an active selection
///
/// \code
/// has_selection() -> bool
/// \endcode
static int api_has_selection(lua_State* state)
{
	LuaContext* ctx = context(state);

	ctx->api->pushboolean(state, ctx->editor->sel.active);

	return 1;
}


/// @brief Get the content of a selection
///
/// \code
/// get_selection(void) -> string
/// \endcode
static int api_get_selection(lua_State* state)
{
	LuaContext* ctx = context(state);

	const Editor* editor = ctx->editor;

	if (!editor->sel.active) {
		ctx->api->pushstring(state, "");

		return 1;
	}

	Clipboard cb = clipboard_new();

	if (file_copy_selection(
			&editor_get_actual_file_const(editor)->file,
			&cb,
			&editor->sel,
			NULL) < 0)
	{
		clipboard_free(&cb);
		ctx->api->pushstring(state, "");

		return 1;
	}

	char* content = u32string_into_u8(&cb.text);

	ctx->api->pushstring(state, content);

	clipboard_free(&cb);
	free(content);

	return 1;
}


/// @brief Return the boundaries of an active selection
///
/// \code
/// get_selection_limits(void) -> (x1, y1, x2, y2)
/// \endcode
static int api_get_selection_limits(lua_State* state)
{
	LuaContext* ctx = context(state);

	const Editor* editor = ctx->editor;

	if (!editor->sel.active) {
		ctx->api->pushinteger(state, -1);

		return 1;
	}

	Position a, b;

	selection_normalize(&editor->sel, &a, &b);

	ctx->api->pushinteger(state, a.x + 1);

	ctx->api->pushinteger(state, a.y + 1);

	ctx->api->pushinteger(state, b.x + 1);

	ctx->api->pushinteger(state, b.y + 1);

	return 4;
}


/// @brief Set the file as dirty
///
/// \code
/// set_dirty(index: integer) -> integer
/// \endcode
static int api_set_dirty(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* files = &ctx->editor->files;

	if (!valid || number < 1 ||
		(unsigned long long)number > files->size)
	{
		ctx->api->pushinteger(state, -1);

		return 1;
	}

	EditorFile* ef = vector_get(files, number - 1);

	if (ef->type == EDITOR_FILE_PROTOTYPE) {
		ctx->api->pushinteger(state, -1);

		return 1;
	}

	if (ef->readonly) {
		ctx->api->pushinteger(state, -1);

		return 1;
	}

	ef->file.dirty = 1;

	ctx->api->pushinteger(state, 0);

	return 1;
}


/// @brief Set the actual file as dirty
///
/// \code
/// set_actual_dirty(index: integer) -> integer
/// \endcode
static int api_set_actual_dirty(lua_State* state)
{
	LuaContext* ctx = context(state);

	EditorFile* ef = editor_get_actual_file(ctx->editor);

	if (ef->readonly) {
		ctx->api->pushinteger(state, -1);

		return 1;
	}

	ef->file.dirty = 1;

	ctx->api->pushinteger(state, 0);

	return 1;
}

/// @brief Set the @b dirty flag of a line
///
/// \code
/// set_line_dirty(line: integer) -> integer
/// \endcode
static int api_set_line_dirty(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	File* file = &editor_get_actual_file(ctx->editor)->file;

	if (!valid || number < 1 ||
		(unsigned long long)number > file->lines.size)
	{
		ctx->api->pushinteger(state, -1);

		return 1;
	}

	file->dirty = 1;
	file->has_dirty_line = 1;
	file_set_line_dirty(file, (size_t)number - 1);

	ctx->api->pushinteger(state, 0);

	return 1;
}

/// @brief Return the gutter width of the file
///
/// The gutter width is the size of the space reserved
/// for rendering line numbers.
///
/// \code
/// gutter_width(index: integer) -> integer
/// \endcode
static int api_gutter_width(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* files = &ctx->editor->files;

	if (!valid || number < 1 ||
		(unsigned long long)number > files->size)
	{
		ctx->api->pushinteger(state, -1);

		return 1;
	}

	EditorFile* ef = vector_get(files, number - 1);

	size_t gutter = (ctx->editor->config.line_numbers)
		? get_gutter_width(file_num_lines(&ef->file))
		: 0;

	ctx->api->pushinteger(state, (long long)gutter);

	return 1;
}


/// @brief Return the gutter width of the actual file
///
/// The gutter width is the size of the space reserved
/// for rendering line numbers.
///
/// \code
/// actual_gutter_width(void) -> integer
/// \endcode
static int api_actual_gutter_width(lua_State* state)
{
	LuaContext* ctx = context(state);

	EditorFile* ef = editor_get_actual_file(ctx->editor);

	size_t gutter = (ctx->editor->config.line_numbers)
		? get_gutter_width(file_num_lines(&ef->file))
		: 0;

	ctx->api->pushinteger(state, (long long)gutter);

	return 1;
}


/// @brief Return whether the editor has an active window
///
/// \code
/// has_window(void) -> bool
/// \endcode
static int api_has_window(lua_State* state)
{
	LuaContext* ctx = context(state);
	ctx->api->pushboolean(state, ctx->editor->has_window);
	return 1;
}

/// @brief Close an active window
///
/// \code
/// close_window(void) -> void
/// \endcode
static int api_close_window(lua_State* state)
{
	LuaContext* ctx = context(state);
	editor_close_window(ctx->editor);
	return 0;
}


/// @brief Create a summary of an error message that has
/// occurred when running a script
///
/// @param error Error mesage
/// @param[out] out Output
/// @param out_size Size of the already reserved output
static void
lua_error_summary(const char* error, char* out, size_t out_size)
{
	if (!out || out_size == 0) {
		return;
	}
	out[0] = '\0';
	if (!error) {
		snprintf(out, out_size, "Lua plugin failed");
		return;
	}

	// skip leading whitespace/newlines
	while (*error && (unsigned char)*error <= 32) {
		error++;
	}
	if (*error == '\0') {
		snprintf(out, out_size, "Lua plugin failed");
		return;
	}

	size_t j = 0;
	int last_space = 0;
	for (size_t i = 0; error[i] && j + 1 < out_size; i++) {
		unsigned char c = (unsigned char)error[i];
		if (c == '\n' || c == '\r' || c == '\t' || c < 32 || c == 127)
		{
			c = ' ';
		}
		if (c == ' ') {
			if (j == 0 || last_space) {
				continue;
			}
			last_space = 1;
			out[j++] = ' ';
			continue;
		}
		last_space = 0;
		out[j++] = (char)c;
	}
	while (j > 0 && out[j - 1] == ' ') {
		j--;
	}
	out[j] = '\0';
	if (j == 0) {
		snprintf(out, out_size, "Lua plugin failed");
	}
}


/// @brief Indicates whether the error message would
/// exceed the prompt size
///
/// @param error Error message
/// @param max_prompt Max prompt size
///
/// @return 1 means true
static int
lua_error_needs_buffer(const char* error, size_t max_prompt)
{
	if (!error) {
		return 0;
	}
	size_t len = 0;
	for (const char* p = error; *p; p++) {
		if (*p == '\n' || *p == '\r') {
			return 1;
		}
		len++;
	}
	return len > max_prompt;
}


/// @brief Show a lua script error
///
/// Where this message appears depends on the nature
/// of the error message. If it is larger than the prompt,
/// a file will be created that displays the error message.
/// In an error message file already exists, it will be
/// recreated.
void lua_plugin_show_error(Editor* editor, const char* error)
{
	if (!editor) {
		return;
	}

	char summary[256];
	lua_error_summary(error, summary, sizeof(summary));

	size_t max_prompt = 120;
	if (editor->tsize.cols > 20) {
		max_prompt = (size_t)editor->tsize.cols - 10;
		if (max_prompt > sizeof(summary) - 1) {
			max_prompt = sizeof(summary) - 1;
		}
	}

	char prompt_msg[300];
	if (lua_error_needs_buffer(error, max_prompt)) {
		snprintf(
			prompt_msg,
			sizeof(prompt_msg),
			"Lua error: %.180s (see *lua-error*)",
			summary);
	}
	else {
		snprintf(
			prompt_msg,
			sizeof(prompt_msg),
			"Lua error: %.220s",
			summary);
	}
	prompt_init(&editor->status_bar, prompt_msg, PT_INFO);

	if (!lua_error_needs_buffer(error, max_prompt)) {
		return;
	}

	// open/update internal buffer with full error
	for (size_t i = 0; i < editor->files.size; i++) {
		EditorFile* ef = vector_get(&editor->files, i);
		const char* name = (ef->type == EDITOR_FILE_LOADED)
			? ef->file.filename
			: NULL;
		if (name && strcmp(name, "*lua-error*") == 0) {
			editor_close_file_forced(editor, i, NULL);
			break;
		}
	}

	Clipboard cb = clipboard_new();
	u32string_free(&cb.text);
	cb.text = u32string_from(error ? error : "Lua plugin failed");

	if (editor_create_internal_file(
			editor, "*lua-error*", &cb, NULL) < 0)
	{
		clipboard_free(&cb);
		return;
	}
	clipboard_free(&cb);

	EditorFile* ef = editor_get_actual_file(editor);
	ef->readonly = 1;
	ef->file.dirty = 0;
	ef->internal = 1;
	editor_cursor_move(editor, (Position){0, 0});
}


/// @brief Create a Vector of strings
///
/// @param[out] content Pointer to the vector that will be filled
/// @param text A clipboard-like string
static void lua_window_fill_content(Vector* content, const char* text)
{
	if (!text) {
		return;
	}

	const char* p = text;
	const char* line_start = text;
	while (1) {
		if (*p == '\n' || *p == '\0') {
			size_t len = (size_t)(p - line_start);
			char* tmp = malloc(len + 1);
			if (!tmp) {
				return;
			}
			memcpy(tmp, line_start, len);
			tmp[len] = '\0';
			u32string line = u32string_from(tmp);
			free(tmp);
			vector_push(content, &line);
			if (*p == '\0') {
				break;
			}
			p++;
			line_start = p;
			continue;
		}
		p++;
	}
}

/// @brief Create a window
///
/// \code
/// window(pos: string, content: string|table, callback: function)
//    -> integer
/// \endcode
///
/// Pos must be "center", "centered", "centre" or nil. The support
/// for custom positions must be implemented later on.
///
/// The content must be either a clipboard-like string or a table
/// of strings.
///
/// The basic signature of callback is:
///
/// \code
/// callback(index, line) -> integer
/// \endcode
///
/// @a index is the 1-based index of the selected line inside
/// the window's content; @a line is the integral content of the
/// selected line.
/// The returned value indicates what to do with the window
/// after the callback has finished. The possible values are:
///
/// - 0 (WINDOW_KEEP_OPEN)    -> keep the window open
/// - 1 (WINDOW_CLOSE)        -> close the window
/// - 2 (WINDOW_QUIT_PROGRAM) -> quit the program
/// - anything else (WINDOW_CLOSE)
///
/// @subsection lua_window_contract Lua's window TERMS OF USE
///
/// By creating windows using Lua scripts, you agree to:
///
/// - Do not attempt to create more than one window inside the
///    same script
/// - Terminate the script immediately after creating a window
/// - That your callback won't break the program
///
/// Breaking these rules will result in deep sadness (a nice name
/// for segfaults or worse)
static int api_window(lua_State* state)
{
	LuaContext* ctx = context(state);
	Editor* editor = ctx->editor;

	// fail if a window already exists or this script already created one
	if (editor->has_window || ctx->window_created) {
		ctx->api->pushinteger(state, -1);
		return 1;
	}

	// need registry/type helpers to keep callback alive safely
	if (!ctx->api->L_ref || !ctx->api->rawgeti || !ctx->api->type ||
		!ctx->api->pushvalue || !ctx->api->gettop ||
		!ctx->api->settop)
	{
		ctx->api->pushinteger(state, -1);
		return 1;
	}

	WindowOptions options = {0};
	options.pos_type = WINDOWPOS_CENTRALIZED;
	options.sw = 0.5f;
	options.sh = 0.5f;
	options.tsize = editor->tsize;
	options.tab_size = editor_get_actual_file(editor)->file.tab_size;
	options.on_select = NULL;

	// position (currently only centralized is supported)
	int arg_type = ctx->api->type(state, 1);
	if (arg_type == 4 /* LUA_TSTRING */) {
		const char* pos = string_arg(ctx, state, 1);
		if (!(pos &&
			  (strcmp(pos, "center") == 0 ||
			   strcmp(pos, "centralized") == 0 ||
			   strcmp(pos, "centre") == 0)))
		{
			// unknown position
			ctx->api->pushinteger(state, -1);
			return 1;
		}
		options.pos_type = WINDOWPOS_CENTRALIZED;
	}
	else if (
		arg_type == 0 /* LUA_TNIL */ ||
		arg_type == -1 /* LUA_TNONE */)
	{
		options.pos_type = WINDOWPOS_CENTRALIZED;
	}
	else {
		ctx->api->pushinteger(state, -1);
		return 1;
	}

	// build content
	editor->window = window_new(&options);
	editor->has_window = 1;

	int content_type = ctx->api->type(state, 2);
	if (content_type == 4 /* string */) {
		const char* text = string_arg(ctx, state, 2);
		lua_window_fill_content(&editor->window.content, text);
	}
	else if (content_type == 5 /* table */) {
		// iterate integer keys 1..n
		for (long long i = 1; i < 1000000; i++) {
			ctx->api->rawgeti(state, 2, i);
			int t = ctx->api->type(state, -1);
			if (t == 0 /* LUA_TNIL */) {
				ctx->api->settop(state, ctx->api->gettop(state) - 1);
				break;
			}
			if (t == 4 /* string */) {
				const char* sv = ctx->api->tolstring(state, -1, NULL);
				u32string line = u32string_from(sv ? sv : "");
				vector_push(&editor->window.content, &line);
			}
			ctx->api->settop(state, ctx->api->gettop(state) - 1);
		}
	}
	else if (content_type == 0 || content_type == -1) {
		// empty content is allowed
	}
	else {
		editor_close_window(editor);
		ctx->api->pushinteger(state, -1);
		return 1;
	}

	// ensure at least one line so window input code is safe
	if (editor->window.content.size == 0) {
		u32string empty = u32string_new();
		vector_push(&editor->window.content, &empty);
	}

	// callback (optional)
	int cb_type = ctx->api->type(state, 3);
	if (cb_type == 6 /* LUA_TFUNCTION */) {
		ctx->api->pushvalue(state, 3);
		// LUA_REGISTRYINDEX = -1001000
		ctx->lua_callback_ref = ctx->api->L_ref(state, -1001000);
		editor->window.on_select = lua_plugin_window_on_select;
	}
	else if (cb_type == 0 || cb_type == -1) {
		/* no callback: default window behavior closes on selection */
		editor->window.on_select = NULL;
	}
	else {
		editor_close_window(editor);
		ctx->api->pushinteger(state, -1);
		return 1;
	}

	ctx->window_created = 1;

	ctx->api->pushinteger(state, 0);
	return 1;
}


/// @brief Set all lines dirty
///
/// \code
/// set_all_lines_dirty(index: integer) -> integer
/// \endcode
static int api_set_all_lines_dirty(lua_State* state)
{
	LuaContext* ctx = context(state);

	int valid = 0;
	long long number = integer_arg(ctx, state, 1, &valid);

	Vector* files = &ctx->editor->files;

	if (!valid || number < 1 ||
		(unsigned long long)number > files->size)
	{
		ctx->api->pushinteger(state, -1);

		return 1;
	}

	EditorFile* ef = vector_get(files, number - 1);

	if (ef->type == EDITOR_FILE_PROTOTYPE || !ef->lexer) {
		ctx->api->pushinteger(state, -1);

		return 1;
	}

	file_set_all_lines_dirty(&ef->file);

	ctx->api->pushinteger(state, 0);

	return 1;
}

/// @brief Set all actual lines dirty
///
/// \code
/// set_all_actual_lines_dirty() -> integer
/// \endcode
static int api_set_all_actual_lines_dirty(lua_State* state)
{
	LuaContext* ctx = context(state);

	EditorFile* ef = editor_get_actual_file(ctx->editor);

	if (!ef->lexer) {
		ctx->api->pushinteger(state, -1);

		return 1;
	}

	file_set_all_lines_dirty(&ef->file);

	ctx->api->pushinteger(state, 0);

	return 1;
}


/// @brief Return whether the editor has a file named @a name
///
/// \code
/// has_file(name: string) -> bool
/// \endcode
static int api_has_file(lua_State* state)
{
	LuaContext* ctx = context(state);

	const char* name = string_arg(ctx, state, 1);

	if (!name || *name == '\0') {
		ctx->api->pushboolean(state, 0);
		return 1;
	}

	ssize_t index = 0;

	if (editor_find_file(ctx->editor, name, &index) < 0) {
		ctx->api->pushboolean(state, 0);

		return 1;
	}

	ctx->api->pushboolean(state, index >= 0);

	return 1;
}


static void lua_push_config(
	lua_State* state, LuaContext* ctx, const struct config* config)
{
	ctx->api->createtable(state, 0, 12);

	ctx->api->pushstring(state, config->shell);
	ctx->api->setfield(state, -2, "shell");

	ctx->api->pushboolean(state, config->auto_shell);
	ctx->api->setfield(state, -2, "auto_shell");

	ctx->api->pushstring(state, config->theme_path);
	ctx->api->setfield(state, -2, "theme");

	ctx->api->pushinteger(state, config->tab_size);
	ctx->api->setfield(state, -2, "tab_size");

	ctx->api->pushboolean(state, config->use_spaces);
	ctx->api->setfield(state, -2, "use_spaces");

	ctx->api->pushboolean(state, config->line_numbers);
	ctx->api->setfield(state, -2, "line_numbers");

	ctx->api->pushboolean(state, config->cursor_follow_scroll);
	ctx->api->setfield(state, -2, "cursor_follow_scroll");

	ctx->api->pushboolean(state, config->show_tabs);
	ctx->api->setfield(state, -2, "show_tabs");

	ctx->api->pushboolean(state, config->left_click_end_selection);
	ctx->api->setfield(state, -2, "left_click_end_selection");

	ctx->api->pushboolean(state, config->auto_save_quit);
	ctx->api->setfield(state, -2, "auto_save_quit");

	ctx->api->pushboolean(state, config->use_autocomplete);
	ctx->api->setfield(state, -2, "use_autocomplete");

	ctx->api->pushboolean(state, config->select_line_selects_next);
	ctx->api->setfield(state, -2, "select_line_selects_next");
}


/// @brief Return the editor's config
///
/// \code
/// get_config(key or nothing) -> depends
/// \endcode
///
/// If no argument is passed, a table containing all
/// settings will be returned.
static int api_get_config(lua_State* state)
{
	LuaContext* ctx = context(state);

	const struct config* config = &ctx->editor->config;

	if (ctx->api->gettop(state) == 0) {
		lua_push_config(state, ctx, config);

		return 1;
	}

	const char* key = string_arg(ctx, state, 1);

	if (!key || *key == '\0') {
		ctx->api->pushnil(state);

		return 1;
	}

	if (strcmp(key, "shell") == 0) {
		ctx->api->pushstring(state, config->shell);
	}

	else if (strcmp(key, "auto_shell") == 0) {
		ctx->api->pushboolean(state, config->auto_shell);
	}

	else if (strcmp(key, "theme") == 0) {
		ctx->api->pushstring(state, config->theme_path);
	}

	else if (strcmp(key, "tab_size") == 0) {
		ctx->api->pushinteger(state, config->tab_size);
	}

	else if (strcmp(key, "use_spaces") == 0) {
		ctx->api->pushboolean(state, config->use_spaces);
	}

	else if (strcmp(key, "line_numbers") == 0) {
		ctx->api->pushboolean(state, config->line_numbers);
	}

	else if (strcmp(key, "cursor_follow_scroll") == 0) {
		ctx->api->pushboolean(state, config->cursor_follow_scroll);
	}

	else if (strcmp(key, "show_tabs") == 0) {
		ctx->api->pushboolean(state, config->show_tabs);
	}

	else if (strcmp(key, "left_click_end_selection") == 0) {
		ctx->api->pushboolean(
			state, config->left_click_end_selection);
	}

	else if (strcmp(key, "auto_save_quit") == 0) {
		ctx->api->pushboolean(state, config->auto_save_quit);
	}

	else if (strcmp(key, "use_autocomplete") == 0) {
		ctx->api->pushboolean(state, config->use_autocomplete);
	}

	else if (strcmp(key, "select_line_selects_next") == 0) {
		ctx->api->pushboolean(
			state, config->select_line_selects_next);
	}

	else {
		ctx->api->pushnil(state);
	}

	return 1;
}


/// @brief Set a specific editor's config
///
/// \code
/// set_config(config: string, value: depends) -> integer
/// \endcode
static int api_set_config(lua_State* state)
{
	LuaContext* ctx = context(state);

	const char* key = string_arg(ctx, state, 1);

	if (!key || *key == '\0') {
		ctx->api->pushinteger(state, -1);
		return 1;
	}

	struct config* config = &ctx->editor->config;

	if (strcmp(key, "shell") == 0) {
		const char* value = string_arg(ctx, state, 2);

		if (!value || *value == '\0') {
			ctx->api->pushinteger(state, -1);
			return 1;
		}

		snprintf(config->shell, sizeof(config->shell), "%s", value);
		config->auto_shell = 0;
	}

	else if (strcmp(key, "theme") == 0) {
		const char* value = string_arg(ctx, state, 2);

		if (!value || *value == '\0') {
			ctx->api->pushinteger(state, -1);
			return 1;
		}

		char tmp[PATH_MAX_LENGTH];

		snprintf(tmp, sizeof(tmp), "%s", value);

		if (config_load_specific_theme(config, tmp) < 0) {
			ctx->api->pushinteger(state, -1);

			return 1;
		}
	}

	else if (strcmp(key, "tab_size") == 0) {
		int valid = 0;
		long long value = integer_arg(ctx, state, 2, &valid);

		if (!valid || value <= 0) {
			ctx->api->pushinteger(state, -1);
			return 1;
		}

		config->tab_size = value;
	}

	else if (strcmp(key, "use_spaces") == 0) {
		int value = boolean_arg(ctx, state, 2);

		config->use_spaces = value;
	}

	else if (strcmp(key, "line_numbers") == 0) {
		int value = boolean_arg(ctx, state, 2);

		config->line_numbers = value;
	}

	else if (strcmp(key, "cursor_follow_scroll") == 0) {
		int value = boolean_arg(ctx, state, 2);

		config->cursor_follow_scroll = value;
	}

	else if (strcmp(key, "show_tabs") == 0) {
		int value = boolean_arg(ctx, state, 2);

		config->show_tabs = value;
	}

	else if (strcmp(key, "left_click_end_selection") == 0) {
		int value = boolean_arg(ctx, state, 2);

		config->left_click_end_selection = value;
	}

	else if (strcmp(key, "auto_save_quit") == 0) {
		int value = boolean_arg(ctx, state, 2);

		config->auto_save_quit = value;
	}

	else if (strcmp(key, "use_autocomplete") == 0) {
		int value = boolean_arg(ctx, state, 2);

		config->use_autocomplete = value;
	}

	else if (strcmp(key, "select_line_selects_next") == 0) {
		int value = boolean_arg(ctx, state, 2);

		config->select_line_selects_next = value;
	}

	else {
		ctx->api->pushinteger(state, -1);

		return 1;
	}

	ctx->api->pushinteger(state, 0);
	return 1;
}

/// @brief Register a C function
///
/// Register a C function in a Lua table, associating to it
/// a @b LuaContext as upvalue.
///
/// When Lua calls a function associated with @a name,
/// Lua calls @a name passing @a state as argument. The
/// context associated with @a state will be the @a ctx
/// registered here as upvalue.
static void add_function(
	LuaApi* api,
	lua_State* state,
	LuaContext* ctx,
	const char* name,
	lua_CFunction function)
{
	api->pushlightuserdata(state, ctx);
	api->pushcclosure(state, function, 1);
	api->setfield(state, -2, name);
}


/// @brief Actually runs a script
///
/// @param editor Pointer to @b Editor
/// @param path Path to the script
/// @param source String containing a script
/// @param argc Number of arguments
/// @param argv Arguments
/// @param error Possible error message
/// @param error_size Size of the error message
///
/// @return Negative indicates failure
///
/// @note @a path and @a source are mutually exclusive
static int lua_plugin_run_impl(
	Editor* editor,
	const char* path,
	const char* source,
	int argc,
	char** argv,
	char* error,
	size_t error_size)
{
	LuaApi api;

	if (lua_api_load(&api) < 0) {
		if (api.library) {
			dlclose(api.library);
		}

		snprintf(error, error_size, "Lua runtime unavailable");

		return -1;
	}

	active_api = &api;
	lua_State* state = api.L_newstate();

	if (!state) {
		dlclose(api.library);

		snprintf(error, error_size, "failed to create Lua state");

		return -1;
	}

	api.L_openlibs(state);

	LuaContext* ctx = malloc(sizeof(*ctx));
	if (!ctx) {
		api.close(state);
		active_api = NULL;
		dlclose(api.library);
		snprintf(error, error_size, "out of memory");
		return -1;
	}
	ctx->api = &api;
	ctx->editor = editor;
	ctx->window_created = 0;
	ctx->lua_callback_ref = -1;

	api.createtable(state, 0, 55);

	add_function(&api, state, ctx, "prompt", api_prompt);
	add_function(&api, state, ctx, "cursor", api_cursor);
	add_function(&api, state, ctx, "set_cursor", api_set_cursor);
	add_function(
		&api, state, ctx, "cursor_update", api_cursor_update);
	add_function(&api, state, ctx, "move_cursor", api_move_cursor);
	add_function(
		&api, state, ctx, "terminal_size", api_terminal_size);
	add_function(
		&api, state, ctx, "open_terminal", api_open_terminal);
	add_function(&api, state, ctx, "suspend", api_suspend);
	add_function(&api, state, ctx, "update_size", api_update_size);
	add_function(&api, state, ctx, "next_file", api_next_file);
	add_function(&api, state, ctx, "prev_file", api_prev_file);
	add_function(&api, state, ctx, "change_file", api_change_file);
	add_function(&api, state, ctx, "file_count", api_file_count);
	add_function(
		&api, state, ctx, "actual_file_index", api_actual_file_index);
	add_function(&api, state, ctx, "new_file", api_new_file);
	add_function(
		&api, state, ctx, "internal_file", api_internal_file);
	add_function(&api, state, ctx, "open_file", api_open_file);
	add_function(&api, state, ctx, "close_file", api_close_file);
	add_function(
		&api, state, ctx, "close_actual_file", api_close_actual_file);
	add_function(&api, state, ctx, "save_file", api_save_file);
	add_function(
		&api, state, ctx, "save_actual_file", api_save_actual_file);
	add_function(
		&api, state, ctx, "selection_start", api_selection_start);
	add_function(
		&api, state, ctx, "selection_clear", api_selection_clear);
	add_function(
		&api,
		state,
		ctx,
		"selection_complete",
		api_selection_complete);
	add_function(&api, state, ctx, "select_range", api_select_range);
	add_function(&api, state, ctx, "select_line", api_select_line);
	add_function(&api, state, ctx, "select_all", api_select_all);
	add_function(&api, state, ctx, "select_word", api_select_word);
	add_function(&api, state, ctx, "copy", api_copy);
	add_function(&api, state, ctx, "paste", api_paste);
	add_function(&api, state, ctx, "line_count", api_line_count);
	add_function(
		&api, state, ctx, "actual_line_count", api_actual_line_count);
	add_function(&api, state, ctx, "line", api_line);
	add_function(&api, state, ctx, "line_size", api_line_size);
	add_function(&api, state, ctx, "set_prompt", api_set_prompt);
	add_function(&api, state, ctx, "insert", api_insert);
	add_function(
		&api, state, ctx, "insert_newline", api_insert_newline);
	add_function(&api, state, ctx, "delete", api_delete);
	add_function(&api, state, ctx, "delete_left", api_delete_left);
	add_function(&api, state, ctx, "delete_right", api_delete_right);
	add_function(&api, state, ctx, "indent", api_indent);
	add_function(&api, state, ctx, "unindent", api_unindent);
	add_function(&api, state, ctx, "comment", api_comment);
	add_function(&api, state, ctx, "move_up", api_move_up);
	add_function(&api, state, ctx, "move_down", api_move_down);
	add_function(&api, state, ctx, "scroll", api_scroll);
	add_function(&api, state, ctx, "is_word_char", api_is_word_char);
	add_function(&api, state, ctx, "find", api_find);
	add_function(&api, state, ctx, "replace", api_replace);
	add_function(&api, state, ctx, "undo", api_undo);
	add_function(&api, state, ctx, "redo", api_redo);
	add_function(&api, state, ctx, "filename", api_filename);
	add_function(
		&api, state, ctx, "actual_filename", api_actual_filename);
	add_function(&api, state, ctx, "relative", api_relative);
	add_function(
		&api, state, ctx, "actual_relative", api_actual_relative);
	add_function(&api, state, ctx, "absolute", api_absolute);
	add_function(
		&api, state, ctx, "actual_absolute", api_actual_absolute);
	add_function(&api, state, ctx, "getcwd", api_getcwd);
	add_function(&api, state, ctx, "is_empty", api_is_empty);
	add_function(
		&api, state, ctx, "is_actual_empty", api_is_actual_empty);
	add_function(&api, state, ctx, "is_loaded", api_is_loaded);
	add_function(&api, state, ctx, "is_prototype", api_is_prototype);
	add_function(&api, state, ctx, "is_internal", api_is_internal);
	add_function(
		&api,
		state,
		ctx,
		"is_actual_internal",
		api_is_actual_internal);
	add_function(&api, state, ctx, "is_new", api_is_new);
	add_function(
		&api, state, ctx, "is_actual_new", api_is_actual_new);
	add_function(&api, state, ctx, "is_readonly", api_is_readonly);
	add_function(
		&api,
		state,
		ctx,
		"is_actual_readonly",
		api_is_actual_readonly);
	add_function(
		&api, state, ctx, "is_ext_modified", api_is_ext_modified);
	add_function(
		&api,
		state,
		ctx,
		"is_actual_ext_modified",
		api_is_actual_ext_modified);
	add_function(
		&api, state, ctx, "is_ext_deleted", api_is_ext_deleted);
	add_function(
		&api,
		state,
		ctx,
		"is_actual_ext_deleted",
		api_is_actual_ext_deleted);
	add_function(
		&api, state, ctx, "is_ext_movedfrom", api_is_ext_movedfrom);
	add_function(
		&api,
		state,
		ctx,
		"is_actual_ext_movedfrom",
		api_is_actual_ext_movedfrom);
	add_function(
		&api,
		state,
		ctx,
		"is_ext_attrib_changed",
		api_is_ext_attrib_changed);
	add_function(
		&api,
		state,
		ctx,
		"is_actual_ext_attrib_changed",
		api_is_actual_ext_attrib_changed);
	add_function(&api, state, ctx, "is_dirty", api_is_dirty);
	add_function(
		&api, state, ctx, "is_actual_dirty", api_is_actual_dirty);
	add_function(&api, state, ctx, "tab_size", api_tab_size);
	add_function(
		&api, state, ctx, "actual_tab_size", api_actual_tab_size);
	add_function(&api, state, ctx, "use_spaces", api_use_spaces);
	add_function(
		&api, state, ctx, "actual_use_spaces", api_actual_use_spaces);
	add_function(&api, state, ctx, "set_readonly", api_set_readonly);
	add_function(
		&api,
		state,
		ctx,
		"set_actual_readonly",
		api_set_actual_readonly);
	add_function(
		&api, state, ctx, "set_writeable", api_set_writeable);
	add_function(
		&api,
		state,
		ctx,
		"set_actual_writeable",
		api_set_actual_writeable);
	add_function(&api, state, ctx, "set_tab_size", api_set_tab_size);
	add_function(
		&api,
		state,
		ctx,
		"set_actual_tab_size",
		api_set_actual_tab_size);
	add_function(
		&api, state, ctx, "set_use_spaces", api_set_use_spaces);
	add_function(
		&api,
		state,
		ctx,
		"set_actual_use_spaces",
		api_set_actual_use_spaces);
	add_function(&api, state, ctx, "has_lexer", api_has_lexer);
	add_function(
		&api, state, ctx, "actual_has_lexer", api_actual_has_lexer);
	add_function(
		&api, state, ctx, "file_has_language", api_file_has_language);
	add_function(
		&api,
		state,
		ctx,
		"actual_has_language",
		api_actual_has_language);
	add_function(
		&api,
		state,
		ctx,
		"editor_has_language",
		api_editor_has_language);
	add_function(&api, state, ctx, "get_rules", api_get_rules);
	add_function(&api, state, ctx, "set_language", api_set_language);
	add_function(
		&api,
		state,
		ctx,
		"set_actual_language",
		api_set_actual_language);
	add_function(&api, state, ctx, "language", api_language);
	add_function(
		&api, state, ctx, "actual_language", api_actual_language);
	add_function(
		&api, state, ctx, "has_selection", api_has_selection);
	add_function(
		&api, state, ctx, "get_selection", api_get_selection);
	add_function(
		&api,
		state,
		ctx,
		"get_selection_limits",
		api_get_selection_limits);
	add_function(&api, state, ctx, "set_dirty", api_set_dirty);
	add_function(
		&api, state, ctx, "set_actual_dirty", api_set_actual_dirty);
	add_function(
		&api, state, ctx, "set_line_dirty", api_set_line_dirty);
	add_function(
		&api,
		state,
		ctx,
		"set_all_lines_dirty",
		api_set_all_lines_dirty);
	add_function(
		&api,
		state,
		ctx,
		"set_all_actual_lines_dirty",
		api_set_all_actual_lines_dirty);
	add_function(&api, state, ctx, "gutter_width", api_gutter_width);
	add_function(
		&api,
		state,
		ctx,
		"actual_gutter_width",
		api_actual_gutter_width);
	add_function(&api, state, ctx, "get_indent", api_get_indent);
	add_function(&api, state, ctx, "set_name", api_set_name);
	add_function(
		&api, state, ctx, "set_actual_name", api_set_actual_name);
	add_function(&api, state, ctx, "window", api_window);
	add_function(&api, state, ctx, "has_window", api_has_window);
	add_function(&api, state, ctx, "close_window", api_close_window);
	add_function(&api, state, ctx, "has_file", api_has_file);
	add_function(&api, state, ctx, "get_config", api_get_config);
	add_function(&api, state, ctx, "set_config", api_set_config);

	api.setglobal(state, "nyt");

	api.createtable(state, argc, 0);

	for (int i = 0; i < argc; i++) {
		api.pushstring(state, argv[i]);
		api.rawseti(state, -2, i + 1);
	}

	api.setglobal(state, "arg");

	int ret = source ? api.L_loadstring(state, source)
					 : api.L_loadfilex(state, path, NULL);

	if (ret == 0) {
		for (int i = 0; i < argc; i++) {
			api.pushstring(state, argv[i]);
		}

		ret = api.pcallk(state, argc, 0, 0, 0, NULL);
	}

	if (ret != 0) {
		const char* message = api.tolstring(state, -1, NULL);

		snprintf(
			error,
			error_size,
			"%s",
			(message) ? message : "Lua plugin failed");

		// Script failed after creating a window: close window to avoid a
		// dangling Lua callback.
		if (ctx->window_created && editor->has_window) {
			editor_close_window(editor);
		}
	}

	// If a Lua-created window is active, the editor owns it after the
	// script returns. Callback-backed windows keep the Lua state alive so the
	// selection callback can run; no-callback windows can outlive the runtime.
	if (ret == 0 && ctx->window_created && editor->has_window) {
		if (editor->window.on_select == lua_plugin_window_on_select) {
			LuaWindowState* ws = malloc(sizeof(*ws));
			if (!ws) {
				editor_close_window(editor);
				if (ctx->lua_callback_ref >= 0 && api.L_unref) {
					api.L_unref(
						state, -1001000, ctx->lua_callback_ref);
				}
				api.close(state);
				active_api = NULL;
				dlclose(api.library);
				free(ctx);
				snprintf(error, error_size, "out of memory");
				return -1;
			}
			memset(ws, 0, sizeof(*ws));
			ws->api = api;
			ws->state = state;
			ws->ctx = ctx;
			ws->ctx->api =
				&ws->api; // ctx->api must not point to run_impl stack
			ws->callback_ref = ctx->lua_callback_ref;
			editor->lua_window_state = ws;
			editor->lua_window_api = &ws->api;
			editor->lua_window_callback_ref = ws->callback_ref;
			active_api = NULL;
			return 0;
		}

		// No callback: release runtime now, keep window open. */
		if (ctx->lua_callback_ref >= 0 && api.L_unref) {
			api.L_unref(state, -1001000, ctx->lua_callback_ref);
		}
		api.close(state);
		active_api = NULL;
		dlclose(api.library);
		free(ctx);
		return 0;
	}

	// No active Lua window: release any callback ref and close runtime. */
	if (ctx->window_created && editor->has_window) {
		editor_close_window(editor);
	}
	if (ctx->lua_callback_ref >= 0 && api.L_unref) {
		api.L_unref(state, -1001000, ctx->lua_callback_ref);
	}
	api.close(state);
	active_api = NULL;
	dlclose(api.library);
	free(ctx);

	return (ret == 0) ? 0 : -1;
}


int lua_plugin_run(
	Editor* editor,
	const char* path,
	int argc,
	char** argv,
	char* error,
	size_t error_size)
{
	return lua_plugin_run_impl(
		editor, path, NULL, argc, argv, error, error_size);
}


int lua_plugin_run_string(
	Editor* editor,
	const char* source,
	int argc,
	char** argv,
	char* error,
	size_t error_size)
{
	return lua_plugin_run_impl(
		editor, NULL, source, argc, argv, error, error_size);
}
