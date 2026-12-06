#!/usr/bin/env python3
"""Regenerate or check the synthetic PFC1 fixtures.

Usage (repository root):
    PYTHONPATH=src python3 tests/fixtures/catalog/generate.py          # write
    PYTHONPATH=src python3 tests/fixtures/catalog/generate.py --check  # verify

Fixtures are synthetic: invented titles and paths, no ROMs. A diff in the
generated golden bytes means the PFC1 wire format or catalog ordering changed
and requires a contract review (docs/contracts/PFC1.md), not a silent refresh.

The malformed corpus (malformed/*.pfc + malformed/cases.txt) is shared by the
Python validator (tests/test_catalog.py) and the C reader (tests/catalog_test.c)
so both languages are tested against identical invalid bytes.
cases.txt columns: file  c_status  python_expect
  c_status: pf_catalog_status_name() returned by pf_catalog_open_status
            (ok | header | layout | record | order | offset | string | utf8 | path | pool)
  python_expect: valid | invalid (pocketforge.catalog.read_catalog)
"""
import json
import struct
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "src"))
from pocketforge.catalog import compile_catalog  # noqa: E402

GOLDEN_GAMES = json.loads((HERE / "golden.json").read_text(encoding="utf-8"))
GOLDEN = compile_catalog(GOLDEN_GAMES)
COUNT, POOL, SIZE = struct.unpack_from("<III", GOLDEN, 4)


def rec(i):
    return 16 + 16 * i


def u32(b, offset, value):
    struct.pack_into("<I", b, offset, value & 0xFFFFFFFF)


def raw(records, pool_tail=b""):
    """Canonical-layout PFC1 bytes from (system, rank, title, path) without validation."""
    table = bytearray(); pool = bytearray()
    for system, rank, title, path in records:
        t = len(pool); pool += title + b"\0"
        p = len(pool); pool += path + b"\0"
        table += struct.pack("<IIII", system, rank, t, p)
    pool += pool_tail
    return struct.pack("<4sIII", b"PFC1", len(records), 16 + len(table), len(pool)) + bytes(table) + bytes(pool)


def golden_with(fn):
    """Copy of the golden bytes after an in-place mutation."""
    b = bytearray(GOLDEN)
    fn(b)
    return bytes(b)


def swap(b, i, j):
    b[rec(i):rec(i) + 16], b[rec(j):rec(j) + 16] = b[rec(j):rec(j) + 16], b[rec(i):rec(i) + 16]


def poke(b, offset, data):
    b[offset:offset + len(data)] = data


def pool_at(record, field):
    """Absolute file offset of a golden record's title (8) or path (12) string."""
    return POOL + struct.unpack_from("<I", GOLDEN, rec(record) + field)[0]


def path_case(path):
    return raw([(4, 2, b"Example", path)])


def count_wrap(b):
    u32(b, 4, 0x10000000); u32(b, 8, 16); u32(b, 12, len(GOLDEN) - 16)


def swap_offsets(b):
    u32(b, rec(0) + 8, 9); u32(b, rec(0) + 12, 0)


