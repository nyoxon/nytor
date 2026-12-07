#include <wchar.h>

#include "unicode_gb_data.h"
#include "util/unicode.h"

// UAX #29 grapheme cluster boundaries (Unicode 17.0.0 data).
// Data tables are generated from unicode17/ by scripts/gen_unicode_gb.py.
// This file implements only grapheme-cluster segmentation (not word/sentence).

static uint8_t ucd_range8_lookup(
	const UnicodeRange8* ranges, size_t count, uint32_t cp)
{
	size_t lo = 0;
	size_t hi = count;

	while (lo < hi) {
		size_t mid = lo + (hi - lo) / 2;
		const UnicodeRange8* r = &ranges[mid];

		if (cp < r->start) {
			hi = mid;
		}
		else if (cp > r->end) {
			lo = mid + 1;
		}
		else {
			return r->value;
		}
	}

	return 0;
}

static uint8_t unicode_gcb(uint32_t cp)
{
	return ucd_range8_lookup(
		ucd_gcb_ranges, ucd_gcb_ranges_count, cp);
}

static bool unicode_is_ext_pict(uint32_t cp)
{
	return ucd_range8_lookup(
			   ucd_extpict_ranges, ucd_extpict_ranges_count, cp) != 0;
}

static uint8_t unicode_incb(uint32_t cp)
{
	return ucd_range8_lookup(
		ucd_incb_ranges, ucd_incb_ranges_count, cp);
}

bool unicode_is_cluster_continuation(uint32_t cp)
{
	// Back-compat helper used by some code paths/tests; keep conservative.
	uint8_t gcb = unicode_gcb(cp);
	if (gcb == UCD_GCB_Extend || gcb == UCD_GCB_ZWJ ||
		gcb == UCD_GCB_SpacingMark)
	{
		return true;
	}
	// Variation selectors are GCB=Extend in UCD; this is redundant but explicit.
	if ((cp >= 0xFE00 && cp <= 0xFE0F) ||
		(cp >= 0xE0100 && cp <= 0xE01EF))
	{
		return true;
	}
	if (cp >= 0x1F3FB && cp <= 0x1F3FF) {
		return true; /* skin tone modifiers */
	}
	if (cp == 0x200C) {
		return true; /* ZWNJ has GCB=Extend, keep explicit */
	}
	return false;
}

static int unicode_cluster_forces_wide(uint32_t cp)
{
	// Terminal-width heuristic (not UAX): emoji presentation / ZWJ sequences
	// are commonly rendered as 2 cells; avoid shrinking.
	uint8_t gcb = unicode_gcb(cp);
	if (gcb == UCD_GCB_ZWJ) {
		return 1;
	}
	if (cp == 0xFE0F) { /* VS16 emoji presentation */
		return 1;
	}
	return 0;
}

static bool unicode_is_regional_indicator(uint32_t cp)
{
	return unicode_gcb(cp) == UCD_GCB_Regional_Indicator;
}

static bool
gb9c_has_linker_consonant_before(const u32string* line, size_t i)
{
	// GB9c: ... Consonant (Extend|Linker)* Linker (Extend|Linker)* x Consonant
	// i points to break position (before current codepoint). Scan left.
	if (i == 0) {
		return false;
	}

	size_t p = i;
	int saw_linker = 0;

	while (p > 0) {
		uint32_t cp = u32string_char(line, p - 1);
		uint8_t incb = unicode_incb(cp);
		if (incb == UCD_INCB_Extend || incb == UCD_INCB_Linker) {
			if (incb == UCD_INCB_Linker) {
				saw_linker = 1;
			}
			p--;
			continue;
		}
		break;
	}

	if (!saw_linker || p == 0) {
		return false;
	}

	return unicode_incb(u32string_char(line, p - 1)) ==
		UCD_INCB_Consonant;
}

