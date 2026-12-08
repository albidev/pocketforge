# App registry v1 (PFA1)

Q15a defines an offline host listing and a borrowed-buffer C11 reader. A listing describes
installed package inputs and the capabilities they declare. It confers no authority to run them.

## Discover installed packages

`pf apps-index <apps-root> -o <index>` requires two explicit paths. Select an existing POSIX
host directory corresponding to the Q07 read-only package root (default logical name
`packages/`). Per-app writable data lives in `data/apps/<id>/`. Neither command selects a
default mount, creates a package root, or reads an app binary.

1. Open the selected directory. Ancestor symlinks are resolved by the host. A symlink at the
   root itself is refused. Missing, inaccessible or unlistable roots fail the operation with
   `IO`. An accessible empty root produces a valid empty index.
2. Consider immediate real subdirectories only. Skip names starting with a dot, including
   staging and Q07 temporary entries. Skip ordinary files, symlinks and special entries.
   All other directory names participate, including names with temporary-looking suffixes.
   Limit discovery to 128 participating directories. A basename occupies 1–255 filesystem
   bytes. Exceeding either limit fails the whole build with `LIMIT_EXCEEDED`.
3. Inspect only `manifest.json` and the optional `.disabled` marker relative to the opened
   app directory. Both must be ordinary non-symlink files. The presence of the marker disables
   an otherwise eligible app, regardless of its contents. A missing manifest, unreadable app
   directory or manifest, special file, symlink or metadata read failure produces one
   `INVALID / FILE_READ` entry. Zero manifest read-mode bits mean unreadable even for a
   privileged process. Read at most 65,537 manifest bytes to enforce Q06's 65,536-byte limit.
4. Validate the Q06 envelope, fields, capability declarations and compatibility. Future integer
   manifest versions get `FORMAT_VERSION_UNSUPPORTED` before v1 field requirements. For an ABI
   or runtime rejection only, finish checking the schema with compatibility checks disabled.
   A later structural error becomes the invalid row's Q06 reason. This preserves reportable
   metadata and requirements for structurally valid incompatible apps.
5. Every structurally valid manifest claims its declared ID. Two or more claims make **all**
   claimants `DUPLICATE`, including a correctly named directory. Otherwise compare the
   directory bytes to the declared ASCII ID exactly. A difference gives `ID_MISMATCH`.
   Remaining precedence is `INCOMPATIBLE`, `DISABLED`, then `OK`. Invalid manifests never
   claim an ID. Invalid rows retain the directory for diagnosis and have empty manifest fields
   and zero capabilities. All other states retain the validated manifest fields.
6. Sort by unsigned directory bytes, strictly increasing. Preserve spelling without case
   folding, locale rules or Unicode normalization. CLI JSON escapes non-UTF-8 basename bytes
   using POSIX filesystem decoding with surrogate escape. Required capabilities are printed
   in bit order. Optional capabilities and warnings stay in the Q06 manifest report.

## Publication and commands

The output parent must exist outside the input root. Walk the parent path one component at a
time, including each symlink target and each `..`. Compare every visited directory's device
and inode against the apps root and observed inputs. Reject a protected identity before
continuing the walk. Follow at most 40 parent symlinks per output path (`IO` on overflow).
Check the opened parent's physical ancestry as well. Traversal uses search-only descriptors
when Python exposes `O_SEARCH` or `O_PATH`. Otherwise every visited directory, including
physical ancestors, needs read and search permission. An access denial returns `IO`. The final
parent needs read access for its sync-capable descriptor and write/search access for replacement.
The output leaf must be a Q07-safe basename and either absent or a regular non-symlink file.
Check its device and inode against all observed manifests and markers before writing and again
before replacement. These checks cover case aliases on case-insensitive filesystems, normalization
aliases and hard links. Discovery uses a search-only app directory descriptor where available
to identify inputs even when the directory lacks read permission. If any input identity cannot
be determined, both destination checks reject a file with more than one hard link
(`OUTPUT_INVALID`). A missing input has no identity to protect.

`storage.atomic_write_at(parent_fd, name, data, protected)` uses Q07's write-all and file sync
in the pinned parent directory, followed by same-directory replacement and directory sync.
The caller owns the directory descriptor. Temporary files have mode 0600. A pre-rename error
preserves the prior output. A directory sync error may leave the new output visible. A parent
symlink retarget cannot redirect the replacement. A concurrent rename can move the pinned parent
under the apps root after ancestry validation. A hard link to an input can appear between the
final check and replacement. Replacement then removes that directory entry while leaving the
input inode's bytes intact. Coordinate package installers, directory renames and output writers
from discovery through publication when tree changes are possible. Discovery reads individual
files without a package-tree snapshot.

