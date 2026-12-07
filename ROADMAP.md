# MAINTENANCE ROADMAP

This roadmap prioritizes reliability and maintenance costs, keeping `nytor`
small and well-suited for its current use. It does not assume any major expansion in scope.


## Implement a Unicode engine

**Priority: high high**

An 'engine' is overkill; we should only build what the editor actually needs.

We should review how Unicode is currently used within the editor and consider which other aspects of the Unicode standard are still needed. Furthermore, it will be necessary to revise the editor's rendering system.

Any new implementation must be built from scratch; we will not rely on external libraries. The implementation process must be closely monitored.

Since this will be a highly important mechanism, it would be a good idea for it to have its own dedicated files (e.g., unicode.h), and any other components that depend on it should include them.

In other words, we should implement it "without considering the existence of the editor"—while, obviously, still taking it into account (especially: we work with codepoints and a vector of them).

Regarding `u32string`, many aspects depend on the "API" it defines—most notably, random access. For this reason, there is simply no straightforward way to alter this structure efficiently (at least for now). We must, therefore, work with what we have—that is, by operating on code points.

There are currently three rendering engines in the editor: terminal, window, and prompt. Is it possible to use the same logic for all three? If so, we should do so.

Since Unicode is a subject I’m not well-versed in, I’d like the agent to guide me and help me understand the relevant aspects of the Unicode standard—that is, I don’t want it to just do everything on its own; rather, I’d like it to explain the reasoning behind each step, why certain things are done, why they’re important, and so on.

I believe that, after this, there won’t be any change to the editor of such great importance.


## Revise the configuration file parser and perhaps migrate to TOML

**Priority: high**

The main objective is to maintain consistency in how both the configuration file and the themes are read. The idea of ​​using TOML doesn't seem all that advantageous to me, but it would be interesting to use a well-known file format.


## Revise input handler

**Priority: medium**

`editor_handle_normal_input` is a monster, and the excessive use of `if` statements in that section is also an issue. It would be worth considering a better approach.


## Review the show_error use
**Priority: medium**

The functions in `action.c` already handle a great deal of logic. Is it really a good idea to pass a `show_error` callback? Perhaps it would be better to simply pass the `result` and let the caller handle the creation of the prompt.


## Standardize the use of result_ok

**Priority: medium**

Currently, some lower-level functions that receive a `result` may call `result_ok`. The issue is that certain higher-level functions, which depend on these lower-level ones, also perform the same action. While calling `result_ok` twice on the same `result` object is not currently problematic—given that the function sets `reason` to `NULL`—we should standardize the use of this function to prevent potential issues down the line.

A good solution would be to either force whoever creates the `result` object to call `result_ok` after initializing it, or to incorporate the logic of `result_ok` directly into the initialization function itself.


## Incremental decomposition of core modules

**Priority: medium**

`src/editor/core/cmd.c` and `editor_handle_normal_input` currently handle a wide range of responsibilities. Separate distinct areas—such as search, text operations, and command groups—whenever a functional change in these areas necessitates modifications to these files.


## Review of the includes

**Priority: medium**

find unused includes in source files and fix potential transitive includes.

## Review security and consistency in the Lua API

**Priority: low**

clearly define the contract regarding who is responsible for what, and analyze the API as a whole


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

## Should File handles tokens?

**Priority: low**

The main difference between `EditorFile` and `File` is that the former should encompass concerns beyond just the file itself. However, as it stands, `File` is aware of the existence of tokens. Should this really be the case? Shouldn't `EditorFile` be the one responsible for this?

## Doxygen mainpage

**Priority: low**

Document initial workflows and key implementation designs on the Doxygen main page in a simplified way.


## Benchmarks

**Priority: low**

Mainly memory benchmarks. 

I ran a few isolated tests using 10MB plain ASCII text files, and some interesting things happened. Since the editor uses a fixed 4 bytes per character, in theory, the process should have an RSS of around 40MB, however, here are some values ​​for 10MB files with varying numbers of lines:

- 1 line: 53556 KB
- 40 lines: 98904 KB
- 80 lines: 83880 KB
- 120 lines: 57928 KB
- 160 lines: 76288 KB
- 320 lines: 72476 KB
- one character per line: 740328 KB (brutal)

This clearly indicates that line overhead influences (just a little bit) the process's RAM usage. Just to give you an idea, Vim uses 43,000 KB: nytor uses nearly 17 times more memory (nano uses 495560 KB, this means that we are brothers).

The idea isn't to run these benchmarks in order to change Nytor's architecture, but rather just for a bit of fun and to make use of some mathematical models.

An interesting point: a 10MB file with one character per line contains 5,242,880 lines. According to GDB, `sizeof(Line)` is 112 bytes. Therefore, we have 5,242,880 * 112 / 1024^2 = 560MB just of line metadata.

This highlights something significant. I’ve been using types as "wrappers" for lower-level constructs, treating them almost like objects or classes, but I hadn’t realized this could carry such a high cost in memory (however, the gain in abstraction is a good and truly relevant thing). Perhaps it’s worth shifting this approach—that is, working directly with the underlying data itself in C - though I won’t apply that to this editor; it’s already been through enough.