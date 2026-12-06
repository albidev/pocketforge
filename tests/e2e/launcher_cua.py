#!/usr/bin/env python3
"""Desktop launcher e2e through the real input path (macOS, cua-driver).

Launches build/graphics-desktop on a synthetic catalog with PF_DESKTOP_TRACE,
sends keys through cua-driver (background delivery, no focus steal), and checks
every frame the app reports against the portable-core oracle
build/launcher-snap. Optional screenshots go to --shots DIR for visual review.

Not part of `make check`: it needs a macOS GUI session, SDL2 and cua-driver.
CUA_DRIVER overrides the cua-driver binary. The C launcher test stays the authority on logic; this proves the same
behaviour survives SDL event delivery. Usage:

    make desktop build/launcher-snap
    python3 tests/e2e/launcher_cua.py [--shots build/e2e-shots-<stamp>]
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DESKTOP = ROOT / "build" / "graphics-desktop"
SNAP = ROOT / "build" / "launcher-snap"
CATALOGS = ROOT / "tests" / "fixtures" / "catalog"
KEYS = {"U": "up", "D": "down", "L": "left", "R": "right", "A": "return", "B": "x"}
ACTION_NAMES = {"U": "up", "D": "down", "L": "left", "R": "right", "A": "accept", "B": "back"}
PAGE_ROWS = 7  # PF_LAUNCHER_PAGE_ROWS

# (name, catalog, actions): each scenario starts from a fresh process.
SCENARIOS = [
    ("browse_browser", "browser.pfc", "AARRLLBDADBDDDDARRRRBBRD"),
    ("empty_platform_and_back_stack", "browser.pfc", "ADAUAABBA"),
    ("platform_page2_single_rom", "browser.pfc", "ARDDDAUDRLBLRDDDDDD"),
    ("golden_counts", "golden.pfc", "ARLDDDDA"),
    ("empty_catalog", "empty.pfc", "AADAB"),
    ("no_catalog_modes", None, "ABRABDABUL"),
]


CUA = os.environ.get("CUA_DRIVER") or shutil.which("cua-driver") or "cua-driver"


def cua(tool, args):
    out = subprocess.run([CUA, "call", tool, json.dumps(args)],
                         capture_output=True, text=True, timeout=30)
    if out.returncode:
        raise RuntimeError(f"cua-driver {tool} failed: {out.stderr.strip() or out.stdout.strip()}")
    try:
        return json.loads(out.stdout)
    except json.JSONDecodeError:
        return {"raw": out.stdout}


def oracle(catalog, actions):
    """Expected trace line for a state, from the portable core (no SDL)."""
    with tempfile.TemporaryDirectory() as tmp:
        out = subprocess.run([str(SNAP), str(catalog) if catalog else "-", actions or "-",
                              os.path.join(tmp, "f.ppm")], capture_output=True, text=True, check=True)
    return dict(kv.split("=", 1) for kv in out.stdout.split())


def find_window(pid, deadline):
    while time.monotonic() < deadline:
        res = cua("list_windows", {"pid": pid})
        wins = res.get("windows") or res.get("structuredContent", {}).get("windows") or []
        for w in wins:
            if w.get("pid") == pid and "PocketForge" in (w.get("title") or ""):
                return w["window_id"]
        time.sleep(0.2)
    raise RuntimeError(f"no PocketForge window for pid {pid}")


def read_trace(path, count, deadline):
    while time.monotonic() < deadline:
        lines = path.read_text().splitlines() if path.exists() else []
        if len(lines) >= count:
            return [dict(kv.split("=", 1) for kv in line.split()) for line in lines]
        time.sleep(0.05)
    lines = path.read_text().splitlines() if path.exists() else []
    raise RuntimeError(f"expected {count} trace lines, got {len(lines)}")


def check_frame(name, step, prefix, got, want_action, catalog, failures):
    want = oracle(catalog, prefix)
    if got.get("seq") != str(step):
        failures.append(f"{name} step {step}: seq {got.get('seq')} != {step}")
    if got.get("action") != want_action:
        failures.append(f"{name} step {step}: action {got.get('action')} != {want_action}")
    for field in ("screen", "selected", "platform", "game", "hash"):
        if got.get(field) != want[field]:
            failures.append(f"{name} step {step} ({prefix or 'start'}): {field} {got.get(field)} != {want[field]}")


def check_line_count(name, rows, actions):
    extra = len(rows) - len(actions) - 1
    return [f"{name}: {extra} unexpected trailing trace line(s)"] if extra else []


def run(name, catalog_name, actions, shots, workdir):
    """Returns (failures, trace rows). Every trace line, including the startup frame,
    must match the oracle, and the app must report exactly one line per key."""
    catalog = (CATALOGS / catalog_name) if catalog_name and "/" not in catalog_name else (
        Path(catalog_name) if catalog_name else None)
    trace = workdir / f"{name}.trace"
    env = dict(os.environ, PF_DESKTOP_TRACE=str(trace))
    argv = [str(DESKTOP)] + ([str(catalog)] if catalog else [])
    proc = subprocess.Popen(argv, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
    failures, rows = [], []
    try:
        window = find_window(proc.pid, time.monotonic() + 10)
        rows = read_trace(trace, 1, time.monotonic() + 5)
        check_frame(name, 0, "", rows[0], "start", catalog, failures)
        for i, key in enumerate(actions, start=1):
            cua("press_key", {"pid": proc.pid, "window_id": window, "key": KEYS[key]})
            rows = read_trace(trace, i + 1, time.monotonic() + 5)
            check_frame(name, i, actions[:i], rows[i], ACTION_NAMES[key], catalog, failures)
        time.sleep(0.5)  # let any stray event land before counting
        rows = read_trace(trace, len(actions) + 1, time.monotonic() + 1)
        failures += check_line_count(name, rows, actions)
        if shots:
            shot = (shots / f"{name}.png").resolve()   # the daemon has its own cwd
            # SDL exposes no accessibility tree; skip the AX walk (it times out at 20 s).
            cua("get_window_state", {"pid": proc.pid, "window_id": window, "include_accessibility_tree": False,
                                     "screenshot_out_file": str(shot)})
            if not shot.exists():
                failures.append(f"{name}: screenshot not written to {shot}")
        if proc.poll() is not None:
            err = proc.stderr.read().strip() if proc.stderr else ""
            failures.append(f"{name}: app exited early rc={proc.returncode}: {err}")
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=5)
        except subprocess.TimeoutExpired:
            proc.kill()
    print(f"{name}: {len(actions)} key(s), {'ok' if not failures else f'{len(failures)} failure(s)'}")
    return failures, rows


def platform_counts(catalog):
    """Per-platform counts from the Python reader, independent of the C launcher."""
    sys.path.insert(0, str(ROOT / "src"))
    from pocketforge.catalog import SYSTEM_IDS, read_catalog
    records = read_catalog(Path(catalog).read_bytes())
    return [sum(1 for r in records if r["system"] == s) for s in SYSTEM_IDS]


def all_platforms_walk(counts):
    """Home -> platforms; for each non-empty platform open its games, show page 2 when
    it exists, go back; move down; end at home. Empty platforms are only focused."""
    keys = "A"
    for p, n in enumerate(counts):
        if n:
            keys += "A" + ("R" if n > PAGE_ROWS else "") + "B"
        if p < len(counts) - 1:
            keys += "D"
    return keys + "B"


def walk_coverage(name, counts, rows):
    """Asserts the walk really opened every non-empty platform and its second page."""
    opened = {int(r["platform"]) for r in rows if r.get("screen") == "games"}
    paged = {int(r["platform"]) for r in rows if r.get("screen") == "games" and int(r["game"]) >= PAGE_ROWS}
    failures = []
    for p, n in enumerate(counts):
        if n and p not in opened:
            failures.append(f"{name}: platform {p} ({n} games) never opened")
        if n > PAGE_ROWS and p not in paged:
            failures.append(f"{name}: platform {p} second page never shown")
        if not n and p in opened:
            failures.append(f"{name}: empty platform {p} opened a game list")
    print(f"{name}: coverage {len(opened)} platform(s) opened, {len(paged)} with page 2")
    return failures


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--shots", type=Path, help="directory for final-state screenshots (must not exist)")
    ap.add_argument("--catalog", type=Path, help="also browse a private PFC1 file (local only; keep its "
                    "screenshots out of Git)")
    args = ap.parse_args(argv)
    if sys.platform != "darwin" or not shutil.which(CUA):
        print("launcher-e2e: skipped (needs macOS and cua-driver)")
        return 0
    for binary in (DESKTOP, SNAP):
        if not binary.exists():
            print(f"missing {binary.relative_to(ROOT)}; run: make desktop build/launcher-snap", file=sys.stderr)
            return 2
    if args.shots:
        args.shots = args.shots.resolve()
        args.shots.mkdir(parents=True, exist_ok=False)
    walks = [("all_platforms_browser", CATALOGS / "browser.pfc")]
    if args.catalog:
        walks.append(("private_catalog", args.catalog.resolve()))
    scenarios: list = [(n, c, a, None) for n, c, a in SCENARIOS]
    for name, path in walks:
        counts = platform_counts(path)
        scenarios.append((name, str(path), all_platforms_walk(counts), counts))
    failures = []
    with tempfile.TemporaryDirectory(dir=os.environ.get("TMPDIR")) as tmp:
        for name, catalog, actions, counts in scenarios:
            got, rows = run(name, catalog, actions, args.shots, Path(tmp))
            failures += got
            if counts is not None:
                failures += walk_coverage(name, counts, rows)
    for f in failures:
        print("FAIL", f, file=sys.stderr)
    steps = sum(len(sc[2]) for sc in scenarios)
    print(f"launcher-e2e: {len(failures)} failure(s), {len(scenarios)} scenario(s), {steps} key(s)")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())