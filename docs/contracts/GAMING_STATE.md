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

## In-memory revision (Q23)

Each caller-owned state exposes a 64-bit unsigned `revision`. Compare it for equality with a
snapshot of the same store. The process allocates increasing tokens across stores, so adjacent
revisions of one store can skip values. Allocation wraps modulo 2^64. Reusing an entry token
requires a full cycle, over 584 years even at one billion allocations per second.

- C `init` and `free` assign fresh revisions on every reset, including on an empty state.
  First initialization accepts uninitialized storage.
- Adding or removing a favorite and recording any successful play assign a fresh revision.
  Repeating a favorite setting, a failed or cancelled play, and rejected calls preserve it.
- A load returning OK, EMPTY or FALLBACK assigns a fresh revision even if the payload is
  identical or the load repairs an invalid state. Other load statuses preserve the state.
  Python construction and load return freshly stamped objects. Each store owns its favorites
  list, history list and mutable history entries. Construction copies these inputs so callers
  can keep or reuse them. Each stored history entry is a plain `HistoryEntry` with the input's
  current `play_count`, `last_seq` and `game_id`. Subclass initialization runs only when the
  caller creates the input. `dataclasses.replace` and `copy.copy` also construct independent stores.
- Queries and save preserve the caller's revision. PFGS 1 encodes only the persistent payload.
  Rebuilding C consumers is required because the public struct grew.

Writes to public fields, including copying a whole struct over a live store or editing Python
lists directly, are outside revision tracking. Callers must serialize access to a shared store.
The token supplies process-local change detection only. Cross-process notification and device
durability remain open. Q23 tests exercise synthetic stores on the host.

## Encoding and generations

The two files are `gaming-state.a` and `gaming-state.b`. The UTF-8/ASCII
serialization is deterministic, LF-only, and has exactly one final LF:

```
PFGS 1
generation <positive-u32>
next_seq <positive-u32>
F <game-id>                         # bytewise sorted, unique
H <play-count> <last-seq> <game-id> # last_seq positive, descending
crc32 <8 lowercase hex digits>
```

The CRC is IEEE CRC-32 (zlib-compatible) over every byte before the trailer.
Numbers are canonical decimal without leading zeroes, at most 10 digits.
Unknown tags, wrong order, duplicates, non-canonical numbers, CR, NUL, extra
spaces, overflow, malformed IDs, bad checksums and truncation reject the
complete slot. Game IDs containing CR or LF are valid Q07 identities but cannot
be stored on one line, so set/record/save reject them as INVALID (Q07 itself
already rejects NUL).

The first line is classified before any v1 rule, including the size bound and
UTF-8: `PFGS 1` continues as v1; `PFGS <n>` with any canonical decimal n > 1,
at any width, is UNSUPPORTED; anything else is CORRUPT. Slots are read up to
the bound plus one byte; a header whose digits run past that window is judged
on the digits read, so it is UNSUPPORTED too. UNSUPPORTED in either slot fails
load and blocks save, so a future file is never replaced.

The reader validates both slots fully and selects the highest valid generation;
on equal generations slot A wins. If the other slot is corrupt or unreadable
(it may hold a newer generation) load returns the valid slot with FALLBACK.
Slot read errors use the STORAGE.md errno table at every stage (stat, open and
read): EACCES, EPERM or EROFS is READ_ONLY, anything else is IO.
Reads never write files. A missing or non-directory gaming root is unavailable
storage (STORAGE.md section 5): load and save return IO (READ_ONLY on a
permission error), never EMPTY, and leave the caller's state untouched.

A save re-reads both slots, writes generation current+1 into the other slot via
`pf_storage_atomic_write` / `storage.atomic_write`, and leaves the selected
valid slot intact. Empty stores begin at generation 1 in slot A. Corrupt stores
are not overwritten; callers must preserve evidence and recover explicitly.
A corrupt slot next to a valid one is replaced by the next generation. An
unreadable slot is never replaced: save returns READ_ONLY (or IO) and writes
nothing.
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
- `next_seq` and every `last_seq` are positive u32; zero is reserved and never
  assigned to a play. Recording when `next_seq` equals UINT32_MAX returns
  OVERFLOW without mutation; recording with `next_seq` 0 returns INVALID.
- `play_count` saturates at UINT32_MAX: a further success still refreshes
  `last_seq`. A file of exactly 1,179,264 bytes loads and saves; one more byte
  is CORRUPT.

The C state uses fixed-capacity arrays owned by the caller and is approximately
1.18 MB. Callers must allocate it statically or on the heap, never as an
automatic local; `init` initializes and `free` resets it without internal
allocation. Iterators return borrowed pointers valid until the next mutation or
reset. Python uses stdlib only and raises `GamingStateError` with the same
uppercase C status name.

Every mutating call (`set_favorite`, `record_play`) and `save` first validates
the whole caller-owned state against the rules above and returns INVALID
without changes if it does not hold; in C a game ID array without a NUL within
its `PF_GS_MAX_GAME_ID + 1` bytes is INVALID and is never scanned past its end.
`count_unmatched` applies the same check and returns INVALID before calling the
catalog callback; it then scans only the entries present at that check, so a
callback that changes the state cannot extend the scan. The per-row reads never
index past the fixed arrays: a favorites list above capacity makes `is_favorite`
false in both languages, and in C a count above capacity makes `favorite_at` /
`history_at` return NULL for every index (the list reads as empty), while ID
compares are bounded by the array size.
`save` takes the state read-only in both languages: the written generation is
not copied back into the caller's state.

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
