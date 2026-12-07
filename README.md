# nytor

**A terminal-based text editor written in C designed for programming.**

![nytor demo](assets/showcase.png)

*IMAGE: nyt opened with an empty buffer, using the [cyberpunk](themes/cyberpunk) theme.*

`nytor` is a terminal-based text editor focused on being fast, lightweight, independent of third parties libs, 
minimal and somehow extensible, while providing a modern editing experience for
Linux and FreeBSD.

## Objective and purpose

The idea behind it was to create a terminal-based editor 
like vim or hex (which i don't like because they are horrible to use)
but one that includes some of extra features, such as those found in editors
like sublime text (which i don't like to getting pop-ups asking me to buy it); 
and above all, be an editor I would use on a daily basis.

`nytor` was developed primarily as a personal and recreational project from scratch (In fact, this README was created for recreational purposes.). It is not intended to serve anyone other than myself. The idea behind this repository is simply to avoid relying solely on internal storage to keep files related to the project.


## Why use nytor

Actually, there's no reason at all, given that any mainstream
editor does what `nytor` does, and likely does it better or
more efficiently.

See some [limitations](LIMITATIONS.md).

## Major features

### Syntax highlighting

Syntax highlighting is provided through plugins, allowing different languages to have their own syntax rules.

![Syntax highlighting](assets/syntax.png)

*IMAGE: example of highlighting in C.*

Currently supported:

* C
* Bash
* Python
* Make
* Lua
* Rust
* Assembly x86
* GDScript

There is a poorly documented API ([here](include/plugins/language_syntax.h))
that someone could use in order to create their own lexer. It is also possible to create custom color themes ([see some examples](themes/)).

If you install the program using `make install`, you must explicitly specify the language plugins you wish to use. Run:

```bash
nyt -c
```

to open the configuration file.

### Autocomplete

The editor provides word completion based on the contents of the current file.

The use of the autocomplete is optional and is disabled by default,
but you can enable it using the config file.

![Autocomplete](assets/autocomplete.png)

*IMAGE: autocomplete window appears upon pressing TAB when autocomplete is enabled in the configuration file.*

### Multiple files

Open and switch between multiple files without leaving the editor.

![Multiple files](assets/multiple_files.png)

*IMAGE: window showing all files opened by the editor, the result of the `files` command.*

### Unicode 17 support

The editor did not implement—nor did it make any effort to implement—the full Unicode standard and its functionalities. The only things that were implemented are those that the editor actually needed to maintain consistency in rendering and cursor movement. In any case, the editor merely sends the Unicode sequences; the terminal you are using is still responsible for rendering them correctly.

![unicode](assets/unicode.png)

*IMAGE: showing some non-ASCII Unicode characters.*

Open, using `nyt`, the [unicode](test_files/unicode) showcase file in order to see it.

### Prompt command

In order to extend some of the keybind functionalities, there is a prompt
where you can enter specific commands.

You can open it by pressing Ctrl + N. Try tipping the `help` command:

![help interface](assets/help_commands.png
)

*IMAGE: window containing all the editor's internal commands, the result of the `help` command.*

In addition, the prompt also features autocomplete:

![promptautocompt](assets/prompt.png
)

*IMAGE: autocomplete window showing file suggestions in ~/*

### Lua scripts

Programs written in Lua can be called directy from the editor.
There is no divine reason for using Lua (rather than, say, C,
which is already used for a large portion of the prompt commands
and lexer plugins); it's simply because i've never used two
languages in a single project and would like to give it
a try.

Naturally, there's an API of defined functions ([here](src/plugins/lua_plugin.c))
that a Lua script must use to communicate with the editor's
internal structures.

![lua](assets/lua.png
)

*IMAGE: example of a Lua script. It interacts with the editor using the `nyt` table.*


You don't need to have the Lua interpreter installed on your system to use the editor,
as it's loaded dynamically into the editor process's memory. In any case, use Lua 5.2 or newer.
See some examples of scripts [here](plugins).

### File-watching mechanism

The editor uses hidden tricks (inotify/kqueue) to observe whether a file currently being edited has, for example, been changed externally.

![inotify](assets/filewatching.png
)

*IMAGE: editor notifying the user that the file in question has been modified externally.*

## Build and installing

### Dependencies

In order to compile the project, you'll need a C compiler (preferably GCC) and `make` (specifically GNU's make)

On Debian-based systems:

```bash
apt install gcc make
```
On FreeBSD:
```bash
pkg install gcc gmake
```

#### Clipboard dependencies

In order to use your system's clipboard, you'll need one of these programs, depending on your graphical session:

- wl-clipboard (wayland)
- xclip		   (x11)
- xsel		   (x11)

None of this is really necessary, as the editor has an internal clipboard, but it's required if you want to copy text from within the editor directly to your system clipboard and vice versa.

### Building

Clone the repository and build:

```bash
git clone <repository>
cd nytor

make (or gmake)
```

Then run:

```bash
./nyt file.txt
```

or


```bash
./nyt -h
```

You can exit the program by pressing Ctrl + Q

### Installing

You can automatically install the program with a default
configuration, themes and plugins:

```bash
make
sudo make (or gmake) install
```

To use a different install prefix, clean and pass the same `PREFIX` to build
and install, for example `gmake clean`, `gmake PREFIX=/opt/nytor`, then
`gmake PREFIX=/opt/nytor install`.

If `PREFIX` is not provided during compilation, /usr/local/ will be used by default. The `PREFIX` will be used during compilation and its value will be "baked into" the programs executable; this means the program knows where to look at and you'll probably need to recompile the program if you wish to change the configuration directory.

### Uninstalling

In order to uninstall the program:

```bash
sudo make uninstall
```

## Usage

```bash
nyt [ARGS] [FILE...]
```

If no file is provided, the program starts with an empty buffer.

## Terminal requirements

`nytor` draws directly with ANSI escape sequences and leaves text shaping to
the terminal. For the intended behavior:

- **UTF-8 locale.** Set `LANG`/`LC_ALL` to a UTF-8 locale (for example
  `C.UTF-8` or `pt_BR.UTF-8`). The editor calls `setlocale(LC_ALL, "")`; without
  a UTF-8 locale, non-ASCII text and width calculations are unreliable.
- **ANSI/VT support.** Cursor addressing, line erase, colors, raw mode and
  signal handling are required. The editor uses 256 colors or truecolor when
  the terminal advertises them (`TERM` containing `256color`, or
  `COLORTERM=truecolor`/`24bit`), falling back to fewer colors otherwise.
- **Mouse reporting (optional).** Mouse selection requires the xterm mouse
  extensions (`?1000`/`?1006`, SGR format). They are enabled only when `TERM`
  looks compatible (`xterm`, `screen`, `tmux`, `rxvt`, `kitty`, `wezterm`,
  `alacritty`); otherwise the editor stays keyboard-only.
- **Unicode shaping and font coverage.** Combining marks, emoji ZWJ sequences,
  skin-tone modifiers and flags are treated as single grapheme clusters for
  cursor movement and editing, but the terminal and font decide how (or
  whether) they are composed on screen. Terminals/fonts with good Unicode and
  emoji support (for example kitty, foot or wezterm) render more sequences
  correctly than minimal terminals.
- **Consistent character width.** Wide/emoji/ambiguous characters rely on the
  locale's `wcwidth` plus a conservative emoji adjustment. Terminal-specific
  ambiguous-width overrides can misalign columns; avoid them when editing files
  with such characters, and use the same terminal/font for editing and viewing.
- **Reasonable terminal size.** Windows and prompt messages are clipped on very
  small terminals.

See also the Unicode and terminal-related entries in
[LIMITATIONS.md](LIMITATIONS.md).

## Documentation

Generate the documentation with:

```
make docs
```

Clean it using:

```
make clean-docs
```


## Default config file, themes and plugins

The `nytor` directory, which houses the config file, themes,
plugins, etc, must be located in one of these three directories
(in fact, the editor checks for the directory's existence in
precisely this order):

- $HOME/.config/
- PREFIX/share/ (default: /usr/local/)
- /usr/share/

## Manual

See how to use the editor, change settings, create themes and more on the man page:

```bash
man manual/nyt.1
```

or

```bash
man nyt
```


## Project status

Given the program's simple nature and my goal of creating an editor that is basic yet good enough for my daily use, the `nyt` is technically completely finished, meaning no major changes or features are likely to be added, but only improvements and improvements.

## Contributing

Contributions, bug reports and suggestions are welcome. For contributions guidelines, check the file [`contributing`](./CONTRIBUTING.md).

Before reporting a bug, check if it has already been discovered
in [`CHANGELOG.md`](./CHANGELOG.md).

## License

This project is licensed under the GNU General Public License v3.0.
See the [LICENSE](LICENSE) file for details.
