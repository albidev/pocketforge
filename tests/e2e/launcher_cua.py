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
            return [dict(kv.split("=", 1) for kv in line.split()) for line in lines[:count]]
        time.sleep(0.05)
    lines = path.read_text().splitlines() if path.exists() else []
    raise RuntimeError(f"expected {count} trace lines, got {len(lines)}")


def run(name, catalog_name, actions, shots, workdir):
    catalog = (CATALOGS / catalog_name) if catalog_name and "/" not in catalog_name else (
        Path(catalog_name) if catalog_name else None)
    trace = workdir / f"{name}.trace"
    env = dict(os.environ, PF_DESKTOP_TRACE=str(trace))
    argv = [str(DESKTOP)] + ([str(catalog)] if catalog else [])
    proc = subprocess.Popen(argv, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
    failures = []
    try:
        window = find_window(proc.pid, time.monotonic() + 10)
        read_trace(trace, 1, time.monotonic() + 5)
        for i, key in enumerate(actions, start=1):
            cua("press_key", {"pid": proc.pid, "window_id": window, "key": KEYS[key]})
            got = read_trace(trace, i + 1, time.monotonic() + 5)[i]
            want = oracle(catalog, actions[:i])
            if got["action"] != ACTION_NAMES[key]:
                failures.append(f"{name} step {i}: action {got['action']} != {ACTION_NAMES[key]}")
            for field in ("screen", "selected", "platform", "game", "hash"):
                if got[field] != want[field]:
                    failures.append(f"{name} step {i} ({actions[:i]}): {field} {got[field]} != {want[field]}")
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
    scenarios = list(SCENARIOS)
    if args.catalog:
        # Every platform, first and next page, back stack; works for any non-empty catalog.
        scenarios.append(("private_catalog", str(args.catalog.resolve()), "A" + "ARRLBD" * 13 + "ARB" + "BAB"))
    failures = []
    with tempfile.TemporaryDirectory(dir=os.environ.get("TMPDIR")) as tmp:
        for scenario in scenarios:
            failures += run(*scenario, args.shots, Path(tmp))
    for f in failures:
        print("FAIL", f, file=sys.stderr)
    steps = sum(len(s[2]) for s in scenarios)
    print(f"launcher-e2e: {len(failures)} failure(s), {len(scenarios)} scenario(s), {steps} key(s)")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())