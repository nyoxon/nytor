#include "test.h"

#include <dlfcn.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "plugins/plugin.h"

static int check_lexer(const char* path, const uint32_t* line, size_t len) {
	void* handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	CHECK(handle != NULL);
	plugin_init_t init;
	void* symbol = dlsym(handle, "plugin_init");
	memcpy(&init, &symbol, sizeof(init));
	CHECK(init != NULL);
	const struct language_plugin* plugin = init();
	CHECK(plugin && plugin->create_lexer);
	struct lexer* lexer = plugin->create_lexer();
	CHECK(lexer && lexer->tokenize_line);
	struct token tokens[256];
	enum lex_state state = LEX_STATE_NORMAL;
	size_t count = lexer->tokenize_line(lexer, line, len, tokens,
		ARRAY_SIZE(tokens), LEX_STATE_NORMAL, &state);
	CHECK(count <= ARRAY_SIZE(tokens));
	for (size_t i = 0; i < count; i++) {
		CHECK(tokens[i].begin <= tokens[i].end);
		CHECK(tokens[i].end <= len);
		CHECK(tokens[i].highlight > HL_NONE && tokens[i].highlight < HL_COUNT);
	}
	uint32_t dense_line[2048];
	for (size_t i = 0; i < ARRAY_SIZE(dense_line); i++) {
		dense_line[i] = (i & 1) ? U' ' : U'x';
	}
	count = lexer->tokenize_line(lexer, dense_line, ARRAY_SIZE(dense_line),
		tokens, ARRAY_SIZE(tokens), LEX_STATE_NORMAL, &state);
	CHECK(count <= ARRAY_SIZE(tokens));
	for (size_t i = 0; i < count; i++) {
		CHECK(tokens[i].begin <= tokens[i].end);
		CHECK(tokens[i].end <= ARRAY_SIZE(dense_line));
	}
	if (lexer->destroy) {
		lexer->destroy(lexer);
	} else {
		free(lexer);
	}
	dlclose(handle);
	return 0;
}

int test_lexers(void) {
	static const uint32_t bash[] = U"if true; then echo \"value\\n\" # comment";
	static const uint32_t c[] = U"#define VALUE 0x1.fp2\nint main(void) { return VALUE; }";
	static const uint32_t make[] = U"target: dep\n\tprintf \"a\\#b\" # recipe";
	CHECK(check_lexer("build/plugins/lexers/bash/bash_lexer.so", bash,
		sizeof(bash) / sizeof(*bash) - 1) == 0);
	CHECK(check_lexer("build/plugins/lexers/c/c_lexer.so", c,
		sizeof(c) / sizeof(*c) - 1) == 0);
	CHECK(check_lexer("build/plugins/lexers/make/make_lexer.so", make,
		sizeof(make) / sizeof(*make) - 1) == 0);
	static const uint32_t asm_line[] = U"mov eax, 42 ; comment";
	static const uint32_t gdscript[] = U"func ready():\n\tprint(\"hello\")";
	static const uint32_t lua[] = U"local value = 'hello' -- comment";
	static const uint32_t rust[] = U"fn main() { let value: i32 = 42; }";
	static const uint32_t python[] = U"def greet(name: str = 'world'):\n    print(f\"hello {name}\") # comment";
	CHECK(check_lexer("build/plugins/lexers/asm_x86/asm_x86_lexer.so",
		asm_line, sizeof(asm_line) / sizeof(*asm_line) - 1) == 0);
	CHECK(check_lexer("build/plugins/lexers/gdscript/gdscript_lexer.so",
		gdscript, sizeof(gdscript) / sizeof(*gdscript) - 1) == 0);
	CHECK(check_lexer("build/plugins/lexers/lua/lua_lexer.so", lua,
		sizeof(lua) / sizeof(*lua) - 1) == 0);
	CHECK(check_lexer("build/plugins/lexers/rust/rust_lexer.so", rust,
		sizeof(rust) / sizeof(*rust) - 1) == 0);
	CHECK(check_lexer("build/plugins/lexers/python/python_lexer.so", python,
		sizeof(python) / sizeof(*python) - 1) == 0);
	return 0;
}
