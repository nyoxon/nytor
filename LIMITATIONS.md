## Introduction

Here, a limitation is considered more a matter of implementation than a feature. A limitation refers to something that a subsystem—specifically its implementation or contract—either fails to do or chooses not to do, likely in the interest of maintaining simplicity.  

For example: "is the lack of integration with LSP servers a limitation of the editor?" "is the absence of window multiplexing a limitation of the editor?" I answer these questions with a simple `no`.

However, "is it a limitation for the editor to rely on the terminal for text shaping?" or "is it a limitation for the editor to use 4 bytes per character?"—in these cases, it is indeed a limitation.


## Known limitations

- The editor represents characters using a fixed 4 bytes and stores them in arrays. This approach is straightforward, as it ensures simplicity and O(1) random access, but it uses more memory than it should to simply represent a file itself.
- Currently, the memory overhead when handling large files—especially those with many lines—can be enormous in certain cases.
- The editor simply won't open if it encounters invalid UTF-8. The editor assumes that it is dealing with regular files
- The implementation of Vector—the editor's most important type—is so simple that it easily leads to memory errors. The API is documented in a way that attempts to prevent errors from occurring, but anything can happen in C—especially when you don't know what you're doing (like me).

- \r\n is normalized to \n
- The autocomplete algorithm has complexity O(size of file)

- Unicode grapheme-cluster segmentation follows UAX #29 (Unicode 17.0.0), but the editor does not normalize text and does not perform shaping, font fallback or terminal-width discovery. Whether combining marks, emoji ZWJ sequences and other clusters are drawn as a single glyph depends on the terminal and font in use. Cursor movement, editing and scrolling remain consistent per cluster even when the terminal renders a cluster imperfectly.
- Terminal cell width for wide/emoji/ambiguous characters is a heuristic (`wcwidth` from the active locale plus a conservative emoji adjustment). UAX #29 does not define terminal width, so column alignment can differ from what a given terminal/font actually draws, especially with ambiguous-width codepoints, emoji presentation variants and terminals with custom width rules.
- Visual results depend on the terminal setup. The editor expects a UTF-8 locale, VT/ANSI escape support, and a font with coverage/shaping for the characters being edited; see "Terminal requirements" in the README. Minimal terminals or fonts without combining-mark/emoji support may render clusters as separate glyphs, even though the editor treats them as one unit.
- The editor covers some key sequences for input, but it doesn't aim to handle all of them.
- The editor attempts to save a file atomically whenever possible, but there may be extremely rare cases where some information (primarily metadata) in a file could be lost. In such cases, the editor is not responsible for keeping a previous copy of the file or anything of the sort.
- It is not possible to read the entire prompt message if its length exceeds that of the prompt itself. For this reason, the editor aims to use reasonably short diagnostic messages, and users should try to avoid using filenames that are too long and a terminal size that is too small.
- Windows are relatively simple types that lack the metadata needed to facilitate their use in every possible scenario. A case in point is the "findall" command, which must track and utilize the starting position of each match found within the window's own content.
- The editor acknowledges that there is a possibility of a race condition occurring in main.c, but chooses simply not to care about it given that this, were it to happen, would likely not lead to serious consequences
- Regarding the file-watching subsystem, the editor is only concerned with notifying the user that something has occurred. Handling the changes is the user's responsibility, although the editor does exhibit specific behavior for permission changes, as it attempts to maintain consistency with the filesystem whenever possible.
- Indentation is handled in a peculiar way within the editor. Basically, if the file being edited uses tabs for indentation, it does not consider spaces as indentation, and vice versa.
- Undo/redo stacks are limited to 200 operations. When the limit is reached, the oldest operations are discarded.
- While autocomplete within the file itself attempts to suggest words found in that file, autocomplete within the prompt attempts to suggest internal commands, Lua scripts, or files from the filesystem.