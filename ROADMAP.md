# MAINTENANCE ROADMAP

This roadmap prioritizes reliability and maintenance costs, keeping `nytor`
small and well-suited for its current use. It does not assume any major expansion in scope.

## Documentation update

**Priority: low**

Significantly improve the documentation across various sections of the editor, such as for critical functions within the core codebase, the Lua API, etc.


## Protecting files when saving

**Priority: high**

`file_save()` truncates the destination before completing the write operation. A write failure
could leave behind a partial file. Evaluate and implement writing to a temporary file
within the same directory, followed by an atomic replacement.


## Terminal input robustness

**Priority: medium**

Strengthen the parser to handle invalid or incomplete UTF-8, as well as unknown or interrupted CSI/escape sequences; also, add support for reading new key bindings such as PAGEUP, HOME, etc. Ensure that the input reading mechanism remains compatible with various terminals and FreeBSD.

## Autocomplete performance in large files

**Priority: low**

The word autocomplete feature scans the file's content when invoked.
First, measure the cost using representative files; then, if the measurements
justify it, maintain an up-to-date index of words as lines are modified.

## Incremental decomposition of core modules

**Priority: low; to be addressed alongside functional changes**

`src/editor/core/action.c` and `src/editor/core/cmd.c` currently handle a wide range of responsibilities. Separate distinct areas—such as search, text operations, and command groups—whenever a functional change in these areas necessitates modifications to these files.

## Potential future items

- Improved support for composite Unicode characters and emoji clusters.
- Regular expression-based search, should there be sufficient demand.
- Features such as compiler integration or hexadecimal viewing—to be considered only after verifying that they align with the editor’s minimalist design goal.

## Out of scope for this roadmap

There are no plans to reintroduce tries for autocomplete (don't even remind me). They are not part of the current implementation and are not required for the proposed improvements.