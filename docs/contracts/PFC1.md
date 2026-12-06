# PFC1 — catalog wire contract (frozen)

Status: **frozen as of Q01** (2026-12-06). Magic `PFC1`, layout version 1. This document is
the normative description of the existing format plus the validation status of every
invariant. Producer: `src/pocketforge/catalog.py`. Consumer: `sdk/include/pf_catalog.h`,
`sdk/src/catalog.c`, launcher indexing in `sdk/src/launcher.c`.

## Compatibility policy
- Never renumber, reorder or reinterpret an existing system ID, rank value or field.
- System IDs are append-only. A new system takes the next free ID (14, 15, …) and requires a
  coordinated update of `SYSTEM_IDS` (Python), `pf_system_id`/`system_keys` (C), launcher names
  and the golden fixture. Older readers reject unknown IDs at record level (`pf_catalog_get`
  returns 0); this is the only forward-compatible extension allowed inside PFC1.
- Any layout change (header fields, record size, string encoding, endianness) requires a new
  magic (for example `PFC2`) and a migration path. Existing valid PFC1 catalogs must remain
  readable.
- A change in the golden fixture bytes means the wire format or ordering changed. It requires a
  contract review, not a silent regeneration.

## Byte layout
All integers are unsigned 32-bit little-endian. No padding, no alignment requirement.

| Offset | Size | Field | Rule |
|---|---|---|---|
| 0 | 4 | magic | ASCII `PFC1` (case-sensitive) |
| 4 | 4 | count | number of records |
| 8 | 4 | pool_offset | absolute file offset of the string pool; must equal `16 + 16 * count` (computed in 64-bit) |
| 12 | 4 | pool_size | string pool byte length |
| 16 | 16 × count | records | see below |
| pool_offset | pool_size | pool | NUL-terminated UTF-8 strings |

File length must equal `pool_offset + pool_size`; trailing bytes are invalid.
`pool_offset + pool_size` must not exceed `2^31 - 1` (`PF_CATALOG_MAX_BYTES`), so the C reader
can use signed `long` seeks on 32-bit targets. The compiler refuses to emit larger files.

Record (16 bytes):

| Offset | Field | Rule |
|---|---|---|
| 0 | system | frozen system ID, `< 14` |
| 4 | rank | English rank, `< 4` |
| 8 | title | display-title offset relative to pool start, `< pool_size` |
| 12 | path | ROM path offset relative to pool start, `< pool_size` |

Empty catalog: 16 bytes, `PFC1`, count 0, pool_offset 16, pool_size 0.

## Frozen system IDs

| ID | Key | ID | Key |
|---|---|---|---|
| 0 | arcade | 7 | nes |
| 1 | atari | 8 | ngpc |
| 2 | gamegear | 9 | pce |
| 3 | gb | 10 | ps1 |
| 4 | gba | 11 | sms |
| 5 | gbc | 12 | snes |
| 6 | megadrive | 13 | wonderswan |

Keys match `pocketforge.catalog.SYSTEM_IDS` and `pf_catalog_system_key()`. The historical
derivation "sorted system names" is no longer used; the table above is authoritative.

## English rank
0 explicit English language tag, 1 English-friendly region (USA/Europe/World) without declared
language, 2 unknown, 3 other declared language only. Rank is a filename heuristic, not proof of
actual game language.

## Strings
- UTF-8, terminated by a single NUL; NUL never appears inside a value.
- Compiler emits title then path for each record, in record order, each at a fresh offset, so
  every offset points at the start of a string.
- Titles are non-empty display titles (`gaming.metadata().display_title`).
- Consumers must treat strings as untrusted bytes; `pf_catalog_string` copies at most
  `capacity - 1` bytes and fails (empty output) on truncation, missing terminator or bad offset.
  The current pixel font renders only A–Z and 0–9; other bytes are skipped visually.

## Ordering and grouping
- Records are sorted by `(system, rank, title.casefold(), path)` using Python `str.casefold`.
- Consequence: each system forms one contiguous group, and ranks are non-decreasing inside a
  group. The launcher relies on contiguous groups (`first[system]`, `counts[system]`).
- Title order within `(system, rank)` is a compiler property only. The portable C reader does
  not validate it (would need Unicode case-folding tables) and consumers must not depend on it
  for correctness.

## Paths
Relative to the selected ROM root, `/`-separated. Rejected by the compiler: empty, absolute,
empty/`.`/`..` segments (including trailing `/`), backslash, colon, NUL, duplicates. Never pass
a catalog path to a shell; resolve it under the ROM root and re-check containment at use time.

## Validation status

| Invariant | Compiler (Python) | Reader (C) |
|---|---|---|
| Magic, header arithmetic, exact file length, size limit | enforced | enforced at open |
| system < 14, rank < 4, offsets < pool_size | enforced | enforced per record (`pf_catalog_get`) |
| String terminated within pool, fits caller buffer | enforced | enforced per string (`pf_catalog_string`) |
| Contiguous system groups, non-decreasing (system, rank) | enforced | **not enforced** (Q02) |
| Offsets point at string start | enforced | **not enforced** (Q02) |
| Valid UTF-8, non-empty title | enforced | **not enforced** (Q02) |
| Safe relative paths, no duplicates | enforced | **not enforced** (Q02 to enforce or reclassify) |
| Title casefold order | enforced | tolerated, not validated by design |

## Tests
- `tests/fixtures/catalog/golden.json` → `golden.pfc` (20 synthetic records, all 14 systems,
  all ranks, Japanese/Chinese/accented titles, casefold and path tie-break ordering) and
  `empty.pfc`, generated by `tests/fixtures/catalog/generate.py` (`--check` verifies).
- `tests/test_catalog.py`: frozen IDs, byte-exact golden output, order, compiler rejections,
  size limit, no-overwrite output.
- `tests/catalog_test.c`: C reader against the golden fixtures plus byte mutations (bad magic,
  truncation, trailing data, count/size overflow, out-of-range system/rank/offset, unterminated
  strings). Reader gaps listed above run as strict expected failures: if the reader starts
  rejecting one, the test fails until the case is promoted to an enforced expectation.
- Run: `make test-catalog` (`PYTHON=` must point to Python ≥ 3.11).
- SHA-256 at freeze (informational; the Python byte-equality test is authoritative):
  `golden.pfc` `6721861dc9a5536cedf9f22212077b4e44e51f857b2d360d15fd2ec591347f6f`,
  `empty.pfc` `afa70a86a04dd6649068103669e59a9551e60f078965ec3ade4f820f7ba4d490`.
