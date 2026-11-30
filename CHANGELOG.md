This File should contain the changes made in the editor during the period between the release of the most recent version and a potential future version.

### version: 1.3.1



### DATE: dd/mm/yy

## 17/11/26

### BUGFIX: autocomplete
- Prompt suggestions now retain their completion type and prefix position,
  so selecting a command or path uses the correct insertion behavior.
- File and command prefix matching now compares Unicode code points, and
  directory detection falls back to `fstatat` when `dirent.d_type` is unknown.
- Word suggestions use a valid, deterministic sort order and search beyond
  the previous 128-candidate limit.
- Pressing Tab at the start of a word no longer opens suggestions for an
  empty prefix.
- File paths entered in the prompt now expand `~` and `~/path` to `$HOME`;
  path autocomplete uses the expanded directory while retaining the typed path.

### BUGFIX: window rendering
- Window dimensions and positions now reserve space for all four borders,
  preventing the frame from being drawn outside the terminal.
- Small terminals and empty window contents no longer cause invalid scroll
  arithmetic, cursor access, or non-terminating navigation loops.
- Wide characters are clipped at the window edges, and control characters
  are rendered as spaces to avoid sending them directly to the terminal.
- Resizing repositions centered windows and updates their scroll and cursor;
  the visible window cursor now controls terminal cursor visibility.

### BUGFIX: Bash, C, and Make lexers
- Token emission now respects the fixed token-buffer capacity, including inside
  strings and escape sequences; Bash also handles a final `$` in a string safely.
- Bash recognizes comments after shell control operators.
- C preprocessor highlighting now follows backslash-continued directives, and
  hexadecimal floating-point constants are tokenized as numbers.
- Make recipes, continued lines, and `define` bodies are no longer mistaken
  for targets; escaped `#` characters remain literal and continued comments
  stay comments.

### TESTS: editor coverage
- Added unit coverage for vectors, hash tables, Unicode strings and cursor
  coordinates, selections, history inversion, editor scrolling, and window
  sizing, resizing, cursor movement, and empty or tiny layouts.
- Added lexer contract checks for every lexer plugin, including token bounds
  and highlight values.
- Extended the pseudo-terminal editor flow to exercise undo/redo, save and
  editable/read-only `open` and `openr` commands.
- Added checks for prompt editing, config parsing and keybind validation,
  command errors, clipboard and stack behavior, terminal key and mouse parsing,
  autocomplete sorting and home-directory paths, plus window clipping and
  cursor visibility. Keyboard edits, undo/redo, mouse placement and selection,
  and the main editor's rendered text are covered as well.


28/11/26

### BUGFIX/CHANGE: window rendering

When moving the cursor while a window was being displayed,
the window's content would sometimes flicker.
I discovered that i can resolve this by preventing
the rest of the screen from rendering while a window
is active, however this has introduced a new issue regarding
the rendering of the last visible line on the screen (the last line
that doesn't have a number): if the prompt is not active,
the prompt_draw functil will clear that line and is the only,
along with render_utf which is the function that we would not
call if a window is active, that actually renders that line.
Therefore, it was necessary to create a new function,
"render_last_empty_line" that be called before drawing
the window. I am not yet aware of any other problems that this 
change might have created.

### BUGFIX: program crashing when calling `findall` with a pattern that hold only one match only when the program was compiled with optimization flags

Yes, this problem is extremely specific, and I discovered
it by chance.
The problem occurred because the `findall` block contained two
(yes, two) undefined behaviors, and we all know that compilers
don't forgive undefined behaviors when using opt flags.


### CHANGE: horizontal scroll with cursor_follow_scroll

There has always been an issue with horizontal scrolling when
cursor_follow_scroll = true: it wouldnt trigger when the
cursor was positioned over a tab. i'd always ignored it out
of sheers laziness but the day finally arrived to fix it.
Fixing this issue reminded me why some earlier versions of the
editor didnt have tabs: because working with tabs is horrible.
Fixing this problem might have created even more problems that i'm not aware

### ADDED: python lexer

### ADDED: args to lua scripts

Lua scripts now can receive arguments



## 29/11/26:

### ADDED: doxygen

Documentation with doxygen has started


### CHANGED: internal files

The conception of internal files inside the editor has
changed. Now, an internal file is a virtual file that
cannot be saved on disk.


### ADDED: `newi`

New command `newi` that creates an internal file


### CHANGED: `lua` cmd

Added the following features to `lua` cmd:

- The program will give preference to files that are
already open within the editor. If none are found,
it will perform the standard search

- Now it's possible to run a script of an opened file
that does not exist on disk. That means that is
possible to execute a script inside a internal file.
Just provide the filename of the file.

- The program will execute the first file it finds
with specified name



## 30/11

### ADDED: finished documentation of editor.* and editor_file.h