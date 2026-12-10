#ifndef U32STRING_H
#define U32STRING_H

#include <unistd.h>
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include "util/types/vector.h"

void u32string_destructor(void* ptr);
void u32string_cloner(const void* src, void* dst);

typedef struct {
	Vector text;
} u32string;

void u32string_free(u32string* string);

u32string u32string_new(void);
u32string u32string_with_capacity(size_t capacity);
u32string u32string_from(const char* text);
u32string u32string_from_raw(uint32_t* text, size_t size);
u32string u32string_from_raw_copy(const uint32_t* text, size_t size);
u32string
u32string_slice(const u32string* string, size_t begin, size_t end);
u32string u32string_clone(const u32string* string);

void u32string_push(u32string* string, uint32_t c);
void u32string_insert(u32string* string, uint32_t c, size_t index);
void u32string_remove(u32string* string, size_t index, uint32_t* out);
void u32string_replace_char(
	u32string* string, uint32_t c, size_t index);
void u32string_remove_range(
	u32string* string, size_t begin, size_t end);

void u32string_replace_text_raw(
	u32string* string, uint32_t* text, size_t size);

void u32string_replace_text_raw_copy(
	u32string* string, const uint32_t* text, size_t size);

size_t u32string_print_range(
	const u32string* string, size_t start, size_t n);
size_t u32string_print(const u32string* string);
size_t u32string_printn(const u32string* string, size_t n);

void u32string_set_indent(
	u32string* string,
	size_t indent,
	size_t tab_size,
	int use_spaces);

void u32string_add_indent(
	u32string* string,
	size_t indent,
	size_t tab_size,
	int use_spaces);

void u32string_reserve(u32string* string, size_t capacity);

/// @brief Append @p size code points from @p text
///
/// @warning @p text must not point into @b u32string::text of @p string.
/// The destination may be reallocated before the source is read.
void u32string_append_raw(
	u32string* string, const uint32_t* text, size_t size);

void u32string_appendu8(u32string* string, const char* text);

/// @brief Prepend @p size code points from @p text
///
/// @warning @p text must not point into @b u32string::text of @p string.
/// The destination may be reallocated/shifted before the source is read.
void u32string_prepend_raw(
	u32string* string, const uint32_t* text, size_t size);

/// @brief Insert @p count code points from @p text at @p index
///
/// @warning @p text must not point into @b u32string::text of @p string.
/// The destination may be reallocated/shifted before the source is read.
void u32string_insert_range_raw(
	u32string* string,
	size_t index,
	const uint32_t* text,
	size_t count);

ssize_t u32string_strstr(u32string* haystack, u32string* needle);
uint32_t u32string_char(const u32string* string, size_t index);

uint32_t* u32string_chr(const u32string* string, uint32_t c);
uint32_t* u32string_rchr(const u32string* string, uint32_t c);

char* u32string_into_u8(const u32string* string);

/// @brief Return a borrowed pointer to the internal code point buffer
///
/// @warning The pointer is invalidated by any operation that may reallocate,
/// insert, remove or free @b u32string::text. The caller is responsible for
/// re-fetching it after such mutations.
uint32_t* u32string_into_ptr(u32string* string);

/// @brief Return a borrowed const pointer to the internal code point buffer
///
/// @warning Same invalidation rules as @b u32string_into_ptr
const uint32_t* u32string_into_ptr_const(const u32string* string);

uint32_t* u32_strstr(
	const uint32_t* haystack,
	size_t haystack_size,
	const uint32_t* needle,
	size_t needle_size);

int u32string_is_empty(const u32string* string);

int u32string_equal(const u32string* a, const u32string* b);
int u32string_equaln(
	const u32string* a, const u32string* b, size_t n);

int u32string_equalu32(
	const u32string* a, const uint32_t* b, size_t b_size);

int u32string_equalnu32(
	const u32string* a, const uint32_t* b, size_t b_size, size_t n);

int u32string_equalu8(const u32string* a, const char* b);
int u32string_equalnu8(const u32string* a, const char* b, size_t n);
int u32string_equalpu8(const u32string* a, size_t pos, const char* b);

size_t
u32string_common_prefix(const u32string* a, const u32string* b);

long u32string_stol(const u32string* string);

int u32string_is_comment(
	const u32string* string,
	size_t indent,
	const char* comment_fmt,
	size_t comment_fmt_size);

size_t u32string_size(const u32string* string);
size_t u32string_get_indent(const u32string* string, size_t tab_size);
size_t u32string_get_indent_size(const u32string* string);

ssize_t u32string_find(
	const u32string* string,
	size_t from,
	size_t until,
	const u32string* pattern);

int u32_encode(uint32_t cp, char out[4]);
int u32_decode(const char* text, size_t size, uint32_t* cp);

void u32cpy(
	uint32_t* dst,
	size_t dst_size,
	const uint32_t* src,
	size_t src_size);

void u32ncpy(
	uint32_t* dst,
	size_t dst_size,
	const uint32_t* src,
	size_t src_size,
	size_t n);

long u32stol(const u32string* s);
int u32_is_printable(uint32_t cp);
char* u32_to_utf8(const uint32_t* text, size_t len);

size_t utf8_to_u32(const char* text, uint32_t* out, size_t out_size);

int u32_isspace(uint32_t c);
int u32_isalpha(uint32_t c);
int u32_isalnum(uint32_t c);

void u32_print_cp(uint32_t cp);
void u32_print(const uint32_t* string, size_t size);


// djb2
size_t hash_u32string(const void* ptr);
bool equals_u32string(const void* a, const void* b);

#endif
