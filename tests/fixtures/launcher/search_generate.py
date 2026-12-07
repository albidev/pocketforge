#!/usr/bin/env python3
"""Generate synthetic multi-page search corpus; no ROM data."""
from pathlib import Path
import struct
import sys

OUT = Path(__file__).resolve().parents[1] / "catalog" / "search-many.pfc"

def make_catalog():
    records = []
    for rank in range(4):
        for i in range(36):
            title = f"{('Alpha' if i % 3 == 0 else 'Beta' if i % 3 == 1 else 'Gamma')} Test {rank:02d} {i:02d}"
            if i == 3:
                title = "MixEd Case: Search-Test!"
            if i == 4:
                title = "Space  Between Words"
            if i == 5:
                title = "Punct. ' & - Query"
            if i == 6:
                title = "Caf\u00e9 Unknown"
            if i == 7:
                title = "Longest " + "X" * 1015
            records.append((0, rank, title, f"ARCADE/synthetic-{rank}-{i:02d}.zip"))
    records.sort(key=lambda r: (r[0], r[1], r[2].casefold(), r[3]))
    table = bytearray(); pool = bytearray()
    for system, rank, title, path in records:
        t = len(pool); pool.extend(title.encode("utf-8") + b"\0")
        p = len(pool); pool.extend(path.encode("utf-8") + b"\0")
        table.extend(struct.pack("<IIII", system, rank, t, p))
    return struct.pack("<4sIII", b"PFC1", len(records), 16 + len(table), len(pool)) + table + pool

DETAILS_OUT = OUT.with_name("details-ids.pfc")


def make_details_catalog():
    """Q07 IDs with CR or LF are valid identities the Q09a store cannot hold."""
    records = [
        (0, 0, "Carriage Return", "ARCADE/cr\rpath.zip"),
        (0, 0, "Line Feed", "ARCADE/lf\npath.zip"),
        (0, 0, "Plain Path", "ARCADE/plain.zip"),
    ]
    table = bytearray(); pool = bytearray()
    for system, rank, title, path in records:
        t = len(pool); pool.extend(title.encode("utf-8") + b"\0")
        p = len(pool); pool.extend(path.encode("utf-8") + b"\0")
        table.extend(struct.pack("<IIII", system, rank, t, p))
    return struct.pack("<4sIII", b"PFC1", len(records), 16 + len(table), len(pool)) + table + pool


def main():
    data = make_catalog()
    if "--check" in sys.argv:
        if not OUT.exists() or OUT.read_bytes() != data:
            print("search fixture is stale", file=sys.stderr); return 1
    else:
        OUT.write_bytes(data)
    print(f"search fixture: {len(data)} bytes")
    details = make_details_catalog()
    if "--check" in sys.argv:
        if not DETAILS_OUT.exists() or DETAILS_OUT.read_bytes() != details:
            print("details fixture is stale", file=sys.stderr); return 1
    else:
        DETAILS_OUT.write_bytes(details)
    print(f"details fixture: {len(details)} bytes")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
