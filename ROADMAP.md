# MAINTENANCE ROADMAP

This roadmap prioritizes reliability and maintenance costs, keeping `nytor`
small and well-suited for its current use. It does not assume any major expansion in scope.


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