# (file, bytes, c_status, python_expect)
CASES = [
    # Header and size.
    ("bad_magic", golden_with(lambda b: poke(b, 0, b"X")), "header", "invalid"),
    ("lowercase_magic", golden_with(lambda b: poke(b, 0, b"pfc1")), "header", "invalid"),
    ("empty_file", b"", "header", "invalid"),
    ("short_header", GOLDEN[:15], "header", "invalid"),
    ("header_only", GOLDEN[:16], "layout", "invalid"),
    ("truncated_table", GOLDEN[:rec(10) + 5], "layout", "invalid"),
    ("truncated_pool", GOLDEN[:-1], "layout", "invalid"),
    ("trailing_byte", GOLDEN + b"\0", "layout", "invalid"),
    ("count_plus_one", golden_with(lambda b: u32(b, 4, COUNT + 1)), "layout", "invalid"),
    ("count_max", golden_with(lambda b: u32(b, 4, 0xFFFFFFFF)), "layout", "invalid"),
    # 16 * 0x10000000 wraps to 0 in 32-bit arithmetic: pool=16 would match if unchecked.
    ("count_wrap32", golden_with(count_wrap), "layout", "invalid"),
    ("pool_offset_mismatch", golden_with(lambda b: u32(b, 8, POOL + 1)), "layout", "invalid"),
    ("pool_size_short", golden_with(lambda b: u32(b, 12, SIZE - 1)), "layout", "invalid"),
    ("pool_size_over_limit", golden_with(lambda b: u32(b, 12, 0x7FFFFFFF)), "layout", "invalid"),
    ("pool_size_max", golden_with(lambda b: u32(b, 12, 0xFFFFFFFF)), "layout", "invalid"),
    # Record ranges.
    ("system_14", golden_with(lambda b: u32(b, rec(3), 14)), "record", "invalid"),
    ("system_max", golden_with(lambda b: u32(b, rec(7), 0xFFFFFFFF)), "record", "invalid"),
    ("rank_4", golden_with(lambda b: u32(b, rec(5) + 4, 4)), "record", "invalid"),
    ("title_offset_eq_size", golden_with(lambda b: u32(b, rec(2) + 8, SIZE)), "offset", "invalid"),
    ("path_offset_max", golden_with(lambda b: u32(b, rec(19) + 12, 0xFFFFFFFF)), "offset", "invalid"),
    # Strings and canonical layout.
    ("unterminated_last", golden_with(lambda b: poke(b, len(GOLDEN) - 1, b"x")), "string", "invalid"),
    ("unterminated_pool_no_records", struct.pack("<4sIII", b"PFC1", 0, 16, 3) + b"abc", "pool", "invalid"),
    ("unreferenced_pool_tail", raw([(4, 2, b"Example", b"GBA/Example.gba")], pool_tail=b"x\0"),
     "pool", "invalid"),
    ("offset_inside_string", golden_with(lambda b: u32(b, rec(0) + 8, 1)), "offset", "invalid"),
    ("shared_path_offset", golden_with(lambda b: u32(b, rec(1) + 12, 9)), "offset", "invalid"),
    ("title_path_offsets_swapped", golden_with(swap_offsets), "offset", "invalid"),
    ("empty_title", raw([(4, 2, b"", b"GBA/x.gba")]), "string", "invalid"),
    ("empty_path", raw([(4, 2, b"Example", b"")]), "string", "invalid"),
    ("title_1023_bytes", raw([(4, 2, b"T" * 1023, b"GBA/x.gba")]), "ok", "valid"),
    ("title_1024_bytes", raw([(4, 2, b"T" * 1024, b"GBA/x.gba")]), "string", "invalid"),
    ("path_1024_bytes", raw([(4, 2, b"Example", b"GBA/" + b"p" * 1020)]), "string", "invalid"),
    # UTF-8 (strict: no overlongs, surrogates or code points above U+10FFFF).
    ("utf8_invalid_byte", golden_with(lambda b: poke(b, pool_at(0, 8), b"\xff")), "utf8", "invalid"),
    ("utf8_overlong_nul", raw([(4, 2, b"A\xc0\x80B", b"GBA/x.gba")]), "utf8", "invalid"),
    ("utf8_overlong_3byte", raw([(4, 2, b"\xe0\x80\xaf", b"GBA/x.gba")]), "utf8", "invalid"),
    ("utf8_surrogate", raw([(4, 2, b"\xed\xa0\x80", b"GBA/x.gba")]), "utf8", "invalid"),
    ("utf8_above_max", raw([(4, 2, b"\xf4\x90\x80\x80", b"GBA/x.gba")]), "utf8", "invalid"),
    ("utf8_truncated_sequence", raw([(4, 2, b"Star \xe6\x98", b"GBA/x.gba")]), "utf8", "invalid"),
    ("utf8_lone_continuation", raw([(4, 2, b"\x80", b"GBA/x.gba")]), "utf8", "invalid"),
    ("utf8_valid_4byte", raw([(4, 2, "Pocket \U0001F3AE".encode(), b"GBA/x.gba")]), "ok", "valid"),
    ("utf8_max_code_point", raw([(4, 2, b"\xf4\x8f\xbf\xbf", b"GBA/x.gba")]), "ok", "valid"),
    ("utf8_invalid_path", raw([(4, 2, b"Example", b"GBA/\xff.gba")]), "utf8", "invalid"),
    # Paths.
    ("path_absolute", path_case(b"/GBA/x.gba"), "path", "invalid"),
    ("path_traversal", path_case(b"GBA/../x.gba"), "path", "invalid"),
    ("path_dot_segment", path_case(b"GBA/./x.gba"), "path", "invalid"),
    ("path_dotdot_only", path_case(b".."), "path", "invalid"),
    ("path_dot_only", path_case(b"."), "path", "invalid"),
    ("path_empty_segment", path_case(b"GBA//x.gba"), "path", "invalid"),
    ("path_trailing_slash", path_case(b"GBA/x.gba/"), "path", "invalid"),
    ("path_backslash", path_case(b"GBA\\x.gba"), "path", "invalid"),
    ("path_colon", path_case(b"C:/x.gba"), "path", "invalid"),
    ("path_dots_in_name", path_case(b"GBA/..x...gba"), "ok", "valid"),
    # Ordering and grouping.
    ("noncontiguous_system", raw([(0, 2, b"A", b"MAME/a.zip"), (5, 2, b"B", b"GBC/b.gbc"),
                                  (1, 2, b"C", b"ATARI/c.a26")]), "order", "invalid"),
    ("unsorted_systems", raw([(5, 2, b"A", b"GBC/a.gbc"), (4, 2, b"B", b"GBA/b.gba")]), "order", "invalid"),
    ("unsorted_rank", raw([(4, 1, b"A", b"GBA/a.gba"), (4, 0, b"B", b"GBA/b.gba")]), "order", "invalid"),
    # Swapping golden records keeps groups plausible but breaks canonical string order.
    ("swapped_records_systems", golden_with(lambda b: swap(b, 2, 3)), "offset", "invalid"),
    ("swapped_records_rank", golden_with(lambda b: swap(b, 5, 6)), "offset", "invalid"),
    ("golden_record_system_changed", golden_with(lambda b: u32(b, rec(1), 5)), "order", "invalid"),
    ("rank_reset_next_system", raw([(4, 3, b"A", b"GBA/a.gba"), (5, 0, b"B", b"GBC/b.gbc")]),
     "ok", "valid"),
    # Compiler-only invariants the portable reader tolerates by design (see PFC1.md).
    ("unsorted_titles", raw([(12, 1, b"Canal Story", b"SFC/c.sfc"), (12, 1, b"anchor Bay", b"SFC/a.sfc")]),
     "ok", "invalid"),
    ("duplicate_path_content", raw([(4, 2, b"A", b"GBA/x.gba"), (4, 2, b"B", b"GBA/x.gba")]),
     "ok", "invalid"),
]


