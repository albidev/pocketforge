#!/usr/bin/env python3
"""Generate deterministic synthetic gaming-state vectors."""
import argparse
from pathlib import Path

from pocketforge.gaming_state import GamingState, HistoryEntry, _encode

ROOT = Path(__file__).resolve().parent
VECTORS = {
    "empty.pfgs": _encode(GamingState(1, 1)),
    "golden.pfgs": _encode(GamingState(
        2,
        3,
        ["game:v1:main:7:synthetic/alpha.nes"],
        [HistoryEntry(2, 2, "game:v1:main:4:synthetic/beta.gba"),
         HistoryEntry(1, 1, "game:v1:main:7:synthetic/alpha.nes")],
    )),
}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    mismatches = []
    for name, data in VECTORS.items():
        path = ROOT / name
        if args.check:
            if not path.exists() or path.read_bytes() != data:
                mismatches.append(name)
        else:
            path.write_bytes(data)
    if mismatches:
        raise SystemExit("stale gaming-state vectors: " + ", ".join(mismatches))
    print(f"gaming-state-fixtures: {len(VECTORS)} vectors")


if __name__ == "__main__":
    main()
