/* Generated from unicode17/GraphemeBreakTest.txt by
 * scripts/gen_unicode_gb_test.py. Do not hand-edit. */

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#include "test.h"
#include "util/types/u32string.h"
#include "util/unicode.h"

static void run_case(
	size_t case_no,
	const uint32_t* cps,
	size_t n,
	const uint8_t* expected_break_before)
{
	u32string s = u32string_new();
	uint8_t got_break_before[256];
	size_t pos = 0;

	for (size_t i = 0; i < n; i++) {
		u32string_push(&s, cps[i]);
	}
	if (n + 1 > 256) {
		fprintf(stderr, "case too long\n");
		assert(0);
	}

	for (size_t i = 0; i <= n; i++) {
		got_break_before[i] = 0;
	}
	got_break_before[0] = 1;
	while (pos < n) {
		size_t next = unicode_next_grapheme(&s, pos);
		if (next <= pos || next > n) {
			fprintf(
				stderr,
				"bad next at case %zu pos %zu next %zu n %zu\n",
				case_no,
				pos,
				next,
				n);
			assert(0);
		}
		got_break_before[next] = 1;
		pos = next;
	}

	for (size_t i = 0; i <= n; i++) {
		if (got_break_before[i] != expected_break_before[i]) {
			fprintf(
				stderr,
				"GraphemeBreakTest case %zu failed at boundary %zu "
				"(got=%u expected=%u, n=%zu)\n",
				case_no,
				i,
				(unsigned)got_break_before[i],
				(unsigned)expected_break_before[i],
				n);
			fprintf(stderr, " cps:");
			for (size_t j = 0; j < n; j++) {
				fprintf(stderr, " %04X", cps[j]);
			}
			fprintf(stderr, "\n");
			assert(0);
		}
	}

	u32string_free(&s);
}

