#!/usr/bin/env python3
"""End-to-end tests for the optional toy image (batch 27).

Boots `make qemu-toys` with a fresh, disposable fs-toys.img (never fs.img),
puts a few fixture files into that image before boot, and drives the serial
console as root and as alice.  Logic-level checks live in `/toy selftest`;
this script covers the real terminal paths: fixed snapshots, stdin/pipes,
interactive maze solving, animation, signals, job control, UID filtering and
exit statuses.

    make test-toys CPUS=1
    python3 tests/test-toys.py --cpus 1

Run serially with other QEMU tests in this checkout.
"""

import argparse
import json
import os
import re
import signal
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
RESULTS = ROOT / "test-results"
IMAGE = "fs-toys.img"


class Guest:
    """One `make qemu-toys' session in its own process group."""

    def __init__(self, cpus, log_path):
        self.cpus = cpus
        self.log_path = log_path
        self.log = open(log_path, "wb")
        self.proc = subprocess.Popen(
            ["make", "qemu-toys", f"CPUS={cpus}"],
            cwd=ROOT, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, start_new_session=True)
        os.set_blocking(self.proc.stdout.fileno(), False)
        self.output = ""

    def read(self):
        while True:
            try:
                buf = os.read(self.proc.stdout.fileno(), 4096)
            except BlockingIOError:
                break
            if not buf:
                break
            self.output += buf.decode("utf-8", "replace")

    def send(self, data):
        if isinstance(data, str):
            data = data.encode()
        self.proc.stdin.write(data)
        self.proc.stdin.flush()

    def expect(self, pattern, start=0, timeout=30):
        deadline = time.monotonic() + timeout
        while True:
            self.read()
            text = self.output[start:]
            if re.search(pattern, text, re.M):
                return text
            if "panic:" in text or "usertrap():" in text:
                raise RuntimeError(f"guest failure while waiting for "
                                   f"{pattern!r}: {text[-1500:]!r}")
            if self.proc.poll() is not None:
                raise RuntimeError(f"QEMU exited while waiting for "
                                   f"{pattern!r}: {text[-1500:]!r}")
            if time.monotonic() >= deadline:
                raise RuntimeError(f"timeout waiting for {pattern!r}: "
                                   f"{text[-1500:]!r}")
            time.sleep(0.02)

    def command(self, text, timeout=30):
        self.read()
        start = len(self.output)
        self.send(text + "\n")
        return self.expect(r"\$ *$", start, timeout)

    def login(self, user, password):
        start = len(self.output)
        self.send(user + "\n")
        self.expect(r"Password: $", start, 30)
        start = len(self.output)
        self.send(password + "\n")
        self.expect(r"\$ *$", start, 30)

    def logout(self):
        self.read()
        start = len(self.output)
        self.send("exit\n")
        self.expect(r"login: $", start, 30)

    def stop(self):
        if self.proc.poll() is None:
            try:
                os.killpg(self.proc.pid, signal.SIGTERM)
            except ProcessLookupError:
                pass
        try:
            self.proc.wait(timeout=5)
        except subprocess.TimeoutExpired:
            try:
                os.killpg(self.proc.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
            self.proc.wait()
        self.read()
        self.log.write(self.output.encode())
        self.log.close()
        self.proc.stdin.close()
        self.proc.stdout.close()


def run(cmd, **kw):
    result = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, **kw)
    if result.returncode != 0:
        raise RuntimeError(f"{cmd} failed:\n{result.stdout}\n{result.stderr}")
    return result


def build_image(tmpdir):
    """Rebuild fs-toys.img from scratch and add fixture files."""
    path = ROOT / IMAGE
    if path.exists():
        path.unlink()
    run(["make", IMAGE])
    fixtures = {
        "fx-empty": b"",
        "fx-esc": b"a\tb\x1bc\x80\nline2\n",
        "fx-long": b"x" * 45 + b"\n",
        "fx-nine": b"".join(f"L{i}\n".encode() for i in range(1, 10)),
        "fx-nonl": b"no-newline",
        "fx-fit": b"Q" * (8 * 38),
        "fx-overfit": b"Q" * (8 * 38 + 1),
        "fx-4095": b"Y" * 4095,
        "fx-4096": b"Z" * 4096,
        "fx-4097": b"Z" * 4097,
        "fx-q": b"q\n",
    }
    for name, data in fixtures.items():
        host = Path(tmpdir) / name
        host.write_bytes(data)
        run([sys.executable, "tools/onyxfs.py", "put", IMAGE, str(host), name])


