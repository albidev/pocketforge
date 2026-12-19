"""Static startup references in the factory SD copy. Never execute scripts."""
from collections import Counter
import hashlib
from itertools import islice
import re
import subprocess

from offline import check_registry, local_image, mounted_image

LIMIT = 128 * 1024
MAX_ENTRIES = 128
# Literal indicators only. A shell variable, quote or conditional may change
# their meaning. Never expand, source, print, or execute any of these lines.
PATTERNS = {
    "SYSINIT": rb"^[^:]*:[^:]*:sysinit:",
    "SHUTDOWN": rb"^[^:]*:[^:]*:shutdown:",
    "RESPAWN": rb"^[^:]*:[^:]*:respawn:",
    "RCS": rb"\brcS\b",
    "RCK": rb"\brcK\b",
    "INIT_DIR": rb"/etc/init\.d/",
    "START_GLOB": rb"S(?:\?\?|\[0-9\]\[0-9\])?\*",
    "START": rb"\bstart\b",
    "STOP": rb"\bstop\b",
    "CUBEVOL": rb"\bcubevol\b",
    "RKGAME": rb"\brkgame\b",
    "SD": rb"/mnt/sdcard\b",
    "CUBEGM": rb"\bcubegm\b",
    "MDEV": rb"\bmdev\b",
    "LOCAL": rb"\brc\.local\b",
}


def inspect_file(path):
    if path.is_symlink():
        raise SystemExit("STOP link in startup inventory")
    if not path.exists():
        return "MISSING", set()
    if not path.is_file() or path.stat().st_size > LIMIT:
        return "SKIPPED", set()
    data = path.read_bytes()
    if b"\0" in data:
        return "BINARY", set()
    lines = [line.strip() for line in data.splitlines()]
    tokens = {name for name, pattern in PATTERNS.items()
              if any(re.search(pattern, line) for line in lines
                     if line and not line.startswith(b"#"))}
    return hashlib.sha256(data).hexdigest(), tokens


def inventory(root):
    check_registry(root)
    etc = root / "rootfs/etc"
    init = etc / "init.d"
    for directory in (root/"rootfs", etc, init):
        if directory.is_symlink() or not directory.is_dir():
            raise SystemExit("STOP expected factory rootfs/etc/init.d")
    rows = []
    for path in (etc/"inittab", init/"rcS", init/"rcK", etc/"rc.local"):
        digest, tokens = inspect_file(path)
        rows.append(" ".join([path.name, digest, *sorted(tokens)]))
    entries = list(islice(init.iterdir(), MAX_ENTRIES + 1))
    if len(entries) > MAX_ENTRIES:
        raise SystemExit("STOP init directory limit")
    stats = Counter()
    for path in entries:
        if not re.match(r"^S[0-9][0-9]", path.name):
            continue
        stats["CANDIDATES"] += 1
        digest, tokens = inspect_file(path)
        if digest in ("MISSING", "BINARY", "SKIPPED"):
            stats["SKIPPED"] += 1
            continue
        stats["TEXT"] += 1
        stats.update(tokens)
        if {"START", "STOP"} <= tokens:
            stats["BOTH"] += 1
    rows.append("Snn " + " ".join(f"{key}={stats[key]}" for key in
                                sorted(set(stats) | {"CANDIDATES", "TEXT", "SKIPPED", "BOTH"})))
    return rows


def main():
    with mounted_image(local_image()) as root:
        rows = inventory(root)
    print("FACTORY SD COPY / STATIC REFERENCES ONLY")
    print(*rows, sep="\n")
    print("[PASS] offline inventory / live startup and shutdown UNKNOWN")


if __name__ == "__main__":
    try:
        main()
    except (OSError, subprocess.SubprocessError, KeyboardInterrupt):
        raise SystemExit("STOP local startup inventory incomplete")
