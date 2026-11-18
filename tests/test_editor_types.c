#include "test.h"

#include <string.h>
#include <stdlib.h>

#include "util/types/vector.h"
#include "util/types/hash.h"
#include "util/types/cursor.h"
#include "util/types/selection.h"
#include "util/types/u32string.h"

static size_t int_hash(const void* value) {
	return (size_t)*(const int*)value;
}

static bool int_equal(const void* a, const void* b) {
	return *(const int*)a == *(const int*)b;
}

int test_editor_types(void) {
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

	HashTable table = hash_table_new(sizeof(int), NULL, sizeof(int), NULL,
		int_hash, int_equal);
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
