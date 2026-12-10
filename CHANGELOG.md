This File should contain the changes made in the editor during the period between the release of the most recent version and a potential future version.

### version: 1.3.1

## 2026 (unreleased)

### BUGFIX/CHANGE: Lua API consistency
- `line_count()` now returns `-1` for invalid/prototype file indexes (instead of `false`).
- `close_file()` and `close_current_file()` now return `-1` when the editor refuses to close the file (e.g. unsaved changes without force).
- `change_file()` now reports failure (`-1`) instead of always returning success.
- `set_name()` refreshes the prompt after a successful rename.
- `set_tab_size()` and `set_use_spaces()` now return an integer result (`0`/new value on success, `-1` on invalid input).
- `set_readonly()` and `insert()` now consistently return integer results.
- `get_selection()` no longer leaks its temporary clipboard on copy failure.

### ADDED: Lua script keybinds
- Added `[scripts]` config section to bind keys to Lua plugins: `script_name = "ctrl+alt+x"`.
- Script keybinds are resolved by plugin name (same lookup as `:lua`) and run synchronously; errors are shown in the status bar.
- Config load now rejects script keybind conflicts with editor actions or other script bindings.
- v1 limitation: no script arguments in keybind bindings.
- Documented Lua scripts and the `nyt.*` API in `manual/nyt.1`.
- Added runtime-guarded Lua API tests (`tests/test_lua_api.c`).
- Fixed Lua-created no-callback windows to remain open after script execution while releasing the Lua runtime.
- Lua runtime errors now show a sanitized one-line summary in the status bar; long/multiline errors also open a read-only `*lua-error*` internal buffer with the full message.

### CHANGED: internal maintenance milestones
- Unified config/theme parsing paths in `config_load()`/theme loading (shared key-value parsing and quoted-value handling).
- Moved tokenization lifecycle ownership to `EditorFile` helpers; render/search/cmd now use `EditorFile` token APIs.
- Removed a few unused includes in touched render/prompt modules.

### ADDED: benchmark harness and memory results (Rounds 1–2)
- Added `scripts/bench_memory.py`, a dependency-free PTY harness that samples
  `VmRSS`/`VmHWM`, measures startup/shutdown, and writes CSV/summary output.
- Added `scripts/bench_round2.py`, which varies file size and line length to
  identify `Mem = a + b·S + c·N` separately and reports a heap-only fit.
- Added `BENCHMARKS.md` documenting the Round 1 line-count matrix and the
  Round 2 size × line-length matrix, including the allocator boundary found at
  128 KiB line buffers.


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


## 28/11/26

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


## 02/12


### CHANGE: filename, relative and absolute

`File` now have a filename, and a relative and absolute pathnames. This
was necessary because the older pathname could be relative or absolute, which might lead to inconsistences when checking whether a file is already open

### CHANGE: actions API

The function signatures in action.h have changed


### BUGFIX: editor_close_file

The logic within the close functions did not respect prototypes


### BUGFIX/CHANGE: readonly change

Now the file's readonly status can change in response to an asynchronous event



## 03/12

### BUGFIX/CHANGE: editor_operation_*

The selection update for some editor_operation_* functions was inconsistent. Now the selection is not updated anymore, but recreated

### BUGFIX: empty lines during retokenization

- Empty lines appear again :D . This time, the issue occured when unindenting a selection that contained an empty line. Upon encountering an empty line, file_unindent_a_line would return immediately without making the line as dirty, if this empty line were not the last one
in the selection, the lines following it would not have their tokens updated.

- line_tokenize now discards tokens when an empty line is encountered


### BUGFIX: pty create by `terminal`

The terminal created by the command now behaves like a real terminal. The old one wasn't created taking important things into consideration or performing proper checks throughout its lifespan.


## 04/12

### BUGFIX: Vector slice and remove

- Corrected the behavior of `vector_slice` for empty ranges and copied elements.
- Corrected `vector_remove` so removing an element preserves the remaining
  elements and transfers or destroys the removed value according to `out`.

