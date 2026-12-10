# BENCHMARKS

This file records the benchmark rounds used to answer the questions in
`ROADMAP.md`. Each round states the questions, the method, the raw data
location, the mathematical model, and the conclusions.

The benchmark harnesses are `scripts/bench_memory.py` (Round 1) and
`scripts/bench_round2.py` (Round 2). They are intentionally small and
dependency-free: fixtures are generated deterministically, `nyt` is run
through a pseudo-terminal, and process memory is sampled from `/proc`.

Raw output from the rounds is written to `/tmp/opencode/nyt-bench/` and is not
committed. The tables in this file are the durable record.

---

## Round 1 — memory scaling with line count

**Date:** 2026-12-09  
**Status:** complete

### Questions

1. For a fixed text size `S`, how does process memory change with the number of
   lines `N`? Is the cost well described by `O(S + N)`?
2. What is the real per-line cost, including allocator overhead?
3. How close is a bottom-up model (`Line` metadata + UTF-32 text + malloc
   chunks) to the measured memory?
4. How different are steady-state RSS and peak RSS, and where does the peak
   come from?
5. Does the editor reproduce the preliminary numbers recorded in `ROADMAP.md`?

### Environment

- Linux 6.12.117+deb13-amd64, x86_64.
- AMD Ryzen 5 5500, 6 cores / 12 threads, 15 GiB RAM, 4 KiB pages.
- GCC 14.2.0 (`cc`), release build: `-O2 -Wall -Wextra -Wpedantic -std=c17`,
  `-D_GNU_SOURCE` on Linux.
- `nyt` 1.3.1, built from the working tree with `make -j12`.
  Binary SHA-256 used for the run:
  `ee72d4de75eac0b2142c7df717eeb7ac9d7d61702e4e3ce8739e02425ac1c9bf`.
- PTY size: 80 columns × 24 rows.
- Isolated `HOME` with a minimal `[ui]` config (no theme, no language plugins),
  `TERM=xterm-256color`, `LC_ALL=C.UTF-8`, no `LD_PRELOAD`.
- 5 repetitions per normal case, 3 repetitions for the extreme case. Tables
  report the median; parentheses show min–max.
- All 48 runs exited normally with status `0` via the default `Ctrl+Q`
  keybind.

The isolated config matters: it removes local themes and language plugins so
this round measures file storage, not plugin memory. Colors and keybinds do not
affect the file representation.

### Fixtures

All fixtures are exactly **10 MiB = 10,485,760 bytes** of plain ASCII
(`a` bytes and `\n` separators). The total size is fixed while `N` changes, so
the average line length is `S / N`.

Because the editor stores a final empty line after a trailing newline, a
fixture with `N` content lines produces **`N + 1` `Line` objects** in memory.
The tables use the stored count.

Normal cases (`ascii_10m_<N>l.txt`):

`N = 1, 40, 80, 120, 160, 320, 1280, 5120, 20480`

Extreme case (`ascii_10m_1c_per_line.txt`):

- `N = 5,242,880` content lines of one character each (`a\n`), the case
  mentioned in `ROADMAP.md`.
- Stored `Line` objects: `5,242,881`.

### Measurement method

`scripts/bench_memory.py` performs each run as follows:

1. `fork` + `exec` `nyt <fixture>` on a pseudoterminal.
2. Poll `/proc/<pid>/status` roughly every 20 ms for `VmRSS` and `VmHWM`.
3. Wait until the editor has produced output and both output and RSS have been
   quiet for 0.5 s. This is the **steady state** after the file is loaded and
   the initial frame is rendered.
4. Take 10 steady samples over ~0.3 s and use their median as steady RSS.
5. Send `Ctrl+Q` and wait for exit.
6. Reap with `wait4()` and record `ru_maxrss`.

`ru_maxrss` and the last `VmHWM` agreed exactly in all 48 runs, which confirms
that the peak measurement is consistent. Definitions used below:

- **steady RSS**: `VmRSS` after load/render quiescence.
- **peak RSS**: `VmHWM` (`ru_maxrss`); includes transient load buffers.
- **startup**: time from `exec` to the first terminal output (config load +
  file decode + line split + initial render).
- **shutdown**: time from sending `Ctrl+Q` to process exit.

Startup and shutdown are secondary observations in this round; memory is the
primary subject.