def stat_value(text, key):
    match = re.search(rf"\b{key}=(\d+)", text)
    if not match:
        raise AssertionError(f"missing {key}= in {text!r}")
    return int(match.group(1))


def test_result(out, program="/toy"):
    m = re.search(rf"^TEST RESULT {re.escape(program)} (-?\d+)\r?$", out, re.M)
    if not m:
        raise AssertionError(f"no TEST RESULT for {program}: {out!r}")
    return int(m.group(1))


def card_lines(out):
    lines = [l.rstrip("\r") for l in out.splitlines()]
    return [l for l in lines if len(l) == 40 and l[:1] in "+|"]


def map_lines(out):
    lines = [l.rstrip("\r") for l in out.splitlines()]
    return [l for l in lines if len(l) == 21 and set(l) <= set("#@O*? ")]


def parse_map(lines):
    if len(lines) < 11:
        raise AssertionError(f"not a map: {lines!r}")
    grid = lines[-11:]
    for y, row in enumerate(grid):
        if y in (0, 10) and set(row) != {"#"}:
            raise AssertionError(f"bad border row: {row!r}")
    return grid


def wait_map(q, start, timeout=20):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        q.read()
        lines = map_lines(q.output[start:])
        if len(lines) >= 11:
            return parse_map(lines)
        time.sleep(0.02)
    raise AssertionError(f"no complete map: {q.output[start:][-800:]!r}")


def solve(grid, start=None):
    """BFS over cell centres (odd coordinates, 2-unit moves)."""
    pos = start
    exit_pos = None
    for y in range(11):
        for x in range(21):
            if grid[y][x] == "@":
                pos = (x, y)
            elif grid[y][x] == "O":
                exit_pos = (x, y)
    if pos is None or exit_pos is None:
        raise AssertionError(f"missing @ or O in {grid!r}")
    dirs = [("w", 0, -1), ("d", 1, 0), ("s", 0, 1), ("a", -1, 0)]
    prev = {pos: None}
    queue = [pos]
    while queue:
        cur = queue.pop(0)
        if cur == exit_pos:
            break
        for ch, dx, dy in dirs:
            nx, ny = cur[0] + 2 * dx, cur[1] + 2 * dy
            mx, my = cur[0] + dx, cur[1] + dy
            if not (0 <= nx < 21 and 0 <= ny < 11):
                continue
            if grid[my][mx] == "#" or grid[ny][nx] == "#":
                continue
            if (nx, ny) in prev:
                continue
            prev[(nx, ny)] = (cur, ch)
            queue.append((nx, ny))
    if exit_pos not in prev:
        raise AssertionError(f"exit unreachable from {pos}")
    path = []
    cur = exit_pos
    while prev[cur] is not None:
        p, ch = prev[cur]
        path.append(ch)
        cur = p
    path.reverse()
    return "".join(path)


def frames_of(out):
    """Split life output into (gen, alive, grid)."""
    lines = [l.rstrip("\r") for l in out.splitlines()]
    frames = []
    i = 0
    while i < len(lines):
        if len(lines[i]) == 40 and set(lines[i]) <= set(".#"):
            grid = lines[i:i + 12]
            if len(grid) != 12 or any(len(r) != 40 or set(r) - set(".#")
                                      for r in grid):
                raise AssertionError(f"bad grid at {i}: {lines[i:i+12]!r}")
            i += 12
            m = re.match(r"generation (\d+) / alive (\d+)$", lines[i])
            if not m:
                raise AssertionError(f"missing footer after grid: "
                                     f"{lines[i]!r}")
            frames.append((int(m.group(1)), int(m.group(2)), grid))
            i += 1
        else:
            i += 1
    return frames


