#!/usr/bin/env python3
"""Memory benchmark harness for the ROADMAP benchmark round 1.

The script generates deterministic ASCII fixtures, runs nyt through a
pseudo-terminal, and records process memory and startup timings. It does not
modify the repository; fixtures, results and the isolated HOME live under
/tmp/opencode/nyt-bench by default.

Usage (from the repository root, after building `nyt`):

    python3 scripts/bench_memory.py

The primary outputs are:

    /tmp/opencode/nyt-bench/results_round1.csv
    /tmp/opencode/nyt-bench/results_round1_summary.txt
"""

from __future__ import annotations

import argparse
import csv
import errno
import fcntl
import os
import pty
import select
import signal
import statistics
import struct
import sys
import termios
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_BINARY = os.path.join(ROOT, "nyt")
DEFAULT_WORKDIR = "/tmp/opencode/nyt-bench"

FIXTURE_SIZE = 10 * 1024 * 1024
FIXTURE_LINES = [1, 40, 80, 120, 160, 320, 1280, 5120, 20480]
EXTREME_LINES = FIXTURE_SIZE // 2

LINE_SIZE = 112  # sizeof(Line) in the current build
MMAP_THRESHOLD = 128 * 1024


def fixture_name(kind: str, lines: int) -> str:
	if kind == "ascii":
		return f"ascii_10m_{lines}l.txt"
	return "ascii_10m_1c_per_line.txt"


def write_ascii_fixture(path: str, size: int, lines: int) -> None:
	base, remainder = divmod(size, lines)
	with open(path, "wb") as stream:
		for index in range(lines):
			length = base + (1 if index < remainder else 0)
			if length < 1:
				raise ValueError("fixture line would be empty")
			stream.write(b"a" * (length - 1))
			stream.write(b"\n")
	if os.path.getsize(path) != size:
		raise RuntimeError(f"bad fixture size: {path}")


def write_one_char_fixture(path: str, size: int) -> None:
	unit = b"a\n"
	count = size // len(unit)
	chunk = unit * 65536
	with open(path, "wb") as stream:
		while count >= 65536:
			stream.write(chunk)
			count -= 65536
		if count:
			stream.write(unit * count)
	if os.path.getsize(path) != size:
		raise RuntimeError(f"bad fixture size: {path}")


def ensure_fixtures(directory: str) -> list[dict]:
	os.makedirs(directory, exist_ok=True)
	cases = []

	for lines in FIXTURE_LINES:
		name = fixture_name("ascii", lines)
		path = os.path.join(directory, name)
		if not os.path.exists(path) or os.path.getsize(path) != FIXTURE_SIZE:
			write_ascii_fixture(path, FIXTURE_SIZE, lines)
		cases.append({
			"case": name,
			"kind": "ascii",
			"path": path,
			"bytes": FIXTURE_SIZE,
			"lines": lines,
			"stored_lines": lines + 1,
		})

	name = fixture_name("extreme", EXTREME_LINES)
	path = os.path.join(directory, name)
	if not os.path.exists(path) or os.path.getsize(path) != FIXTURE_SIZE:
		write_one_char_fixture(path, FIXTURE_SIZE)
	cases.append({
		"case": name,
		"kind": "extreme",
		"path": path,
		"bytes": FIXTURE_SIZE,
		"lines": EXTREME_LINES,
		"stored_lines": EXTREME_LINES + 1,
	})

	return cases


def write_isolated_home(directory: str) -> str:
	home = os.path.join(directory, "home")
	config_dir = os.path.join(home, ".config", "nytor")
	os.makedirs(config_dir, exist_ok=True)
	# No theme and no language plugins: only file-storage memory is measured.
	with open(os.path.join(config_dir, "config.ny"), "w", encoding="utf-8") as f:
		f.write("# benchmark config: defaults only\n[ui]\n")
	return home


def read_status(pid: int) -> dict[str, int]:
	fields = {}
	try:
		with open(f"/proc/{pid}/status", "r", encoding="ascii") as stream:
			for line in stream:
				if ":" not in line:
					continue
				key, value = line.split(":", 1)
				value = value.strip()
				if not value or not value.split()[0].isdigit():
					continue
				fields[key] = int(value.split()[0])
	except (FileNotFoundError, ProcessLookupError):
		return {}
	return fields