### Mathematical model

The model is bottom-up. For each stored line:

- `sizeof(Line) = 112` bytes (includes the `u32string` and token `Vector`
  headers).
- Text is stored as UTF-32: 4 bytes per code point.
- `split_lines()` pushes code points one by one. `Vector` capacity starts at 4
  and doubles, so each non-empty line owns a power-of-two UTF-32 allocation.
- Small allocations use glibc chunks. A one-character line requests 4 × 4 =
  16 bytes, but glibc rounds it to a 32-byte chunk. This is the key reason the
  one-character-per-line case is more expensive than 4 bytes per character.
- Large allocations normally use `mmap`; only the written text pages are
  resident, not the unused vector capacity.
- The file itself is first decoded into a temporary UTF-32 buffer of
  `4 × S` bytes and then split into lines. That buffer is freed before steady
  state, but it is alive during the load peak.

The harness computes:

```text
model_storage =
    sum(resident text bytes per line)      # power-of-two capacity / malloc chunk
  + stored_lines × 112                     # Line metadata
```

The `Line` vector itself is allocated to the next power of two, so it may
reserve more virtual address space than it actually touches. The extreme-case
section quantifies this padding; the model intentionally counts only the
resident `Line` objects.

A second, simpler model is used across cases:

```text
Mem(stored_lines) = intercept + slope × stored_lines
```

### Results

All values are KiB (1 KiB = 1024 B). The model column is
`model_storage`; the residual is `steady RSS − model_storage`.

| fixture | content lines | stored lines | steady RSS (min–max) | peak RSS (min–max) | startup (s) | model | residual |
|---|---:|---:|---:|---:|---:|---:|---:|
| `ascii_10m_1l.txt` | 1 | 2 | 53,256 (52,304–53,836) | 94,076 (93,140–94,540) | 0.081 | 40,960 | +12,296 |
| `ascii_10m_40l.txt` | 40 | 41 | 43,632 (43,604–43,652) | 84,436 (84,352–84,476) | 0.101 | 40,964 | +2,668 |
| `ascii_10m_80l.txt` | 80 | 81 | 43,612 (43,548–43,644) | 84,352 (84,336–84,476) | 0.102 | 40,968 | +2,644 |
| `ascii_10m_120l.txt` | 120 | 121 | 44,100 (44,032–44,172) | 84,876 (84,780–84,964) | 0.102 | 41,293 | +2,807 |
| `ascii_10m_160l.txt` | 160 | 161 | 43,612 (43,604–43,672) | 84,436 (84,360–84,444) | 0.102 | 40,977 | +2,635 |
| `ascii_10m_320l.txt` | 320 | 321 | 43,680 (43,656–43,732) | 84,456 (84,328–84,468) | 0.102 | 40,995 | +2,685 |
| `ascii_10m_1280l.txt` | 1,280 | 1,281 | 43,876 (43,856–43,916) | 84,576 (84,552–84,716) | 0.101 | 41,120 | +2,756 |
| `ascii_10m_5120l.txt` | 5,120 | 5,121 | 44,292 (44,240–44,332) | 85,080 (84,912–85,128) | 0.101 | 41,600 | +2,692 |
| `ascii_10m_20480l.txt` | 20,480 | 20,481 | 46,856 (46,556–47,380) | 87,592 (87,252–88,132) | 0.102 | 43,520 | +3,336 |
| `ascii_10m_1c_per_line.txt` | 5,242,880 | 5,242,881 | 740,020 (739,868–740,052) | 780,644 (780,460–780,848) | 0.407 | 737,280 | +2,740 |

The residual is stable at about **2.6–2.7 MiB** for most cases (3.3 MiB at
20,480 lines) except the one-line fixture, whose residual is **+12.3 MiB**.
In that case the single line grows through repeated power-of-two reallocations
to a 64 MiB mapping (`16,777,216 × 4`), but only the written 40 MiB is resident.
`/proc/<pid>/smaps` shows the extra ~10 MiB in the heap, consistent with the
freed 10 MiB byte buffer being retained by glibc. This round did not isolate
that retention from other allocator bookkeeping, and it does not affect the
multi-line conclusions.

### Extreme-case decomposition

The one-character-per-line fixture is where line overhead dominates. Its
measured steady RSS is almost exactly the bottom-up prediction:

