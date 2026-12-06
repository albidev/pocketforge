# PFC1 — existing wire format and hardening target

Current compiler and reader use little-endian uint32 values. Header: ASCII PFC1, record count, absolute string pool offset, pool byte length (16 bytes total). Record: system ID, English rank, title offset, path offset (16 bytes). Offsets in records are relative to pool. Pool contains NUL-terminated UTF-8 strings. File length equals pool offset + pool length; pool offset equals 16 + 16 * count. Current C reader limits total length to INT32_MAX.

Existing system IDs (freeze without renumbering): 0 arcade, 1 atari, 2 gamegear, 3 gb, 4 gba, 5 gbc, 6 megadrive, 7 nes, 8 ngpc, 9 pce, 10 ps1, 11 sms, 12 snes, 13 wonderswan. Rank 0 explicit English, 1 English-friendly region without declared language, 2 unknown, 3 other declared language. Rank is not proof of actual game language.

Compiler orders by system, rank, casefolded display title, path. Launcher requires contiguous system groups. Paths are relative to selected ROM root; reject absolute paths, traversal, backslashes, colon, NUL and duplicate paths. Never use catalog path as shell input.

Q01/Q02 must enforce and test these invariants; this document describes current layout and intended validation, not a claim that every check is implemented. Breaking layout or ID changes require new magic/version and migration. Existing PFC1 catalogs must remain readable when valid.