def read_available(master: int) -> bytes:
	try:
		return os.read(master, 65536)
	except OSError as error:
		if error.errno == errno.EIO:
			return b""
		raise


def child_exited(pid: int) -> bool:
	try:
		info = os.waitid(
			os.P_PID,
			pid,
			os.WEXITED | os.WNOHANG | os.WNOWAIT,
		)
	except ChildProcessError:
		return True
	return info is not None


def send_quit(master: int, pid: int) -> tuple[float | None, str]:
	start = time.monotonic()

	attempts = [
		(b"\x11", 5.0, "ctrl+q"),
		(b"\x1bq", 2.0, "alt+q"),
	]

	for payload, timeout, name in attempts:
		try:
			os.write(master, payload)
		except OSError:
			pass

		deadline = time.monotonic() + timeout
		while time.monotonic() < deadline:
			if child_exited(pid):
				return time.monotonic() - start, name

			ready, _, _ = select.select([master], [], [], 0.02)
			if ready:
				read_available(master)

	if child_exited(pid):
		return time.monotonic() - start, "late-exit"

	for sig, name in ((signal.SIGTERM, "SIGTERM"), (signal.SIGKILL, "SIGKILL")):
		try:
			os.kill(pid, sig)
		except ProcessLookupError:
			return time.monotonic() - start, name

		deadline = time.monotonic() + 2.0
		while time.monotonic() < deadline:
			if child_exited(pid):
				return time.monotonic() - start, name
			time.sleep(0.02)

	return None, "unreaped"


def run_once(binary: str, home: str, case: dict, timeout: float) -> dict:
	child, master = pty.fork()
	if child == 0:
		env = os.environ.copy()
		env.update({
			"HOME": home,
			"TERM": "xterm-256color",
			"LC_ALL": "C.UTF-8",
		})
		env.pop("LD_PRELOAD", None)
		os.execve(binary, [binary, case["path"]], env)
		os._exit(127)

	fcntl.ioctl(
		master,
		termios.TIOCSWINSZ,
		struct.pack("HHHH", 24, 80, 0, 0),
	)

	start = time.monotonic()
	first_output = None
	last_output = start
	last_rss = None
	last_rss_change = start
	samples: list[tuple[float, int]] = []
	vmhwm = None
	exited_early = False

	while time.monotonic() - start < timeout:
		now = time.monotonic()

		if child_exited(child):
			exited_early = True
			break

		ready, _, _ = select.select([master], [], [], 0.02)
		if ready:
			data = read_available(master)
			if data:
				if first_output is None:
					first_output = now
				last_output = now

		status = read_status(child)
		rss = status.get("VmRSS")
		if rss is not None:
			samples.append((now, rss))
			if last_rss is None or abs(rss - last_rss) > 512:
				last_rss_change = now
			last_rss = rss
			vmhwm = status.get("VmHWM", vmhwm)

		if (
			first_output is not None
			and now - last_output >= 0.5
			and now - last_rss_change >= 0.5
		):
			break

	settle_time = time.monotonic() - start

	steady_samples = []
	for _ in range(10):
		status = read_status(child)
		if "VmRSS" in status:
			steady_samples.append(status["VmRSS"])
			vmhwm = status.get("VmHWM", vmhwm)
		time.sleep(0.03)

	steady_rss = int(statistics.median(steady_samples)) if steady_samples else None

	shutdown = None
	quit_method = "early-exit" if exited_early else "none"

	if not exited_early:
		shutdown, quit_method = send_quit(master, child)

	try:
		_, status, usage = os.wait4(child, 0)
		exit_code = os.waitstatus_to_exitcode(status)
	except ChildProcessError:
		exit_code = None
		usage = None

	try:
		os.close(master)
	except OSError:
		pass

	return {
		"startup_s": (
			None if first_output is None else first_output - start
		),
		"settle_s": settle_time,
		"shutdown_s": shutdown,
		"steady_rss_kb": steady_rss,
		"vmhwm_kb": vmhwm,
		"ru_maxrss_kb": None if usage is None else usage.ru_maxrss,
		"exit_code": exit_code,
		"quit_method": quit_method,
		"exited_early": exited_early,
	}


