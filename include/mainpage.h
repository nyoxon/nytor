/// \mainpage Nytor implementation
///
/// # Introduction
///
/// `nytor` is a TUI text editor implemented in a amateur and recreational way using the C programming language. The goal is to be fast, minimal and somehow modular and being used primarily for programming.
///
/// Its main features are language plugins (for language rules and syntax highlighting) and interacting with the editor and its files via a prompt command, keybinds and Lua scripts.
///
/// Even though `nytor` is a TUI editor, it does not intend to be like
/// `vim` or `helix` (because they are crap), but moving closer to editors like `sublime` and `emacs`, while still retaining something original.
///
///
/// ### Documentations details
///
/// #### Programming style
///
/// ##### Typedef, methods and mutability
///
/// Even though the editor is written in C, the programming style is close to object-oriented and ADTs. Structs are defined using `typedef` and named in PascalCase, while public functions that handle these types have signatures, in snake_case: `cool_struct_something` for a type called CoolStruct:
///
/// ```
/// file: cool_struct.h
///
/// typedef struct { ... } CoolStruct;
///
/// int cool_struct_new(CoolStruct* cs, ...);
/// void cool_struct_destroy(CoolStruct* cs, ...);
///
/// size_t cool_struct_get_some_value(const CoolStruct* cs, ...);
/// ```
/// Yes, I place the asterisk closer to the type than to the value, because I find that, in most cases, it makes more sense.
///
///
/// Inspired by Rust, I like to explicitly use the `const` keyword to indicate the mutability of certain values, even though this is not mandatory. In fact, there are generally two implementations for an operation that returns a pointer to something within the type:
///
/// ```
/// void* vector_get(Vector* v, size_t index);
/// const void* vector_get_const(const Vector* v, size_t index);
/// ```
///
/// ##### Indentation and formatting
///
/// I like the code I write to appear vertically and visually
/// clean. I don't like lines that extend beyond the horizontal
/// width of the terminal and, when that happens, the line
/// in question will be splited in the most brutal way possible.
///
/// Here is a sample of code that illustrates this
///
/// ```
/// 		// char
/// 		if (line[i] == U'\'') {
/// 			tokens[ntokens++] = (struct token) {
/// 				HL_PUNCTUATION,
/// 				i,
/// 				i + 1
/// 			};
///
/// 			state_has_changed = 1;
///
/// 			i++;
///
/// 			handle_multiline_lexer_state(
/// 				c,
/// 				line,
/// 				len,
/// 				&i,
/// 				tokens,
/// 				&ntokens,
/// 				max_tokens,
/// 				HL_CHAR,
/// 				state_out
/// 			);
///
/// 			first_token = 0;
/// 			continue;
/// 		}
/// ```
/// In general, prototypes, calls, struct inits
/// and comparison expressions are splited based on
/// the position of the comma.
///
/// It would be tedious to list all the cases and rules that
/// I follow, but the most important rule is:
/// the code must be vertical and clean, don't be afraid
/// to use newlines.
///
/// #### Documentation style
///
/// I usually don’t document my code—partly out of laziness—but I do appreciate good documentation. That said, this documentation was put together in a lazy way (just for fun) and probably isn’t very good.
///
/// I like to document a function in the following way:
///
/// - In the prototype: say what it does, when it does it, perhaps why it fails and if it allocates memory
/// - In the implementation: to say something more regarding that specific implementation
///
/// I prefer to document a struct in the following way:
///
/// - What it is used for, its useful lifespan, and who is responsible for allocating and releasing the memory inside it
///
/// Obviously, not every function and struct follows these rules, as I sometimes forget about them.
///
/// Generally, though not always, the best information regarding structs or functions in a specific file can be found in the documentation for the file itself, rather than in the documentation for the struct or function. An example of this is in editor_file.h