def test_root(q):
    baseline = q.command("testrun /check --stats")
    assert stat_value(baseline, "violations") == 0, baseline
    # Index, help and selftest.
    out = q.command("/toy")
    for word in ("fortune", "postcard", "maze", "aquarium", "life",
                 "selftest"):
        assert word in out, out
    assert "\x1b" not in out
    out = q.command("/help toy")
    assert "toy" in out and "fs-toys.img" in out, out
    out = q.command("testrun /toy selftest")
    assert test_result(out) == 0, out
    assert "toy selftest: OK (6 suites)" in out, out

    # Fortune: fixed seed snapshot, determinism, boundaries, invalid input.
    snap1 = q.command("/toy fortune --seed 42")
    snap2 = q.command("/toy fortune --seed 42")
    for snap in (snap1, snap2):
        assert "+-- OnyxOS / seed 42 --+" in snap, snap
        assert ("A sleeping process is also making progress: in its dreams."
                in snap), snap
        assert "\x1b" not in snap
    assert snap1.splitlines()[1:] == snap2.splitlines()[1:]
    assert "+-- OnyxOS / seed 0 --+" in q.command("/toy fortune --seed 0")
    assert ("+-- OnyxOS / seed 4294967295 --+"
            in q.command("/toy fortune --seed 4294967295"))
    for bad in ("abc", "-1", "4294967296", "12x", ""):
        cmd = "testrun /toy fortune --seed " + bad if bad else \
              "testrun /toy fortune --seed"
        assert test_result(q.command(cmd)) == 2, bad
    assert test_result(q.command("testrun /toy fortune --bogus")) == 2

    # Postcard: empty, normal, control bytes, wrapping, truncation, cap.
    out = q.command("testrun /toy postcard < /fx-empty")
    assert test_result(out) == 0
    lines = card_lines(out)
    assert len(lines) == 5, lines
    assert all(len(l) == 40 for l in lines)
    assert "[ONYX / RV64]" in lines[2] and lines[2].endswith("|")

    out = q.command("/echo hello | /toy postcard")
    lines = card_lines(out)
    assert len(lines) == 6 and lines[1].startswith("|hello "), lines
    assert "[ONYX / RV64]" in lines[3]
    assert "\x1b" not in out

    out = q.command("testrun /toy postcard < /fx-esc")
    assert test_result(out) == 0
    assert "\x1b" not in out, "ESC leaked from fixture into output"
    lines = card_lines(out)
    assert any("a b?c?" in l for l in lines), lines

    out = q.command("testrun /toy postcard < /fx-long")
    lines = card_lines(out)
    # border + 2 wrapped content lines (38 + 7) + separator + 2 stamps + border
    assert len(lines) == 7, lines
    assert lines[1] == "|" + "x" * 38 + "|"
    assert lines[2].startswith("|xxxxxxx") and lines[2].endswith(" " * 31 + "|")

    out = q.command("testrun /toy postcard < /fx-nine")
    lines = card_lines(out)
    assert any("... truncated ..." in l for l in lines), lines
    assert len(lines) == 2 + 8 + 1 + 1 + 2, len(lines)

    out = q.command("testrun /toy postcard < /fx-nonl")
    assert "|no-newline " in out

    # Exactly 8 lines x 38 columns fits; one more byte truncates.
    out = q.command("testrun /toy postcard < /fx-fit")
    assert test_result(out) == 0 and "... truncated ..." not in out
    assert len(card_lines(out)) == 2 + 8 + 1 + 2, card_lines(out)
    out = q.command("testrun /toy postcard < /fx-overfit")
    assert test_result(out) == 0 and "... truncated ..." in out
    # Inputs at and beyond the 4096-byte read cap stop there (no hang) and
    # are shown truncated because the card only holds 304 columns.
    for name in ("fx-4095", "fx-4096", "fx-4097"):
        out = q.command(f"testrun /toy postcard < /{name}", timeout=15)
        assert test_result(out) == 0 and "... truncated ..." in out, name
    assert test_result(q.command("testrun /toy postcard extra")) == 2

    # Life: still life, oscillator, glider translation, edge death, ANSI.
    out = q.command("testrun /toy life --pattern block --steps 0")
    assert test_result(out) == 0
    frames = frames_of(out)
    assert len(frames) == 1 and frames[0][1] == 4 and frames[0][0] == 0
    assert "\x1b" not in out

    out = q.command("/toy life --pattern blinker --steps 2")
    frames = frames_of(out)
    assert [f[0] for f in frames] == [0, 1, 2]
    assert all(f[1] == 3 for f in frames)
    assert frames[0][2] == frames[2][2] and frames[0][2] != frames[1][2]
    assert "\x1b" not in out

    out = q.command("/toy life --pattern glider --steps 4")
    frames = frames_of(out)
    assert len(frames) == 5 and frames[0][1] == 5 and frames[4][1] == 5
    g0, g4 = frames[0][2], frames[4][2]
    for y in range(12):
        for x in range(40):
            sy, sx = y - 1, x - 1
            want = (0 <= sy < 12 and 0 <= sx < 40 and g0[sy][sx] == "#")
            assert (g4[y][x] == "#") == want, (y, x)

    assert test_result(q.command("testrun /toy life --pattern nope")) == 2
    assert test_result(q.command("testrun /toy life --steps 101")) == 2
    assert test_result(q.command("testrun /toy life --steps abc")) == 2

    start = time.monotonic()
    out = q.command("testrun /toy life --pattern block --steps 1 --ansi",
                    timeout=30)
    assert test_result(out) == 0
    assert out.count("\x1b[2J\x1b[H") == 2, out
    assert time.monotonic() - start >= 0.3, "ANSI life did not pause"

    # Aquarium: default snapshots, ANSI frames, argument validation.
    out = q.command("testrun /toy aquarium --frames 1")
    assert test_result(out) == 0
    lines = [l.rstrip("\r") for l in out.splitlines()]
    tank = [l for l in lines if len(l) == 60]
    assert len(tank) == 18, len(tank)
    assert "idle is fine" in tank[17]
    assert "frame 1/1" in out and "fish " in out and "free " in out
    assert "\x1b" not in out

    start = time.monotonic()
    out = q.command("/toy aquarium --frames 2", timeout=30)
    assert "frame 1/2" in out and "frame 2/2" in out
    assert time.monotonic() - start >= 0.5, "aquarium did not pause"

    out = q.command("testrun /toy aquarium --frames 2 --ansi", timeout=30)
    assert test_result(out) == 0
    assert out.count("\x1b[2J\x1b[H") == 2, out
    for bad in ("0", "121", "abc"):
        assert test_result(q.command(
            f"testrun /toy aquarium --frames {bad}")) == 2, bad
    assert test_result(q.command("testrun /toy aquarium --bogus")) == 2

    # Maze: deterministic map, ANSI, interactive bump + hint + solve.
    out1 = q.command("testrun /toy maze --seed 42 < /fx-q")
    assert test_result(out1) == 0
    grid1 = parse_map(map_lines(out1))
    assert "Page-Table Caverns M1-42" in out1
    assert "\x1b" not in out1
    out2 = q.command("testrun /toy maze --seed 42 < /fx-q")
    assert parse_map(map_lines(out2)) == grid1
    out_ansi = q.command("testrun /toy maze --seed 42 --ansi < /fx-q")
    assert test_result(out_ansi) == 0 and "\x1b[2J\x1b[H" in out_ansi

    # Interactive solve with a deliberate wall bump and one hint.
    q.read()
    start = len(q.output)
    q.send("/toy maze --seed 42\n")
    q.expect(r"Commands: w/a/s/d move, h hint, q quit", start, 20)
    grid = wait_map(q, start)

    bump_mark = len(q.output)
    q.send("w\n")  # start (1,1) has a wall above it
    grid_after_bump = wait_map(q, bump_mark)
    assert grid_after_bump == grid, "wall bump moved the player"

    mark = len(q.output)
    q.send("h\n")
    hint_text = q.expect(r"hint: [wasd] \(\d+ steps to exit\)", mark, 20)
    m = re.search(r"hint: ([wasd]) \((\d+) steps to exit\)", hint_text)
    hint_dir, hint_steps = m.group(1), int(m.group(2))
    path = solve(grid)
    assert len(path) == hint_steps, (path, hint_steps)
    assert path[0] == hint_dir, (path, hint_dir)
    wait_map(q, mark)

    mark = len(q.output)
    for ch in path:
        q.send(ch + "\n")
        time.sleep(0.03)
    q.expect(r"You escaped the cavern!", mark, 30)
    q.expect(r"\$ *$", mark, 30)
    m = re.search(r"moves: (\d+)  bumps: (\d+)  fragments: (\d+)/3  "
                  r"notes: (\d+)/3  assisted: (yes|no)", q.output[mark:])
    assert m, q.output[mark:]
    assert int(m.group(1)) == len(path), m.groups()
    assert int(m.group(2)) == 1, m.groups()
    assert m.group(5) == "yes", m.groups()

    # Invalid actions, overlong line, then quit.
    q.send("/toy maze --seed 7\n")
    q.expect(r"Commands: w/a/s/d move, h hint, q quit", len(q.output), 20)
    mark = len(q.output)
    q.send("x\n")
    q.expect(r"unknown action", mark, 20)
    q.send("ww\n")
    q.expect(r"one action per line", mark, 20)
    mark = len(q.output)
    q.send("w" * 70 + "\n")
    q.expect(r"line too long", mark, 20)
    mark = len(q.output)
    q.send("q\n")
    q.expect(r"\$ *$", mark, 20)
    assert "\nalive\n" in q.command("/echo alive")
    assert q.command("jobs").count("running") == 0

    # Ctrl-C and Ctrl-Z/fg on a bounded animation.
    q.read()
    start = len(q.output)
    q.send("/toy aquarium --frames 60\n")
    q.expect(r"frame 1/60", start, 20)
    start = len(q.output)
    q.send(b"\x03")
    q.expect(r"\$ *$", start, 20)
    assert q.command("jobs").count("[") == 0

    q.read()
    start = len(q.output)
    q.send("/toy aquarium --frames 60\n")
    q.expect(r"frame 1/60", start, 20)
    start = len(q.output)
    q.send(b"\x1a")
    q.expect(r"\$ *$", start, 20)
    jobs = q.command("jobs")
    m = re.search(r"\[(\d+)\] stopped", jobs)
    assert m, jobs
    pg = m.group(1)
    mark = len(q.output)
    q.send(f"fg {pg}\n")
    q.expect(r"frame [2-9]\d*/60", mark, 20)
    q.send(b"\x03")
    q.expect(r"\$ *$", len(q.output), 20)
    assert q.command("jobs").count("[") == 0

    # Shell healthy, no leftover toy process, no leaked fds/VMAs and no
    # invariant violations.
    ps = q.command("ps")
    for line in ps.splitlines():
        fields = line.split()
        if fields and fields[-1] == "toy":
            raise AssertionError(f"toy process left behind: {line!r}")
    out = q.command("testrun /check --stats")
    assert stat_value(out, "violations") == 0, out
    assert stat_value(out, "fd") == stat_value(baseline, "fd"), (baseline, out)
    assert stat_value(out, "vma") == stat_value(baseline, "vma"), (baseline, out)


