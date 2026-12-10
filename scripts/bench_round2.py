#!/usr/bin/env python3
"""Memory benchmark harness for ROADMAP benchmark round 2.

Round 2 separates the text-size term from the line-count term. It varies the
file size and the line length independently, which makes the line count a
function of both (`N = S_bytes / L`). Keeping the line length fixed within a
fixture avoids the extreme aspect ratios of Round 1 (a single 10 MiB line or
millions of one-character lines) and the allocator pathologies they trigger.

It reuses the PTY and process-sampling code from scripts/bench_memory.py.

Usage (from the repository root, after building `nyt`):

    python3 scripts/bench_round2.py

The primary outputs are:

    /tmp/opencode/nyt-bench/results_round2.csv
    /tmp/opencode/nyt-bench/results_round2_summary.txt
"""

from __future__ import annotations

import argparse
import csv
import os
import statistics
import sys

import bench_memory as base

DEFAULT_BINARY = base.DEFAULT_BINARY
DEFAULT_WORKDIR = base.DEFAULT_WORKDIR

SIZES_MIB = (1, 10, 50)
# Line lengths are powers of two so the UTF-32 vector capacity is exactly the
# line length and the text term stays close to 4*S. The range spans three
# orders of magnitude: short lines expose the per-line allocation overhead,
# long lines make the text term dominate.
LINE_LENGTHS = (64, 512, 4096, 32768)

MIB = 1024 * 1024
KIB = 1024


def fixture_name(size_mib: int, line_length: int) -> str:
	return f"r2_ascii_{size_mib}m_{line_length}b.txt"