### BUGFIX: allocation and external command failures

- Clipboard reads now preserve the original buffer when `realloc` fails and
  return an empty string when reading cannot allocate a buffer.
- Config plugin values use a checked allocation instead of copying into a
  fixed-size buffer.
- Unicode string allocation failures are handled, and invalid UTF-8 no longer
  leaks a partially built string.
- External command execution now handles `popen` failure without passing a null
  stream to `fgets` or `pclose`.
- Initialized cursor movement values used by comment and delimiter handling.

### ADDED: static analysis targets

Added Makefile targets for GCC `-fanalyzer`, Clang `scan-build`, and Cppcheck.

### CHANGE: remove unused linewise metadata

Removed `linewise` from `Selection` and `Clipboard`; the editor did not set
linewise selections or use clipboard linewise metadata when pasting.

### DOCS: Vector copy and pointer behavior

Documented that `vector_push` copies element bytes only: pointers inside an
element remain aliases, and a source pointer into the vector can be invalidated
if the push reallocates it.


## 05/12

### BUGFIX: safe file saving

`file_save` no longer truncates the destination before the new contents are
complete. It writes the file to a temporary in the same directory, syncs it,
and atomically renames it over the destination, so a conversion, write, fsync
or close failure leaves the original file intact.

- Existing permissions and ownership are preserved (ownership best-effort);
  new files keep the mode `open(..., 0644)` would produce under the current
  umask.
- Extended attributes are copied to the temporary best-effort, without ever
  failing the save. On Linux this includes POSIX ACLs and security labels that
  are stored as xattrs. On FreeBSD, user and system extended attributes are
  copied, but POSIX ACLs are not, since they are not exposed as extended
  attributes there. The FreeBSD `USER` namespace copy is covered by a test and
  was validated on FreeBSD 15.1; the `SYSTEM` namespace is copied best-effort
  but was not exercised. Other platforms do not copy extended attributes.
- Non-regular targets (devices, FIFOs), permission failures while creating or
  renaming the temporary, filesystems that reject permission changes, and a
  target too long for the temporary name fall back to the legacy in-place
  write. Filesystems that do not support `fsync` skip it instead of failing
  the save.
- The temporary is removed on every failure path, so an aborted save leaves no
  `.nytor-` files behind.
- Hard links are intentionally broken by the atomic rename.
- Atomic saving requires write permission on the parent directory; the
  fallback covers the cases where it is missing.

### BUGFIX: self-triggered moved-into events

The editor watches its files and the atomic save produces a moved-into
notification for the destination. `handle_file_moved_into` now compares the
current metadata with the metadata stored after the save, so the editor no
longer reports its own save as an external modification.

On FreeBSD, the file-level kqueue watcher is rebound to the new inode after a
successful save, keeping permission-change notifications working. This was
validated on FreeBSD 15.1 by a dedicated test that checks the rebound watcher
still receives `NOTE_ATTRIB` after the rename.

### TESTS: file saving

Added coverage for permission preservation, extended-attribute preservation,
new-file mode under umask, saving through symlinks, hard-link behavior, a write
failure that must leave the original file intact without temporary leftovers,
directory targets, the read-only-directory fallback, a target longer than the
temporary-name budget, and the self-save moved-into detection. On FreeBSD, a
dedicated test verifies that the kqueue file watcher is rebound after the
rename and still reports permission changes.

### BUGFIX: zero-length line-edit buffers

The line editing helpers `file_merge_lines`, `file_indent_a_line`,
`file_unindent_a_line`, `delete_within_line`, `delete_multiline` and
`file_copy_selection` now allocate only when the resulting text is non-empty
and pass a null pointer to `u32string_replace_text_raw` only for an empty
result. This makes the zero-length invariant explicit and clears the GCC
analyzer warnings about zero-sized allocations and null arguments.

`file_unindent_a_line` and `delete_within_line` now also validate the allocation
size with `checked_u32_allocation_size`, matching the other line operations, so
an overflowing size is rejected instead of wrapping.

