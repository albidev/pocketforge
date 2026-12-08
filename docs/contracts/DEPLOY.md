# Host deploy transaction (Q13)

Status: Q13 host-only contract and implementation. This is not authorization or
support for writing a physical SD, original media, internal NOR, firmware, or a
device. HC1600 mount mapping remains a hypothesis; see
[firmware findings](../HC1600_FIRMWARE_FINDINGS.md). The implementation accepts
only an explicitly named ordinary host directory with a PocketForge marker.
There is no disk enumeration, `/Volumes` scanning, target default, network, or
raw block-device API.

## Target marker and scope

The caller must provide both `--target DIRECTORY` and `--target-id ID`
(`[A-Za-z0-9][A-Za-z0-9._-]`, 1–64 characters). The selected target directory
must already exist, be a non-symlink ordinary non-mount directory, and not be
`/`, nor `/Volumes`, `/media`, `/mnt`, `/run/media` or anything beneath them
(automatic removable-media mount locations, `TARGET_MOUNT`). This is checked by
path and by file-system identity (device and inode of the target and of each
ancestor), so on a case-insensitive or normalizing volume an alias such as
`/volumes` is refused too. Symlinked *ancestors* (for example macOS `/var` → `/private/var`)
are resolved once; every later operation uses that resolved path, and the
target itself must not be a symlink. A marker at `.pocketforge-target.json`
must be a regular, non-symlink file with this exact v1 shape (additional keys
are ignored in v1):

```json
{"format_version":1,"kind":"host-directory","target_id":"demo-host-a","label":"Synthetic staging target"}
```

All deploy JSON (marker, source manifest, journal, activation record,
generation manifest) is parsed strictly: regular non-symlink file, at most
1 MiB, UTF-8, **duplicate keys rejected** (so `"kind":"stock","kind":"host-directory"`
cannot pass as the last value), no `NaN`/`Infinity`, and `format_version` must
be the JSON integer `1` (`true` and `1.0` are refused).

The requested target ID must equal the marker ID. `kind` values `original`,
`stock`, `original_sd`, `stock_media`, `nor`, and `device` are always refused
(compared case-insensitively, `TARGET_PROTECTED`); every other kind except the
exact string `host-directory` is refused (`TARGET_KIND`). The marker is an explicit
host-side safety label, not cryptographic proof of media identity. The operator
must create it on a disposable directory they control. A file system mount root
is refused even if marked. A symlinked target, marker, state entry, or payload
is refused. `storage.safe_join` supplies the Q07 path and entry-type checks.

## Source manifest

`--source` names an explicitly chosen ordinary source directory containing
`deploy.json` and payload files. The UTF-8 JSON manifest is:

```json
{"format_version":1,"target_id":"demo-host-a","files":{"apps/demo.bin":{"sha256":"<64 lowercase hex>","size":42}}}
```

The source directory must not overlap the target (equal, inside it, or
containing it → `SOURCE_INVALID`). Overlap is decided by directory identity
along both ancestor chains, not by spelling, so `target`/`TARGET` or NFC/NFD
spellings of the same directory count as overlap. `files` is a non-empty object of at most
4,096 safe relative file paths, each with exactly `sha256` (64 lowercase hex)
and an integer `size` (`MANIFEST_INVALID` otherwise). Paths are checked through
Q07 `_relative_path`/`safe_join`; payloads must be regular files. A first
segment equal to `deploy.json`, `.pocketforge-target.json` or `.pocketforge`
(case-insensitively) is reserved. Targets may be case-insensitive (FAT/exFAT)
or normalizing (APFS), so names are compared component by component under
Unicode canonical caseless matching (`NFD(casefold(NFD(name)))`; casefolding an
NFC string alone misses pairs such as U+1FB7 / U+1FBC U+0342, which APFS treats
as one name): every path must already be NFC, two paths may not
fold to the same name, one directory may not be spelled two ways (`Apps/a` and
`apps/b`), and a file may not also be a directory of another path (`a` and
`a/b`, also `A` and `a/b`). All of these fail as `MANIFEST_INVALID` in `plan`,
before any write. Size and SHA-256 are each verified
(`CHECKSUM_MISMATCH`) before any target writes. Files in the source that the
manifest does not list are ignored and never staged. `plan` also refuses
(`MANIFEST_INVALID`) a manifest whose journal or generation manifest would
exceed the 1 MiB read limit once serialized, so `apply` never writes a record
that `verify`/`recover` would then reject. A wrong target ID, missing marker, stock
marker, unsafe path, special entry, symlink, or checksum mismatch fails closed.
Payloads are data only; no install scripts are executed. `apps/` is an example
path, not an app registry or ownership policy.