def browser_games():
    """Synthetic launcher fixture: multi-page lists, exact page boundaries (7, 8),
    a single game, nine empty platforms, long, Unicode and punctuated titles."""
    games = []
    def add(system, folder, ext, titles):
        for i, title in enumerate(titles):
            games.append({"system": system, "title": title, "path": f"{folder}/{i:02d}-{system}.{ext}"})
    add("arcade", "MAME", "zip", [f"Arcade Test {i:02d}" for i in range(1, 16)])
    add("nes", "FC", "nes", [f"Seven Steps {i}" for i in range(1, 8)])
    add("snes", "SFC", "sfc", [f"Eight Lanes {i}" for i in range(1, 9)])
    add("ps1", "PS", "cue", ["Lonely Disc"])
    gba = [f"Pocket Run {i:02d}" for i in range(1, 20)]
    gba += ["The Extremely Long Synthetic Adventure Of The Pixel Knight And Friends",
            "\u661f\u306e\u5ead Deluxe", "Rock & Roll: Part 2!", "Who's Next? (Rev 1)"]
    add("gba", "GBA", "gba", gba)
    return games


def outputs():
    files = {"empty.pfc": compile_catalog([]), "golden.pfc": GOLDEN,
             "browser.pfc": compile_catalog(browser_games())}
    lines = ["# Generated by generate.py; do not edit. file c_status python_expect"]
    for name, data, c_status, py_expect in CASES:
        files[f"malformed/{name}.pfc"] = data
        lines.append(f"{name}.pfc {c_status} {py_expect}")
    files["malformed/cases.txt"] = ("\n".join(lines) + "\n").encode()
    return files


def main(argv):
    check = "--check" in argv
    files = outputs()
    wanted = {Path(n).name for n in files if n.startswith("malformed/")}
    present = {p.name for p in (HERE / "malformed").glob("*")} if (HERE / "malformed").is_dir() else set()
    stale = []
    for name, data in files.items():
        target = HERE / name
        if check:
            if not target.is_file() or target.read_bytes() != data:
                stale.append(name)
        else:
            target.parent.mkdir(exist_ok=True)
            target.write_bytes(data)
    if check:
        stale += sorted(f"malformed/{n} (unexpected)" for n in present - wanted)
    else:
        for n in present - wanted:
            (HERE / "malformed" / n).unlink()
        print(f"wrote {len(files)} fixture files")
    if stale:
        print("stale PFC1 fixtures: " + ", ".join(stale), file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))