Added regression coverage for unindenting and indenting a line to empty,
merging empty lines, deleting all characters of a line, joining empty lines,
and copying an empty selection.

### BUGFIX: static analyzer findings in `file.c`

`read_file` now guards the final `realloc` with a `codepoint_count > 0` check.
Empty files already return before allocating, but `realloc(ptr, 0)` may free the
original block and return `NULL`; the explicit guard documents the invariant
and prevents a future empty path from leaving a dangling pointer.

Two dead stores in `file_save_atomic` were removed: the unused initial value of
`operation` and the `temp_ready = 0` assignment on the successful return path.
The temporary file is still unlinked on every failure path.

With these changes `gcc -fanalyzer` and `scan-build` report no findings in
`src/file/file.c`. The zero-length edits and empty-file path are covered by the
test suite on Linux and FreeBSD, including sanitizer builds.

### BUGFIX: newline insertion bounds

`file_insert_newline` now validates its arguments before calculating
`line_size - pos.x`. A line index outside the file, a column past the end of the
line, or a null `file` returns an error instead of reading an invalid line or
underflowing the tail size. The head and tail allocation sizes are checked for
overflow, and the contract is documented in `include/file/file.h`.

Added `test_file_newline_bounds`, covering an out-of-range line, an
out-of-range column, a null file, and valid insertion at the end of a line.


### CHANGE: action modules
- Split editor actions into terminal, file, selection, editing, search, and
  operation modules under `src/editor/core/action/`; private helpers remain
  local to their implementation modules.

### CHANGE: sanitizer test environment
- The `test-sanitize` target now removes `LD_PRELOAD` only while running the
  sanitizer test binary, avoiding conflicts with preloaded libraries.



## 06/12


### BUGFIX: comment operation bounds

`file_comment_line` and `file_comment_selection` now validate their inputs before
mutating lines. Both reject invalid line ranges, and selection comments ignore
empty lines when deciding whether the selection is already commented. Uncomment
uses the found marker index as the exclusive range end (`index + marker [+ space]`)
instead of the marker length, and it no longer reads past a line when the marker
is missing.

`file_init`/`file_free` now reset the full `File` state (names, dirty flags, tab
settings and line vector) to avoid stale metadata after reuse or free.

Added `test_file_comment_operations` covering out-of-range comment requests,
selection comment/uncomment, empty lines inside a selection, invalid selection
bounds, and null inputs.

### BUGFIX: terminal parser robustness

`parser_read_key` now validates UTF-8 continuation bytes, rejects overlong
encodings and UTF-16 surrogates, and returns `U+FFFD` for invalid or truncated
multibyte input. Invalid continuation bytes are pushed back so the next input is
not lost. ESC/CSI/SS3 parsing uses a short timeout for continuation bytes, so a
bare `Esc` or an interrupted sequence no longer blocks the editor; incomplete
`ESC [` / `ESC O` prefixes fall back to `Alt+[` / `Alt+O`. The main loop drains
pending parser bytes before blocking in `poll()`.

CSI parsing consumes unknown sequences to their final byte and recognizes common
navigation keys (Home/End/Delete/PageUp/PageDown/Insert), including SS3,
modifier and Shift+Tab (`ESC[Z`) forms. Keyboard handling maps these keys to
existing cursor/scroll/edit actions, and the config parser accepts `home`,
`end`, `delete`, `pageup`, `pagedown`, and `insert` key names.

SGR mouse parsing now accepts only complete `ESC[<button;x;yM/m` events and
ignores malformed/truncated mouse sequences instead of emitting partial events.
Mouse mode no longer enables motion reporting (`1002`), matching the current
click/scroll handling.

Added parser regressions for invalid/truncated UTF-8, navigation keys, unknown
CSI sequences, bare `Esc`, modified special keys, and malformed mouse input.

### BUGFIX: config keybind parsing

`parse_keybind` now rejects malformed keybind tokens before copying them,
avoiding a size underflow that could produce an invalid string copy. This latent
issue was exposed by the new key name parsing and is covered by existing config
validation tests.

