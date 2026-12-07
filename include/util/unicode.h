#ifndef UNICODE_H
#define UNICODE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "util/types/u32string.h"

/*
 * Unicode/grapheme-lite engine for nytor.
 *
 * Scope is intentionally limited to what the editor needs: stable cursor
 * movement, deletion and screen-column measurement over UTF-32 codepoints.
 * This is NOT a full UAX #29 implementation and it does not attempt to model
 * every terminal's emoji width behavior.
 */

typedef struct {
	size_t index;	 /* codepoint index of cluster start */
	size_t len;		 /* codepoints in cluster */
	size_t width;	 /* terminal cells occupied by cluster */
	size_t screen_x; /* screen column at cluster start */
	uint32_t cp;	 /* base codepoint */
} UnicodeCluster;

typedef struct {
	size_t left_skip;
	size_t right_skip;
	size_t visible;
	int clipped;
} UnicodeClusterView;

bool unicode_is_cluster_continuation(uint32_t cp);
size_t unicode_codepoint_width(
	uint32_t cp, size_t screen_x, size_t tab_size);
size_t unicode_next_grapheme(const u32string* line, size_t index);
size_t unicode_prev_grapheme(const u32string* line, size_t index);
size_t unicode_cluster_width(
	const u32string* line,
	size_t index,
	size_t screen_x,
	size_t tab_size,
	size_t* out_len);

/*
 * Read cluster metrics at index. Returns 1 on success, 0 when index is out of
 * range or line is NULL.
 */
int unicode_cluster_at(
	const u32string* line,
	size_t index,
	size_t screen_x,
	size_t tab_size,
	UnicodeCluster* out);

/* Compute visible/clipped cell slice for a cluster within [left, right). */
UnicodeClusterView unicode_cluster_view(
	size_t screen_x, size_t width, size_t left, size_t right);

#endif