def test_alice(q):
    q.logout()
    q.login("alice", "alice")
    out = q.command("id")
    assert "uid=1001" in out, out
    out = q.command("testrun /toy selftest")
    assert test_result(out) == 0 and "toy selftest: OK (6 suites)" in out
    out = q.command("/toy fortune --seed 42")
    assert "A sleeping process is also making progress: in its dreams." in out
    out = q.command("testrun /toy maze --seed 42 < /fx-q")
    assert test_result(out) == 0 and "M1-42" in out
    out = q.command("testrun /toy aquarium --frames 1")
    assert test_result(out) == 0
    names = [l for l in out.splitlines() if l.startswith("names:")]
    assert names, out
    assert "sh" in names[0] and "toy" in names[0], names[0]
    for other in ("init", "agent", "login"):
        assert other not in names[0], names[0]


def main():
    parser = argparse.ArgumentParser(description="toy image end-to-end tests")
    parser.add_argument("--cpus", type=int, choices=(1, 3),
                        default=int(os.environ.get("CPUS", "3")))
    args = parser.parse_args()
    if not (ROOT / "kernel" / "kernel").exists():
        run(["make", "kernel/kernel"])
    RESULTS.mkdir(parents=True, exist_ok=True)
    stamp = str(time.time_ns())
    log_path = RESULTS / f"{stamp}-toys-cpu{args.cpus}.serial.log"
    with tempfile.TemporaryDirectory(prefix="toy-fixtures-") as tmpdir:
        build_image(tmpdir)
        guest = Guest(args.cpus, log_path)
        try:
            guest.expect(r"login: $", 0, 30)
            guest.login("root", "root")
            test_root(guest)
            test_alice(guest)
        except BaseException:
            guest.read()
            print(guest.output[-2500:])
            raise
        finally:
            guest.stop()
    summary = {
        "cpus": args.cpus, "argv": sys.argv,
        "commit": run(["git", "rev-parse", "HEAD"]).stdout.strip(),
        "status": "PASS", "seconds": round(time.time(), 3),
    }
    (RESULTS / f"{stamp}-toys-summary.json").write_text(
        json.dumps(summary, indent=2))
    print(f"toys: PASS cpus={args.cpus} serial log {log_path}")


if __name__ == "__main__":
    try:
        main()
    except (RuntimeError, AssertionError, subprocess.CalledProcessError) as exc:
        print(f"FAIL: {exc}", file=sys.stderr)
        sys.exit(1)
