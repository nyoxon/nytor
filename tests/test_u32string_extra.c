#include "test.h"

#include <string.h>
#include <stdlib.h>

#include "util/types/u32string.h"

static int line_eq(const u32string* s, const char* expected)
{
	char* actual = u32string_into_u8(s);
	if (!actual) {
		return 0;
	}
	int ok = strcmp(actual, expected) == 0;
	free(actual);
	return ok;
}

int test_u32string_extra(void)
{
	u32string s = u32string_from("  \tfoo");
	CHECK(u32string_get_indent_size(&s) == 3);
	CHECK(u32string_get_indent(&s, 4) == 6);
	u32string_free(&s);

	s = u32string_from("\t\tbar");
	CHECK(u32string_get_indent_size(&s) == 2);
	CHECK(u32string_get_indent(&s, 4) == 8);
	u32string_free(&s);

	s = u32string_from("hello world hello");
	u32string needle = u32string_from("hello");
	u32string missing = u32string_from("nope");
	CHECK(u32string_find(&s, 0, u32string_size(&s), &needle) == 0);
	CHECK(u32string_find(&s, 1, u32string_size(&s), &needle) == 12);
	CHECK(u32string_find(&s, 0, 5, &needle) == 0);
	CHECK(u32string_find(&s, 1, 5, &needle) == -1);
	CHECK(u32string_find(&s, 0, u32string_size(&s), &missing) == -1);
	u32string_free(&needle);
	u32string_free(&missing);
	u32string_free(&s);

	u32string a = u32string_from("prefix_abc");
	u32string b = u32string_from("prefix_xyz");
	CHECK(u32string_common_prefix(&a, &b) == 7);
	u32string_free(&a);
	u32string_free(&b);

	s = u32string_new();
	u32string_set_indent(&s, 6, 4, 1);
	CHECK(line_eq(&s, "      "));
	u32string_free(&s);

	s = u32string_new();
	u32string_set_indent(&s, 6, 4, 0);
	CHECK(line_eq(&s, "\t  "));
	u32string_free(&s);

	s = u32string_from("foo");
	u32string_set_indent(&s, 4, 4, 1);
	CHECK(line_eq(&s, "    foo"));
	u32string_set_indent(&s, 8, 4, 0);
	CHECK(line_eq(&s, "\t\tfoo"));
	u32string_set_indent(&s, 6, 4, 0);
	CHECK(line_eq(&s, "\t  foo"));
	u32string_set_indent(&s, 0, 4, 1);
	CHECK(line_eq(&s, "foo"));
	u32string_free(&s);

	s = u32string_from("  // hello");
	CHECK(u32string_is_comment(&s, 2, "//", 2) == 1);
	CHECK(u32string_is_comment(&s, 2, "#", 1) == 0);
	u32string_free(&s);

	char out[4];
	CHECK(u32_encode('A', out) == 1 && out[0] == 'A');
	CHECK(u32_encode(0x03C0, out) == 2);
	CHECK(u32_encode(0x1F600, out) == 4);

	uint32_t cp = 0;
	CHECK(u32_decode(out, 4, &cp) == 4 && cp == 0x1F600);

	s = u32string_from("ab");
	uint32_t raw[] = {'X', 'Y'};
	u32string_insert_range_raw(&s, 1, raw, 2);
	CHECK(line_eq(&s, "aXYb"));
	u32string_remove_range(&s, 1, 3);
	CHECK(line_eq(&s, "ab"));
	u32string_prepend_raw(&s, raw, 1);
	CHECK(line_eq(&s, "Xab"));
	u32string_free(&s);

	return 0;
}
