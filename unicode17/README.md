# Unicode data (UCD 17.0.0) for nytor

This directory contains the Unicode Character Database (UCD) source files used by
nytor's Unicode/grapheme engine. The files are **source data** (text) used to
generate compact C tables; they are not parsed at runtime.

## Version / provenance

- Unicode version: **17.0.0** (Unicode Standard, September 2025)
- UCD base URL: `https://www.unicode.org/Public/17.0.0/ucd/`
- Downloaded into this directory for reproducible table generation.
- `ReadMe.txt` is the upstream UCD readme for this version.

## Files and purpose (UAX #29 grapheme clusters)

Only grapheme-cluster segmentation (GB rules) is needed for the editor (cursor
movement/deletion and screen-column measurement). Word/sentence boundaries are
not used.

| File | Upstream path | Used for |
|---|---|---|
| `GraphemeBreakProperty.txt` | `auxiliary/GraphemeBreakProperty.txt` | `Grapheme_Cluster_Break` (GCB) property values (GB3-GB13/GB999) |
| `emoji-data.txt` | `emoji/emoji-data.txt` | `Extended_Pictographic` property (GB11) |
| `DerivedCoreProperties.txt` | `DerivedCoreProperties.txt` | `Indic_Conjunct_Break` (`InCB`: Consonant/Extend/Linker) (GB9c) |
| `GraphemeBreakTest.txt` | `auxiliary/GraphemeBreakTest.txt` | Official conformance tests for grapheme cluster breaks |
| `ReadMe.txt` | `ReadMe.txt` | UCD version/provenance |
| `license.txt` | Unicode license | Unicode License V3 (data license/attribution) |

## What is generated

`scripts/gen_unicode_gb.py` extracts only the properties needed by GB rules:

- `Grapheme_Cluster_Break` (GCB)
- `Extended_Pictographic` (binary)
- `Indic_Conjunct_Break` (InCB)

and emits compact C ranges for compile-time use in
`src/util/unicode_gb_data.h`. The full `.txt` files remain here as
source/provenance; they are not linked into the binary.

## Regenerating the tables

After updating/changing the UCD files here, regenerate the tables with:

```bash
make unicode-data        # gmake unicode-data on FreeBSD
```

The target runs `scripts/gen_unicode_gb.py`, rewrites
`src/util/unicode_gb_data.h` and applies `clang-format` when it is available
(so the generated header stays compatible with `make format-check`). Commit the
UCD update and the regenerated header together.

## Regenerating the conformance test

The official conformance cases in `GraphemeBreakTest.txt` are mirrored in the
checked-in test `tests/test_unicode_gb.c` (so `make test` does not parse UCD
text at runtime). Regenerate it after changing the Unicode version/data:

```bash
make unicode-test-data   # gmake unicode-test-data on FreeBSD
```

This runs `scripts/gen_unicode_gb_test.py` and applies `clang-format` when
available. Keep `unicode-data` and `unicode-test-data` in sync with the same
UCD version.

## Notes

- Pin the Unicode version explicitly when regenerating tables.
- When updating Unicode version, replace these files from the matching
  `/Public/<version>/ucd/` directory and regenerate tables/tests.
- Keep Unicode data/license attribution when redistributing source/binaries as
  required by the Unicode License V3.
