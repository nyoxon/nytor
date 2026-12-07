## Introduction

Here, a limitation is considered more a matter of implementation than a feature. A limitation refers to something that a subsystem—specifically its implementation or contract—either fails to do or chooses not to do, likely in the interest of maintaining simplicity.  

For example: "is the lack of integration with LSP servers a limitation of the editor?" "is the absence of window multiplexing a limitation of the editor?" I answer these questions with a simple `no`.

However, "is it a limitation for the editor to adopt a 'grapheme-lite' approach?" or "is it a limitation for the editor to use 4 bytes per character?"—in these cases, it is indeed a limitation.


## Known limitations

- The editor represents characters using a fixed 4 bytes and stores them in arrays. This approach is straightforward, as it ensures simplicity and O(1) random access, but it uses more memory than it should
- The editor simply won't open if it encounters invalid UTF-8. The editor assumes that it is dealing with regular files
- The implementation of Vector—the editor's most important type—is so simple that it easily leads to memory errors. The API is documented in a way that attempts to prevent errors from occurring, but anything can happen in C—especially when you don't know what you're doing (like me).

- \r\n is normalized to \n
- The autocomplete algorithm has complexity O(size of file)

- Grapheme-lite approach to Unicode clusters does not preserve the actual width of clusters on the screen, but it attempts to keep the rest of the rendering and cursor movement consistent, without corrupting the file content. Furthermore, this approach is a heuristic, not a complete implementation of the Unicode standard. It is recommended that the user not attempt to use this editor to edit files that contain clusters. 
- The editor covers some key sequences for input, but it doesn't aim to handle all of them.
- The editor attempts to save a file atomically whenever possible, but there may be extremely rare cases where some information (primarily metadata) in a file could be lost. In such cases, the editor is not responsible for keeping a previous copy of the file or anything of the sort.
- It is not possible to read the entire prompt message if its length exceeds that of the prompt itself. For this reason, the editor aims to use reasonably short diagnostic messages, and users should try to avoid using filenames that are too long and a terminal size that is too small.
- Windows are relatively simple types that lack the metadata needed to facilitate their use in every possible scenario. A case in point is the "findall" command, which must track and utilize the starting position of each match found within the window's own content.
- The editor acknowledges that there is a possibility of a race condition occurring in main.c, but chooses simply not to care about it given that this, were it to happen, would likely not lead to serious consequences
- Regarding the file-watching subsystem, the editor is only concerned with notifying the user that something has occurred. Handling the changes is the user's responsibility, although the editor does exhibit specific behavior for permission changes, as it attempts to maintain consistency with the filesystem whenever possible.
- Indentation is handled in a peculiar way within the editor. Basically, if the file being edited uses tabs for indentation, it does not consider spaces as indentation, and vice versa.
- Undo/redo stacks are limited to 200 operations. When the limit is reached, the oldest operations are discarded.