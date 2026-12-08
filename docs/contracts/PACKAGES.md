# Host directory packages v1

Q15c manages app software beneath an explicitly selected host target. Consumers read
`packages/<id>/`. App-owned writable data lives in `data/apps/<id>/`.
[Storage](STORAGE.md) defines these roots. [App registry](APP_REGISTRY.md) defines discovery.

## Package directory

The root contains the regular files `package.json` and `manifest.json`. All remaining entries
must be declared payload files or directories needed to reach them. Empty extra directories,
missing files, symlinks (including dangling links), FIFOs and other special entries are errors.

The package descriptor uses strict UTF-8 JSON with unique keys and standard JSON constants.
The common JSON envelope limit is 1,048,576 bytes including whitespace. Within that envelope,
an integer `format_version` above 1 returns `FORMAT_VERSION_UNSUPPORTED` before any v1 field,
size or grammar rule, including for integers too wide to convert. V1 integer tokens are at most
ten digits. Boolean and floating-point values cannot stand in for integers.

| Field | Required v1 value |
|---|---|
| `format_version` | Integer 1 |
| `id` | Exact Q06 manifest ID |
| `version` | Exact Q06 manifest version, including any build metadata |
| `files` | Array of 1–128 file records, including the record for `manifest.json` |

These four fields are the complete schema. Every file record also has exactly four fields.

| Field | Required value |
|---|---|
| `path` | Q07-safe relative NFC path of at most 256 UTF-8 bytes |
| `size` | Integer byte length, from zero through 8,388,608 inclusive |
| `sha256` | 64 lowercase hexadecimal digits, computed over the exact file bytes |
| `mode` | JSON string `"0644"` or `"0755"`, applied on installation |

The sum of listed sizes must be at most 33,554,432 bytes. Sort records in ascending UTF-8
path order. Use the Q13 canonical caseless component check for duplicate paths, conflicting
directory spellings and file/directory conflicts. Reserve the first components `package.json`
and `.disabled` under the same comparison. The descriptor has no self-record and is installed
with mode 0644. All payload source modes are ignored. Directories created by the manager are
private to their owner. Package contents, including executable files, are always handled as data.

The listed manifest must pass [Q06 validation](APP_MANIFEST.md), including ABI and runtime
compatibility. Its entrypoint and all declared assets must name listed files. Validation
checks the entire source inventory and retains its exact verified bytes before any target
write. Source and target must be separate ordinary host directories. An input file sharing
a device/inode pair with the selected active package or its retained backup is refused.
Regular files are opened without following leaf symlinks or waiting on FIFOs, checked by
descriptor, then read with a one-byte overrun limit.

## Commands

Each command requires both the existing marked host directory and its marker ID. The Q13
marker, protected kinds, path/identity mount exclusions, symlink and overlap rules apply.
A missing target is an error. Only a real transaction may create the managed `packages/` root
and its package subdirectories. [Deploy](DEPLOY.md) specifies target selection.

```text
pf apps-install --target DIR --target-id ID PACKAGE [--allow-downgrade] [--dry-run]
pf apps-remove --target DIR --target-id ID APP_ID [--purge-data] [--dry-run]
pf apps-rollback --target DIR --target-id ID APP_ID
pf apps-recover --target DIR --target-id ID
```

- Install compares Q06-valid SemVer strings by numeric major/minor/patch, then prerelease.
  A release follows its prereleases. Compare prerelease identifiers left to right, numeric
  before nonnumeric, numerics by value and other identifiers by ASCII order. A shorter equal
  prefix comes first. Ignore build metadata for ordering. Equal precedence returns
  `ALREADY_INSTALLED` without writing. Lower precedence requires `--allow-downgrade`.
- Update retains the displaced version at `packages/.<id>.previous`. Rollback restores that
  package and retains the displaced active version. A fresh install has no previous version.
  Activating an absent ID consumes any retained backup for that ID. A new visible directory
  must fit the Q15a limit of 128, including other participating directories. Install (including
  dry run) and rollback refuse activation if another Q15a directory already claims the app ID.
- Remove detaches the active package and retains it for rollback. By default it leaves the
  entire data tree untouched. Only `--purge-data` on removal authorizes deleting that ID's
  data after detachment. Dry run and apply list the data tree without following leaf symlinks,
  reject mounted directories, and require a write mode bit plus write/search access on every
  directory and the data parent. They check the parent and every entry for BSD user/system
  immutable and append-only flags where `st_flags` is available. Linux uses unprivileged
  `statx` with no symlink following for supported immutable and append-only attributes.
  Kernels, libc versions and filesystems without those attributes have permission checks only.
  A detected permission or flag conflict returns `IO_ERROR` before detachment. ACL or sticky-bit
  restrictions on individual deletions, concurrent changes, I/O errors or sync failures can
  still interrupt reclamation after detachment. This can leave partially deleted data and a
  committed removal journal. Recovery retries deletion. Rollback of the same ID can instead
  finish software cleanup, cancel the pending purge and restore the retained package.
  Rollback checks the registry claim before changing the pending purge. A refusal preserves
  the journal, backup layout and data for recovery. Already deleted data stays deleted.