def next_power_of_two(value: int) -> int:
	if value <= 1:
		return 1
	return 1 << (value - 1).bit_length()


def utf32_text_chunk(chars: int) -> int:
	"""Approximate resident/allocated bytes for a char-by-char u32string."""
	if chars == 0:
		return 0

	capacity = 4
	while capacity < chars:
		capacity *= 2

	request = capacity * 4

	if request < MMAP_THRESHOLD:
		# glibc chunk: at least 32 bytes, 16-byte aligned, 8 bytes for the
		# in-use header.
		return max(32, (request + 8 + 15) // 16 * 16)

	# Large allocations normally use mmap; only the written text pages are
	# resident, not the unused vector capacity.
	return (chars * 4 + 4095) // 4096 * 4096


def model_for(case: dict) -> dict:
	size = case["bytes"]
	lines = case["lines"]
	stored = case["stored_lines"]

	line_vector_capacity = next_power_of_two(stored)

	if case["kind"] == "extreme":
		text_chars = lines
		text_physical = lines * utf32_text_chunk(1)
	else:
		base, remainder = divmod(size, lines)
		text_chars = 0
		text_physical = 0

		for index in range(lines):
			length = base + (1 if index < remainder else 0)
			chars = length - 1
			text_chars += chars
			text_physical += utf32_text_chunk(chars)

	line_meta = stored * LINE_SIZE
	model_storage = text_physical + line_meta
	line_vector_alloc = line_vector_capacity * LINE_SIZE

	return {
		"text_chars": text_chars,
		"model_text_kb": text_physical // 1024,
		"model_lines_kb": line_meta // 1024,
		"model_storage_kb": model_storage // 1024,
		"line_vector_alloc_kb": line_vector_alloc // 1024,
		"line_vector_padding_kb": (line_vector_alloc - line_meta) // 1024,
	}


def linear_regression(points: list[tuple[float, float]]) -> tuple[float, float, float]:
	n = len(points)
	if n < 2:
		return 0.0, 0.0, 0.0

	mean_x = sum(x for x, _ in points) / n
	mean_y = sum(y for _, y in points) / n

	ss_xx = sum((x - mean_x) ** 2 for x, _ in points)
	ss_xy = sum((x - mean_x) * (y - mean_y) for x, y in points)

	if ss_xx == 0:
		return mean_y, 0.0, 0.0

	slope = ss_xy / ss_xx
	intercept = mean_y - slope * mean_x

	ss_res = sum((y - (intercept + slope * x)) ** 2 for x, y in points)
	ss_tot = sum((y - mean_y) ** 2 for _, y in points)
	r2 = 0.0 if ss_tot == 0 else 1.0 - ss_res / ss_tot

	return intercept, slope, r2


def summary(cases: list[dict], rows: list[dict]) -> str:
	by_case: dict[str, list[dict]] = {}
	for row in rows:
		by_case.setdefault(row["case"], []).append(row)

	out = []
	out.append(
		"case,lines,stored_lines,steady_rss_kb,steady_min,steady_max,"
		"vmhwm_kb,vmhwm_min,vmhwm_max,startup_s,"
		"model_storage_kb,model_text_kb,model_lines_kb,"
		"line_vector_alloc_kb,line_vector_padding_kb"
	)

	medians = {}
	for case in cases:
		case_rows = by_case.get(case["case"], [])
		if not case_rows:
			continue

		def values(key: str):
			return [r[key] for r in case_rows if r[key] is not None]

		def median_int(key: str):
			items = values(key)
			return int(statistics.median(items)) if items else None

		def median_float(key: str):
			items = values(key)
			return statistics.median(items) if items else None

		steady_values = values("steady_rss_kb")
		peak_values = values("vmhwm_kb")
		steady = median_int("steady_rss_kb")
		peak = median_int("vmhwm_kb")
		startup = median_float("startup_s")
		model = model_for(case)
		medians[case["case"]] = {
			"steady": steady,
			"peak": peak,
			"lines": case["lines"],
			"stored": case["stored_lines"],
		}

		startup_text = "n/a" if startup is None else f"{startup:.3f}"
		out.append(
			f"{case['case']},{case['lines']},{case['stored_lines']},"
			f"{steady},{min(steady_values)},{max(steady_values)},"
			f"{peak},{min(peak_values)},{max(peak_values)},{startup_text},"
			f"{model['model_storage_kb']},{model['model_text_kb']},"
			f"{model['model_lines_kb']},{model['line_vector_alloc_kb']},"
			f"{model['line_vector_padding_kb']}"
		)

	normal = [c for c in cases if c["kind"] == "ascii"]
	extreme = next((c for c in cases if c["kind"] == "extreme"), None)

	def points_for(selection: list[dict], key: str):
		points = []
		for case in selection:
			data = medians.get(case["case"])
			if not data or data[key] is None:
				continue
			points.append((data["stored"], data[key]))
		return points

	multi_line_normal = [c for c in normal if c["lines"] != 1]
	selections = [("normal fixtures (exclude extreme)", normal)]
	if multi_line_normal:
		selections.append(
			("multi-line normal (exclude 1-line anomaly)", multi_line_normal)
		)
	if extreme:
		selections.append(("normal + extreme", normal + [extreme]))

	out.append("")
	out.append("linear regression Mem = intercept + slope * stored_lines")
	for title, selection in selections:
		out.append(f"[{title}]")
		for label, key in (("steady_rss", "steady"), ("vmhwm", "peak")):
			points = points_for(selection, key)
			intercept, slope, r2 = linear_regression(points)
			out.append(
				f"{label}: intercept={intercept:.1f} KiB "
				f"slope={slope:.3f} KiB/line ({slope * 1024:.1f} B/line) "
				f"r2={r2:.6f}"
			)

	if extreme and extreme["case"] in medians:
		data = medians[extreme["case"]]
		model = model_for(extreme)
		out.append("")
		out.append("extreme case")
		out.append(
			f"{extreme['case']}: stored_lines={data['stored']} "
			f"steady_rss={data['steady']} KiB vmhwm={data['peak']} KiB "
			f"model_storage={model['model_storage_kb']} KiB "
			f"line_vector_alloc={model['line_vector_alloc_kb']} KiB"
		)

	return "\n".join(out) + "\n"


def main() -> int:
	parser = argparse.ArgumentParser(description=__doc__)
	parser.add_argument("--binary", default=DEFAULT_BINARY)
	parser.add_argument("--workdir", default=DEFAULT_WORKDIR)
	parser.add_argument("--reps", type=int, default=5)
	parser.add_argument("--extreme-reps", type=int, default=3)
	parser.add_argument("--timeout", type=float, default=180.0)
	parser.add_argument("--no-extreme", action="store_true")
	args = parser.parse_args()

	if not os.path.isfile(args.binary):
		parser.error(f"binary not found: {args.binary}")

	home = write_isolated_home(args.workdir)
	cases = ensure_fixtures(args.workdir)

	if args.no_extreme:
		cases = [c for c in cases if c["kind"] != "extreme"]

	all_rows = []
	total = sum(
		args.extreme_reps if c["kind"] == "extreme" else args.reps
		for c in cases
	)

	index = 0
	for case in cases:
		reps = args.extreme_reps if case["kind"] == "extreme" else args.reps
		for rep in range(reps):
			index += 1
			print(
				f"[{index}/{total}] {case['case']} rep {rep + 1}/{reps}",
				file=sys.stderr,
				flush=True,
			)
			result = run_once(args.binary, home, case, args.timeout)
			row = {
				"case": case["case"],
				"kind": case["kind"],
				"bytes": case["bytes"],
				"lines": case["lines"],
				"stored_lines": case["stored_lines"],
				"rep": rep + 1,
				**result,
			}
			all_rows.append(row)

	csv_path = os.path.join(args.workdir, "results_round1.csv")
	with open(csv_path, "w", newline="", encoding="utf-8") as stream:
		writer = csv.DictWriter(stream, fieldnames=list(all_rows[0].keys()))
		writer.writeheader()
		writer.writerows(all_rows)

	text = summary(cases, all_rows)
	summary_path = os.path.join(args.workdir, "results_round1_summary.txt")
	with open(summary_path, "w", encoding="utf-8") as stream:
		stream.write(text)

	sys.stdout.write(text)
	print(f"\nCSV: {csv_path}", file=sys.stderr)
	print(f"summary: {summary_path}", file=sys.stderr)
	return 0


if __name__ == "__main__":
	raise SystemExit(main())