### BUGFIX: UTF-8 rendering and horizontal clipping

Editor text rendering now preserves screen-column alignment when a tab, wide
character, or non-printable control crosses the left or right horizontal scroll
edge. Partially visible cells are padded instead of skipping the glyph entirely,
so the remaining line content stays aligned with cursor/scroll columns.

Non-printable control bytes are rendered explicitly as two lowercase hex digits
(using the low byte) and only when fully visible; partially visible control
cells are padded. Prompt/status rendering uses the same display-width logic for
horizontal scrolling, avoiding codepoint-index slicing that could misalign
UTF-8/wide characters.

Added a render regression covering left-edge clipping for tabs and wide
characters.

### BUGFIX: UTF-8 grapheme-lite cursor/render consistency

Introduced a small grapheme-lite heuristic (no external Unicode library) to keep
cursor movement, screen-column calculation, and rendering aligned for common
multi-codepoint sequences. Continuation codepoints (combining marks, variation
selectors, ZWJ/ZWNJ, skin tone modifiers, keycap combining) are treated as part
of the previous cluster.

Editor/prompt/window rendering now iterates grapheme clusters: all cluster
codepoints are emitted, but screen width advances once per cluster. Left/right
cursor movement and backspace now operate on cluster boundaries. `file_to_screen_x`
and `screen_to_file_x` use the same cluster width rules.

As a conservative terminal-compatibility heuristic, clusters containing `U+FE0F`
or `U+200D` are given minimum width 2 to reduce layout drift (e.g. `☺️` in
`test_files/emojis.txt`).

The Unicode logic was moved into a dedicated module (`include/util/unicode.h`,
`src/util/unicode.c`) so cursor/render/prompt/window share one place for
codepoint classification and grapheme-lite boundaries/width. The heuristic now
also treats a Regional Indicator pair as one cluster and, after ZWJ, consumes
the next non-continuation codepoint to keep common ZWJ sequences together.
Tests cover VS16, combining marks, a simple ZWJ sequence, and an RI pair.

Follow-up consistency fixes: cursor clamping now snaps to grapheme-cluster
boundaries (prevents landing inside a cluster after input/resize paths),
horizontal scroll uses cluster width (not single-codepoint width), and
delete-to-end-of-line operations snap to a cluster boundary before deleting.
`file_tabs_to_spaces()` also advances by grapheme clusters when measuring
non-tab width.

Rendering paths (editor, prompt, window) now consume cluster metrics through the
same Unicode engine API (`unicode_cluster_at` + `unicode_cluster_view`) for
cluster iteration and horizontal clipping, keeping layout decisions in one place
while leaving style/gutter/border behavior local to each renderer.

Limitation: at this stage segmentation was not full UAX #29 and emoji width still
depended on terminal/libc behavior; complex sequences could still differ visually.
This was later superseded by the UAX #29 grapheme cluster boundary work below.

## 07/12/26

### UNICODE: UAX #29 grapheme cluster boundaries (GB)
- Added pinned Unicode 17.0.0 UCD source files in `unicode17/` (GraphemeBreakProperty,
  emoji-data Extended_Pictographic, DerivedCoreProperties Indic_Conjunct_Break,
  GraphemeBreakTest, ReadMe, license) with provenance notes (`unicode17/README.md`).
- Added `scripts/gen_unicode_gb.py` to generate compact compile-time GB property
  tables from those files (no runtime `.txt` parsing, no external Unicode library).
- Generated `src/util/unicode_gb_data.h` (GCB/Extended_Pictographic/InCB ranges)
  and switched `src/util/unicode.c` grapheme segmentation to UAX #29 GB rules
  (GB3-GB999, including Hangul, GB9a/b/c, GB11 ExtPict+ZWJ, and RI parity),
  keeping the existing Unicode/cursor API stable.
- Added `tests/test_unicode_gb.c` conformance coverage generated from
  `unicode17/GraphemeBreakTest.txt` (766 cases).