## Transaction and activation

Each transaction uses `.pocketforge/` inside the marked host directory:

- `journal.json`: durable transaction record.
- `generations/g-<uuid>/files/`: immutable staged payload (payload namespace).
- `generations/g-<uuid>/manifest.json`: the generation's verified manifest, kept
  outside `files/` so no payload name can collide with it.
- `active.json`: the single activation record naming the current generation.

Every state path an operation traverses (`.pocketforge`, `generations`, the
generation it reads or creates and their subdirectories, the activation record
and journal) is checked with `lstat` before use and must be a real directory or
regular file; a symlink on a traversed path fails closed with `STATE_INVALID`
before anything is written. Inside a generation being verified, a symlink or
special file is `VERIFY_FAILED` (exact verification). Entries the operation does
not traverse (for example a retained generation that is neither active nor
the rollback target, or an unrelated file in `.pocketforge`) are neither
inspected nor followed. Records are replaced by rename, which replaces a link
rather than writing through it, so writes cannot escape the selected target. A
new generation directory is created exclusively.

The prior active generation remains untouched and is the rollback backup. New
files are staged separately, re-read and SHA-256/size verified, then
`active.json` is atomically replaced using Q07's temp → write → file fsync →
rename → parent-directory fsync protocol. The active pointer is the sole commit
point: clients must consume only the generation named by it, never scan or
partially read a staging directory. No payload file is overwritten in place;
unrelated target content (including saves) is untouched. Old and incomplete
generations are retained; garbage collection and retention limits are not
implemented.

Journal format v1 is deterministic UTF-8 JSON (sorted keys, compact
separators, non-ASCII stored as UTF-8 rather than `\u` escapes, LF):

```json
{"files":{"apps/demo.bin":{"sha256":"...","size":42}},"format_version":1,"next":"g-<32 lowercase hex>","previous":null,"state":"staging","target_id":"demo-host-a","transaction":"g-<32 lowercase hex>"}
```

`previous` is null for first activation or the prior generation ID. State values
are `staging`, `verified`, `committed`, or `rolled_back`. The journal must have
exactly these seven keys with valid values (non-empty file map of at most 4,096
valid entries and names); `apply` and `recover` share one validator, so a
missing field, unknown key, unknown state or unsupported version fails with
`STATE_INVALID` (exit 2) and writes nothing; an unsafe or colliding name in the
journal or in a generation manifest is also `STATE_INVALID` (only a source
manifest reports `MANIFEST_INVALID`). The generation manifest has exactly
`files`, `format_version` and `target_id`; the activation record exactly
`format_version` and `generation`. Journal and activation records are each Q07
atomic writes; a generation is immutable once activated.

### Apply stages and crash recovery

1. Validate marker, explicit ID, source manifest, paths and every source digest;
   no target writes occur on validation failure.
2. Create transaction state/generation directories, persist `staging` journal,
   then copy files into the new generation through Q07 atomic writes.
3. Persist generation manifest, reread it through the same reader `verify` uses
   and verify every file; persist `verified` journal.
4. Atomically replace `active.json` to name `next` (activation/commit point).
5. Persist `committed` journal.

`apply` refuses with `RECOVERY_REQUIRED` while a `staging` or `verified`
journal exists, so an unrecovered transaction is never overwritten.

`pf deploy recover` handles the journal for a crashed apply. For `staging` or
`verified`, it restores `previous` (or removes `active.json` when there was no
previous generation) and persists `rolled_back`. If the journal is `committed`,
recovery reports `ALREADY_COMMITTED` when `next` is still active. If an explicit
rollback switched activation to `previous` but crashed before writing
`rolled_back`, recovery recognizes that pointer and completes the journal
update. If the crash occurred before the first journal became durable, the old
activation remains authoritative and recovery reports `NOTHING_TO_RECOVER`; harmless empty
state directories may remain. A crash after activation but before committed
journal still rolls back using the retained previous generation. Recovery does
not delete partial generations; these are inert and retained for inspection.

`pf deploy rollback` explicitly switches back to the retained previous
generation after a committed transaction. The first generation has no prior
backup, so rollback removes its activation record. Rollback itself atomically
switches the activation record; if interrupted, repeat recovery/rollback. 
Recovery never reports success without a verified whole version: before
switching, finalizing a journal, or answering `ALREADY_COMMITTED`/`ROLLED_BACK`,
it fully verifies the generation that ends up active (manifest and every byte);
a damaged generation fails with `VERIFY_FAILED` and changes nothing. Every recovery decision is cross-checked with
the activation record: a `rolled_back` journal whose activation names another
generation, an activation naming neither `previous` nor `next`, or a journal
whose `transaction` differs from `next` all fail with `STATE_INVALID` and
change nothing. A malformed journal or invalid target identity stops without
guessing. This is a
host process-crash model, not proof of physical-media power-loss durability.

