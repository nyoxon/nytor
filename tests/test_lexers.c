#include "test.h"

#include <dlfcn.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "plugins/plugin.h"
#include "util/types/u32string.h"
#include "file/file.h"
#include "file/line.h"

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

	/* Bash lexer: specific multiline/stateful behavior (rewritten lexer). */
	{
		const struct language_plugin* plugin = NULL;
		void* handle = dlopen("build/plugins/lexers/bash/bash_lexer.so",
			RTLD_NOW | RTLD_LOCAL);
		CHECK(handle != NULL);
		plugin_init_t init;
		void* symbol = dlsym(handle, "plugin_init");
		memcpy(&init, &symbol, sizeof(init));
		CHECK(init != NULL);
		plugin = init();
		CHECK(plugin && plugin->create_lexer && plugin->rules);
		CHECK(plugin->rules->pair_count >= 5);

		struct lexer* lexer = plugin->create_lexer();
		CHECK(lexer && lexer->tokenize_line);
		struct token tokens[256];
		enum lex_state state = LEX_STATE_NORMAL;

		uint32_t line1[256];
		size_t n1 = 0;
		const char* s1 = "echo \"hello $name\" # c";
		for (size_t i = 0; s1[i]; i++) line1[n1++] = (unsigned char)s1[i];
		size_t c1 = lexer->tokenize_line(lexer, line1, n1, tokens,
			ARRAY_SIZE(tokens), LEX_STATE_NORMAL, &state);
		CHECK(c1 > 0);
		CHECK(state == LEX_STATE_NORMAL);
		CHECK(tokens[0].highlight == HL_LIB_FUNCTION || tokens[0].highlight == HL_POSIX);
		int saw_string = 0, saw_comment = 0, saw_constant = 0;
		for (size_t i = 0; i < c1; i++) {
			if (tokens[i].highlight == HL_STRING) saw_string = 1;
			if (tokens[i].highlight == HL_COMMENT) saw_comment = 1;
			if (tokens[i].highlight == HL_CONSTANT) saw_constant = 1;
		}
		CHECK(saw_string && saw_comment && saw_constant);

		/* heredoc start propagates state */
		uint32_t line2[64]; size_t n2 = 0;
		const char* s2 = "cat <<EOF";
		for (size_t i = 0; s2[i]; i++) line2[n2++] = (unsigned char)s2[i];
		lexer->tokenize_line(lexer, line2, n2, tokens, ARRAY_SIZE(tokens),
			LEX_STATE_NORMAL, &state);
		CHECK(state == LEX_STATE_BASH_HEREDOC);

		uint32_t line3[64]; size_t n3 = 0;
		const char* s3 = "hello $USER";
		for (size_t i = 0; s3[i]; i++) line3[n3++] = (unsigned char)s3[i];
		size_t c3 = lexer->tokenize_line(lexer, line3, n3, tokens,
			ARRAY_SIZE(tokens), state, &state);
		CHECK(c3 > 0);
		CHECK(state == LEX_STATE_BASH_HEREDOC);
		int heredoc_has_const = 0;
		for (size_t i = 0; i < c3; i++) {
			if (tokens[i].highlight == HL_CONSTANT) heredoc_has_const = 1;
		}
		CHECK(heredoc_has_const);

		uint32_t line4[8]; size_t n4 = 0;
		const char* s4 = "EOF";
		for (size_t i = 0; s4[i]; i++) line4[n4++] = (unsigned char)s4[i];
		lexer->tokenize_line(lexer, line4, n4, tokens, ARRAY_SIZE(tokens),
			state, &state);
		CHECK(state == LEX_STATE_NORMAL);

		/* quoted heredoc delimiter disables expansion */
		const char* s5 = "cat <<'EOF'";
		uint32_t line5[64]; size_t n5 = 0;
		for (size_t i = 0; s5[i]; i++) line5[n5++] = (unsigned char)s5[i];
		lexer->tokenize_line(lexer, line5, n5, tokens, ARRAY_SIZE(tokens),
			LEX_STATE_NORMAL, &state);
		CHECK(state == LEX_STATE_BASH_HEREDOC_NOEXPAND);
		const char* s6 = "$USER";
		uint32_t line6[64]; size_t n6 = 0;
		for (size_t i = 0; s6[i]; i++) line6[n6++] = (unsigned char)s6[i];
		size_t c6 = lexer->tokenize_line(lexer, line6, n6, tokens,
			ARRAY_SIZE(tokens), state, &state);
		CHECK(c6 == 1);
		CHECK(tokens[0].highlight == HL_STRING);
		const char* s7 = "EOF";
		uint32_t line7[8]; size_t n7 = 0;
		for (size_t i = 0; s7[i]; i++) line7[n7++] = (unsigned char)s7[i];
		lexer->tokenize_line(lexer, line7, n7, tokens, ARRAY_SIZE(tokens),
			state, &state);
		CHECK(state == LEX_STATE_NORMAL);

		/* multiline double quote */
		const char* s8 = "echo \"hello";
		uint32_t line8[64]; size_t n8 = 0;
		for (size_t i = 0; s8[i]; i++) line8[n8++] = (unsigned char)s8[i];
		lexer->tokenize_line(lexer, line8, n8, tokens, ARRAY_SIZE(tokens),
			LEX_STATE_NORMAL, &state);
		CHECK(state == LEX_STATE_BASH_DQUOTE);
		const char* s9 = "world\"";
		uint32_t line9[64]; size_t n9 = 0;
		for (size_t i = 0; s9[i]; i++) line9[n9++] = (unsigned char)s9[i];
		lexer->tokenize_line(lexer, line9, n9, tokens, ARRAY_SIZE(tokens),
			state, &state);
		CHECK(state == LEX_STATE_NORMAL);

		if (lexer->destroy) lexer->destroy(lexer); else free(lexer);
		dlclose(handle);
	}

	/* On-demand tokenization API (tokens no longer stored per Line). */
	{
		const struct language_plugin* plugin = NULL;
		void* handle = dlopen("build/plugins/lexers/bash/bash_lexer.so",
			RTLD_NOW | RTLD_LOCAL);
		CHECK(handle != NULL);
		plugin_init_t init;
		void* symbol = dlsym(handle, "plugin_init");
		memcpy(&init, &symbol, sizeof(init));
		CHECK(init != NULL);
		plugin = init();
		CHECK(plugin && plugin->create_lexer);
		struct lexer* lx = plugin->create_lexer();
		CHECK(lx && lx->tokenize_line);

		File f;
		file_init(&f);
		const char* lines[] = {
			"cat <<EOF",
			"hello $USER",
			"EOF",
			"echo ok",
			"cat <<'Q'",
			"$USER",
			"Q",
			"after"
		};
		for (size_t i = 0; i < sizeof(lines)/sizeof(lines[0]); i++) {
			Line l = line_new();
			u32string_appendu8(&l.text, lines[i]);
			file_push(&f, &l);
		}

		file_create_tokens(&f, lx);
		/* states should have propagated */
		CHECK(((Line*)vector_get(&f.lines,0))->state_out == LEX_STATE_BASH_HEREDOC);
		CHECK(((Line*)vector_get(&f.lines,1))->state_in == LEX_STATE_BASH_HEREDOC);
		CHECK(((Line*)vector_get(&f.lines,1))->state_out == LEX_STATE_BASH_HEREDOC);
		CHECK(((Line*)vector_get(&f.lines,2))->state_out == LEX_STATE_NORMAL);
		CHECK(((Line*)vector_get(&f.lines,4))->state_out == LEX_STATE_BASH_HEREDOC_NOEXPAND);
		CHECK(((Line*)vector_get(&f.lines,5))->state_in == LEX_STATE_BASH_HEREDOC_NOEXPAND);

		struct token tokens[64];
		size_t n = 0;

		/* random access inside heredoc (after reset): prepare_resume must recover delim */
		n = file_tokenize_line(&f, lx, 1, tokens, ARRAY_SIZE(tokens));
		CHECK(n > 0);
		int saw_const = 0;
		for (size_t i = 0; i < n; i++) {
			if (tokens[i].highlight == HL_CONSTANT) saw_const = 1;
		}
		CHECK(saw_const);

		/* random access inside quoted heredoc: no expansion */
		n = file_tokenize_line(&f, lx, 5, tokens, ARRAY_SIZE(tokens));
		CHECK(n == 1);
		CHECK(tokens[0].highlight == HL_STRING);

		/* normal line */
		n = file_tokenize_line(&f, lx, 3, tokens, ARRAY_SIZE(tokens));
		CHECK(n > 0);
		CHECK(tokens[0].highlight == HL_LIB_FUNCTION || tokens[0].highlight == HL_POSIX);

		/* sequential prepared range (render path) */
		file_prepare_tokenize_range(&f, lx, 1);
		n = file_tokenize_line_prepared(&f, lx, 1, tokens, ARRAY_SIZE(tokens));
		CHECK(n > 0);
		saw_const = 0;
		for (size_t i = 0; i < n; i++) if (tokens[i].highlight == HL_CONSTANT) saw_const = 1;
		CHECK(saw_const);
		n = file_tokenize_line_prepared(&f, lx, 2, tokens, ARRAY_SIZE(tokens));
		CHECK(n > 0);
		CHECK(tokens[0].highlight == HL_KEYWORD); /* heredoc end delimiter */

		/* editing marks dirty and recalc updates states */
		Line* l1 = file_get_line(&f, 0);
		u32string_free(&l1->text);
		l1->text = u32string_from("cat <<END");
		file_set_line_dirty(&f, 0);
		file_set_has_dirty_line(&f);
		ssize_t rs = -1, re = -1;
		file_recalculate_tokens(&f, lx, &rs, &re);
		CHECK(rs >= 0);
		CHECK(((Line*)vector_get(&f.lines,0))->state_out == LEX_STATE_BASH_HEREDOC);
		/* delimiter changed, so EOF line no longer closes; END would, but we have EOF */
		CHECK(((Line*)vector_get(&f.lines,2))->state_out == LEX_STATE_BASH_HEREDOC);

		file_free(&f);
		if (lx->destroy) lx->destroy(lx); else free(lx);
		dlclose(handle);
	}
	return 0;
}