| component | bytes | KiB | MiB |
|---|---:|---:|---:|
| `Line` objects: 5,242,881 × 112 | 587,202,672 | 573,440 | 560.0 |
| text chunks: 5,242,880 × 32 (glibc minimum) | 167,772,160 | 163,840 | 160.0 |
| **model storage** | **754,974,832** | **737,280** | **720.0** |
| measured steady RSS | — | 740,020 | 722.7 |
| measured peak RSS | — | 780,644 | 762.3 |

Additional observations for this case:

- The `Line` vector is allocated with capacity for 8,388,608 entries:
  `8,388,608 × 112 = 896 MiB`.
- Only 5,242,881 entries (560 MiB) are touched; the remaining **336 MiB** is
  reserved virtual address space, not resident RSS. This is why counting
  `N × sizeof(Line)` alone (560 MiB) is not the whole story for virtual
  memory, while the resident metadata is indeed about 560 MiB.
- The text is only 20 MiB of raw UTF-32 code points, but the 32-byte glibc
  minimum chunk makes it 160 MiB resident.
- Combined per-line cost: `112 + 32 = 144 B/line`, or 720 MiB for 5.24 million
  lines. The 2.7 MiB baseline brings the prediction to 722.7 MiB, matching the
  measurement.

### Regression

`Mem = intercept + slope × stored_lines`:

| selection | metric | intercept | slope | R² |
|---|---|---:|---:|---:|
| normal incl. 1-line anomaly | steady RSS | 44,991.7 KiB | 0.072 KiB/line (73.8 B/line) | 0.023 |
| normal incl. 1-line anomaly | peak RSS | 85,772.1 KiB | 0.070 KiB/line (71.6 B/line) | 0.022 |
| multi-line normal (exclude 1-line) | steady RSS | 43,679.4 KiB | 0.153 KiB/line (156.7 B/line) | 0.975 |
| multi-line normal (exclude 1-line) | peak RSS | 84,453.5 KiB | 0.151 KiB/line (154.9 B/line) | 0.975 |
| normal + extreme | steady RSS | 44,806.6 KiB | 0.133 KiB/line (135.8 B/line) | 0.999814 |
| normal + extreme | peak RSS | 85,580.4 KiB | 0.133 KiB/line (135.8 B/line) | 0.999812 |

The first fit is poor mainly because the one-line case is an allocator-retention
outlier: it sits at 53,256 KiB instead of roughly 43,700 KiB. Excluding that
case, the eight multi-line normal fixtures give a clear line term of about
`156.7 B/line` with `R² = 0.975`. The bottom-up model already explains their
absolute values; the low `R²` of the first fit is an artifact of the outlier,
not evidence that line overhead is absent in normal files.

The fixed-`S` design still cannot separate the per-byte text cost from the
intercept; that requires varying `S` (Round 2). Including the extreme case
makes the one-variable fit almost perfect because the line term dominates, but
its slope is effectively the extreme case's marginal cost relative to the
40 MiB long-text baseline. Each extra line adds `112 B` of metadata and a
`32 B` minimum chunk, while two characters (8 B) leave the long-line text
buffer: one becomes the new line's character and the other becomes the newline
separator. The net slope is therefore about `112 + 32 − 8 = 136 B` per extra
line. The exact extreme-case model above uses `144 B/line` because it counts
the full line storage, not the difference from the long-line baseline.

### Findings

1. **At fixed `S` with long lines, steady memory is text-dominated and almost
   flat.** All multi-line normal cases sit around 42.6–45.8 MiB steady despite
   the line count changing by a factor of 20,480 (the one-line case is the
   allocator-retention exception noted above). The 10 MiB text is stored as
   UTF-32 (40 MiB), and line metadata is a small fraction of that.
2. **The line term is measurable in normal multi-line files too.** Excluding
   the one-line allocator outlier, the normal multi-line fit is about
   `156.7 B/line` with `R² = 0.975`. The absolute memory looks almost flat only
   because the 40 MiB text term dominates; the line term is not absent.
3. **The extreme case is linear in `N`, and the line term is real.** At
   5,242,880 one-character lines, steady RSS is 722.7 MiB and peak RSS is
   762.3 MiB. The bottom-up model predicts 720.0 MiB; the difference is the
   ~2.7 MiB process baseline.