- Dry run performs input, installed-state and policy checks without creating directories,
  lock files, staging or journal records. It returns `writes: 0` for `DRY_RUN`. It cannot
  predict a subsequent filesystem write or exchange failure.

## Activation and recovery

All four operations hold an exclusive nonblocking advisory lock on the selected target
directory descriptor. Coordinate other writers, registry builds, app-data writers, mounts
and directory moves separately. The host target must be privately controlled and free of
nested mounts, including bind mounts. Only the live generation and one previous generation
are retained at rest. A reader holding the v1 directory open can resolve its files after
updating to v2. Updating to v3 reclaims v1, so a later relative open on that same handle
can fail with ENOENT. Independent path lookups spanning activation can see different generations.
The future Q10/Q21 launcher and process adapter must prevent updates while that app runs.
Coordination remains open. Registry publication and consumer snapshot semantics follow Q15a.

One transaction at a time owns `packages/.package-journal.json`. It uses Q13's strict reader,
atomic journal writer, directory sync, generation ID and event hooks. Q07 persists files through
a same-directory temporary file, file sync, replacement and parent sync. Staging applies each
declared mode and syncs the file again. New directories and their parents are synced.
The first install creates the reserved, empty `.pocketforge-packages.new` in the locked target,
sets mode 0700, then renames it to `packages`. A retry removes an interrupted, empty bootstrap
directory before recreating it. Every install transaction syncs the target before journaling,
including retries that find `packages/` already published. An inaccessible journal lookup
returns `IO_ERROR`.
If the target sync fails on a retry, the command returns `IO_ERROR` before writing a journal.
An empty published root stays empty and the save stays intact. A later install can retry the sync.
If a legacy `packages/` root is inaccessible, first confirm it is a manager-owned directory
in the selected target. Restore owner access with `chmod 700` on that directory, run
`pf apps-recover` with the same target and target ID, then retry the install.
Q15a skips all staging, retired and backup names because they start with a dot.

The journal has exactly `format_version` (integer 1), `target_id`, `id`, `transaction`
(`g-` followed by 32 lowercase hex digits), `state`, `old`, `new`, `prior` and `purge`.
Each generation reference is null for absence or the lowercase SHA-256 of its exact descriptor
bytes. The descriptor binds all payload paths, sizes, digests and modes. Old and new must
differ. The purge boolean may be true only when the new generation is absent.

1. Persist `staging` before creating `.<transaction>/`. Copy the verified source snapshot
   there, then reopen the complete stage and check inventory, modes and bytes.
2. Persist `ready`. Publish a first install with one rename, or detach a removal with one
   rename into the hidden stage slot. Replacing an active directory uses atomic exchange
   (APFS via Darwin `renamex_np` with `RENAME_SWAP`, Linux via `renameat2` with
   `RENAME_EXCHANGE` on a supporting filesystem). Readers can resolve the live name to a
   complete directory throughout replacement. Sync the parent after activation.
   An unavailable exchange returns `EXCHANGE_UNSUPPORTED` after staging and journaling.
   The old package stays live. Run recovery to discard the stage and clear the ready journal.
   FAT, exFAT and vfat device storage are expected to lack atomic directory exchange.
   The device update strategy remains undecided.
3. Persist `committed`. Verify and rename the prior backup into `.retired-<transaction>`
   before reclamation. Rename the displaced active generation into the backup slot and sync
   the parent. Delete retired contents. For an explicit purge, delete the app data and sync
   the existing `data/apps` parent even when the app data is already absent. Remove the journal
   and sync its parent. At rest there is at most one retained package per ID.

Recovery fully verifies the visible package before comparing its descriptor with the journal.
An absent live directory compares as null. The rename or exchange determines the outcome.
If the live generation matches the new digest in a ready journal, recovery checks the displaced
generation and backup layout before persisting the committed phase. A generation refusal
preserves the ready journal, software and saves for inspection and retry.

| Durable phase | Live equals old | Live equals new | Other live generation |
|---|---|---|---|
| staging | Discard partial stage | STATE_INVALID | STATE_INVALID |
| ready | Discard stage | Finish committed cleanup | STATE_INVALID |
| committed | STATE_INVALID | Finish committed cleanup | STATE_INVALID |