def write_fixed_length_fixture(path: str, size: int, line_length: int) -> None:
	"""Write a file whose lines all have exactly @p line_length bytes."""
	unit = b"a" * (line_length - 1) + b"\n"
	repeat = max(1, 65536 // line_length)
	block = unit * repeat

	with open(path, "wb") as stream:
		remaining = size

		while remaining >= len(block):
			stream.write(block)
			remaining -= len(block)

		if remaining:
			if remaining % line_length != 0:
				raise ValueError("fixture size is not a multiple of the line length")
			stream.write(unit * (remaining // line_length))

	if os.path.getsize(path) != size:
		raise RuntimeError(f"bad fixture size: {path}")


def ensure_fixtures(directory: str) -> list[dict]:
	os.makedirs(directory, exist_ok=True)

	cases = []

	for size_mib in SIZES_MIB:
		size = size_mib * MIB

		for line_length in LINE_LENGTHS:
			if size % line_length != 0:
				raise ValueError(
					f"size {size_mib} MiB is not divisible by {line_length} B"
				)

			lines = size // line_length
			name = fixture_name(size_mib, line_length)
			path = os.path.join(directory, name)

			if not os.path.exists(path) or os.path.getsize(path) != size:
				write_fixed_length_fixture(path, size, line_length)

			cases.append({
				"case": name,
				"path": path,
				"size_mib": size_mib,
				"bytes": size,
				"line_length": line_length,
				"lines": lines,
				"stored_lines": lines + 1,
			})

	return cases


def model_for(case: dict) -> dict:
	size = case["bytes"]
	lines = case["lines"]
	stored = case["stored_lines"]

	base_length, remainder = divmod(size, lines)

	text_physical = 0

	for index in range(lines):
		length = base_length + (1 if index < remainder else 0)
		chars = length - 1
		text_physical += base.utf32_text_chunk(chars)

	line_meta = stored * base.LINE_SIZE
	model_storage = text_physical + line_meta

	# During load the UTF-32 decode buffer (4 * size) coexists with the
	# already split per-line text. The byte buffer is freed before split_lines.
	model_peak = model_storage + 4 * size

	line_vector_capacity = base.next_power_of_two(stored)
	line_vector_alloc = line_vector_capacity * base.LINE_SIZE

	return {
		"model_text_kb": text_physical // KIB,
		"model_lines_kb": line_meta // KIB,
		"model_storage_kb": model_storage // KIB,
		"model_peak_kb": model_peak // KIB,
		"line_vector_alloc_kb": line_vector_alloc // KIB,
		"line_vector_padding_kb": (line_vector_alloc - line_meta) // KIB,
	}


def fit_additive(
	points: list[tuple[float, float, float]],
) -> tuple[float, float, float, float]:
	"""Fit y = a + b*x1 + c*x2 by least squares.

	The predictors are centered before solving the 2x2 normal equations, which
	keeps the system well conditioned even when x1 (MiB) and x2 (lines) have
	very different magnitudes.
	"""
	n = len(points)

	if n < 3:
		return 0.0, 0.0, 0.0, 0.0

	mean_x1 = sum(point[0] for point in points) / n
	mean_x2 = sum(point[1] for point in points) / n
	mean_y = sum(point[2] for point in points) / n

	s11 = 0.0
	s22 = 0.0
	s12 = 0.0
	s1y = 0.0
	s2y = 0.0

	for x1, x2, y in points:
		d1 = x1 - mean_x1
		d2 = x2 - mean_x2
		dy = y - mean_y

		s11 += d1 * d1
		s22 += d2 * d2
		s12 += d1 * d2
		s1y += d1 * dy
		s2y += d2 * dy

	determinant = s11 * s22 - s12 * s12

	if abs(determinant) < 1e-9:
		return 0.0, 0.0, 0.0, 0.0

	slope_x1 = (s1y * s22 - s2y * s12) / determinant
	slope_x2 = (s2y * s11 - s1y * s12) / determinant
	intercept = mean_y - slope_x1 * mean_x1 - slope_x2 * mean_x2

	ss_res = 0.0

	for x1, x2, y in points:
		predicted = intercept + slope_x1 * x1 + slope_x2 * x2
		ss_res += (y - predicted) ** 2

	ss_tot = sum((y - mean_y) ** 2 for _, _, y in points)
	r2 = 0.0 if ss_tot == 0 else 1.0 - ss_res / ss_tot

	return intercept, slope_x1, slope_x2, r2


def fit_report(
	label: str,
	points: list[tuple[float, float, float]],
) -> list[str]:
	intercept, slope_x1, slope_x2, r2 = fit_additive(points)

	# x1 is MiB, x2 is lines, y is KiB.
	bytes_per_byte = slope_x1 / KIB
	bytes_per_line = slope_x2 * KIB

	return [
		f"{label}:",
		f"  intercept = {intercept:.1f} KiB",
		f"  size slope = {slope_x1:.3f} KiB/MiB "
		f"({bytes_per_byte:.3f} B per input byte)",
		f"  line slope = {slope_x2:.3f} KiB/line "
		f"({bytes_per_line:.1f} B/line)",
		f"  R2 = {r2:.6f}",
	]


def summary(cases: list[dict], rows: list[dict]) -> str:
	by_case: dict[str, list[dict]] = {}

	for row in rows:
		by_case.setdefault(row["case"], []).append(row)

	out = []
	out.append(
		"case,size_mib,line_length,lines,stored_lines,"
		"steady_rss_kb,steady_min,steady_max,"
		"peak_rss_kb,peak_min,peak_max,startup_s,"
		"model_text_kb,model_lines_kb,model_storage_kb,model_peak_kb,"
		"line_vector_alloc_kb,line_vector_padding_kb,"
		"residual_kb,peak_residual_kb"
	)

	medians = {}

	for case in cases:
		case_rows = by_case.get(case["case"], [])

		if not case_rows:
			continue

		def values(key: str):
			return [row[key] for row in case_rows if row[key] is not None]

		def median_int(key: str):
			items = values(key)
			return int(statistics.median(items)) if items else None

		def median_float(key: str):
			items = values(key)
			return statistics.median(items) if items else None

		steady_values = values("steady_rss_kb")
		# ru_maxrss is exact; VmHWM is sampled and can miss the true peak when
		# the load is shorter than one sampling interval (the 1 MiB cases).
		peak_values = values("ru_maxrss_kb") or values("vmhwm_kb")
		steady = median_int("steady_rss_kb")
		peak = (
			int(statistics.median(peak_values)) if peak_values else None
		)
		startup = median_float("startup_s")
		model = model_for(case)

		medians[case["case"]] = {
			"steady": steady,
			"peak": peak,
			"stored": case["stored_lines"],
			"size_mib": case["size_mib"],
		}

		startup_text = "n/a" if startup is None else f"{startup:.3f}"
		residual = (
			None if steady is None else steady - model["model_storage_kb"]
		)
		peak_residual = (
			None if peak is None else peak - model["model_peak_kb"]
		)

		out.append(
			f"{case['case']},{case['size_mib']},{case['line_length']},"
			f"{case['lines']},{case['stored_lines']},"
			f"{steady},{min(steady_values)},{max(steady_values)},"
			f"{peak},{min(peak_values)},{max(peak_values)},{startup_text},"
			f"{model['model_text_kb']},{model['model_lines_kb']},"
			f"{model['model_storage_kb']},{model['model_peak_kb']},"
			f"{model['line_vector_alloc_kb']},"
			f"{model['line_vector_padding_kb']},"
			f"{residual},{peak_residual}"
		)

	steady_points = []
	peak_points = []

	for case in cases:
		data = medians.get(case["case"])

		if not data or data["steady"] is None or data["peak"] is None:
			continue

		steady_points.append(
			(float(data["size_mib"]), float(data["stored"]), float(data["steady"]))
		)
		peak_points.append(
			(float(data["size_mib"]), float(data["stored"]), float(data["peak"]))
		)

	out.append("")
	out.append("additive least-squares fit: Mem = a + b*S + c*N")
	out.extend(fit_report("steady RSS", steady_points))
	out.append("")
	out.extend(fit_report("peak RSS", peak_points))

	# A 32,768-byte line needs a 4 * 32,768 = 131,072-byte UTF-32 buffer,
	# exactly glibc's default mmap threshold. Those allocations may or may not
	# be mmap'd depending on the process's dynamic threshold history, so they
	# are reported separately as well.
	heap_cases = [
		case for case in cases
		if case["line_length"] * 4 < base.MMAP_THRESHOLD
	]
	heap_cases = [case for case in heap_cases if case["case"] in medians]

	if heap_cases and len(heap_cases) < len(cases):
		heap_steady = []
		heap_peak = []

		for case in heap_cases:
			data = medians[case["case"]]

			if data["steady"] is None or data["peak"] is None:
				continue

			heap_steady.append(
				(float(data["size_mib"]), float(data["stored"]),
				 float(data["steady"]))
			)
			heap_peak.append(
				(float(data["size_mib"]), float(data["stored"]),
				 float(data["peak"]))
			)

		out.append("")
		out.append(
			"heap-only fit (exclude line buffers at the mmap threshold)"
		)
		out.extend(fit_report("steady RSS", heap_steady))
		out.append("")
		out.extend(fit_report("peak RSS", heap_peak))

	if steady_points:
		steady_residuals = []
		peak_residuals = []

		for case in cases:
			data = medians.get(case["case"])

			if not data or data["steady"] is None or data["peak"] is None:
				continue

			model = model_for(case)
			steady_residuals.append(
				data["steady"] - model["model_storage_kb"]
			)
			peak_residuals.append(data["peak"] - model["model_peak_kb"])

		out.append("")
		out.append("bottom-up model residuals")
		out.append(
			f"steady: median={statistics.median(steady_residuals):.1f} KiB "
			f"min={min(steady_residuals):.1f} KiB "
			f"max={max(steady_residuals):.1f} KiB"
		)
		out.append(
			f"peak: median={statistics.median(peak_residuals):.1f} KiB "
			f"min={min(peak_residuals):.1f} KiB "
			f"max={max(peak_residuals):.1f} KiB"
		)

	# Cross-check against Round 1 points that used the same size and line
	# length (10 MiB with 512-byte and 32,768-byte lines).
	cross_checks = [
		(512, "46,856", "87,592"),
		(32768, "43,680", "84,456"),
	]

	for line_length, round1_steady, round1_peak in cross_checks:
		name = fixture_name(10, line_length)
		cross = medians.get(name)

		if cross and cross["steady"] is not None:
			out.append("")
			out.append(
				f"cross-check: 10 MiB / {line_length} B lines "
				f"steady={cross['steady']} KiB peak={cross['peak']} KiB "
				f"(Round 1: {round1_steady} KiB steady, "
				f"{round1_peak} KiB peak)"
			)

	return "\n".join(out) + "\n"


def main() -> int:
	parser = argparse.ArgumentParser(description=__doc__)
	parser.add_argument("--binary", default=DEFAULT_BINARY)
	parser.add_argument("--workdir", default=DEFAULT_WORKDIR)
	parser.add_argument("--reps", type=int, default=5)
	parser.add_argument("--timeout", type=float, default=180.0)
	parser.add_argument(
		"--mmap-threshold",
		default=None,
		help="set MALLOC_MMAP_THRESHOLD_ for the child processes",
	)
	args = parser.parse_args()

	if not os.path.isfile(args.binary):
		parser.error(f"binary not found: {args.binary}")

	if args.mmap_threshold is not None:
		os.environ["MALLOC_MMAP_THRESHOLD_"] = args.mmap_threshold

	home = base.write_isolated_home(args.workdir)
	fixtures_dir = os.path.join(args.workdir, "round2")
	cases = ensure_fixtures(fixtures_dir)

	total = len(cases) * args.reps
	all_rows = []
	index = 0

	for case in cases:
		for rep in range(args.reps):
			index += 1
			print(
				f"[{index}/{total}] {case['case']} rep {rep + 1}/{args.reps}",
				file=sys.stderr,
				flush=True,
			)
			result = base.run_once(args.binary, home, case, args.timeout)
			row = {
				"case": case["case"],
				"size_mib": case["size_mib"],
				"line_length": case["line_length"],
				"lines": case["lines"],
				"stored_lines": case["stored_lines"],
				"rep": rep + 1,
				**result,
			}
			all_rows.append(row)

	csv_path = os.path.join(args.workdir, "results_round2.csv")

	with open(csv_path, "w", newline="", encoding="utf-8") as stream:
		writer = csv.DictWriter(stream, fieldnames=list(all_rows[0].keys()))
		writer.writeheader()
		writer.writerows(all_rows)

	text = summary(cases, all_rows)
	summary_path = os.path.join(args.workdir, "results_round2_summary.txt")

	with open(summary_path, "w", encoding="utf-8") as stream:
		stream.write(text)

	sys.stdout.write(text)
	print(f"\nCSV: {csv_path}", file=sys.stderr)
	print(f"summary: {summary_path}", file=sys.stderr)

	return 0


if __name__ == "__main__":
	raise SystemExit(main())