4. **The per-line cost is larger than `sizeof(Line)`.** For one-character
   lines it is `112 B` of metadata plus a 32-byte glibc chunk for the 4-byte
   UTF-32 character: **144 B/line**. The minimum allocation size, not the
   UTF-32 payload, is what makes the extreme case expensive.
5. **Peak RSS is almost exactly steady RSS + 40 MiB.** Across all ten cases the
   difference is 40,624–40,824 KiB. This matches the temporary UTF-32 buffer
   used while decoding the 10 MiB file (`4 × S = 40 MiB`). The peak is a load
   artifact, not steady editor state.
6. **Startup is fast in this setup.** Normal fixtures reach the first rendered
   output in about 0.10 s; the extreme case takes about 0.41 s. Shutdown is
   about 0.001–0.005 s normally and 0.14 s for the extreme case (freeing
   5.24 million lines).
7. **The preliminary `ROADMAP.md` extreme-case number is reproduced almost
   exactly.** `ROADMAP.md` recorded 740,328 KB for the one-character-per-line
   case; this round measured 740,020 KiB steady (a 0.04% difference).
   The moderate-case numbers in `ROADMAP.md` (53,556–98,904 KB) are not
   monotonic and overlap this round's **peak** values in some cases. They
   appear to mix steady and peak observations, so they are not directly
   comparable as a single metric. This round separates the two.

### Limitations

- One machine, one allocator (glibc), one page size (4 KiB), one release
  build.
- ASCII text only. UTF-8 multibyte files and lexer/token memory are not
  covered yet.
- `VmRSS`/`VmHWM` include the binary, shared libraries and allocator
  bookkeeping; the model isolates file storage by comparing against the
  residual baseline.
- The peak includes the transient decode buffer. That is the right number for
  “how much memory does opening this file require”, but not for “steady editor
  footprint”.
- Page cache and disk I/O are not measured; the fixtures stay cached.
- The PTY and idle detection add a fixed 0.5 s wait, but startup is measured to
  the first output and shutdown is measured separately, so that wait is not
  included in those numbers.
- Only Linux. FreeBSD is available separately and is a good future comparison.

### Reproduce

```sh
make -j12
python3 scripts/bench_memory.py
```

Useful options:

```sh
python3 scripts/bench_memory.py --reps 10
python3 scripts/bench_memory.py --no-extreme
python3 scripts/bench_memory.py --binary ./nyt --workdir /tmp/opencode/nyt-bench
```

Outputs:

- `/tmp/opencode/nyt-bench/results_round1.csv` — one row per run.
- `/tmp/opencode/nyt-bench/results_round1_summary.txt` — medians, model and
  regression.

---

## Round 2 — separating text size and line count

**Date:** 2026-12-09  
**Status:** complete

### Questions

Round 1 held `S` fixed, so its regression could not separate the per-byte text
cost from the process baseline, and the one-line / many-line extremes mixed in
allocator pathologies. This round asks:

1. Can `Mem = a + b·S + c·N` be identified with enough variation in both `S`
   and `N`?
2. What are `b` and `c`, and do they match the bottom-up model?
3. Does the peak differ from the steady state only by the decode buffer?
4. Do the results reproduce Round 1 at the same `S` and line length?

### Environment

Same machine, compiler, build and isolated `HOME` as Round 1. The binary is the
same (`sha256 ee72d4de…`). PTY 80×24, `TERM=xterm-256color`, `LC_ALL=C.UTF-8`,
no `LD_PRELOAD`. 5 repetitions per case, 60 runs total. All 60 exited `0` via
`Ctrl+Q`.

### Design

Instead of fixing `S` and varying `N`, this round fixes the **line length** `L`
and varies `S`, so `N = S / L`:

- `S ∈ {1, 10, 50}` MiB;
- `L ∈ {64, 512, 4096, 32768}` bytes per line, newline included;
- all fixtures are plain ASCII (`a` bytes);
- `N = S_bytes / L` content lines, `N + 1` stored `Line` objects.

Keeping every line length moderate avoids the extremes of Round 1 (a single
10 MiB line, millions of one-character lines). Those extremes are real, but
they drive glibc into very different allocation regimes and obscure the
additive law. The power-of-two `L` values also make the UTF-32 capacity exactly
`L`, so the text term is exactly `4·S` apart from the allocator header.

