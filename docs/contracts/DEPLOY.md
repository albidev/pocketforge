# Host deploy transaction (Q13)

Status: Q13 host-only contract and implementation. This is not authorization or
support for writing a physical SD, original media, internal NOR, firmware, or a
device. HC1600 mount mapping remains a hypothesis; see
[firmware findings](../HC1600_FIRMWARE_FINDINGS.md). The implementation accepts
only an explicitly named ordinary host directory with a PocketForge marker.
There is no disk enumeration, `/Volumes` scanning, target default, network, or
raw block-device API.

## Target marker and scope

The caller must provide both `--target DIRECTORY` and `--target-id ID`. The
selected target directory must already exist, be a non-symlink ordinary
non-mount directory, not be `/`, `/Volumes`, or beneath `/Volumes`, and not be
a block/character device. A marker at `.pocketforge-target.json` must be a
regular, non-symlink file with this exact v1 shape (additional keys are ignored
in v1):

```json
{"format_version":1,"kind":"host-directory","target_id":"demo-host-a","label":"Synthetic staging target"}
```

The requested target ID must equal the marker ID. `kind` values `original`,
`stock`, `original_sd`, `stock_media`, `nor`, and `device` are always refused;
all other kinds except `host-directory` are refused. The marker is an explicit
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

`files` is a non-empty object of safe relative file paths, each with exact byte
size and SHA-256. Paths are checked through `storage.safe_join`; payloads must
be regular files, may not use reserved transaction names, and checksums are
verified before any target writes. A wrong target ID, missing marker, stock
marker, unsafe path, special entry, symlink, or checksum mismatch fails closed.
Payloads are data only; no install scripts are executed. `apps/` is an example
path, not an app registry or ownership policy.

## Transaction and activation

Each transaction uses `.pocketforge/` inside the marked host directory:

- `journal.json`: durable transaction record.
- `generations/g-<uuid>/`: immutable staged payload plus its verified manifest.
- `active.json`: the single activation record naming the current generation.

The prior active generation remains untouched and is the rollback backup. New
files are staged separately, re-read and SHA-256/size verified, then
`active.json` is atomically replaced using Q07's temp → write → file fsync →
rename → parent-directory fsync protocol. The active pointer is the sole commit
point: clients must consume only the generation named by it, never scan or
partially read a staging directory. No payload file is overwritten in place;
unrelated target content (including saves) is untouched. Old and incomplete
generations are retained; garbage collection and retention limits are not
implemented.

Journal format v1 is deterministic JSON (sorted keys, compact separators, LF):

```json
{"files":{"apps/demo.bin":{"sha256":"...","size":42}},"format_version":1,"next":"g-<32 lowercase hex>","previous":null,"state":"staging","target_id":"demo-host-a","transaction":"g-<32 lowercase hex>"}
```

`previous` is null for first activation or the prior generation ID. State values
are `staging`, `verified`, `committed`, or `rolled_back`. Journal and activation
records are each Q07 atomic writes; a generation is immutable once activated.

### Apply stages and crash recovery

1. Validate marker, explicit ID, source manifest, paths and every source digest;
   no target writes occur on validation failure.
2. Create transaction state/generation directories, persist `staging` journal,
   then copy files into the new generation through Q07 atomic writes.
3. Persist generation manifest, reread and verify every file; persist `verified`
   journal.
4. Atomically replace `active.json` to name `next` (activation/commit point).
5. Persist `committed` journal.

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
switches the activation record; if interrupted, repeat recovery/rollback. A
malformed journal or invalid target identity stops without guessing. This is a
host process-crash model, not proof of physical-media power-loss durability.

## CLI and statuses

Every command requires `--target` and `--target-id`; plan requires source.
`plan` is read-only and the only implicit/default workflow step. It reports the
label, current generation, file hashes/sizes, write/unchanged changes, removed
paths, and `writes: 0`; tests compare the complete target tree before and after.
`apply` requires both a prior operator-reviewed plan and `--confirm`. The CLI
cannot establish that a previous plan was run, so `--confirm` is an explicit
human gate rather than a cryptographic plan token. `verify` checks the active
manifest and all active payload bytes. `recover` handles an interrupted apply;
`rollback` is a separately explicit rollback request. Errors return exit 2 with
JSON `{status: "ERROR", code, message}`.

Stable error/status codes include: `DRY_RUN`, `APPLIED`, `VERIFIED`,
`ROLLED_BACK`, `ALREADY_COMMITTED`, `NOTHING_TO_RECOVER`, `TARGET_INVALID`,
`TARGET_TYPE`, `TARGET_SYMLINK`, `TARGET_MOUNT`, `TARGET_MARKER`,
`TARGET_PROTECTED`, `TARGET_KIND`, `TARGET_ID`, `TARGET_MISMATCH`,
`SOURCE_INVALID`, `MANIFEST_INVALID`, `CHECKSUM_MISMATCH`, `STATE_INVALID`,
`VERIFY_FAILED`, `NOT_DEPLOYED`, and `CONFIRM_REQUIRED`.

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
- A cryptographic approval binding the reviewed dry-run report to the apply.

This Q13 host-only slice does not complete D05 or W07, and does not authorize
physical deployment.
