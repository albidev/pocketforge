# PFER v1 emulator metadata sidecar

PFER annotates, but never changes, a frozen PFEM v1 map. It supplies the Q30
registry metadata that PFEM cannot encode. See [PFEM](EMULATOR.md) and
[Gaming Runtime](GAMING_RUNTIME.md).

## Envelope and body

The first line is exactly `PFER 1\n`. The envelope is `PFER `, a canonical
positive decimal version (no leading zero), and LF. A canonical version above 1
is `UNSUPPORTED`; malformed or missing envelopes and empty files are `CORRUPT`.
Version recognition uses decimal digits, not integer overflow. Size is checked
first; the body is interpreted only after v1 dispatch.

PFER v1 is ASCII only. NUL, CR, bytes >= 0x80 and control bytes other than TAB
and LF are corrupt. Every row, including the final row, ends in LF. The header
may stand alone for an empty sidecar; blank rows, comments and BOM are invalid.
The entire file is at most 4096 bytes and contains at most 14 rows.

Each row contains exactly eight TAB-separated fields:

| Field | Rule |
|---|---|
| system | Exact lowercase PFC1 key; keys are unique. |
| id | 1–32 bytes, `[a-z0-9][a-z0-9._-]*`; IDs are unique. |
| abi | `host`, `mipsel-o32-hf` or `unknown`. |
| source | `configured` or `stock`. |
| verified | `0` or `1`; `1` is legal only for `stock`. |
| resources | Nonempty comma-list of unique `display`, `input`, `audio`. |
| priority | Decimal 0–255, no leading zero except `0`. Lower wins. |
| extensions | `*`, or 1–8 unique `[a-z0-9]{1,15}` values separated by commas. |

Resource and extension order has no meaning. `*` means no extension filter.
Configured records with verified=1 are rejected. Parsing has no filesystem or
process dependency.

## Limits and deterministic checks

| Quantity | Inclusive limit | Past limit |
|---|---:|---|
| File bytes | 4096 | LIMIT |
| Rows | 14 | LIMIT when otherwise distinct |
| ID bytes | 32 | LIMIT |
| Extensions per row | 8 | LIMIT |
| Extension bytes | 15 | LIMIT |
| Priority | 255 | LIMIT |
| Resource entries | 3 | CORRUPT on duplicate or unknown |

Check order is file size, envelope/version, v1 framing and encoding, then rows
in file order and fields left to right. Within a row, check field count, system
and its known-key status, ID grammar/length and uniqueness, ABI, source,
verification, resources, priority and extensions. The first failing check wins.

## C and Python APIs

`pf_emu_meta_parse(meta, bytes, size)` copies strings into caller-owned
`pf_emu_meta` storage. Its output is cleared on every error. The structure is
about 6.8 KiB including parser scratch; allocate it statically or on the heap.
The parser is portable C11 and performs no I/O.

`pf_emu_registry_add_meta(registry, map, meta)` is all-or-nothing. Every
metadata row needs a PFEM row (`NO_ADAPTER`), and every PFEM row needs exactly
one metadata row (`MISSING_METADATA`). Records are added in PFC1 order. **A
PFEM row without metadata must never default to a launchable configured
record: doing so could bypass the `UNVERIFIED_STOCK` guard.**

Python provides `parse_meta(bytes)` and `read_meta(path)`; failures raise
`EmulatorError` with the PFEM numeric status. `pf emulator-meta-check MAP META`
prints one JSON status object and returns the status as its process exit code.
The cross-check reports `NO_ADAPTER` or `MISSING_METADATA` as applicable.

| Code | Name | Meaning |
|---:|---|---|
| 0 | OK | Parsed or matched successfully. |
| 1 | CORRUPT | Invalid envelope, framing, encoding or v1 field. |
| 2 | UNSUPPORTED | Recognized future version. |
| 3 | NO_ADAPTER | Metadata names a system absent from PFEM. |
| 4 | INVALID | Invalid API argument. |
| 5 | LIMIT | File, row, ID, extension-list, extension or priority bound exceeded. |
| 6 | UNKNOWN_SYSTEM | Unknown PFC1 key. |
| 7 | DUPLICATE | Repeated system or ID. |
| 8 | IO | Host could not read metadata. |
| 12 | MISSING_METADATA | A PFEM system has no corresponding sidecar row. |

## Evidence and open decisions

Synthetic C/Python vectors are shared and reproducible with
`tests/tools/generate_pfer_vectors.py`; the 45-vector floor and committed-output equality
are gated by `make test-emulator-meta-vectors`. The size-bound vectors reach exactly 4096
and 4097 bytes; 4096 advances to row validation (CORRUPT for the deliberately padded body),
while 4097 is LIMIT. A valid 4096-byte file cannot be constructed under the other v1 bounds:
14 maximal rows plus the header are at most 3129 bytes. Host, sanitizer and QEMU checks
exercise the parser; no ROM, BIOS, firmware or real emulator binary is used.
The HC1600 stock `config.xml` to PFER mapping is **not done and unverified**.
No device metadata has been inferred from that file.

Open implementation choice: the parser checks the 14-row limit before reading
row 15, so every 15th row reports LIMIT even if its system repeats a prior key.
This bounds row storage and gives the row-count limit deterministic precedence.
