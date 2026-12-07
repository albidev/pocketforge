#!/usr/bin/env python3
"""Generate valid and malformed deterministic gaming-state vectors."""
import argparse
import zlib
from pathlib import Path

from pocketforge.gaming_state import GamingState, HistoryEntry, _encode

ROOT = Path(__file__).resolve().parent
A = "game:v1:main:7:synthetic/alpha.nes"
B = "game:v1:main:4:synthetic/beta.gba"
FILES = {}
CASES = []


def encoded_body(lines):
    return ("\n".join(lines) + "\n").encode("utf-8")


def with_crc(body, *, trailer=True, uppercase=False):
    if not trailer:
        return body
    crc = zlib.crc32(body)
    code = f"{crc:08X}" if uppercase else f"{crc:08x}"
    return body + f"crc32 {code}\n".encode("ascii")


def case(name, data, status="CORRUPT"):
    filename = f"case-{len(CASES):02d}.pfgs"
    FILES[filename] = data
    CASES.append((name, filename, status))


def build_cases():
    valid_lines = ["PFGS 1", "generation 1", "next_seq 3", f"F {B}",
                   f"H 2 2 {A}", f"H 1 1 {B}"]
    valid = _encode(GamingState(
        1, 3, [B], [HistoryEntry(2, 2, A), HistoryEntry(1, 1, B)]
    ))
    case("valid_minimal", valid, "OK")
    body = encoded_body(valid_lines)
    case("unknown_tag", with_crc(body + b"X unknown\n"))
    case("wrong_order", with_crc(encoded_body([
        "PFGS 1", "generation 1", "next_seq 3", f"H 1 1 {A}", f"F {B}"
    ])))
    case("duplicate_favorite", with_crc(encoded_body([
        "PFGS 1", "generation 1", "next_seq 1", f"F {A}", f"F {A}"
    ])))
    case("unsorted_favorites", with_crc(encoded_body([
        "PFGS 1", "generation 1", "next_seq 1", f"F {A}", f"F {B}"
    ])))
    case("duplicate_history_id", with_crc(encoded_body([
        "PFGS 1", "generation 1", "next_seq 3", f"H 1 2 {A}", f"H 2 1 {A}"
    ])))
    case("duplicate_last_seq", with_crc(encoded_body([
        "PFGS 1", "generation 1", "next_seq 3", f"H 1 2 {A}", f"H 1 2 {B}"
    ])))
    case("unsorted_last_seq", with_crc(encoded_body([
        "PFGS 1", "generation 1", "next_seq 4", f"H 1 1 {A}", f"H 1 2 {B}"
    ])))
    case("last_seq_at_next_seq", with_crc(encoded_body([
        "PFGS 1", "generation 1", "next_seq 2", f"H 1 2 {A}"
    ])))
    case("play_count_zero", with_crc(encoded_body([
        "PFGS 1", "generation 1", "next_seq 2", f"H 0 1 {A}"
    ])))
    case("leading_zero", with_crc(encoded_body([
        "PFGS 1", "generation 01", "next_seq 1"
    ])))
    case("plus_sign", with_crc(encoded_body([
        "PFGS 1", "generation +1", "next_seq 1"
    ])))
    case("minus_sign", with_crc(encoded_body([
        "PFGS 1", "generation -1", "next_seq 1"
    ])))
    case("u32_overflow", with_crc(encoded_body([
        "PFGS 1", "generation 4294967296", "next_seq 1"
    ])))
    crlf_body = encoded_body(["PFGS 1", "generation 1", "next_seq 1"])
    case("carriage_return", with_crc(crlf_body.replace(b"\n", b"\r\n")))
    case("carriage_return_in_id", with_crc(encoded_body([
        "PFGS 1", "generation 1", "next_seq 1",
        "F game:v1:main:7:synthetic/a" + chr(13) + "b.nes"
    ])))
    case("nul_byte", with_crc(body + b"\0"))
    case("tab", with_crc(encoded_body([
        "PFGS 1", "generation 1", "next_seq 1", f"F\t{A}"
    ])))
    case("double_space", with_crc(encoded_body([
        "PFGS 1", "generation 1", "next_seq 1", f"F  {A}"
    ])))
    case("trailing_space", with_crc(encoded_body([
        "PFGS 1", "generation 1", "next_seq 1 "])))
    case("missing_trailer", with_crc(body, trailer=False))
    bad_crc = bytearray(valid)
    checksum_start = valid.rfind(b"crc32 ") + 6
    bad_crc[checksum_start] = ord("0") if bad_crc[checksum_start] != ord("0") else ord("1")
    case("bad_crc", bytes(bad_crc))
    case("uppercase_crc", with_crc(encoded_body([
        "PFGS 1", "generation 7", "next_seq 1"
    ]), uppercase=True))
    case("data_after_trailer", valid + b"extra\n")
    case("missing_final_lf", valid[:-1])
    case("two_final_lfs", valid + b"\n")
    case("bad_root_id", with_crc(encoded_body([
        "PFGS 1", "generation 1", "next_seq 1", "F game:v1:Bad:0:x"
    ])))
    case("system_id_out_of_range", with_crc(encoded_body([
        "PFGS 1", "generation 1", "next_seq 1", "F game:v1:main:99:x"
    ])))
    case("empty_path", with_crc(encoded_body([
        "PFGS 1", "generation 1", "next_seq 1", "F game:v1:main:0:"
    ])))
    case("schema_zero", with_crc(encoded_body([
        "PFGS 0", "generation 1", "next_seq 1"
    ])))
    case("schema_two", with_crc(encoded_body([
        "PFGS 2", "generation 1", "next_seq 1"
    ])), "UNSUPPORTED")
    case("next_seq_zero", with_crc(encoded_body([
        "PFGS 1", "generation 1", "next_seq 0"
    ])))
    case("generation_zero", with_crc(encoded_body([
        "PFGS 1", "generation 0", "next_seq 1"
    ])))
    case("generation_max", _encode(GamingState(0xffffffff, 1)), "OK")
    case("only_lf", b"\n")
    case("schema_over_u32", with_crc(encoded_body([
        "PFGS 4294967296", "generation 1", "next_seq 1"
    ])), "UNSUPPORTED")
    case("schema_eleven_digits", with_crc(encoded_body([
        "PFGS 10000000000", "generation 1", "next_seq 1"
    ])), "UNSUPPORTED")
    case("schema_leading_zero", b"PFGS 02\n")
    case("schema_signed", b"PFGS +2\n")
    case("generation_eleven_digits", with_crc(encoded_body([
        "PFGS 1", "generation 10000000000", "next_seq 1"
    ])))
    case("last_seq_zero", with_crc(encoded_body([
        "PFGS 1", "generation 1", "next_seq 2", f"H 1 0 {A}"
    ])))
    case("future_schema_max", b"PFGS 4294967295\n", "UNSUPPORTED")
    case("future_non_utf8", b"PFGS 2\n\xff\n", "UNSUPPORTED")
    case("future_many_lines", b"PFGS 2\n" + b"x\n" * 1106, "UNSUPPORTED")
    case("play_count_saturated", _encode(GamingState(
        1, 3, [], [HistoryEntry(0xffffffff, 2, A)]
    )), "OK")


def main():
    build_cases()
    FILES["empty.pfgs"] = _encode(GamingState(1, 1))
    FILES["golden.pfgs"] = _encode(GamingState(
        2,
        3,
        [A],
        [HistoryEntry(2, 2, B), HistoryEntry(1, 1, A)],
    ))
    FILES["generation-max.pfgs"] = _encode(GamingState(0xffffffff, 1))
    cases_text = "".join(f"{name} {filename} {status}\n"
                         for name, filename, status in CASES)
    FILES["cases.txt"] = cases_text.encode("ascii")
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    stale = []
    for name, data in FILES.items():
        path = ROOT / name
        if args.check:
            if not path.exists() or path.read_bytes() != data:
                stale.append(name)
        else:
            path.write_bytes(data)
    actual_files = {p.name for p in ROOT.iterdir() if p.is_file()}
    actual_files.discard(Path(__file__).name)
    if args.check and actual_files != set(FILES):
        stale.append("unexpected files")
    if stale:
        raise SystemExit("stale gaming-state vectors: " + ", ".join(stale))
    print(f"gaming-state-fixtures: {len(CASES)} cases, {len(FILES) - 1} state files")


if __name__ == "__main__":
    main()
