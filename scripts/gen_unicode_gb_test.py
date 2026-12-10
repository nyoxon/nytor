#!/usr/bin/env python3
"""Generate C conformance test for UAX #29 grapheme cluster boundaries.

Reads unicode17/GraphemeBreakTest.txt (Unicode 17.0.0) and writes
tests/test_unicode_gb.c.

The generated test is checked in so `make test` does not depend on Python
parsing UCD text at test runtime; regenerate it when the Unicode version/data
changes.
"""
from __future__ import annotations

import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
UCD = os.path.join(ROOT, "unicode17")
SRC = os.path.join(UCD, "GraphemeBreakTest.txt")
OUT = os.path.join(ROOT, "tests", "test_unicode_gb.c")


def parse_cases(path: str) -> list[tuple[list[int], list[int]]]:
    cases: list[tuple[list[int], list[int]]] = []
    with open(path, "r", encoding="utf-8") as f:
        for line in f:
            line = line.split("#", 1)[0].strip()
            if not line:
                continue
            parts = line.split()
            seq: list[int] = []
            breaks: list[int] = []
            for p in parts:
                if p == "÷":
                    breaks.append(1)
                elif p == "×":
                    breaks.append(0)
                else:
                    seq.append(int(p, 16))
            if len(breaks) != len(seq) + 1:
                raise ValueError(f"bad test line: {line!r}")
            cases.append((seq, breaks))
    return cases


def main() -> int:
    cases = parse_cases(SRC)

    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write("/* Generated from unicode17/GraphemeBreakTest.txt by\n")
        f.write(" * scripts/gen_unicode_gb_test.py. Do not hand-edit. */\n\n")
        f.write("#include <assert.h>\n")
        f.write("#include <stdint.h>\n")
        f.write("#include <stdio.h>\n\n")
        f.write('#include "test.h"\n')
        f.write('#include "util/types/u32string.h"\n')
        f.write('#include "util/unicode.h"\n\n')
        f.write(
            "static void run_case(\n"
            "\tsize_t case_no,\n"
            "\tconst uint32_t* cps,\n"
            "\tsize_t n,\n"
            "\tconst uint8_t* expected_break_before)\n"
            "{\n"
            "\tu32string s = u32string_new();\n"
            "\tuint8_t got_break_before[256];\n"
            "\tsize_t pos = 0;\n\n"
            "\tfor (size_t i = 0; i < n; i++) {\n"
            "\t\tu32string_push(&s, cps[i]);\n"
            "\t}\n"
            "\tif (n + 1 > 256) {\n"
            '\t\tfprintf(stderr, "case too long\\n");\n'
            "\t\tassert(0);\n"
            "\t}\n\n"
            "\tfor (size_t i = 0; i <= n; i++) {\n"
            "\t\tgot_break_before[i] = 0;\n"
            "\t}\n"
            "\tgot_break_before[0] = 1;\n"
            "\twhile (pos < n) {\n"
            "\t\tsize_t next = unicode_next_grapheme(&s, pos);\n"
            "\t\tif (next <= pos || next > n) {\n"
            "\t\t\tfprintf(\n"
            "\t\t\t\tstderr,\n"
            '\t\t\t\t"bad next at case %zu pos %zu next %zu n %zu\\n",\n'
            "\t\t\t\tcase_no,\n"
            "\t\t\t\tpos,\n"
            "\t\t\t\tnext,\n"
            "\t\t\t\tn);\n"
            "\t\t\tassert(0);\n"
            "\t\t}\n"
            "\t\tgot_break_before[next] = 1;\n"
            "\t\tpos = next;\n"
            "\t}\n\n"
            "\tfor (size_t i = 0; i <= n; i++) {\n"
            "\t\tif (got_break_before[i] != expected_break_before[i]) {\n"
            "\t\t\tfprintf(\n"
            "\t\t\t\tstderr,\n"
            '\t\t\t\t"GraphemeBreakTest case %zu failed at boundary %zu "\n'
            '\t\t\t\t"(got=%u expected=%u, n=%zu)\\n",\n'
            "\t\t\t\tcase_no,\n"
            "\t\t\t\ti,\n"
            "\t\t\t\t(unsigned)got_break_before[i],\n"
            "\t\t\t\t(unsigned)expected_break_before[i],\n"
            "\t\t\t\tn);\n"
            '\t\t\tfprintf(stderr, " cps:");\n'
            "\t\t\tfor (size_t j = 0; j < n; j++) {\n"
            '\t\t\t\tfprintf(stderr, " %04X", cps[j]);\n'
            "\t\t\t}\n"
            '\t\t\tfprintf(stderr, "\\n");\n'
            "\t\t\tassert(0);\n"
            "\t\t}\n"
            "\t}\n\n"
            "\tu32string_free(&s);\n"
            "}\n\n"
            "int test_unicode_gb(void)\n"
            "{\n"
        )

        for idx, (seq, br) in enumerate(cases):
            cps = ", ".join(f"0x{cp:04X}" for cp in seq) if seq else "0"
            brs = ", ".join(str(b) for b in br)
            f.write("\t{\n")
            f.write(f"\t\tstatic const uint32_t cps[] = {{{cps}}};\n")
            f.write(f"\t\tstatic const uint8_t br[] = {{{brs}}};\n")
            f.write(f"\t\trun_case({idx}, cps, {len(seq)}, br);\n")
            f.write("\t}\n")

        f.write(f'\tprintf("PASS UAX #29 GraphemeBreakTest ({len(cases)} cases)\\n");\n')
        f.write("\treturn 0;\n")
        f.write("}\n")

    print(f"cases: {len(cases)}")
    print(f"wrote {OUT}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
