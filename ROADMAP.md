# MAINTENANCE ROADMAP

This roadmap prioritizes reliability and maintenance costs, keeping `nytor`
small and well-suited for its current use. It does not assume any major expansion in scope.


## Doxygen mainpage

**Priority: high**

Document initial workflows and key implementation designs on the Doxygen main page in a simplified way.

## Standardize the use of result_ok

**Priority: medium**

Currently, some lower-level functions that receive a `result` may call `result_ok`. The issue is that certain higher-level functions, which depend on these lower-level ones, also perform the same action. While calling `result_ok` twice on the same `result` object is not currently problematic—given that the function sets `reason` to `NULL`—we should standardize the use of this function to prevent potential issues down the line.

A good solution would be to either force whoever creates the `result` object to call `result_ok` after initializing it, or to incorporate the logic of `result_ok` directly into the initialization function itself.


## Terminal input robustness

**Priority: medium**

Strengthen the parser to handle invalid or incomplete UTF-8, as well as unknown or interrupted CSI/escape sequences; also, add support for reading new key bindings such as PAGEUP, HOME, etc. Ensure that the input reading mechanism remains compatible with various terminals and FreeBSD.


## Review the rendering of non-ASCII UTF-8

**Priority: medium**

Despite a significant effort during the early stages of the project's development, there are still some issues when rendering UTF-8 characters that are larger than 1 byte (i.e., beyond the ASCII range). The terminal's behavior becomes inconsistent in these cases, particularly when the cursor is positioned on or below the line where the character is located.
This issue could prompt a more in-depth analysis of how UTF is rendered in all parts that render UTF.


## Documentation update (in progress)

**Priority: low**

Significantly improve the documentation across various sections of the editor, such as for critical functions within the core codebase, the Lua API, etc.


## Deep review of Clang Static Analyzer reports (in progress)

**Priority: low; schedule as a dedicated review**

Review the execution paths reported by `scan-build` through `make analyze-clang`.
The analyzer reports can involve reasonably complex paths, so each finding needs
to be traced through the relevant callers and invariants before deciding whether
it is a real defect, a false positive, or a case that needs a test or clearer
guard. Prioritize potential memory-safety, uninitialized-value, and bounds issues.
Do not treat the analyzer's report count as a count of confirmed bugs.

## Incremental decomposition of core modules

**Priority: low; to be addressed alongside functional changes**

`src/editor/core/action.c` and `src/editor/core/cmd.c` currently handle a wide range of responsibilities. Separate distinct areas—such as search, text operations, and command groups—whenever a functional change in these areas necessitates modifications to these files.


## Allow associating Lua scripts with keybinds

**Priority: low**

It would be interesting to associate a keybind with the execution of a Lua script, though it’s not necessary.

Within the editor, a key is currently either a normal_key or a mouse.
I still don’t know how to keep the string containing the script name alive while the program is running. I’m not sure whether the editor itself should maintain a table that maps keybinds to scripts, or if these scripts should be stored within the structure of the key itself.
Both solutions are reasonable, given that the Editor and the configuration keybinds persist throughout the entire program's lifetime, and the latter do not change during execution.


## Find a way to allow Lua scripts to create windows

**Priority: low**

There are currently no Lua API functions that allow for this, as I
haven't found a good way to expose a window to Lua scripts, given that
creating such windows requires the existence of callback functions.

A possible signature:

```
window(position: tuple or constant WINDOW_CENTRALIZED etc, content: string, callback) -> integer
```

The returned value should indicate whether the window was created.
Beyond the flaw present in the standard window-creation process, a Lua script should not be able to create a window if an active window already exists. Furthermore, creating a window should be the very last action a script performs. I am not sure if it is possible to force a script to terminate should this occur; if it is not, then those who write such scripts should keep this rule in mind.

Furthermore, the API should decide who is responsible for the memory within the window. Since creating a window should be the very last thing the script does; we ough to find a way to make the editor itself
responsible for memory management.

## Revise the configuration file parser and perhaps migrate to TOML

**Priority: low**

The main objective is to maintain consistency in how both the configuration file and the themes are read. The idea of ​​using TOML doesn't seem all that advantageous to me, but it would be interesting to use a well-known file format.

## Should File handles tokens?

**Priority: low**

The main difference between `EditorFile` and `File` is that the former should encompass concerns beyond just the file itself. However, as it stands, `File` is aware of the existence of tokens. Should this really be the case? Shouldn't `EditorFile` be the one responsible for this?