static bool
gb11_has_emoji_base_before(const u32string* line, size_t i)
{
	// GB11: Extended_Pictographic Extend* ZWJ x Extended_Pictographic
	// i points to break position before current EP.
	if (i < 2) {
		return false;
	}

	size_t p = i;
	// previous must be ZWJ
	if (unicode_gcb(u32string_char(line, p - 1)) != UCD_GCB_ZWJ) {
		return false;
	}
	p--;

	// skip Extend
	while (p > 0 &&
		   unicode_gcb(u32string_char(line, p - 1)) == UCD_GCB_Extend)
	{
		p--;
	}

	if (p == 0) {
		return false;
	}

	return unicode_is_ext_pict(u32string_char(line, p - 1));
}

static bool gb12_13_odd_ri_before(const u32string* line, size_t i)
{
	// Count contiguous RI codepoints immediately before break point.
	size_t count = 0;
	size_t p = i;
	while (p > 0 &&
		   unicode_is_regional_indicator(u32string_char(line, p - 1)))
	{
		count++;
		p--;
	}
	// Break is between RI and RI when number of RI before is odd.
	return (count % 2) == 1;
}

static bool unicode_grapheme_break(
	const u32string* line,
	size_t i,
	uint8_t prev_gcb,
	uint32_t prev_cp)
{
	// i is index of current codepoint (candidate break before i), i > 0.
	uint32_t cur_cp = u32string_char(line, i);
	uint8_t cur_gcb = unicode_gcb(cur_cp);

	(void)prev_cp;

	// GB3
	if (prev_gcb == UCD_GCB_CR && cur_gcb == UCD_GCB_LF) {
		return false;
	}
	// GB4
	if (prev_gcb == UCD_GCB_Control || prev_gcb == UCD_GCB_CR ||
		prev_gcb == UCD_GCB_LF)
	{
		return true;
	}
	// GB5
	if (cur_gcb == UCD_GCB_Control || cur_gcb == UCD_GCB_CR ||
		cur_gcb == UCD_GCB_LF)
	{
		return true;
	}
	// GB6
	if (prev_gcb == UCD_GCB_L &&
		(cur_gcb == UCD_GCB_L || cur_gcb == UCD_GCB_V ||
		 cur_gcb == UCD_GCB_LV || cur_gcb == UCD_GCB_LVT))
	{
		return false;
	}
	// GB7
	if ((prev_gcb == UCD_GCB_LV || prev_gcb == UCD_GCB_V) &&
		(cur_gcb == UCD_GCB_V || cur_gcb == UCD_GCB_T))
	{
		return false;
	}
	// GB8
	if ((prev_gcb == UCD_GCB_LVT || prev_gcb == UCD_GCB_T) &&
		cur_gcb == UCD_GCB_T)
	{
		return false;
	}
	// GB9
	if (cur_gcb == UCD_GCB_Extend || cur_gcb == UCD_GCB_ZWJ) {
		return false;
	}
	// GB9a
	if (cur_gcb == UCD_GCB_SpacingMark) {
		return false;
	}
	// GB9b
	if (prev_gcb == UCD_GCB_Prepend) {
		return false;
	}
	// GB9c
	if (unicode_incb(cur_cp) == UCD_INCB_Consonant &&
		gb9c_has_linker_consonant_before(line, i))
	{
		return false;
	}
	// GB11
	if (unicode_is_ext_pict(cur_cp) &&
		gb11_has_emoji_base_before(line, i))
	{
		return false;
	}
	// GB12/GB13
	if (prev_gcb == UCD_GCB_Regional_Indicator &&
		cur_gcb == UCD_GCB_Regional_Indicator &&
		gb12_13_odd_ri_before(line, i))
	{
		return false;
	}

	// GB999
	return true;
}

size_t unicode_next_grapheme(const u32string* line, size_t index)
{
	size_t size = line ? u32string_size(line) : 0;

	if (!line || index >= size) {
		return line ? size : 0;
	}

	size_t i = index + 1;
	uint32_t prev_cp = u32string_char(line, index);
	uint8_t prev_gcb = unicode_gcb(prev_cp);

	while (i < size) {
		if (unicode_grapheme_break(line, i, prev_gcb, prev_cp)) {
			return i;
		}
		prev_cp = u32string_char(line, i);
		prev_gcb = unicode_gcb(prev_cp);
		i++;
	}

	return size;
}