Stored-line counts:

| S (MiB) | L=64 | L=512 | L=4096 | L=32768 |
|---:|---:|---:|---:|---:|
| 1 | 16,385 | 2,049 | 257 | 33 |
| 10 | 163,841 | 20,481 | 2,561 | 321 |
| 50 | 819,201 | 102,401 | 12,801 | 1,601 |

### Measurement method

The PTY harness is shared with Round 1; `scripts/bench_round2.py` only changes
the fixture grid and the analysis. One measurement refinement:

- Peak RSS is taken from `ru_maxrss`, not the sampled `VmHWM`. For the 1 MiB
  cases the whole load can finish between two 20 ms samples, so `VmHWM` can
  miss the true peak. `ru_maxrss` is exact; the two agree for the 10 MiB and
  50 MiB cases. The largest discrepancy was 1,364 KiB (13%) on a 1 MiB case.

Steady RSS is still the median of ten `VmRSS` samples after quiescence.

### Mathematical model

The additive model is

```text
Mem = a + b·S + c·N
```

with `S` in MiB and `N` = stored lines. The harness also computes a bottom-up
prediction for every case:

```text
model_storage = sum(resident UTF-32 chunk per line) + N × sizeof(Line)
model_peak    = model_storage + 4·S
```

The `4·S` term is the temporary UTF-32 decode buffer. `split_lines()` runs
while that buffer is still alive; it is freed only after the lines are built.

### Results

All values are KiB. The model column is `model_storage`; the residual is
`steady RSS − model_storage`. Ranges are min–max over five runs.

| fixture | S (MiB) | L (B) | stored lines | steady RSS | peak RSS | startup (s) | model | residual |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `r2_ascii_1m_64b.txt` | 1 | 64 | 16,385 | 8,792 (8,716–8,840) | 12,708 (12,676–12,748) | <0.02 | 6,144 | +2,648 |
| `r2_ascii_1m_512b.txt` | 1 | 512 | 2,049 | 7,264 (7,100–7,332) | 11,896 (11,832–11,896) | <0.02 | 4,352 | +2,912 |
| `r2_ascii_1m_4096b.txt` | 1 | 4,096 | 257 | 6,840 (6,696–6,868) | 11,896 (11,896–11,896) | <0.02 | 4,128 | +2,712 |
| `r2_ascii_1m_32768b.txt` | 1 | 32,768 | 33 | 6,716 (6,652–6,756) | 11,896 (11,896–11,896) | <0.02 | 4,099 | +2,617 |
| `r2_ascii_10m_64b.txt` | 10 | 64 | 163,841 | 64,596 (64,488–65,032) | 105,300 (105,144–105,608) | 0.102 | 61,440 | +3,156 |
| `r2_ascii_10m_512b.txt` | 10 | 512 | 20,481 | 46,288 (46,132–47,412) | 87,156 (86,844–88,112) | 0.101 | 43,520 | +2,768 |
| `r2_ascii_10m_4096b.txt` | 10 | 4,096 | 2,561 | 43,968 (43,912–44,060) | 84,772 (84,712–84,888) | 0.101 | 41,280 | +2,688 |
| `r2_ascii_10m_32768b.txt` | 10 | 32,768 | 321 | 43,672 (43,596–43,780) | 84,448 (84,348–84,564) | 0.101 | 40,995 | +2,677 |
| `r2_ascii_50m_64b.txt` | 50 | 64 | 819,201 | 310,412 (310,244–310,468) | 514,976 (514,880–515,104) | 0.588 | 307,200 | +3,212 |
| `r2_ascii_50m_512b.txt` | 50 | 512 | 102,401 | 220,920 (220,344–221,120) | 425,576 (425,032–425,640) | 0.507 | 217,600 | +3,320 |
| `r2_ascii_50m_4096b.txt` | 50 | 4,096 | 12,801 | 209,080 (209,048–209,196) | 413,760 (413,536–413,832) | 0.506 | 206,400 | +2,680 |
| `r2_ascii_50m_32768b.txt` | 50 | 32,768 | 1,601 | 214,220 (214,164–214,276) | 418,880 (418,820–418,900) | 0.507 | 204,975 | +9,245 |

