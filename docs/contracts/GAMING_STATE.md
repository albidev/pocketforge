# Gaming favorites and history store

Status: Q09a host implementation draft. This is a store contract only; it does
not implement launcher UI, game details, catalog migration UX, or launching.
The caller supplies the authorized writable gaming root (`data/gaming/` by
STORAGE.md); the store never discovers or selects mounts.

## Identity and retained state

Every entry uses the exact Q07 `game:v1:<root-id>:<system-id>:<relative-path>`
grammar and is validated by re-deriving it with the storage identity function.
Favorites and history are separate. Missing catalog IDs are retained forever by
load/save; `count_unmatched` reports unmatched counts without deleting entries.
Titles and similar metadata are never used to migrate an identity. History is
recorded only for a successful play outcome; failed and cancelled outcomes do
not mutate any state field. Ordering uses monotonic sequence numbers, not RTC.

## Encoding and generations

The two files are `gaming-state.a` and `gaming-state.b`. The UTF-8/ASCII
serialization is deterministic, LF-only, and has exactly one final LF:

```
PFGS 1
generation <positive-u32>
next_seq <u32>
F <game-id>                         # bytewise sorted, unique
H <play-count> <last-seq> <game-id> # last_seq descending
crc32 <8 lowercase hex digits>
```

The CRC is IEEE CRC-32 (zlib-compatible) over every byte before the trailer.
Numbers are canonical decimal without leading zeroes. Unknown tags, wrong order,
duplicates, non-canonical numbers, CR, NUL, extra spaces, overflow, malformed
IDs, bad checksums and truncation reject the complete slot. A schema newer than
1 is UNSUPPORTED and blocks save. The reader validates both slots fully and
selects the highest valid generation. A corrupt newest slot falls back to the
older valid slot and reports FALLBACK. Reads never write files.

A save re-reads both slots, writes generation current+1 into the other slot via
`pf_storage_atomic_write` / `storage.atomic_write`, and leaves the selected
valid slot intact. Empty stores begin at generation 1 in slot A. Corrupt stores
are not overwritten; callers must preserve evidence and recover explicitly.
The save validator checks sorted favorites in place and tracks at most 100
history-ID pointers into the bounded heap buffer; it does not construct an
in-memory `pf_gaming_state` object.

Only one writer per gaming root is supported. Each save re-derives the selected
generation and target slot from disk, but concurrent saves are out of scope; no
locking protocol is defined. If both slots are corrupt, load reports CORRUPT
and save refuses without changing either file. Recovery/reset requires a future
explicit user action and is not part of Q09a.

## Bounds

- At most 1000 favorites and 100 history entries. A new play at capacity evicts
  the entry with the smallest `last_seq`.
- A valid game ID is at most 1067 encoded bytes: 8-byte `game:v1:` prefix,
  32-byte root ID, separators, at most two system-ID digits, and a 1023-byte
  relative path.
- Largest serialized file is 1,179,264 bytes: 7-byte header, 22-byte
  generation line, 20-byte next-sequence line, 1000 × 1070-byte favorite lines,
  100 × 1092-byte history lines, and a 15-byte checksum line.
- `next_seq` is a positive u32; zero is reserved and never assigned to a play.
  Recording when it equals UINT32_MAX returns OVERFLOW without mutation.

The C state uses fixed-capacity arrays owned by the caller and is approximately
1.18 MB. Callers must allocate it statically or on the heap, never as an
automatic local; `init` initializes and `free` resets it without internal
allocation. Iterators return borrowed pointers valid until the next mutation or
reset. Python uses stdlib only and raises `GamingStateError` with the same
uppercase C status name.

## Statuses and safety

Statuses are OK, EMPTY, FALLBACK, CORRUPT, UNSUPPORTED, IO, READ_ONLY, INVALID,
and OVERFLOW. All public calls validate before mutation. Atomic replacement
uses the STORAGE.md durability primitive. Read-only roots are never redirected.
Tests use only synthetic game IDs and ROM fixtures; this contract provides no
physical device validation or permission to write ROMs, original SD, or NOR.

## Not decided

- Concurrent writers and cross-process locking; Q09a assumes a single writer.
- Recovery or reset when both generations are corrupt; this requires an explicit
  future user action and is outside Q09a.
- Device-specific storage root and physical durability behavior (Q12).