int test_unicode_gb(void)
{
	{
		static const uint32_t cps[] = {0x000D, 0x000D};
		static const uint8_t br[] = {1, 1, 1};
		run_case(0, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x0308, 0x000D};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(1, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x000A};
		static const uint8_t br[] = {1, 0, 1};
		run_case(2, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x0308, 0x000A};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(3, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x0000};
		static const uint8_t br[] = {1, 1, 1};
		run_case(4, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x0308, 0x0000};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(5, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x094D};
		static const uint8_t br[] = {1, 1, 1};
		run_case(6, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x0308, 0x094D};
		static const uint8_t br[] = {1, 1, 0, 1};
		run_case(7, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x0300};
		static const uint8_t br[] = {1, 1, 1};
		run_case(8, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x0308, 0x0300};
		static const uint8_t br[] = {1, 1, 0, 1};
		run_case(9, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x200C};
		static const uint8_t br[] = {1, 1, 1};
		run_case(10, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x0308, 0x200C};
		static const uint8_t br[] = {1, 1, 0, 1};
		run_case(11, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x200D};
		static const uint8_t br[] = {1, 1, 1};
		run_case(12, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x0308, 0x200D};
		static const uint8_t br[] = {1, 1, 0, 1};
		run_case(13, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x1F1E6};
		static const uint8_t br[] = {1, 1, 1};
		run_case(14, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x0308, 0x1F1E6};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(15, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x06DD};
		static const uint8_t br[] = {1, 1, 1};
		run_case(16, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x0308, 0x06DD};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(17, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x0903};
		static const uint8_t br[] = {1, 1, 1};
		run_case(18, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x0308, 0x0903};
		static const uint8_t br[] = {1, 1, 0, 1};
		run_case(19, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x1100};
		static const uint8_t br[] = {1, 1, 1};
		run_case(20, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x0308, 0x1100};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(21, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x1160};
		static const uint8_t br[] = {1, 1, 1};
		run_case(22, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x0308, 0x1160};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(23, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x11A8};
		static const uint8_t br[] = {1, 1, 1};
		run_case(24, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x0308, 0x11A8};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(25, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0xAC00};
		static const uint8_t br[] = {1, 1, 1};
		run_case(26, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x0308, 0xAC00};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(27, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0xAC01};
		static const uint8_t br[] = {1, 1, 1};
		run_case(28, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x0308, 0xAC01};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(29, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x0915};
		static const uint8_t br[] = {1, 1, 1};
		run_case(30, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x0308, 0x0915};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(31, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x00A9};
		static const uint8_t br[] = {1, 1, 1};
		run_case(32, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x0308, 0x00A9};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(33, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x0020};
		static const uint8_t br[] = {1, 1, 1};
		run_case(34, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x0308, 0x0020};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(35, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x0378};
		static const uint8_t br[] = {1, 1, 1};
		run_case(36, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000D, 0x0308, 0x0378};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(37, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x000D};
		static const uint8_t br[] = {1, 1, 1};
		run_case(38, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x0308, 0x000D};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(39, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x000A};
		static const uint8_t br[] = {1, 1, 1};
		run_case(40, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x0308, 0x000A};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(41, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x0000};
		static const uint8_t br[] = {1, 1, 1};
		run_case(42, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x0308, 0x0000};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(43, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x094D};
		static const uint8_t br[] = {1, 1, 1};
		run_case(44, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x0308, 0x094D};
		static const uint8_t br[] = {1, 1, 0, 1};
		run_case(45, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x0300};
		static const uint8_t br[] = {1, 1, 1};
		run_case(46, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x0308, 0x0300};
		static const uint8_t br[] = {1, 1, 0, 1};
		run_case(47, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x200C};
		static const uint8_t br[] = {1, 1, 1};
		run_case(48, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x0308, 0x200C};
		static const uint8_t br[] = {1, 1, 0, 1};
		run_case(49, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x200D};
		static const uint8_t br[] = {1, 1, 1};
		run_case(50, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x0308, 0x200D};
		static const uint8_t br[] = {1, 1, 0, 1};
		run_case(51, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x1F1E6};
		static const uint8_t br[] = {1, 1, 1};
		run_case(52, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x0308, 0x1F1E6};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(53, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x06DD};
		static const uint8_t br[] = {1, 1, 1};
		run_case(54, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x0308, 0x06DD};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(55, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x0903};
		static const uint8_t br[] = {1, 1, 1};
		run_case(56, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x0308, 0x0903};
		static const uint8_t br[] = {1, 1, 0, 1};
		run_case(57, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x1100};
		static const uint8_t br[] = {1, 1, 1};
		run_case(58, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x0308, 0x1100};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(59, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x1160};
		static const uint8_t br[] = {1, 1, 1};
		run_case(60, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x0308, 0x1160};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(61, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x11A8};
		static const uint8_t br[] = {1, 1, 1};
		run_case(62, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x0308, 0x11A8};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(63, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0xAC00};
		static const uint8_t br[] = {1, 1, 1};
		run_case(64, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x0308, 0xAC00};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(65, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0xAC01};
		static const uint8_t br[] = {1, 1, 1};
		run_case(66, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x0308, 0xAC01};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(67, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x0915};
		static const uint8_t br[] = {1, 1, 1};
		run_case(68, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x0308, 0x0915};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(69, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x00A9};
		static const uint8_t br[] = {1, 1, 1};
		run_case(70, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x0308, 0x00A9};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(71, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x0020};
		static const uint8_t br[] = {1, 1, 1};
		run_case(72, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x0308, 0x0020};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(73, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x0378};
		static const uint8_t br[] = {1, 1, 1};
		run_case(74, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x000A, 0x0308, 0x0378};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(75, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x000D};
		static const uint8_t br[] = {1, 1, 1};
		run_case(76, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x0308, 0x000D};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(77, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x000A};
		static const uint8_t br[] = {1, 1, 1};
		run_case(78, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x0308, 0x000A};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(79, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x0000};
		static const uint8_t br[] = {1, 1, 1};
		run_case(80, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x0308, 0x0000};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(81, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x094D};
		static const uint8_t br[] = {1, 1, 1};
		run_case(82, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x0308, 0x094D};
		static const uint8_t br[] = {1, 1, 0, 1};
		run_case(83, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x0300};
		static const uint8_t br[] = {1, 1, 1};
		run_case(84, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x0308, 0x0300};
		static const uint8_t br[] = {1, 1, 0, 1};
		run_case(85, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x200C};
		static const uint8_t br[] = {1, 1, 1};
		run_case(86, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x0308, 0x200C};
		static const uint8_t br[] = {1, 1, 0, 1};
		run_case(87, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x200D};
		static const uint8_t br[] = {1, 1, 1};
		run_case(88, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x0308, 0x200D};
		static const uint8_t br[] = {1, 1, 0, 1};
		run_case(89, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x1F1E6};
		static const uint8_t br[] = {1, 1, 1};
		run_case(90, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x0308, 0x1F1E6};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(91, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x06DD};
		static const uint8_t br[] = {1, 1, 1};
		run_case(92, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x0308, 0x06DD};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(93, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x0903};
		static const uint8_t br[] = {1, 1, 1};
		run_case(94, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x0308, 0x0903};
		static const uint8_t br[] = {1, 1, 0, 1};
		run_case(95, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x1100};
		static const uint8_t br[] = {1, 1, 1};
		run_case(96, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x0308, 0x1100};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(97, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x1160};
		static const uint8_t br[] = {1, 1, 1};
		run_case(98, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x0308, 0x1160};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(99, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x11A8};
		static const uint8_t br[] = {1, 1, 1};
		run_case(100, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x0308, 0x11A8};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(101, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0xAC00};
		static const uint8_t br[] = {1, 1, 1};
		run_case(102, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x0308, 0xAC00};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(103, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0xAC01};
		static const uint8_t br[] = {1, 1, 1};
		run_case(104, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x0308, 0xAC01};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(105, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x0915};
		static const uint8_t br[] = {1, 1, 1};
		run_case(106, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x0308, 0x0915};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(107, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x00A9};
		static const uint8_t br[] = {1, 1, 1};
		run_case(108, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x0308, 0x00A9};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(109, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x0020};
		static const uint8_t br[] = {1, 1, 1};
		run_case(110, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x0308, 0x0020};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(111, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x0378};
		static const uint8_t br[] = {1, 1, 1};
		run_case(112, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0000, 0x0308, 0x0378};
		static const uint8_t br[] = {1, 1, 1, 1};
		run_case(113, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x000D};
		static const uint8_t br[] = {1, 1, 1};
		run_case(114, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x0308, 0x000D};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(115, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x000A};
		static const uint8_t br[] = {1, 1, 1};
		run_case(116, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x0308, 0x000A};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(117, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x0000};
		static const uint8_t br[] = {1, 1, 1};
		run_case(118, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x0308, 0x0000};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(119, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x094D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(120, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x0308, 0x094D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(121, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x0300};
		static const uint8_t br[] = {1, 0, 1};
		run_case(122, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x0308, 0x0300};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(123, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x200C};
		static const uint8_t br[] = {1, 0, 1};
		run_case(124, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x0308, 0x200C};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(125, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x200D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(126, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x0308, 0x200D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(127, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x1F1E6};
		static const uint8_t br[] = {1, 1, 1};
		run_case(128, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x0308, 0x1F1E6};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(129, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x06DD};
		static const uint8_t br[] = {1, 1, 1};
		run_case(130, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x0308, 0x06DD};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(131, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x0903};
		static const uint8_t br[] = {1, 0, 1};
		run_case(132, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x0308, 0x0903};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(133, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x1100};
		static const uint8_t br[] = {1, 1, 1};
		run_case(134, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x0308, 0x1100};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(135, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x1160};
		static const uint8_t br[] = {1, 1, 1};
		run_case(136, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x0308, 0x1160};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(137, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x11A8};
		static const uint8_t br[] = {1, 1, 1};
		run_case(138, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x0308, 0x11A8};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(139, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0xAC00};
		static const uint8_t br[] = {1, 1, 1};
		run_case(140, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x0308, 0xAC00};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(141, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0xAC01};
		static const uint8_t br[] = {1, 1, 1};
		run_case(142, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x0308, 0xAC01};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(143, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x0915};
		static const uint8_t br[] = {1, 1, 1};
		run_case(144, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x0308, 0x0915};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(145, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x00A9};
		static const uint8_t br[] = {1, 1, 1};
		run_case(146, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x0308, 0x00A9};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(147, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x0020};
		static const uint8_t br[] = {1, 1, 1};
		run_case(148, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x0308, 0x0020};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(149, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x0378};
		static const uint8_t br[] = {1, 1, 1};
		run_case(150, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x094D, 0x0308, 0x0378};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(151, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x000D};
		static const uint8_t br[] = {1, 1, 1};
		run_case(152, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x0308, 0x000D};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(153, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x000A};
		static const uint8_t br[] = {1, 1, 1};
		run_case(154, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x0308, 0x000A};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(155, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x0000};
		static const uint8_t br[] = {1, 1, 1};
		run_case(156, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x0308, 0x0000};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(157, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x094D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(158, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x0308, 0x094D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(159, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x0300};
		static const uint8_t br[] = {1, 0, 1};
		run_case(160, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x0308, 0x0300};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(161, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x200C};
		static const uint8_t br[] = {1, 0, 1};
		run_case(162, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x0308, 0x200C};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(163, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x200D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(164, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x0308, 0x200D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(165, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x1F1E6};
		static const uint8_t br[] = {1, 1, 1};
		run_case(166, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x0308, 0x1F1E6};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(167, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x06DD};
		static const uint8_t br[] = {1, 1, 1};
		run_case(168, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x0308, 0x06DD};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(169, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x0903};
		static const uint8_t br[] = {1, 0, 1};
		run_case(170, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x0308, 0x0903};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(171, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x1100};
		static const uint8_t br[] = {1, 1, 1};
		run_case(172, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x0308, 0x1100};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(173, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x1160};
		static const uint8_t br[] = {1, 1, 1};
		run_case(174, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x0308, 0x1160};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(175, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x11A8};
		static const uint8_t br[] = {1, 1, 1};
		run_case(176, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x0308, 0x11A8};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(177, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0xAC00};
		static const uint8_t br[] = {1, 1, 1};
		run_case(178, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x0308, 0xAC00};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(179, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0xAC01};
		static const uint8_t br[] = {1, 1, 1};
		run_case(180, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x0308, 0xAC01};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(181, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x0915};
		static const uint8_t br[] = {1, 1, 1};
		run_case(182, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x0308, 0x0915};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(183, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x00A9};
		static const uint8_t br[] = {1, 1, 1};
		run_case(184, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x0308, 0x00A9};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(185, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x0020};
		static const uint8_t br[] = {1, 1, 1};
		run_case(186, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x0308, 0x0020};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(187, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x0378};
		static const uint8_t br[] = {1, 1, 1};
		run_case(188, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0300, 0x0308, 0x0378};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(189, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x000D};
		static const uint8_t br[] = {1, 1, 1};
		run_case(190, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x0308, 0x000D};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(191, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x000A};
		static const uint8_t br[] = {1, 1, 1};
		run_case(192, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x0308, 0x000A};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(193, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x0000};
		static const uint8_t br[] = {1, 1, 1};
		run_case(194, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x0308, 0x0000};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(195, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x094D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(196, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x0308, 0x094D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(197, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x0300};
		static const uint8_t br[] = {1, 0, 1};
		run_case(198, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x0308, 0x0300};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(199, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x200C};
		static const uint8_t br[] = {1, 0, 1};
		run_case(200, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x0308, 0x200C};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(201, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x200D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(202, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x0308, 0x200D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(203, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x1F1E6};
		static const uint8_t br[] = {1, 1, 1};
		run_case(204, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x0308, 0x1F1E6};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(205, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x06DD};
		static const uint8_t br[] = {1, 1, 1};
		run_case(206, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x0308, 0x06DD};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(207, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x0903};
		static const uint8_t br[] = {1, 0, 1};
		run_case(208, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x0308, 0x0903};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(209, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x1100};
		static const uint8_t br[] = {1, 1, 1};
		run_case(210, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x0308, 0x1100};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(211, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x1160};
		static const uint8_t br[] = {1, 1, 1};
		run_case(212, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x0308, 0x1160};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(213, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x11A8};
		static const uint8_t br[] = {1, 1, 1};
		run_case(214, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x0308, 0x11A8};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(215, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0xAC00};
		static const uint8_t br[] = {1, 1, 1};
		run_case(216, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x0308, 0xAC00};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(217, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0xAC01};
		static const uint8_t br[] = {1, 1, 1};
		run_case(218, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x0308, 0xAC01};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(219, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x0915};
		static const uint8_t br[] = {1, 1, 1};
		run_case(220, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x0308, 0x0915};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(221, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x00A9};
		static const uint8_t br[] = {1, 1, 1};
		run_case(222, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x0308, 0x00A9};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(223, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x0020};
		static const uint8_t br[] = {1, 1, 1};
		run_case(224, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x0308, 0x0020};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(225, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x0378};
		static const uint8_t br[] = {1, 1, 1};
		run_case(226, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200C, 0x0308, 0x0378};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(227, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x000D};
		static const uint8_t br[] = {1, 1, 1};
		run_case(228, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x0308, 0x000D};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(229, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x000A};
		static const uint8_t br[] = {1, 1, 1};
		run_case(230, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x0308, 0x000A};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(231, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x0000};
		static const uint8_t br[] = {1, 1, 1};
		run_case(232, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x0308, 0x0000};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(233, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x094D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(234, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x0308, 0x094D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(235, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x0300};
		static const uint8_t br[] = {1, 0, 1};
		run_case(236, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x0308, 0x0300};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(237, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x200C};
		static const uint8_t br[] = {1, 0, 1};
		run_case(238, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x0308, 0x200C};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(239, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x200D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(240, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x0308, 0x200D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(241, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x1F1E6};
		static const uint8_t br[] = {1, 1, 1};
		run_case(242, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x0308, 0x1F1E6};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(243, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x06DD};
		static const uint8_t br[] = {1, 1, 1};
		run_case(244, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x0308, 0x06DD};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(245, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x0903};
		static const uint8_t br[] = {1, 0, 1};
		run_case(246, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x0308, 0x0903};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(247, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x1100};
		static const uint8_t br[] = {1, 1, 1};
		run_case(248, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x0308, 0x1100};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(249, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x1160};
		static const uint8_t br[] = {1, 1, 1};
		run_case(250, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x0308, 0x1160};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(251, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x11A8};
		static const uint8_t br[] = {1, 1, 1};
		run_case(252, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x0308, 0x11A8};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(253, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0xAC00};
		static const uint8_t br[] = {1, 1, 1};
		run_case(254, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x0308, 0xAC00};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(255, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0xAC01};
		static const uint8_t br[] = {1, 1, 1};
		run_case(256, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x0308, 0xAC01};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(257, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x0915};
		static const uint8_t br[] = {1, 1, 1};
		run_case(258, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x0308, 0x0915};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(259, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x00A9};
		static const uint8_t br[] = {1, 1, 1};
		run_case(260, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x0308, 0x00A9};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(261, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x0020};
		static const uint8_t br[] = {1, 1, 1};
		run_case(262, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x0308, 0x0020};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(263, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x0378};
		static const uint8_t br[] = {1, 1, 1};
		run_case(264, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x200D, 0x0308, 0x0378};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(265, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x000D};
		static const uint8_t br[] = {1, 1, 1};
		run_case(266, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x0308, 0x000D};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(267, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x000A};
		static const uint8_t br[] = {1, 1, 1};
		run_case(268, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x0308, 0x000A};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(269, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x0000};
		static const uint8_t br[] = {1, 1, 1};
		run_case(270, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x0308, 0x0000};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(271, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x094D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(272, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x0308, 0x094D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(273, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x0300};
		static const uint8_t br[] = {1, 0, 1};
		run_case(274, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x0308, 0x0300};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(275, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x200C};
		static const uint8_t br[] = {1, 0, 1};
		run_case(276, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x0308, 0x200C};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(277, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x200D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(278, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x0308, 0x200D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(279, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x1F1E6};
		static const uint8_t br[] = {1, 0, 1};
		run_case(280, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x0308, 0x1F1E6};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(281, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x06DD};
		static const uint8_t br[] = {1, 1, 1};
		run_case(282, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x0308, 0x06DD};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(283, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x0903};
		static const uint8_t br[] = {1, 0, 1};
		run_case(284, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x0308, 0x0903};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(285, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x1100};
		static const uint8_t br[] = {1, 1, 1};
		run_case(286, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x0308, 0x1100};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(287, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x1160};
		static const uint8_t br[] = {1, 1, 1};
		run_case(288, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x0308, 0x1160};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(289, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x11A8};
		static const uint8_t br[] = {1, 1, 1};
		run_case(290, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x0308, 0x11A8};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(291, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0xAC00};
		static const uint8_t br[] = {1, 1, 1};
		run_case(292, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x0308, 0xAC00};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(293, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0xAC01};
		static const uint8_t br[] = {1, 1, 1};
		run_case(294, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x0308, 0xAC01};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(295, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x0915};
		static const uint8_t br[] = {1, 1, 1};
		run_case(296, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x0308, 0x0915};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(297, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x00A9};
		static const uint8_t br[] = {1, 1, 1};
		run_case(298, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x0308, 0x00A9};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(299, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x0020};
		static const uint8_t br[] = {1, 1, 1};
		run_case(300, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x0308, 0x0020};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(301, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x0378};
		static const uint8_t br[] = {1, 1, 1};
		run_case(302, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1F1E6, 0x0308, 0x0378};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(303, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x000D};
		static const uint8_t br[] = {1, 1, 1};
		run_case(304, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x0308, 0x000D};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(305, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x000A};
		static const uint8_t br[] = {1, 1, 1};
		run_case(306, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x0308, 0x000A};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(307, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x0000};
		static const uint8_t br[] = {1, 1, 1};
		run_case(308, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x0308, 0x0000};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(309, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x094D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(310, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x0308, 0x094D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(311, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x0300};
		static const uint8_t br[] = {1, 0, 1};
		run_case(312, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x0308, 0x0300};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(313, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x200C};
		static const uint8_t br[] = {1, 0, 1};
		run_case(314, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x0308, 0x200C};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(315, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x200D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(316, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x0308, 0x200D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(317, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x1F1E6};
		static const uint8_t br[] = {1, 0, 1};
		run_case(318, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x0308, 0x1F1E6};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(319, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x06DD};
		static const uint8_t br[] = {1, 0, 1};
		run_case(320, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x0308, 0x06DD};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(321, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x0903};
		static const uint8_t br[] = {1, 0, 1};
		run_case(322, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x0308, 0x0903};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(323, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x1100};
		static const uint8_t br[] = {1, 0, 1};
		run_case(324, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x0308, 0x1100};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(325, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x1160};
		static const uint8_t br[] = {1, 0, 1};
		run_case(326, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x0308, 0x1160};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(327, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x11A8};
		static const uint8_t br[] = {1, 0, 1};
		run_case(328, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x0308, 0x11A8};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(329, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0xAC00};
		static const uint8_t br[] = {1, 0, 1};
		run_case(330, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x0308, 0xAC00};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(331, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0xAC01};
		static const uint8_t br[] = {1, 0, 1};
		run_case(332, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x0308, 0xAC01};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(333, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x0915};
		static const uint8_t br[] = {1, 0, 1};
		run_case(334, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x0308, 0x0915};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(335, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x00A9};
		static const uint8_t br[] = {1, 0, 1};
		run_case(336, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x0308, 0x00A9};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(337, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x0020};
		static const uint8_t br[] = {1, 0, 1};
		run_case(338, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x0308, 0x0020};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(339, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x0378};
		static const uint8_t br[] = {1, 0, 1};
		run_case(340, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x06DD, 0x0308, 0x0378};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(341, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x000D};
		static const uint8_t br[] = {1, 1, 1};
		run_case(342, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x0308, 0x000D};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(343, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x000A};
		static const uint8_t br[] = {1, 1, 1};
		run_case(344, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x0308, 0x000A};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(345, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x0000};
		static const uint8_t br[] = {1, 1, 1};
		run_case(346, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x0308, 0x0000};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(347, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x094D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(348, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x0308, 0x094D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(349, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x0300};
		static const uint8_t br[] = {1, 0, 1};
		run_case(350, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x0308, 0x0300};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(351, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x200C};
		static const uint8_t br[] = {1, 0, 1};
		run_case(352, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x0308, 0x200C};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(353, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x200D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(354, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x0308, 0x200D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(355, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x1F1E6};
		static const uint8_t br[] = {1, 1, 1};
		run_case(356, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x0308, 0x1F1E6};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(357, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x06DD};
		static const uint8_t br[] = {1, 1, 1};
		run_case(358, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x0308, 0x06DD};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(359, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x0903};
		static const uint8_t br[] = {1, 0, 1};
		run_case(360, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x0308, 0x0903};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(361, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x1100};
		static const uint8_t br[] = {1, 1, 1};
		run_case(362, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x0308, 0x1100};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(363, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x1160};
		static const uint8_t br[] = {1, 1, 1};
		run_case(364, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x0308, 0x1160};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(365, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x11A8};
		static const uint8_t br[] = {1, 1, 1};
		run_case(366, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x0308, 0x11A8};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(367, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0xAC00};
		static const uint8_t br[] = {1, 1, 1};
		run_case(368, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x0308, 0xAC00};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(369, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0xAC01};
		static const uint8_t br[] = {1, 1, 1};
		run_case(370, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x0308, 0xAC01};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(371, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x0915};
		static const uint8_t br[] = {1, 1, 1};
		run_case(372, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x0308, 0x0915};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(373, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x00A9};
		static const uint8_t br[] = {1, 1, 1};
		run_case(374, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x0308, 0x00A9};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(375, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x0020};
		static const uint8_t br[] = {1, 1, 1};
		run_case(376, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x0308, 0x0020};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(377, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x0378};
		static const uint8_t br[] = {1, 1, 1};
		run_case(378, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0903, 0x0308, 0x0378};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(379, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x000D};
		static const uint8_t br[] = {1, 1, 1};
		run_case(380, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x0308, 0x000D};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(381, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x000A};
		static const uint8_t br[] = {1, 1, 1};
		run_case(382, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x0308, 0x000A};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(383, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x0000};
		static const uint8_t br[] = {1, 1, 1};
		run_case(384, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x0308, 0x0000};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(385, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x094D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(386, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x0308, 0x094D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(387, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x0300};
		static const uint8_t br[] = {1, 0, 1};
		run_case(388, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x0308, 0x0300};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(389, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x200C};
		static const uint8_t br[] = {1, 0, 1};
		run_case(390, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x0308, 0x200C};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(391, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x200D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(392, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x0308, 0x200D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(393, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x1F1E6};
		static const uint8_t br[] = {1, 1, 1};
		run_case(394, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x0308, 0x1F1E6};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(395, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x06DD};
		static const uint8_t br[] = {1, 1, 1};
		run_case(396, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x0308, 0x06DD};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(397, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x0903};
		static const uint8_t br[] = {1, 0, 1};
		run_case(398, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x0308, 0x0903};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(399, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x1100};
		static const uint8_t br[] = {1, 0, 1};
		run_case(400, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x0308, 0x1100};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(401, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x1160};
		static const uint8_t br[] = {1, 0, 1};
		run_case(402, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x0308, 0x1160};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(403, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x11A8};
		static const uint8_t br[] = {1, 1, 1};
		run_case(404, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x0308, 0x11A8};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(405, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0xAC00};
		static const uint8_t br[] = {1, 0, 1};
		run_case(406, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x0308, 0xAC00};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(407, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0xAC01};
		static const uint8_t br[] = {1, 0, 1};
		run_case(408, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x0308, 0xAC01};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(409, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x0915};
		static const uint8_t br[] = {1, 1, 1};
		run_case(410, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x0308, 0x0915};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(411, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x00A9};
		static const uint8_t br[] = {1, 1, 1};
		run_case(412, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x0308, 0x00A9};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(413, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x0020};
		static const uint8_t br[] = {1, 1, 1};
		run_case(414, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x0308, 0x0020};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(415, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x0378};
		static const uint8_t br[] = {1, 1, 1};
		run_case(416, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x0308, 0x0378};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(417, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x000D};
		static const uint8_t br[] = {1, 1, 1};
		run_case(418, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x0308, 0x000D};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(419, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x000A};
		static const uint8_t br[] = {1, 1, 1};
		run_case(420, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x0308, 0x000A};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(421, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x0000};
		static const uint8_t br[] = {1, 1, 1};
		run_case(422, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x0308, 0x0000};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(423, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x094D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(424, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x0308, 0x094D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(425, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x0300};
		static const uint8_t br[] = {1, 0, 1};
		run_case(426, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x0308, 0x0300};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(427, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x200C};
		static const uint8_t br[] = {1, 0, 1};
		run_case(428, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x0308, 0x200C};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(429, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x200D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(430, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x0308, 0x200D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(431, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x1F1E6};
		static const uint8_t br[] = {1, 1, 1};
		run_case(432, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x0308, 0x1F1E6};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(433, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x06DD};
		static const uint8_t br[] = {1, 1, 1};
		run_case(434, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x0308, 0x06DD};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(435, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x0903};
		static const uint8_t br[] = {1, 0, 1};
		run_case(436, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x0308, 0x0903};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(437, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x1100};
		static const uint8_t br[] = {1, 1, 1};
		run_case(438, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x0308, 0x1100};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(439, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x1160};
		static const uint8_t br[] = {1, 0, 1};
		run_case(440, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x0308, 0x1160};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(441, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x11A8};
		static const uint8_t br[] = {1, 0, 1};
		run_case(442, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x0308, 0x11A8};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(443, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0xAC00};
		static const uint8_t br[] = {1, 1, 1};
		run_case(444, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x0308, 0xAC00};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(445, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0xAC01};
		static const uint8_t br[] = {1, 1, 1};
		run_case(446, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x0308, 0xAC01};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(447, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x0915};
		static const uint8_t br[] = {1, 1, 1};
		run_case(448, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x0308, 0x0915};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(449, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x00A9};
		static const uint8_t br[] = {1, 1, 1};
		run_case(450, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x0308, 0x00A9};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(451, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x0020};
		static const uint8_t br[] = {1, 1, 1};
		run_case(452, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x0308, 0x0020};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(453, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x0378};
		static const uint8_t br[] = {1, 1, 1};
		run_case(454, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x1160, 0x0308, 0x0378};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(455, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x000D};
		static const uint8_t br[] = {1, 1, 1};
		run_case(456, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x0308, 0x000D};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(457, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x000A};
		static const uint8_t br[] = {1, 1, 1};
		run_case(458, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x0308, 0x000A};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(459, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x0000};
		static const uint8_t br[] = {1, 1, 1};
		run_case(460, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x0308, 0x0000};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(461, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x094D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(462, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x0308, 0x094D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(463, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x0300};
		static const uint8_t br[] = {1, 0, 1};
		run_case(464, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x0308, 0x0300};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(465, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x200C};
		static const uint8_t br[] = {1, 0, 1};
		run_case(466, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x0308, 0x200C};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(467, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x200D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(468, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x0308, 0x200D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(469, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x1F1E6};
		static const uint8_t br[] = {1, 1, 1};
		run_case(470, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x0308, 0x1F1E6};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(471, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x06DD};
		static const uint8_t br[] = {1, 1, 1};
		run_case(472, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x0308, 0x06DD};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(473, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x0903};
		static const uint8_t br[] = {1, 0, 1};
		run_case(474, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x0308, 0x0903};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(475, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x1100};
		static const uint8_t br[] = {1, 1, 1};
		run_case(476, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x0308, 0x1100};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(477, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x1160};
		static const uint8_t br[] = {1, 1, 1};
		run_case(478, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x0308, 0x1160};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(479, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x11A8};
		static const uint8_t br[] = {1, 0, 1};
		run_case(480, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x0308, 0x11A8};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(481, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0xAC00};
		static const uint8_t br[] = {1, 1, 1};
		run_case(482, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x0308, 0xAC00};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(483, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0xAC01};
		static const uint8_t br[] = {1, 1, 1};
		run_case(484, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x0308, 0xAC01};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(485, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x0915};
		static const uint8_t br[] = {1, 1, 1};
		run_case(486, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x0308, 0x0915};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(487, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x00A9};
		static const uint8_t br[] = {1, 1, 1};
		run_case(488, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x0308, 0x00A9};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(489, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x0020};
		static const uint8_t br[] = {1, 1, 1};
		run_case(490, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x0308, 0x0020};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(491, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x0378};
		static const uint8_t br[] = {1, 1, 1};
		run_case(492, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x11A8, 0x0308, 0x0378};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(493, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x000D};
		static const uint8_t br[] = {1, 1, 1};
		run_case(494, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x0308, 0x000D};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(495, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x000A};
		static const uint8_t br[] = {1, 1, 1};
		run_case(496, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x0308, 0x000A};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(497, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x0000};
		static const uint8_t br[] = {1, 1, 1};
		run_case(498, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x0308, 0x0000};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(499, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x094D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(500, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x0308, 0x094D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(501, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x0300};
		static const uint8_t br[] = {1, 0, 1};
		run_case(502, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x0308, 0x0300};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(503, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x200C};
		static const uint8_t br[] = {1, 0, 1};
		run_case(504, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x0308, 0x200C};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(505, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x200D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(506, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x0308, 0x200D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(507, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x1F1E6};
		static const uint8_t br[] = {1, 1, 1};
		run_case(508, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x0308, 0x1F1E6};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(509, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x06DD};
		static const uint8_t br[] = {1, 1, 1};
		run_case(510, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x0308, 0x06DD};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(511, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x0903};
		static const uint8_t br[] = {1, 0, 1};
		run_case(512, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x0308, 0x0903};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(513, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x1100};
		static const uint8_t br[] = {1, 1, 1};
		run_case(514, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x0308, 0x1100};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(515, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x1160};
		static const uint8_t br[] = {1, 0, 1};
		run_case(516, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x0308, 0x1160};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(517, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x11A8};
		static const uint8_t br[] = {1, 0, 1};
		run_case(518, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x0308, 0x11A8};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(519, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0xAC00};
		static const uint8_t br[] = {1, 1, 1};
		run_case(520, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x0308, 0xAC00};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(521, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0xAC01};
		static const uint8_t br[] = {1, 1, 1};
		run_case(522, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x0308, 0xAC01};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(523, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x0915};
		static const uint8_t br[] = {1, 1, 1};
		run_case(524, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x0308, 0x0915};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(525, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x00A9};
		static const uint8_t br[] = {1, 1, 1};
		run_case(526, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x0308, 0x00A9};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(527, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x0020};
		static const uint8_t br[] = {1, 1, 1};
		run_case(528, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x0308, 0x0020};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(529, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x0378};
		static const uint8_t br[] = {1, 1, 1};
		run_case(530, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x0308, 0x0378};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(531, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x000D};
		static const uint8_t br[] = {1, 1, 1};
		run_case(532, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x0308, 0x000D};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(533, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x000A};
		static const uint8_t br[] = {1, 1, 1};
		run_case(534, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x0308, 0x000A};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(535, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x0000};
		static const uint8_t br[] = {1, 1, 1};
		run_case(536, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x0308, 0x0000};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(537, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x094D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(538, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x0308, 0x094D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(539, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x0300};
		static const uint8_t br[] = {1, 0, 1};
		run_case(540, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x0308, 0x0300};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(541, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x200C};
		static const uint8_t br[] = {1, 0, 1};
		run_case(542, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x0308, 0x200C};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(543, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x200D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(544, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x0308, 0x200D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(545, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x1F1E6};
		static const uint8_t br[] = {1, 1, 1};
		run_case(546, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x0308, 0x1F1E6};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(547, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x06DD};
		static const uint8_t br[] = {1, 1, 1};
		run_case(548, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x0308, 0x06DD};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(549, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x0903};
		static const uint8_t br[] = {1, 0, 1};
		run_case(550, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x0308, 0x0903};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(551, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x1100};
		static const uint8_t br[] = {1, 1, 1};
		run_case(552, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x0308, 0x1100};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(553, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x1160};
		static const uint8_t br[] = {1, 1, 1};
		run_case(554, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x0308, 0x1160};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(555, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x11A8};
		static const uint8_t br[] = {1, 0, 1};
		run_case(556, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x0308, 0x11A8};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(557, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0xAC00};
		static const uint8_t br[] = {1, 1, 1};
		run_case(558, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x0308, 0xAC00};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(559, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0xAC01};
		static const uint8_t br[] = {1, 1, 1};
		run_case(560, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x0308, 0xAC01};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(561, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x0915};
		static const uint8_t br[] = {1, 1, 1};
		run_case(562, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x0308, 0x0915};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(563, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x00A9};
		static const uint8_t br[] = {1, 1, 1};
		run_case(564, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x0308, 0x00A9};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(565, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x0020};
		static const uint8_t br[] = {1, 1, 1};
		run_case(566, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x0308, 0x0020};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(567, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x0378};
		static const uint8_t br[] = {1, 1, 1};
		run_case(568, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x0308, 0x0378};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(569, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x000D};
		static const uint8_t br[] = {1, 1, 1};
		run_case(570, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x0308, 0x000D};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(571, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x000A};
		static const uint8_t br[] = {1, 1, 1};
		run_case(572, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x0308, 0x000A};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(573, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x0000};
		static const uint8_t br[] = {1, 1, 1};
		run_case(574, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x0308, 0x0000};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(575, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x094D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(576, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x0308, 0x094D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(577, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x0300};
		static const uint8_t br[] = {1, 0, 1};
		run_case(578, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x0308, 0x0300};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(579, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x200C};
		static const uint8_t br[] = {1, 0, 1};
		run_case(580, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x0308, 0x200C};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(581, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x200D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(582, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x0308, 0x200D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(583, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x1F1E6};
		static const uint8_t br[] = {1, 1, 1};
		run_case(584, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x0308, 0x1F1E6};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(585, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x06DD};
		static const uint8_t br[] = {1, 1, 1};
		run_case(586, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x0308, 0x06DD};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(587, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x0903};
		static const uint8_t br[] = {1, 0, 1};
		run_case(588, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x0308, 0x0903};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(589, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x1100};
		static const uint8_t br[] = {1, 1, 1};
		run_case(590, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x0308, 0x1100};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(591, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x1160};
		static const uint8_t br[] = {1, 1, 1};
		run_case(592, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x0308, 0x1160};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(593, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x11A8};
		static const uint8_t br[] = {1, 1, 1};
		run_case(594, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x0308, 0x11A8};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(595, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0xAC00};
		static const uint8_t br[] = {1, 1, 1};
		run_case(596, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x0308, 0xAC00};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(597, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0xAC01};
		static const uint8_t br[] = {1, 1, 1};
		run_case(598, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x0308, 0xAC01};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(599, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x0915};
		static const uint8_t br[] = {1, 1, 1};
		run_case(600, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x0308, 0x0915};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(601, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x00A9};
		static const uint8_t br[] = {1, 1, 1};
		run_case(602, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x0308, 0x00A9};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(603, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x0020};
		static const uint8_t br[] = {1, 1, 1};
		run_case(604, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x0308, 0x0020};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(605, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x0378};
		static const uint8_t br[] = {1, 1, 1};
		run_case(606, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x0308, 0x0378};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(607, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x000D};
		static const uint8_t br[] = {1, 1, 1};
		run_case(608, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x0308, 0x000D};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(609, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x000A};
		static const uint8_t br[] = {1, 1, 1};
		run_case(610, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x0308, 0x000A};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(611, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x0000};
		static const uint8_t br[] = {1, 1, 1};
		run_case(612, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x0308, 0x0000};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(613, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x094D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(614, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x0308, 0x094D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(615, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x0300};
		static const uint8_t br[] = {1, 0, 1};
		run_case(616, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x0308, 0x0300};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(617, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x200C};
		static const uint8_t br[] = {1, 0, 1};
		run_case(618, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x0308, 0x200C};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(619, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x200D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(620, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x0308, 0x200D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(621, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x1F1E6};
		static const uint8_t br[] = {1, 1, 1};
		run_case(622, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x0308, 0x1F1E6};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(623, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x06DD};
		static const uint8_t br[] = {1, 1, 1};
		run_case(624, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x0308, 0x06DD};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(625, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x0903};
		static const uint8_t br[] = {1, 0, 1};
		run_case(626, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x0308, 0x0903};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(627, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x1100};
		static const uint8_t br[] = {1, 1, 1};
		run_case(628, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x0308, 0x1100};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(629, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x1160};
		static const uint8_t br[] = {1, 1, 1};
		run_case(630, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x0308, 0x1160};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(631, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x11A8};
		static const uint8_t br[] = {1, 1, 1};
		run_case(632, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x0308, 0x11A8};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(633, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0xAC00};
		static const uint8_t br[] = {1, 1, 1};
		run_case(634, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x0308, 0xAC00};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(635, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0xAC01};
		static const uint8_t br[] = {1, 1, 1};
		run_case(636, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x0308, 0xAC01};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(637, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x0915};
		static const uint8_t br[] = {1, 1, 1};
		run_case(638, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x0308, 0x0915};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(639, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x00A9};
		static const uint8_t br[] = {1, 1, 1};
		run_case(640, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x0308, 0x00A9};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(641, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x0020};
		static const uint8_t br[] = {1, 1, 1};
		run_case(642, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x0308, 0x0020};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(643, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x0378};
		static const uint8_t br[] = {1, 1, 1};
		run_case(644, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x00A9, 0x0308, 0x0378};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(645, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x000D};
		static const uint8_t br[] = {1, 1, 1};
		run_case(646, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x0308, 0x000D};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(647, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x000A};
		static const uint8_t br[] = {1, 1, 1};
		run_case(648, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x0308, 0x000A};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(649, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x0000};
		static const uint8_t br[] = {1, 1, 1};
		run_case(650, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x0308, 0x0000};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(651, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x094D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(652, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x0308, 0x094D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(653, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x0300};
		static const uint8_t br[] = {1, 0, 1};
		run_case(654, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x0308, 0x0300};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(655, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x200C};
		static const uint8_t br[] = {1, 0, 1};
		run_case(656, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x0308, 0x200C};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(657, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x200D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(658, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x0308, 0x200D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(659, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x1F1E6};
		static const uint8_t br[] = {1, 1, 1};
		run_case(660, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x0308, 0x1F1E6};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(661, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x06DD};
		static const uint8_t br[] = {1, 1, 1};
		run_case(662, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x0308, 0x06DD};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(663, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x0903};
		static const uint8_t br[] = {1, 0, 1};
		run_case(664, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x0308, 0x0903};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(665, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x1100};
		static const uint8_t br[] = {1, 1, 1};
		run_case(666, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x0308, 0x1100};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(667, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x1160};
		static const uint8_t br[] = {1, 1, 1};
		run_case(668, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x0308, 0x1160};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(669, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x11A8};
		static const uint8_t br[] = {1, 1, 1};
		run_case(670, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x0308, 0x11A8};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(671, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0xAC00};
		static const uint8_t br[] = {1, 1, 1};
		run_case(672, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x0308, 0xAC00};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(673, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0xAC01};
		static const uint8_t br[] = {1, 1, 1};
		run_case(674, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x0308, 0xAC01};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(675, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x0915};
		static const uint8_t br[] = {1, 1, 1};
		run_case(676, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x0308, 0x0915};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(677, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x00A9};
		static const uint8_t br[] = {1, 1, 1};
		run_case(678, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x0308, 0x00A9};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(679, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x0020};
		static const uint8_t br[] = {1, 1, 1};
		run_case(680, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x0308, 0x0020};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(681, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x0378};
		static const uint8_t br[] = {1, 1, 1};
		run_case(682, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x0308, 0x0378};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(683, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x000D};
		static const uint8_t br[] = {1, 1, 1};
		run_case(684, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x0308, 0x000D};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(685, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x000A};
		static const uint8_t br[] = {1, 1, 1};
		run_case(686, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x0308, 0x000A};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(687, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x0000};
		static const uint8_t br[] = {1, 1, 1};
		run_case(688, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x0308, 0x0000};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(689, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x094D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(690, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x0308, 0x094D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(691, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x0300};
		static const uint8_t br[] = {1, 0, 1};
		run_case(692, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x0308, 0x0300};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(693, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x200C};
		static const uint8_t br[] = {1, 0, 1};
		run_case(694, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x0308, 0x200C};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(695, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x200D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(696, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x0308, 0x200D};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(697, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x1F1E6};
		static const uint8_t br[] = {1, 1, 1};
		run_case(698, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x0308, 0x1F1E6};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(699, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x06DD};
		static const uint8_t br[] = {1, 1, 1};
		run_case(700, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x0308, 0x06DD};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(701, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x0903};
		static const uint8_t br[] = {1, 0, 1};
		run_case(702, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x0308, 0x0903};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(703, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x1100};
		static const uint8_t br[] = {1, 1, 1};
		run_case(704, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x0308, 0x1100};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(705, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x1160};
		static const uint8_t br[] = {1, 1, 1};
		run_case(706, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x0308, 0x1160};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(707, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x11A8};
		static const uint8_t br[] = {1, 1, 1};
		run_case(708, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x0308, 0x11A8};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(709, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0xAC00};
		static const uint8_t br[] = {1, 1, 1};
		run_case(710, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x0308, 0xAC00};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(711, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0xAC01};
		static const uint8_t br[] = {1, 1, 1};
		run_case(712, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x0308, 0xAC01};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(713, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x0915};
		static const uint8_t br[] = {1, 1, 1};
		run_case(714, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x0308, 0x0915};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(715, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x00A9};
		static const uint8_t br[] = {1, 1, 1};
		run_case(716, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x0308, 0x00A9};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(717, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x0020};
		static const uint8_t br[] = {1, 1, 1};
		run_case(718, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x0308, 0x0020};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(719, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x0378};
		static const uint8_t br[] = {1, 1, 1};
		run_case(720, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0378, 0x0308, 0x0378};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(721, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {
			0x000D, 0x000A, 0x0061, 0x000A, 0x0308};
		static const uint8_t br[] = {1, 0, 1, 1, 1, 1};
		run_case(722, cps, 5, br);
	}
	{
		static const uint32_t cps[] = {0x0061, 0x0308};
		static const uint8_t br[] = {1, 0, 1};
		run_case(723, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0020, 0x200D, 0x0646};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(724, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0646, 0x200D, 0x0020};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(725, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1100, 0x1100};
		static const uint8_t br[] = {1, 0, 1};
		run_case(726, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0xAC00, 0x11A8, 0x1100};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(727, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0xAC01, 0x11A8, 0x1100};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(728, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {
			0x1F1E6, 0x1F1E7, 0x1F1E8, 0x0062};
		static const uint8_t br[] = {1, 0, 1, 1, 1};
		run_case(729, cps, 4, br);
	}
	{
		static const uint32_t cps[] = {
			0x0061, 0x1F1E6, 0x1F1E7, 0x1F1E8, 0x0062};
		static const uint8_t br[] = {1, 1, 0, 1, 1, 1};
		run_case(730, cps, 5, br);
	}
	{
		static const uint32_t cps[] = {
			0x0061, 0x1F1E6, 0x1F1E7, 0x200D, 0x1F1E8, 0x0062};
		static const uint8_t br[] = {1, 1, 0, 0, 1, 1, 1};
		run_case(731, cps, 6, br);
	}
	{
		static const uint32_t cps[] = {
			0x0061, 0x1F1E6, 0x200D, 0x1F1E7, 0x1F1E8, 0x0062};
		static const uint8_t br[] = {1, 1, 0, 1, 0, 1, 1};
		run_case(732, cps, 6, br);
	}
	{
		static const uint32_t cps[] = {
			0x0061, 0x1F1E6, 0x1F1E7, 0x1F1E8, 0x1F1E9, 0x0062};
		static const uint8_t br[] = {1, 1, 0, 1, 0, 1, 1};
		run_case(733, cps, 6, br);
	}
	{
		static const uint32_t cps[] = {0x0061, 0x200D};
		static const uint8_t br[] = {1, 0, 1};
		run_case(734, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0061, 0x0308, 0x0062};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(735, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0061, 0x0903, 0x0062};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(736, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0061, 0x0600, 0x0062};
		static const uint8_t br[] = {1, 1, 0, 1};
		run_case(737, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x1F476, 0x1F3FF, 0x1F476};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(738, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0061, 0x1F3FF, 0x1F476};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(739, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {
			0x0061, 0x1F3FF, 0x1F476, 0x200D, 0x1F6D1};
		static const uint8_t br[] = {1, 0, 1, 0, 0, 1};
		run_case(740, cps, 5, br);
	}
	{
		static const uint32_t cps[] = {
			0x1F476, 0x1F3FF, 0x0308, 0x200D, 0x1F476, 0x1F3FF};
		static const uint8_t br[] = {1, 0, 0, 0, 0, 0, 1};
		run_case(741, cps, 6, br);
	}
	{
		static const uint32_t cps[] = {0x1F6D1, 0x200D, 0x1F6D1};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(742, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0061, 0x200D, 0x1F6D1};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(743, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x2701, 0x200D, 0x2701};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(744, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0061, 0x200D, 0x2701};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(745, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x0924};
		static const uint8_t br[] = {1, 1, 1};
		run_case(746, cps, 2, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x094D, 0x0924};
		static const uint8_t br[] = {1, 0, 0, 1};
		run_case(747, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {
			0x0915, 0x094D, 0x094D, 0x0924};
		static const uint8_t br[] = {1, 0, 0, 0, 1};
		run_case(748, cps, 4, br);
	}
	{
		static const uint32_t cps[] = {
			0x0915, 0x094D, 0x200D, 0x0924};
		static const uint8_t br[] = {1, 0, 0, 0, 1};
		run_case(749, cps, 4, br);
	}
	{
		static const uint32_t cps[] = {
			0x0915, 0x093C, 0x200D, 0x094D, 0x0924};
		static const uint8_t br[] = {1, 0, 0, 0, 0, 1};
		run_case(750, cps, 5, br);
	}
	{
		static const uint32_t cps[] = {
			0x0915, 0x093C, 0x094D, 0x200D, 0x0924};
		static const uint8_t br[] = {1, 0, 0, 0, 0, 1};
		run_case(751, cps, 5, br);
	}
	{
		static const uint32_t cps[] = {
			0x0915, 0x094D, 0x0924, 0x094D, 0x092F};
		static const uint8_t br[] = {1, 0, 0, 0, 0, 1};
		run_case(752, cps, 5, br);
	}
	{
		static const uint32_t cps[] = {0x0915, 0x094D, 0x0061};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(753, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x0061, 0x094D, 0x0924};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(754, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {0x003F, 0x094D, 0x0924};
		static const uint8_t br[] = {1, 0, 1, 1};
		run_case(755, cps, 3, br);
	}
	{
		static const uint32_t cps[] = {
			0x0915, 0x094D, 0x094D, 0x0924};
		static const uint8_t br[] = {1, 0, 0, 0, 1};
		run_case(756, cps, 4, br);
	}
	{
		static const uint32_t cps[] = {
			0x0AB8, 0x0AFB, 0x0ACD, 0x0AB8, 0x0AFB};
		static const uint8_t br[] = {1, 0, 0, 0, 0, 1};
		run_case(757, cps, 5, br);
	}
	{
		static const uint32_t cps[] = {
			0x1019, 0x1039, 0x1018, 0x102C, 0x1037};
		static const uint8_t br[] = {1, 0, 0, 1, 0, 1};
		run_case(758, cps, 5, br);
	}
	{
		static const uint32_t cps[] = {
			0x1004, 0x103A, 0x1039, 0x1011, 0x1039, 0x1011};
		static const uint8_t br[] = {1, 0, 0, 0, 0, 0, 1};
		run_case(759, cps, 6, br);
	}
	{
		static const uint32_t cps[] = {
			0x1B12,
			0x1B01,
			0x1B32,
			0x1B44,
			0x1B2F,
			0x1B32,
			0x1B44,
			0x1B22,
			0x1B44,
			0x1B2C,
			0x1B32,
			0x1B44,
			0x1B22,
			0x1B38};
		static const uint8_t br[] = {
			1, 0, 1, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 1};
		run_case(760, cps, 14, br);
	}
	{
		static const uint32_t cps[] = {
			0x179F, 0x17D2, 0x178F, 0x17D2, 0x179A, 0x17B8};
		static const uint8_t br[] = {1, 0, 0, 0, 0, 0, 1};
		run_case(761, cps, 6, br);
	}
	{
		static const uint32_t cps[] = {
			0x1B26, 0x1B17, 0x1B44, 0x1B13};
		static const uint8_t br[] = {1, 1, 0, 0, 1};
		run_case(762, cps, 4, br);
	}
	{
		static const uint32_t cps[] = {
			0x1B27, 0x1B13, 0x1B44, 0x1B0B, 0x1B0B, 0x1B04};
		static const uint8_t br[] = {1, 1, 0, 0, 1, 0, 1};
		run_case(763, cps, 6, br);
	}
	{
		static const uint32_t cps[] = {
			0x1795, 0x17D2, 0x17AF, 0x1798};
		static const uint8_t br[] = {1, 0, 0, 1, 1};
		run_case(764, cps, 4, br);
	}
	{
		static const uint32_t cps[] = {
			0x17A0, 0x17D2, 0x17AB, 0x1791, 0x17D0, 0x1799};
		static const uint8_t br[] = {1, 0, 0, 1, 0, 1, 1};
		run_case(765, cps, 6, br);
	}
	printf("PASS UAX #29 GraphemeBreakTest (766 cases)\n");
	return 0;
}