The bottom-up model matches 11 of 12 cases within **+2.6–3.3 MiB** (median
+2.71 MiB). The only exception is the 50 MiB / 32,768 B case at +9.2 MiB; the
next subsection explains it exactly.

### Regression

`Mem = a + b·S + c·N` (steady and peak):

| selection | metric | intercept | size term | line term | R² |
|---|---|---:|---:|---:|---:|
| all 12 cases | steady RSS | 2,562.7 KiB | 4.051 B/input byte | 125.4 B/line | 0.999800 |
| all 12 cases | peak RSS | 2,869.8 KiB | 8.042 B/input byte | 125.2 B/line | 0.999935 |
| heap-only (exclude `L=32768`) | steady RSS | 2,778.0 KiB | 4.003 B/input byte | 128.5 B/line | 0.999997 |
| heap-only (exclude `L=32768`) | peak RSS | 2,987.4 KiB | 7.996 B/input byte | 128.3 B/line | 0.999996 |

The heap-only fit is the physically meaningful one. Its coefficients are:

- **`b = 4.003 B per input byte`.** ASCII is stored as one UTF-32 code point
  per byte, so the text term is exactly 4 bytes per input byte (minus the
  newlines, which the line term absorbs).
- **`c = 128.5 B per line`.** `sizeof(Line) = 112 B`. For these power-of-two
  lengths, the UTF-32 vector capacity is exactly `L`, so glibc allocates
  `4L + 16` bytes per line (16 B of chunk header/alignment). The size term
  charges `4L`, leaving `112 + 16 = 128 B/line`.
- **Peak adds a second 4 B/byte.** The decode buffer is `4·S`, so the peak size
  slope is `4.003 + 4 ≈ 8 B/byte` (`7.996` in the fit). The line term is
  unchanged, as expected: the decode buffer does not depend on `N`.
- **`a ≈ 2.6–3.0 MiB`.** This is the process baseline: binary, libc, config,
  terminal and allocator bookkeeping.

The all-case fit is slightly tilted by the `L=32768` column: including it
raises the size slope to `4.051` and lowers the line slope to `125.4`, because
that column contains one mmap-heavy outlier (next subsection).

### The 128 KiB allocation boundary

A 32,768-byte line needs a `4 × 32,768 = 131,072`-byte UTF-32 buffer, exactly
glibc's default `M_MMAP_THRESHOLD` (128 KiB). Whether that buffer is mmap'd
depends on the process's dynamic threshold:

- When glibc frees an mmap'd block of at most 32 MiB
  (`DEFAULT_MMAP_THRESHOLD_MAX`), it raises the dynamic threshold to that
  block's size.
- For `S = 1` and `10` MiB, freeing the input byte buffer raises the threshold
  to `S`, so the 128 KiB line buffers come from the heap. Their residual is the
  normal ~2.6–2.7 MiB.
- For `S = 50` MiB, the freed block exceeds the 32 MiB cap and the threshold
  stays at 128 KiB, so each line buffer is mmap'd. An mmap chunk rounds
  `request + header` up to a page: `131,080 B → 135,168 B` (33 pages), i.e.
  **+4 KiB per line**.
- 1,600 content lines × 4 KiB = 6,400 KiB. The page-rounded model, metadata
  and baseline give ~214,075 KiB, within 0.1% of the measured 214,220 KiB.

This was confirmed with a controlled run that forces the 128 KiB buffers onto
the heap. Using a separate workdir and a 1 MiB mmap threshold:

```sh
python3 scripts/bench_round2.py --workdir /tmp/opencode/nyt-bench-heap \
    --mmap-threshold 1048576 --reps 3
```

The 50 MiB / 32,768 B case drops from 214,220 to 207,864 KiB steady — a
difference of **6,356 KiB**, essentially 1,600 × 4 KiB. With every case on the
heap, the all-case fit returns to the physical values:
`b = 4.005 B/byte`, `c = 128.4 B/line`, `R² = 0.999978`.

This is an allocator transition, not a change in the per-line model. It is also
why the heap-only fit is reported separately.

### Cross-checks against Round 1

Two Round 2 fixtures have the same `S` and line length as Round 1 cases:

| case | Round 2 steady | Round 1 steady | Round 2 peak | Round 1 peak |
|---|---:|---:|---:|---:|
| 10 MiB / 512 B lines (20,480 content lines) | 46,288 | 46,856 | 87,156 | 87,592 |
| 10 MiB / 32,768 B lines (320 content lines) | 43,672 | 43,680 | 84,448 | 84,456 |

