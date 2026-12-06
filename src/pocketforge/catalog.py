"""PFC1 portable little-endian catalog compiler.

The binary contract is documented in docs/contracts/PFC1.md. System IDs and
the byte layout are frozen: never renumber, reorder or reinterpret them.
Breaking changes require a new magic/version and a migration path.
"""
import struct
from pathlib import Path
from .gaming import metadata

MAGIC = b"PFC1"
HEADER_SIZE = 16
RECORD_SIZE = 16
# The C reader seeks with signed long offsets; keep files portable to 32-bit targets.
MAX_CATALOG_BYTES = 0x7FFFFFFF
# Frozen PFC1 system IDs: the tuple index is the on-disk ID. Append-only;
# a new system must take the next free ID and update the C reader together.
SYSTEM_IDS = (
    "arcade",      # 0
    "atari",       # 1
    "gamegear",    # 2
    "gb",          # 3
    "gba",         # 4
    "gbc",         # 5
    "megadrive",   # 6
    "nes",         # 7
    "ngpc",        # 8
    "pce",         # 9
    "ps1",         # 10
    "sms",         # 11
    "snes",        # 12
    "wonderswan",  # 13
)
# English rank vocabulary (see gaming.metadata). Rank is not proof of game language.
RANK_ENGLISH, RANK_ENGLISH_REGION, RANK_UNKNOWN, RANK_OTHER_LANGUAGE = range(4)
RANK_COUNT = 4
# Sync with gaming.SYSTEMS is enforced by tests/test_catalog.py; unknown systems
# are rejected by compile_catalog rather than failing at import time.


def _valid_path(path):
    if not path or path in (".", ".."):
        return False
    if any(c in path for c in ("\\", "\0", ":")):
        return False
    return not any(p in ("", ".", "..") for p in path.split("/"))


def compile_catalog(games):
    if not isinstance(games, list):
        raise ValueError("Expected game list")
    records = []; pool = bytearray(); seen = set()
    for g in games:
        if not isinstance(g, dict) or not all(isinstance(g.get(k), str) for k in ("system", "title", "path")):
            raise ValueError("Invalid game record")
        path = g["path"]
        if not _valid_path(path) or path in seen:
            raise ValueError("Invalid or duplicate path")
        seen.add(path)
        if g["system"] not in SYSTEM_IDS:
            raise ValueError("Unknown system")
        m = metadata(g["title"])
        if not m["display_title"]:
            raise ValueError("Empty title")
        if not 0 <= m["english_rank"] < RANK_COUNT:
            raise ValueError("Invalid rank")
        records.append((g, m))
    records.sort(key=lambda r: (SYSTEM_IDS.index(r[0]["system"]), r[1]["english_rank"],
                                r[1]["display_title"].casefold(), r[0]["path"]))
    table = bytearray()
    for g, m in records:
        offsets = []
        for value in (m["display_title"], g["path"]):
            if "\0" in value:
                raise ValueError("NUL in string")
            offsets.append(len(pool))
            pool.extend(value.encode("utf-8") + b"\0")
        table.extend(struct.pack("<IIII", SYSTEM_IDS.index(g["system"]), m["english_rank"], *offsets))
    pool_offset = HEADER_SIZE + len(table)
    if pool_offset + len(pool) > MAX_CATALOG_BYTES:
        raise ValueError("Catalog exceeds PFC1 size limit")
    return struct.pack("<4sIII", MAGIC, len(records), pool_offset, len(pool)) + table + pool


def write_catalog(games, output):
    data = compile_catalog(games)
    with Path(output).open("xb") as f:
        f.write(data)
    return {"records": len(games), "bytes": len(data), "output": str(output)}
