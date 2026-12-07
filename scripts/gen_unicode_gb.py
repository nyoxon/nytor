#!/usr/bin/env python3
"""Generate C tables for UAX #29 grapheme cluster break (GB) properties.

Reads Unicode 17.0.0 UCD files from unicode17/ and writes
src/util/unicode_gb_data.h.

Properties extracted (only what GB rules need):
- Grapheme_Cluster_Break (GCB)
- Extended_Pictographic (ExtPict)
- Indic_Conjunct_Break (InCB)
"""
from __future__ import annotations

import os
import sys
from dataclasses import dataclass

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
UCD = os.path.join(ROOT, "unicode17")
OUT = os.path.join(ROOT, "src", "util", "unicode_gb_data.h")

GCB_VALUES = {
    "Other": 0,
    "CR": 1,
    "LF": 2,
    "Control": 3,
    "Extend": 4,
    "ZWJ": 5,
    "Regional_Indicator": 6,
    "Prepend": 7,
    "SpacingMark": 8,
    "L": 9,
    "V": 10,
    "T": 11,
    "LV": 12,
    "LVT": 13,
}

INCB_VALUES = {
    "None": 0,
    "Consonant": 1,
    "Extend": 2,
    "Linker": 3,
}


@dataclass
class Range:
    start: int
    end: int
    value: int


def parse_ucd_ranges(path: str, wanted_prop: str | None = None, prop_name: str | None = None) -> list[tuple[int, int, str]]:
    ranges: list[tuple[int, int, str]] = []
    with open(path, "r", encoding="utf-8") as f:
        for line in f:
            line = line.split("#", 1)[0].strip()
            if not line:
                continue
            # form: XXXX..YYYY ; VALUE
            # or:   XXXX ; VALUE
            # or:   XXXX..YYYY ; PROP ; VALUE  (DerivedCoreProperties.txt)
            parts = [p.strip() for p in line.split(";")]
            if len(parts) < 2:
                continue
            left = parts[0]
            if len(parts) == 2:
                value = parts[1]
                prop = None
            else:
                prop = parts[1]
                value = parts[2]
            if prop_name is not None and prop != prop_name:
                continue
            if wanted_prop is not None and value != wanted_prop:
                continue
            if ".." in left:
                a, b = left.split("..", 1)
                start, end = int(a, 16), int(b, 16)
            else:
                start = end = int(left, 16)
            ranges.append((start, end, value))
    ranges.sort()
    return ranges


def merge_ranges(ranges: list[Range]) -> list[Range]:
    if not ranges:
        return []
    ranges = sorted(ranges, key=lambda r: (r.start, r.end, r.value))
    out = [Range(ranges[0].start, ranges[0].end, ranges[0].value)]
    for r in ranges[1:]:
        last = out[-1]
        if r.value == last.value and r.start == last.end + 1:
            last.end = r.end
        else:
            if r.start <= last.end:
                raise ValueError(f"overlapping ranges: {last} {r}")
            out.append(Range(r.start, r.end, r.value))
    return out


def build_gcb() -> list[Range]:
    raw = parse_ucd_ranges(os.path.join(UCD, "GraphemeBreakProperty.txt"))
    out: list[Range] = []
    for start, end, name in raw:
        if name not in GCB_VALUES:
            raise SystemExit(f"unknown GCB value: {name}")
        if name == "Other":
            continue
        out.append(Range(start, end, GCB_VALUES[name]))
    return merge_ranges(out)


def build_extpict() -> list[Range]:
    raw = parse_ucd_ranges(os.path.join(UCD, "emoji-data.txt"), wanted_prop="Extended_Pictographic")
    out = [Range(start, end, 1) for start, end, _ in raw]
    return merge_ranges(out)


def build_incb() -> list[Range]:
    raw = parse_ucd_ranges(os.path.join(UCD, "DerivedCoreProperties.txt"), wanted_prop=None, prop_name="InCB")
    out: list[Range] = []
    for start, end, name in raw:
        if name not in INCB_VALUES:
            raise SystemExit(f"unknown InCB value: {name}")
        if name == "None":
            continue
        out.append(Range(start, end, INCB_VALUES[name]))
    return merge_ranges(out)


def emit_table(name: str, ranges: list[Range], f) -> None:
    f.write(f"static const UnicodeRange8 {name}[] = {{\n")
    for r in ranges:
        f.write(f"\t{{0x{r.start:04X}, 0x{r.end:04X}, {r.value}}},\n")
    f.write("};\n")
    f.write(f"static const size_t {name}_count = {len(ranges)};\n\n")


def main() -> int:
    gcb = build_gcb()
    ext = build_extpict()
    incb = build_incb()

    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write("/* Generated from Unicode 17.0.0 UCD by scripts/gen_unicode_gb.py.\n")
        f.write(" * Source files: unicode17/GraphemeBreakProperty.txt, unicode17/emoji-data.txt,\n")
        f.write(" * unicode17/DerivedCoreProperties.txt\n")
        f.write(" * License: see unicode17/license.txt (Unicode License V3).\n")
        f.write(" * Do not hand-edit. */\n\n")
        f.write("#ifndef NYTOR_UNICODE_GB_DATA_H\n")
        f.write("#define NYTOR_UNICODE_GB_DATA_H\n\n")
        f.write("#include <stddef.h>\n")
        f.write("#include <stdint.h>\n\n")
        f.write("typedef struct {\n")
        f.write("\tuint32_t start;\n")
        f.write("\tuint32_t end;\n")
        f.write("\tuint8_t value;\n")
        f.write("} UnicodeRange8;\n\n")
        f.write("enum {\n")
        f.write("\tUCD_GCB_Other = 0,\n")
        f.write("\tUCD_GCB_CR = 1,\n")
        f.write("\tUCD_GCB_LF = 2,\n")
        f.write("\tUCD_GCB_Control = 3,\n")
        f.write("\tUCD_GCB_Extend = 4,\n")
        f.write("\tUCD_GCB_ZWJ = 5,\n")
        f.write("\tUCD_GCB_Regional_Indicator = 6,\n")
        f.write("\tUCD_GCB_Prepend = 7,\n")
        f.write("\tUCD_GCB_SpacingMark = 8,\n")
        f.write("\tUCD_GCB_L = 9,\n")
        f.write("\tUCD_GCB_V = 10,\n")
        f.write("\tUCD_GCB_T = 11,\n")
        f.write("\tUCD_GCB_LV = 12,\n")
        f.write("\tUCD_GCB_LVT = 13\n")
        f.write("};\n\n")
        f.write("enum {\n")
        f.write("\tUCD_INCB_None = 0,\n")
        f.write("\tUCD_INCB_Consonant = 1,\n")
        f.write("\tUCD_INCB_Extend = 2,\n")
        f.write("\tUCD_INCB_Linker = 3\n")
        f.write("};\n\n")
        emit_table("ucd_gcb_ranges", gcb, f)
        emit_table("ucd_extpict_ranges", ext, f)
        emit_table("ucd_incb_ranges", incb, f)
        f.write("#endif /* NYTOR_UNICODE_GB_DATA_H */\n")

    print(f"gcb ranges: {len(gcb)}")
    print(f"extpict ranges: {len(ext)}")
    print(f"incb ranges: {len(incb)}")
    print(f"wrote {OUT}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