## CLI and statuses

Every command requires `--target` and `--target-id`; plan requires source.
`plan` is read-only and the only implicit/default workflow step. It reports the
label, current generation, file hashes/sizes, write/unchanged changes, removed
paths, and `writes: 0`; tests compare the complete target tree before and after.
`plan` also prints `plan_id`, the SHA-256 of the canonical target ID, current
active generation and planned file map. CLI `apply` requires `--confirm` **and**
`--plan-id` (`CONFIRM_REQUIRED` / `PLAN_REQUIRED`); `apply` recomputes the plan
and refuses with `PLAN_STALE`, writing nothing, if the source or the target's
active generation changed since the reviewed plan. This is an integrity binding,
not authentication. `verify` checks the active manifest, every active payload
byte, and that the generation is exact: its root holds only the `files/`
directory and the regular `manifest.json`, and `files/` holds exactly the listed
files (no extra files, symlinks or special entries); a directory inside the
generation that cannot be listed fails verification instead of being skipped.
`recover` handles an interrupted apply;
`rollback` is a separately explicit rollback request. Errors return exit 2 with
JSON `{status: "ERROR", code, message}`, including command-line argument errors
(`USAGE_INVALID`). A `~user` that cannot be expanded is `TARGET_INVALID` /
`SOURCE_INVALID`, not a traceback. An empty `--target` or `--source` is
`TARGET_INVALID` / `SOURCE_INVALID`; it never means the current directory.

Stable error/status codes include: `DRY_RUN`, `APPLIED`, `VERIFIED`,
`ROLLED_BACK`, `ALREADY_COMMITTED`, `NOTHING_TO_RECOVER`, `TARGET_INVALID`,
`TARGET_TYPE`, `TARGET_SYMLINK`, `TARGET_MOUNT`, `TARGET_MARKER`,
`TARGET_PROTECTED`, `TARGET_KIND`, `TARGET_ID`, `TARGET_MISMATCH`,
`SOURCE_INVALID`, `MANIFEST_INVALID`, `CHECKSUM_MISMATCH`, `STATE_INVALID`,
`VERIFY_FAILED`, `NOT_DEPLOYED`, `CONFIRM_REQUIRED`, `PLAN_REQUIRED`,
`PLAN_STALE`, `RECOVERY_REQUIRED`, `USAGE_INVALID`, and `IO_ERROR` (any underlying Q07
`StorageError` or OS error; raw storage statuses are never exposed).

## Test seam and limits

The private apply hook reports named stages and can simulate process loss by
raising after any stage. Tests assert journal/verification/activation order and
fault each reported boundary, then recover and verify the whole old or whole new
generation plus byte-identical unrelated save data. Q07's storage seam tests
assert actual write/fsync/rename/directory-fsync ordering; deploy journal writes
reuse that primitive. Synthetic fixtures contain no ROM, firmware, BIOS, or
personal path data. Host tests establish only software behavior.

## Explicitly undecided

- HC1600 live mounts, mount ownership, writable root, physical target identity,
  or any SD mapping; Q12 and explicit maintainer approval remain prerequisites.
- Physical SD deployment, NOR/firmware writes, removable-media durability,
  filesystem-specific atomic rename guarantees, and power-loss behavior.
- Trust/signature/authentication of manifests and target markers, signing keys,
  package registry, application ownership, install/uninstall scripts, app runtime,
  migration, concurrent writers/locking, quotas and garbage collection.
- Multi-target/distributed deployment, resumable transfer, and a durable external
  transaction log if the host directory itself becomes unavailable.
- Authenticated (signed) approval of a reviewed plan; `plan_id` only detects
  change, it does not prove who reviewed it.
- Concurrent writers: `plan_id` and `RECOVERY_REQUIRED` narrow but do not close
  the window between validation and writes; no lock file is defined.

This Q13 host-only slice does not complete D05 or W07, and does not authorize
physical deployment.

## Host app packages

Q15c uses this target marker, directory identity checks, generation naming and atomic journal
helpers for app packages. The visible app directory is the commit point for Q15a discovery.
The package format, CLI, retained backup and recovery rules are in [PACKAGES](PACKAGES.md).
