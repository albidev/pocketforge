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
# Longest title or path in UTF-8 bytes, excluding the NUL terminator. Every valid
# string therefore fits a 1024-byte consumer buffer (launcher, reader validation).
MAX_STRING_BYTES = 1023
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
            encoded = value.encode("utf-8")
            if len(encoded) > MAX_STRING_BYTES:
                raise ValueError("String exceeds PFC1 length limit")
            offsets.append(len(pool))
            pool.extend(encoded + b"\0")
        table.extend(struct.pack("<IIII", SYSTEM_IDS.index(g["system"]), m["english_rank"], *offsets))
    pool_offset = HEADER_SIZE + len(table)
    if pool_offset + len(pool) > MAX_CATALOG_BYTES:
        raise ValueError("Catalog exceeds PFC1 size limit")
    return struct.pack("<4sIII", MAGIC, len(records), pool_offset, len(pool)) + table + pool


def read_catalog(data):
    """Strictly decode PFC1 bytes; raise ValueError naming the first violation.

    Host-side reference validator. It enforces everything the compiler
    guarantees, including the checks the portable C reader deliberately
    tolerates (title casefold order and duplicate paths); see PFC1.md.
    """
    if not isinstance(data, (bytes, bytearray, memoryview)):
        raise ValueError("Expected bytes")
    data = bytes(data)
    if len(data) < HEADER_SIZE or data[:4] != MAGIC:
        raise ValueError("Bad magic or short header")
    count, pool_offset, pool_size = struct.unpack_from("<III", data, 4)
    if HEADER_SIZE + RECORD_SIZE * count != pool_offset:
        raise ValueError("Pool offset does not match record count")
    if pool_offset + pool_size > MAX_CATALOG_BYTES:
        raise ValueError("Catalog exceeds PFC1 size limit")
    if len(data) != pool_offset + pool_size:
        raise ValueError("File length does not match header")
    pool = data[pool_offset:]
    cursor = 0

    def take(offset, index, field):
        nonlocal cursor
        if offset != cursor:
            raise ValueError(f"Record {index}: {field} offset is not canonical")
        end = pool.find(b"\0", offset)
        if end < 0:
            raise ValueError(f"Record {index}: unterminated {field}")
        if end == offset:
            raise ValueError(f"Record {index}: empty {field}")
        if end - offset > MAX_STRING_BYTES:
            raise ValueError(f"Record {index}: {field} too long")
        try:
            value = pool[offset:end].decode("utf-8")
        except UnicodeDecodeError:
            raise ValueError(f"Record {index}: {field} is not valid UTF-8") from None
        cursor = end + 1
        return value

    games = []; seen = set(); previous = None
    for i in range(count):
        system, rank, title_offset, path_offset = struct.unpack_from("<IIII", data, HEADER_SIZE + RECORD_SIZE * i)
        if system >= len(SYSTEM_IDS):
            raise ValueError(f"Record {i}: unknown system {system}")
        if rank >= RANK_COUNT:
            raise ValueError(f"Record {i}: invalid rank {rank}")
        title = take(title_offset, i, "title")
        path = take(path_offset, i, "path")
        if not _valid_path(path):
            raise ValueError(f"Record {i}: unsafe path")
        if path in seen:
            raise ValueError(f"Record {i}: duplicate path")
        seen.add(path)
        key = (system, rank, title.casefold(), path)
        if previous is not None and key < previous:
            if system < previous[0]:
                raise ValueError(f"Record {i}: system groups out of order")
            if system == previous[0] and rank < previous[1]:
                raise ValueError(f"Record {i}: rank out of order")
            raise ValueError(f"Record {i}: title order")
        previous = key
        games.append({"system": SYSTEM_IDS[system], "english_rank": rank, "title": title, "path": path})
    if cursor != pool_size:
        raise ValueError("Unreferenced bytes in string pool")
    return games


def catalog_summary(path):
    """Validate a PFC1 file read-only and return counts per system."""
    games = read_catalog(Path(path).read_bytes())
    systems = {key: 0 for key in SYSTEM_IDS}
    for g in games:
        systems[g["system"]] += 1
    return {"records": len(games), "systems": systems}


def write_catalog(games, output):
    data = compile_catalog(games)
    with Path(output).open("xb") as f:
        f.write(data)
    return {"records": len(games), "bytes": len(data), "output": str(output)}