size_t unicode_prev_grapheme(const u32string* line, size_t index)
{
	size_t size = line ? u32string_size(line) : 0;

	if (!line || index == 0 || size == 0) {
		return 0;
	}

	if (index > size) {
		index = size;
	}

	// Walk forward from line start so prev/next share the same boundary rules.
	size_t prev = 0;
	size_t i = 0;
	while (i < index) {
		size_t next = unicode_next_grapheme(line, i);

		if (next == 0 || next > index) {
			return i;
		}

		prev = i;
		i = next;
		if (i == prev) {
			break;
		}
	}

	return (i == index) ? prev : i;
}

size_t
unicode_codepoint_width(uint32_t c, size_t screen_x, size_t tab_size)
{
	if (c == U'\t') {
		if (tab_size == 0) {
			return 0;
		}

		return tab_size - (screen_x % tab_size);
	}

	if (c < 0x20 || c == 0x7F) {
		// Non-printables are rendered as 2 hex digits.
		return 2;
	}

	int w = wcwidth((wchar_t)c);
	if (w < 0) {
		return 1;
	}

	return (size_t)w;
}

size_t unicode_cluster_width(
	const u32string* line,
	size_t index,
	size_t screen_x,
	size_t tab_size,
	size_t* out_len)
{
	size_t size = line ? u32string_size(line) : 0;

	if (!line || index >= size) {
		if (out_len) {
			*out_len = 0;
		}
		return 0;
	}

	uint32_t c = u32string_char(line, index);
	size_t width = unicode_codepoint_width(c, screen_x, tab_size);
	size_t next = unicode_next_grapheme(line, index);
	size_t len = (next > index) ? (next - index) : 1;
	int force_wide = 0;

	// Regional Indicator pair: both are base-like code points, so sum widths.
	if (len == 2 && unicode_is_regional_indicator(c) &&
		unicode_is_regional_indicator(
			u32string_char(line, index + 1)))
	{
		width += unicode_codepoint_width(
			u32string_char(line, index + 1),
			screen_x + width,
			tab_size);
		if (out_len) {
			*out_len = len;
		}
		return width;
	}

	for (size_t i = index + 1; i < index + len; i++) {
		uint32_t cont = u32string_char(line, i);
		if (unicode_cluster_forces_wide(cont)) {
			force_wide = 1;
		}
	}

	if (force_wide && width < 2) {
		width = 2;
	}

	if (out_len) {
		*out_len = len;
	}

	return width;
}

int unicode_cluster_at(
	const u32string* line,
	size_t index,
	size_t screen_x,
	size_t tab_size,
	UnicodeCluster* out)
{
	size_t len = 0;
	size_t width = 0;

	if (!line || !out) {
		return 0;
	}

	if (index >= u32string_size(line)) {
		return 0;
	}

	width =
		unicode_cluster_width(line, index, screen_x, tab_size, &len);
	if (len == 0) {
		len = 1;
	}

	out->index = index;
	out->len = len;
	out->width = width;
	out->screen_x = screen_x;
	out->cp = u32string_char(line, index);
	return 1;
}

UnicodeClusterView unicode_cluster_view(
	size_t screen_x, size_t width, size_t left, size_t right)
{
	UnicodeClusterView v = {0};

	if (width == 0) {
		v.clipped = (screen_x < left || screen_x >= right);
		v.visible = 0;
		return v;
	}

	if (screen_x < left) {
		v.left_skip = left - screen_x;
	}
	if (screen_x + width > right) {
		v.right_skip = (screen_x + width) - right;
	}

	v.clipped = (v.left_skip > 0 || v.right_skip > 0);
	if (width > v.left_skip + v.right_skip) {
		v.visible = width - v.left_skip - v.right_skip;
	}
	else {
		v.visible = 0;
	}

	return v;
}