Both commands write ASCII-escaped JSON to stdout. Index success returns `count` and `bytes`.
`pf apps-list <index>` reads a regular non-symlink index, validates the whole buffer, and returns
`count` and ordered `entries`. Each entry includes directory, id, name, version, entrypoint,
state, reason and the required capability names. Invalid package rows are successful listings.
Command errors carry `status: "ERROR"`, `code` and `message`.

| Exit | Code | Meaning |
|---|---|---|
| 0 | success | Complete index built or listed |
| 1 | INVALID | Malformed compiled index |
| 1 | VERSION | Recognized index envelope, unsupported version |
| 2 | IO | Unavailable input root/index, file operation or sync failure |
| 2 | OUTPUT_INVALID | Unsafe output name, type, location or input alias |
| 2 | LIMIT_EXCEEDED | Discovery count or directory byte bound exceeded |
| 2 | USAGE_INVALID | Missing or invalid CLI arguments |

## Byte layout

All integers are unsigned little-endian. The envelope is the three ASCII bytes `PFA` and a
single binary version byte. A complete matching envelope with version other than 1 returns
`VERSION` before **any** v1 length, count or record check. An incomplete or foreign envelope
is `INVALID`. V1 adds a 32-bit record count at offset 4, then exactly that many 840-byte
records from offset 8. The size is exactly `8 + 840 * count`, at most 107,528 bytes. An empty
index is `50 46 41 01 00 00 00 00` in hex.

| Record offset | Bytes | Field |
|---|---|---|
| 0 | 1 | State |
| 1 | 1 | Reason |
| 2 | 2 | Required capability mask |
| 4 | 256 | Directory basename (raw filesystem bytes) |
| 260 | 129 | Q06 ID |
| 389 | 129 | Q06 display name |
| 518 | 65 | Q06 app version |
| 583 | 257 | Q06 relative entrypoint |

Every string slot contains a NUL and has only zero bytes after its first NUL. The directory
is nonempty, never starts with a dot and never contains a slash. Its bytes serve as a listing
key. The other four slots follow the Q06 lexical rules, including strict UTF-8, reserved ID
prefixes, segment length, SemVer and safe relative entrypoints, or are empty for invalid rows.
Each reader checks record order, ID agreement and duplicate classifications across the index.

| State | Value | Allowed reasons |
|---|---|---|
| OK | 0 | 0 NONE |
| DISABLED | 1 | 1 MARKER |
| INCOMPATIBLE | 2 | 2 ABI_INCOMPATIBLE, 3 RUNTIME_INCOMPATIBLE |
| INVALID | 3 | One Q06 error from the table below |
| ID_MISMATCH | 4 | 18 ID_MISMATCH |
| DUPLICATE | 5 | 19 DUPLICATE |

| Value | Q06 error | Value | Q06 error |
|---|---|---|---|
| 4 | FILE_READ | 11 | FIELD_UNKNOWN |
| 5 | FILE_TOO_LARGE | 12 | FORMAT_VERSION_UNSUPPORTED |
| 6 | JSON_UTF8_INVALID | 13 | APP_ID_INVALID |
| 7 | JSON_DUPLICATE_KEY | 14 | VERSION_INVALID |
| 8 | JSON_INVALID | 15 | LIMIT_EXCEEDED |
| 9 | TYPE_INVALID | 16 | PATH_UNSAFE |
| 10 | FIELD_MISSING | 17 | CAPABILITY_UNKNOWN_REQUIRED |

Capability bits 0 through 8 mean, in order, `display`, `input`, `audio`, `storage.app_data`,
`storage.readonly`, `power.battery`, `power.backlight`, `usb.host` and `network.client`.
All higher bits are invalid. State/reason pairs, bits and offsets are frozen for v1.
Changes require an explicit new version. Regenerate an index from its source packages.

## Portable reader and evidence

`pf_registry_open(view, data, length)` validates a potentially unaligned buffer with no heap
allocation or file calls. It returns `PF_REGISTRY_OK` (0), `PF_REGISTRY_INVALID` (1) or
`PF_REGISTRY_VERSION` (2). Failure clears an available output view. The caller supplies
disjoint output objects and keeps the bytes immutable and alive while using the view and its
strings. After opening, `pf_registry_get(view, index, entry)` gives constant-time access,
returning 1 on success and 0 for null arguments or out-of-range indices. Duplicate validation
compares at most 128 × 127 candidate pairs at open, using constant working space.

`make test-registry` checks the compiler against an independent synthetic golden and compares
both readers' statuses and fields on generated vectors. `make test-sanitize` exercises the C
reader on 4,000 deterministic mutations. QEMU execution is a separate gate. Host evidence
does not establish HC1600 compatibility, device timing, physical mounts or durability.

Package installation and updates, reference apps, launcher integration, execution, grants,
signatures, physical deployment and the Q13 activation protocol are outside Q15a.

## Launcher consumption (Q15b)

