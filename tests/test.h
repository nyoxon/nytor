#ifndef NYTOR_TEST_H
#define NYTOR_TEST_H

#include <stdio.h>

#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			fprintf(stderr, "%s:%d: check failed: %s\n", \
				__FILE__, __LINE__, #condition); \
			return 1; \
		} \
	} while (0)

int test_result(void);
int test_utf8_decoder(void);
int test_file_io(void);
int test_editor_types(void);
int test_editor_files(void);
int test_editor_core(void);
int test_lexers(void);
int test_terminal_parser(void);
int test_editor_misc(void);
int test_autocomplete(void);
int test_editor_interaction(void);
int test_unicode_gb(void);
int test_lua_api(void);
int test_u32string_extra(void);

#endif
