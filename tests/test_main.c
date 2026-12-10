#include "test.h"

int main(void) {
	if (test_result() != 0) {
		return 1;
	}

	fprintf(stdout, "PASS Result helpers\n");

	if (test_utf8_decoder() != 0) {
		return 1;
	}

	fprintf(stdout, "PASS strict UTF-8 decoding\n");

	if (test_u32string_extra() != 0) {
		return 1;
	}
	fprintf(stdout, "PASS u32string utilities\n");

	if (test_file_io() != 0) {
		return 1;
	}
	
	fprintf(stdout, "PASS file I/O and Result contract\n");

	if (test_editor_types() != 0) {
		return 1;
	}
	fprintf(stdout, "PASS editor data structures and Unicode cursor\n");

	if (test_unicode_gb() != 0) {
		return 1;
	}
	fprintf(stdout, "PASS UAX #29 grapheme boundaries (Unicode 17.0.0)\n");

	if (test_editor_files() != 0) {
		return 1;
	}
	fprintf(stdout, "PASS editor file vector invariants\n");

	if (test_editor_core() != 0) {
		return 1;
	}
	fprintf(stdout, "PASS editor history, scrolling, and window rendering\n");

	if (test_lexers() != 0) {
		return 1;
	}
	fprintf(stdout, "PASS all lexer plugin contracts\n");

	if (test_terminal_parser() != 0) return 1;
	fprintf(stdout, "PASS terminal key, UTF-8, modifier, and mouse parsing\n");

	if (test_editor_misc() != 0) return 1;
	fprintf(stdout, "PASS prompt, config, clipboard, and stack behavior\n");

	if (test_autocomplete() != 0) return 1;
	fprintf(stdout, "PASS command, path, and word autocomplete\n");

	if (test_lua_api() != 0) return 1;
	fprintf(stdout, "PASS Lua plugin API\n");

	if (test_editor_interaction() != 0) return 1;
	fprintf(stdout, "PASS keyboard editing, undo/redo, and mouse selection\n");

	return 0;
}
