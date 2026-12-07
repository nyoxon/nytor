#include "test.h"

#include <string.h>
#include <stdlib.h>

#include "util/types/vector.h"
#include "util/types/hash.h"
#include "util/types/cursor.h"
#include "util/types/selection.h"
#include "util/types/u32string.h"
#include "util/unicode.h"

static size_t int_hash(const void* value)
{
	return (size_t)*(const int*)value;
}

static bool int_equal(const void* a, const void* b)
{
	return *(const int*)a == *(const int*)b;
}

int test_editor_types(void)
{
	Vector vector;
	vector_init(&vector, sizeof(int), NULL);
	for (int i = 0; i < 12; i++) {
		vector_push(&vector, &i);
	}
	int inserted = 99;
	vector_insert(&vector, 3, &inserted);
	CHECK(*(int*)vector_get(&vector, 3) == 99);
	CHECK(*(int*)vector_get(&vector, 4) == 3);
	int removed = 0;
	vector_remove(&vector, 3, &removed);
	CHECK(removed == 99 && vector.size == 12);
	Vector slice = vector_slice(&vector, 2, 5);
	CHECK(slice.size == 3 && *(int*)vector_get(&slice, 0) == 2);
	vector_free(&slice);
	vector_free(&vector);

	HashTable table = hash_table_new(
		sizeof(int), NULL, sizeof(int), NULL, int_hash, int_equal);
	for (int i = 0; i < 40; i++) {
		int value = i * 10;
		CHECK(hash_table_insert(&table, &i, &value) == 0);
	}
	int key = 17;
	CHECK(*(int*)hash_table_get(&table, &key) == 170);
	int updated = 171;
	CHECK(hash_table_insert(&table, &key, &updated) == 0);
	CHECK(*(int*)hash_table_get(&table, &key) == 171);
	CHECK(hash_table_remove(&table, &key) == 0);
	CHECK(hash_table_get(&table, &key) == NULL);
	int replacement = 999;
	CHECK(hash_table_insert(&table, &key, &replacement) == 0);
	CHECK(*(int*)hash_table_get(&table, &key) == 999);
	hash_table_free(&table);

	Cursor cursor = {0};
	cursor_move_to(&cursor, 3, 1);
	cursor_move_up(&cursor);
	CHECK(cursor.pos.x == 3 && cursor.pos.y == 0);
	cursor_move_down(&cursor, 4);
	CHECK(cursor.pos.y == 1);
	u32string line = u32string_from("a\tb");
	CHECK(file_to_screen_x(&line, 2, 4) == 4);
	CHECK(screen_to_file_x(&line, 1, 4) == 1);
	CHECK(screen_to_file_x(&line, 2, 4) == 2);
	CHECK(screen_to_file_x(&line, 4, 4) == 2);
	u32string_free(&line);

	/* Grapheme-lite / Unicode engine smoke cases (not full UAX #29). */
	CHECK(unicode_is_cluster_continuation(0xFE0F));
	CHECK(unicode_is_cluster_continuation(0x0301));
	CHECK(!unicode_is_cluster_continuation((uint32_t)'a'));

	u32string emoji = u32string_new();
	u32string_push(&emoji, 0x263A); /* ☺ */
	u32string_push(&emoji, 0xFE0F); /* VS16 */
	CHECK(unicode_next_grapheme(&emoji, 0) == 2);
	CHECK(unicode_prev_grapheme(&emoji, 2) == 0);
	CHECK(file_to_screen_x(&emoji, 2, 4) == 2);
	CHECK(screen_to_file_x(&emoji, 1, 4) == 0);
	u32string_free(&emoji);

	u32string comb = u32string_new();
	u32string_push(&comb, (uint32_t)'e');
	u32string_push(&comb, 0x0301); /* combining acute */
	u32string_push(&comb, (uint32_t)'!');
	CHECK(unicode_next_grapheme(&comb, 0) == 2);
	CHECK(unicode_prev_grapheme(&comb, 2) == 0);
	CHECK(file_to_screen_x(&comb, 2, 4) == 1);
	CHECK(file_to_screen_x(&comb, 3, 4) == 2);
	CHECK(screen_to_file_x(&comb, 0, 4) == 0);
	CHECK(
		screen_to_file_x(&comb, 1, 4) ==
		2); /* after 1-cell cluster */
	CHECK(screen_to_file_x(&comb, 2, 4) == 3);
	u32string_free(&comb);

	u32string zwj = u32string_new();
	u32string_push(&zwj, 0x1F600); /* 😀 */
	u32string_push(&zwj, 0x200D);  /* ZWJ continuation */
	u32string_push(&zwj, 0x1F600);
	CHECK(unicode_next_grapheme(&zwj, 0) == 3);
	CHECK(file_to_screen_x(&zwj, 3, 4) == 2);
	u32string_free(&zwj);

	u32string flag = u32string_new();
	u32string_push(&flag, 0x1F1E7); /* regional indicator B */
	u32string_push(&flag, 0x1F1F7); /* regional indicator R */
	CHECK(unicode_next_grapheme(&flag, 0) == 2);
	/* Width is terminal/libc-dependent. The important part is that cursor/render
	 * treat the pair as one grapheme cluster. */
	{
		size_t w = file_to_screen_x(&flag, 2, 4);
		CHECK(w >= 2 && w <= 4);
	}
	u32string_free(&flag);

	u32string emoji2 = u32string_new();
	u32string_push(&emoji2, 0x263A);
	u32string_push(&emoji2, 0xFE0F);
	u32string comb2 = u32string_new();
	u32string_push(&comb2, (uint32_t)'e');
	u32string_push(&comb2, 0x0301);
	u32string_push(&comb2, (uint32_t)'!');
	Cursor c = {0};
	c.pos = (Position){1, 0};
	cursor_snap_to_grapheme(&c, &emoji2);
	CHECK(c.pos.x == 0);
	c.pos = (Position){1, 0};
	cursor_snap_to_grapheme(&c, &comb2);
	CHECK(c.pos.x == 0);
	c.pos = (Position){2, 0};
	cursor_snap_to_grapheme(&c, &comb2);
	CHECK(c.pos.x == 2); /* already at boundary */
	u32string_free(&emoji2);
	u32string_free(&comb2);

	/* unicode_cluster_at / unicode_cluster_view API */
	{
		u32string s = u32string_new();
		u32string_push(&s, 0x263A); /* ☺ */
		u32string_push(&s, 0xFE0F); /* VS16 */
		u32string_push(&s, (uint32_t)'A');
		UnicodeCluster cl = {0};
		CHECK(unicode_cluster_at(&s, 0, 0, 4, &cl) == 1);
		CHECK(cl.index == 0);
		CHECK(cl.len == 2);
		CHECK(cl.width == 2);
		CHECK(cl.cp == 0x263A);
		CHECK(unicode_cluster_at(&s, 2, cl.width, 4, &cl) == 1);
		CHECK(cl.len == 1);
		CHECK(cl.width == 1);
		CHECK(cl.cp == (uint32_t)'A');
		CHECK(unicode_cluster_at(&s, 3, 0, 4, &cl) == 0);
		u32string_free(&s);

		UnicodeClusterView v = unicode_cluster_view(0, 4, 1, 3);
		CHECK(v.clipped == 1);
		CHECK(v.left_skip == 1);
		CHECK(v.right_skip == 1);
		CHECK(v.visible == 2);
		v = unicode_cluster_view(2, 2, 0, 10);
		CHECK(v.clipped == 0);
		CHECK(v.visible == 2);
	}

	Selection selection = {0};
	selection_start(&selection, (Position){4, 2});
	selection_update(&selection, (Position){1, 0});
	Position begin, end;
	selection_normalize(&selection, &begin, &end);
	CHECK(selection.active);
	CHECK(begin.x == 1 && begin.y == 0 && end.x == 4 && end.y == 2);
	selection_clear(&selection);
	CHECK(!selection.active);

	u32string text = u32string_from("café");
	char* utf8 = u32string_into_u8(&text);
	CHECK(strcmp(utf8, "café") == 0);
	free(utf8);
	u32string_free(&text);
	return 0;
}