- Added `make unicode-data` / `make unicode-test-data` to regenerate the
  compact GB tables and the checked-in `GraphemeBreakTest` C test from
  `unicode17/` (and reapply `clang-format` when available).
- Documented terminal requirements for Unicode rendering (UTF-8 locale, VT/ANSI,
  mouse extensions, shaping/font coverage and wide-character width) in the
  README, and updated `LIMITATIONS.md` to distinguish UAX #29 segmentation from
  terminal-dependent shaping and width.


### CHANGED: manual revision

The manual format and content was revised

### ADDED: New Lua API functions

- set_indent(indent: integer, index: integer)
- get_indent(line: integer)
- set_name(name: string, index: integer)

### CHANGED: indentation

- The editor now treats both spaces and tabs as indentation at the beginning of a line.
- `tab_size` continues to indicate the number of spaces equivalent to a `\t` character.
- Regarding `set_indent` functions, the behavior is ambiguous if the desired indentation is not a multiple of `tab_size` and `use_spaces` is set to 0; in this case, the default behavior is to add the maximum possible number of tabs and then fill the remainder with spaces.

### CHANGED/FIXED: Lua plugin API

- Fixed Lua `line_count()` to return the real line count for normal files (and
  a clear invalid/prototype error) instead of a boolean.
- Fixed Lua `set_line_dirty(line)` to target the current file's line (1-based),
  mark file/line dirty, and return an error for out-of-range lines.
- Fixed `close_file()` / `close_current_file()` to return an explicit error when
  the close is not performed (e.g. dirty non-forced close), instead of reporting
  success.
- `set_name()` now refreshes the prompt after a successful rename.
- `set_use_spaces()` now toggles the actual file setting and returns a result.
- `window("center", content, callback)` (ROADMAP) creates a centered window from
  Lua; callback receives `(index, line)` and can return `0` keep open / `1`
  close / `2` quit. Window creation fails if a window is already active, and the
  Lua runtime is kept alive only while a Lua-owned window callback is active.
- Added small Lua helpers: `has_window()` and `close_window()`.


## 08/10/26

Benchmarks and mathematical models were used to confirm the fact that the editor loves to consume memory.

Basically, the resident memory size (RSS) of a process can be modeled—with a surprisingly high R²—using the following model:

mem = 2.8 MiB + 4.003 B/byte + 128.5 B/line

That is, it grows linearly with the file size (S) and the number of lines (N): mem = O(S + N).

The cost per line becomes highly significant in extreme cases. For example, the process needs 700 MiB to handle a 10 MiB file with 1 character per line. This cost is primarily due to the high overhead of the `Line` structure. In the previous example, around 500 MiB is used only for Line overhead (not counting the rest of the virtual memory that isn't being used).

The issue with trying to reduce Line's overhead—and it is possible to reduce it drastically—is the momentary loss of abstraction and the complexity of having to handle memory manually; however, this is something that could be considered further down the line.

## 09/10/26


### REVIEW: The Lua API has been reviewed, documented and extended

There were never any serious issues within the API—just some inconsistencies in names and signatures. Several functions, especially those that take the current file into account, have been added.

Various functions that can fail and that return something other than an integer now return (integer, value). This integer should indicate whether the operation was successful.

### BUGFIX: rendering

There were some serious issues with the editor's rendering. I gradually learned what some of them meant as they appeared and I seemingly fixed them.

The first problem was the lack of buffering during rendering: making many direct calls to `write` carries a significant cost.

The other problem was rendering parts of the editor that do not need to be rendered, which caused the parts that actually do need to be rendered to behave in an visually inappropriate way. This motivated the creation of a better mechanism for deciding when the renderer and its components should be rendered, as opposed to a simple `need_render` flag in the main loop.

There are a few other minor issues that don't warrant much comment.


### CHANGED: bash lexer

The Bash lexer I wrote was extremely limited, and it wasn't worth
fixing. Therefore, it has been rewritten and now correctly covers virtually all Bash feature in the best way it can.