Finishing cleanup requires the verified displaced generation in the stage or its backup slot.
When discarding an aborted stage, recovery restores owner access to mode-000 staging
directories left between mkdir and chmod, including nested directories.
When recovery finds the displaced generation already in the backup slot, it verifies that
generation and syncs the package root before reclaiming retired files or continuing a purge.
If install activated an absent ID, recovery can find its prior backup already retired.
It syncs the package root before deleting any retired contents in that case too.
If this sync fails, recovery returns `IO_ERROR` and retains the retired tree and committed
journal. Recovery retries the sync before reclaiming the tree.
An interrupted cleanup can resume after the backup rename or partway through deletion.
Before the first journal write and after final journal removal, recovery returns
`NOTHING_TO_RECOVER`. Empty infrastructure or a hidden Q07 temporary file can survive a
process exit. A file-sync or directory-sync error can be reported after visibility changes.
Run recovery before starting another operation, except when rolling back a committed purge
for the same ID as described above. The test hook receives an event name, may
raise to simulate interruption, and has no return-value protocol. The optional Python
`sync_dir(path)` callback performs the parent directory sync after activation and backup renames.
It also syncs the purge parent and the journal parent after unlink. Its default calls fsync.
The manager ignores its return value. A raised OS error follows the transaction error path.

## Results and errors

Commands emit one ASCII-escaped JSON object on stdout. Exit 0 carries `status`, `target_id`
and the app `id` when known. Success statuses are `INSTALLED`, `UPDATED`, `ALREADY_INSTALLED`,
`REMOVED`, `ROLLED_BACK`, `RECOVERED`, `NOTHING_TO_RECOVER` and `DRY_RUN`.
Exit 2 carries `status: "ERROR"`, a stable `code` and a diagnostic `message`.

| Code | Condition |
|---|---|
| USAGE_INVALID | Missing or invalid command arguments |
| TARGET_INVALID / TARGET_ID | Unavailable target or invalid requested ID syntax |
| TARGET_TYPE / TARGET_SYMLINK / TARGET_MOUNT | Ineligible target location or type |
| TARGET_MARKER / TARGET_MISMATCH | Invalid or absent marker, or requested ID mismatch |
| TARGET_PROTECTED / TARGET_KIND | Prohibited media kind or unknown kind |
| TARGET_BUSY | Another package operation holds the target lock |
| HOST_UNSUPPORTED | Host lacks fcntl locking for package operations |
| SOURCE_INVALID | Ineligible, overlapping or aliased source |
| FORMAT_VERSION_UNSUPPORTED | Future package format |
| PACKAGE_INVALID | Invalid descriptor, manifest, inventory, referenced path or bounds |
| CHECKSUM_MISMATCH | Source byte length or digest differs from its record |
| APP_ID_INVALID | Removal or rollback argument violates Q06 ID grammar |
| REGISTRY_FULL | Adding this directory would exceed Q15a capacity |
| APP_ID_CLAIMED | Another visible directory claims this ID under Q15a discovery |
| DOWNGRADE_REFUSED | Lower precedence without explicit downgrade |
| NOT_INSTALLED / NO_BACKUP | Required active or retained package absent |
| RECOVERY_REQUIRED | Unfinished package transaction |
| STATE_INVALID | Unsafe or inconsistent installed package, directory, journal or backup |
| EXCHANGE_UNSUPPORTED | Exchange returned ENOTSUP/EOPNOTSUPP, EINVAL or ENOSYS |
| IO_ERROR | Storage, locking, rename, durability or other host operation failed |

## Evidence and open decisions

Host installs accept a single record when the manifest names itself as entrypoint. A separate
fixture installs a zero-byte entrypoint with a one-byte path. Compact fixtures reach 185
descriptor bytes and 193 total payload bytes respectively. Removing one required byte from
each fails validation. Tests also cover zero and 128/129 records, empty and 256/257-byte paths,
negative and 8 MiB / 8 MiB + 1 file sizes, 32 MiB / 32 MiB + 1 totals, and the 1 MiB JSON
envelope including its first excess byte. No ten-digit integer fits a v1 size or version.
Tests check that token width at parsing and classify wider future versions at the envelope.

The [round-six guard and sync tables](../Q15C_RECOVERY_TESTS.md) map public refusals and
injected EIO to their package and deploy callers.

Host tests exercise atomic replacement, retention, recovery retries and PFA1 discovery.
Tree snapshots include bytes, permissions, identities and modification times. At `a8247d4`,
update and rollback passed on Ubuntu via `renameat2` and macOS via `renamex_np`. The pinned MIPS
SDK job also passed. The package transaction suite runs on the hosts. [CI run][q15c-ci]

FAT/exFAT exchange, device storage strategy, deployment and physical durability remain open.
Signing, publisher trust, dependencies, data migration, launch policy and A05/W07 integration
also remain open.

[q15c-ci]: https://github.com/albidev/pocketforge/actions/runs/48067329540