The 32,768 B point reproduces Round 1 within **0.02%**. The 512 B point differs
by 1.2%, inside the overlap of the two runs' ranges (Round 2: 46,132–47,412;
Round 1: 46,556–47,380); a single Round 2 run at the same fixture measured
47,176 KiB. The difference is run-to-run drift, not a model change.

### Findings

1. **The additive law is confirmed.** With both `S` and `N` varying
   independently, the heap-only steady-state fit is
   `Mem ≈ 2.8 MiB + 4.003 B/byte + 128.5 B/line` with `R² = 0.999997`.
   Round 1 could not identify these separately; Round 2 does.
2. **The text term is exactly the UTF-32 cost.** `b ≈ 4 B` per ASCII byte.
   The peak doubles it to `≈ 8 B/byte` because of the temporary decode buffer.
3. **The per-line term is 128 B, not 144 B.** In this regime it is
   `sizeof(Line) = 112 B` plus a 16-byte glibc chunk. Round 1's 144 B/line was
   the one-character minimum-chunk regime (112 + 32), not a general per-line
   cost.
4. **The bottom-up model is accurate.** It predicts steady RSS within
   +2.6–3.3 MiB (the process baseline) for every case whose line buffers stay
   on the heap.
5. **The one large deviation is an allocator boundary, fully explained.** At
   128 KiB line buffers, glibc may switch to mmap and adds one page per line.
   The controlled `MALLOC_MMAP_THRESHOLD_` run confirms the mechanism.
6. **Round 1 reproduces.** Same-`S`, same-`L` cases agree within 0.02% and 1.2%
   (the latter within run-to-run spread).
7. **Startup scales with `S`, with a line-count surcharge.** 10 MiB loads in
   ~0.10 s and 50 MiB in ~0.51 s. The 50 MiB / 64 B fixture (819,201 stored
   lines) takes ~0.59 s, about 0.08 s more for splitting and allocating the
   extra lines.

### Limitations

- One machine, one allocator (glibc), one page size (4 KiB), one release build.
- ASCII text only. `b = 4 B/byte` is the UTF-32 storage cost, not a UTF-8
  claim.
- Line lengths are powers of two, which is the best case for the UTF-32
  vector: capacity is exactly `L`. Non-power-of-two lengths round capacity up
  to the next power of two and can waste up to roughly 2× the text; the
  128 B/line result does not apply unchanged to them.
- At most 50 MiB and ~819k stored lines. Round 1 covers the multi-million-line
  regime.
- The 1 MiB peak is at the startup high-water mark (~11.9 MiB) rather than the
  file-load peak, so the peak intercept is not meaningful at small `S`.
- Lexer/token memory, plugins and rendering buffers are still excluded.

### Reproduce

```sh
make -j12
python3 scripts/bench_round2.py
```

Useful options:

```sh
python3 scripts/bench_round2.py --reps 10
python3 scripts/bench_round2.py --binary ./nyt --workdir /tmp/opencode/nyt-bench
python3 scripts/bench_round2.py --mmap-threshold 1048576
```

Outputs:

- `/tmp/opencode/nyt-bench/results_round2.csv` — one row per run.
- `/tmp/opencode/nyt-bench/results_round2_summary.txt` — medians, bottom-up
  residuals, the all-case fit and the heap-only fit.

### Next rounds

Candidates, in order of value:

1. **Lexer/token cost:** same text as C or Lua with syntax highlighting on/off;
   measure `tokens`, token capacity and retokenization memory.
2. **UTF-8 multibyte:** compare byte size, code-point count and resident memory
   for ASCII vs 2-, 3- and 4-byte sequences.
3. **Line-length distributions:** non-power-of-two and mixed lengths to
   quantify the UTF-32 capacity waste that Round 2 deliberately avoided.
4. **Virtual vs resident:** record `VmSize`/`VmPeak` to quantify the `Line`
   vector padding and large-line capacity.
5. **CPU/render timings:** startup, frame render, insert/delete, search and
   incremental retokenization with `clock_gettime()`.
6. **FreeBSD comparison:** repeat Round 1 on the FreeBSD VM to measure
   allocator and `ru_maxrss` differences.