`pf_launcher_set_registry(state, status, view)` attaches or replaces an index synchronously.
For `PF_APPS_READY`, pass a view successfully opened by `pf_registry_open`. The launcher copies
the view descriptor. Keep its backing bytes immutable and alive until replacement or detachment.
A null launcher is a no-op. A null or cleared READY view or an unknown status selects INVALID.
The setter returns void. These statuses describe presentation and do not change PFA1 wire codes.

| Attachment | Applications card destination |
|---|---|
| PF_APPS_OFF (zero initialization or detach) | Existing Mode screen |
| PF_APPS_READY | Ordered list, including INVALID rows and the valid zero-entry state |
| PF_APPS_UNAVAILABLE | APP INDEX UNAVAILABLE |
| PF_APPS_INVALID | INVALID APP INDEX |
| PF_APPS_VERSION | UNSUPPORTED APP INDEX VERSION |

The list visits only the visible page of the validated 0–128 rows. Details binds the full raw
directory basename (up to 255 bytes), including for invalid rows or multiple claims on one ID.
On replacement, a matching directory keeps Details open at its new position. If the key is gone,
return to the first row. Replacing the list while browsing clamps the current slot to the new
range. B from Details restores the bound directory. Attaching an error discards the old view.
Trace screen values append `apps` (9), `app-details` (10) and `apps-error` (11).

The desktop accepts `--apps-index PATH` independently of a games catalog or gaming storage.
It follows parent symlinks, opens the selected leaf with nonblocking I/O, refuses a leaf symlink
and checks that the descriptor is a regular file. It reads through short reads until EOF or
107,529 bytes, retrying interrupted reads. The initial file size does not limit the read.
An open, type or read failure selects UNAVAILABLE. The portable reader classifies the captured
prefix. A trailing byte appended to a complete v1 index during the read makes it INVALID.
A future PFA envelope is VERSION even if oversized. Omitting the flag selects OFF.
The portable launcher performs no index file operations.

`make test-apps-list` exercises the portable screens, directory identity, all 20 PFA1 reasons
and 128 corruption attempts producing 94 distinct malformed indexes in the two-row golden.
Reload tests compare the Details title, ID, version, entrypoint, state, reason and required
capabilities before and after replacement. B returns to the focused row with the current title
and state. These checks cover an unchanged slot, a move and changes in list size. An INVALID
row uses the directory as its title. Replacing just that directory removes the binding and
returns to the first row. The replacement can then be opened by its new key.

The host loader tests use a CLI-built index. SDL dummy-driver sessions exercise all five
attachment states through the desktop entry point, alone and with a populated games catalog.
Each combined session visits Applications, returns Home and opens Gaming Platforms. The catalog
precedes and follows the index option in separate runs. OFF omits the option and uses the
default ROM root ID to exercise both catalog positions.

At `a1bd7f1`, pinned CI ran `qemu-mipsel build/test-apps-list-mipsel` and passed 10,512
Applications checks. [Run 48065875660][q15b-mips]

At the round-2 tip `1bf999a`, pinned CI ran `qemu-mipsel build/test-apps-list-mipsel` and
passed the same 10,545 checks as the host, including 255-byte directory identity and focus
after a list shrinks. [Run 48068478948, job 147484674564][q15b-r2-mips]

At the round-3 tip `8df409f`, pinned CI ran `qemu-mipsel build/test-apps-list-mipsel` and
passed 10,554 Applications checks, including focus at an in-range slot after a shrink.
[Run 48070649737, job 147492305103][q15b-r3-mips]

At the round-4 tip `dc3480e`, pinned CI ran `qemu-mipsel build/test-apps-list-mipsel` and
passed 10,554 Applications checks. [Run 48072748607, job 147499634420][q15b-r4-mips]

At the round-5 tip `953864f`, pinned CI ran `qemu-mipsel build/test-apps-list-mipsel` and
passed 10,669 Applications checks. [Run 48075609903, job 147510711588][q15b-r5-mips]

At the round-6 tip `02afc32`, the maintainer reported 10,956 Applications checks and 72 frame
hashes in pinned QEMU, with Ubuntu host and SDL green. [Run 48078148811][q15b-r6-mips]

Device validation remains open. App execution, grants, install/remove and search are outside Q15b.

[q15b-mips]: https://github.com/albidev/pocketforge/actions/runs/48065875660/job/147475638864
[q15b-r2-mips]: https://github.com/albidev/pocketforge/actions/runs/48068478948/job/147484674564
[q15b-r3-mips]: https://github.com/albidev/pocketforge/actions/runs/48070649737/job/147492305103
[q15b-r4-mips]: https://github.com/albidev/pocketforge/actions/runs/48072748607/job/147499634420
[q15b-r5-mips]: https://github.com/albidev/pocketforge/actions/runs/48075609903/job/147510711588
[q15b-r6-mips]: https://github.com/albidev/pocketforge/actions/runs/48078148811/job/147518583111
