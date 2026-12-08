# Storage and identity contract

Status: **Q07 review draft**. This document is normative for PocketForge's logical
storage layout and the portable storage primitives. Device-specific mount mapping
is deliberately unconfirmed; see [HC1600 firmware findings](../HC1600_FIRMWARE_FINDINGS.md).

## 1. Root and path vocabulary

`PF_ROOT` is selected/configured by the runtime. Every logical path below is
relative to `PF_ROOT`, uses `/`, and is resolved only after validation. The
runtime must not treat a device mount point as a product fact or silently
substitute another root. These names are defaults; a platform may relocate a
whole root by configuration without changing a store's internal schema.

| Logical root | Default path below `PF_ROOT` | Access and ownership |
|---|---|---|
| ROM roots | `roms/<root-name>/` (one or more explicitly configured roots) | Read-only inputs. Never create, rename, delete, or write ROM files. Catalog paths are relative to the selected ROM root, as in PFC1. Each root has a configured ROM root ID (section 3). |
| Catalog | `catalog/games.pfc` | Writable generated index; source ROM files remain untouched. Replace atomically. |
| Per-app data | `data/apps/<app-id>/` | Writable only by the owning app/runtime grant. `<app-id>` is the app ID per `APP_MANIFEST.md` (Q06); this contract does not define its grammar. |
| Settings | `data/settings/` | Writable PocketForge-owned settings. |
| Favorites/history store | `data/gaming/` | Reserved writable user data for the future Q09 consumer; Q07 does not implement these features. |
| Logs | `data/logs/` | Writable, bounded diagnostic output; never firmware or ROM storage. |
| Cache | `cache/` | Writable and disposable; correctness must not depend on it. |
| Staging | `staging/` | Writable, non-authoritative transaction area. Q07 does not implement deployment or activation. |
| Packages | `packages/` | Installed package inputs are read-only to consumers; package lifecycle is outside Q07. |
| Firmware | `firmware/` if separately mapped | Read-only input. Never store PocketForge user data here or modify stock firmware. |

A configurable root may be on removable media or another explicitly selected
filesystem. All write callers must select an authorized writable logical root;
there is no fallback from a missing/read-only user-data root into ROM roots,
packages, firmware, another app's data, or an unconfirmed mount.

### HC1600 mapping (hypotheses only; Q12 confirmation required)

| Logical location | Candidate HC1600 mapping | Status / evidence |
|---|---|---|
| `PF_ROOT` or ROM root | Possibly an explicitly selected directory on the SD card | **Unconfirmed.** Findings §Memory and boot says the SD rootfs contains `THIS_IS_NOT_YOUR_ROOT_FILESYSTEM`; the live root and boot sequence were not observed. |
| SD mount point | No confirmed path | **Unknown.** Findings §Memory and boot and §Native graphics and lifecycle do not establish a live mount or writable mount. The `/mnt/sdcard/...` string is static firmware evidence only, not a confirmed mount (findings §Native graphics and lifecycle). |
| Writable user data | No confirmed mapping | **Unknown.** Must be established read-only by Q12, with mount options and ownership/permissions recorded before selecting a writable location. |

Do not infer that the SD rootfs is live. Q12 must confirm the mount namespace,
actual ROM locations, mount options, capacity/removal behavior, and a safe
user-data target before any device mapping is implemented. No physical writes
are authorized by this contract.

## 2. Relative paths and containment

A relative path is non-empty, valid UTF-8, at most 1023 encoded bytes, and
contains only `/` separators. Reject NUL, absolute paths, backslashes, colons,
empty components, `.` components, `..` components, and a trailing slash.
Do not normalize unsafe input into a safe path. Names are case-preserving; no
Unicode normalization or case folding is performed. These rules match the
catalog path vocabulary in [PFC1](PFC1.md), with an explicit length limit for
bounded SDK buffers.

Resolve only beneath the configured root. The root must be a non-empty path
naming an existing directory; it is canonicalized (`realpath`), so a symlinked
root is followed once and `/` joins as `/name`. An empty root is invalid and is
never interpreted as the working directory. For each existing component of the
relative path, the C and Python helpers require:

- no symlink anywhere, including the final entry (dangling links too);
- every intermediate component is a directory;
- the final component, if it exists, is a regular file or a directory.

The walk stops at the first missing component; missing descendants are allowed.
Path traversal and symlink escape are errors. A join failure is not permission
to retry against a broader root. The portable join helper's lstat-then-use
check is not a defense against a concurrently malicious filesystem actor;
callers must use private application data roots, and a future adversarial
multi-process threat model requires directory-descriptor/openat-style access.
Never pass catalog or storage paths through a shell.

## 3. Stable game identity

The stable key is the literal UTF-8 string:

```
game:v1:<rom-root-id>:<PFC1-system-id>:<relative-ROM-path>
```

`<rom-root-id>` is the configured identifier of the ROM root the path is
relative to: 1 to 32 bytes matching `[a-z0-9][a-z0-9._-]*` (lowercase ASCII,
never a colon). It names the root, not its mount point: relocating a root by
configuration keeps its ID and its games' IDs, while changing the ID is a
rename of every game in it. The default single root uses `main`. Including it
keeps the same relative path under two roots (`main/FC/x.nes`, `sd2/FC/x.nes`)
two different games.

`<PFC1-system-id>` is the frozen decimal ID from PFC1; the valid range is
derived from the catalog definitions (`PF_CATALOG_SYSTEM_COUNT`,
`pocketforge.catalog.SYSTEM_IDS`), never duplicated. The path is the validated
relative path, stored exactly as spelled. `v1` identifies this identity rule,
not a file format. Neither field may contain a colon, so the first four colons
delimit the ID unambiguously. The C SDK and Python host tooling must produce
byte-identical values; shared vectors live in
`tests/fixtures/storage/identity.tsv`.

This selects path identity rather than content hashing: renaming or moving a
ROM changes its ID and needs an explicit consumer migration; identical bytes
at two paths remain distinct games; no ROM reads or cryptographic-library
dependency are needed. System IDs prevent the same path under different
systems from colliding. Titles and metadata never participate. Paths are neither
case-folded nor Unicode-normalized. On a case-insensitive or
normalization-insensitive filesystem, `Case.nes` and `case.nes`, or NFC and NFD
spellings of `é.nes`, can name the same file but are different IDs; the
identity is stable only while the catalog reports the same spelling. A
consumer must therefore take paths from the catalog, never from user input or
a second directory listing.
A future content-derived identity requires a new version and a migration, not
silent reinterpretation of `game:v1`.

Migration rule: when a catalog refresh detects a path rename/move, preserve the
old record as unmatched and do not transfer favorites, history, or saves based
on title similarity. A future explicit, user-visible migration may map the old
ID to the new ID only with authoritative evidence. Duplicate-content detection
may be advisory but must not merge identities automatically.

## 4. Atomic persistence and recovery

The portable C SDK and Python mirror provide atomic replacement of
`root/relative` under a caller-authorized writable root. Both take the root
and the relative path and run the containment join of section 2 first, so a
symlinked parent, a symlink, FIFO, or directory as target, and a missing parent
are refused before any write. The new file has mode `0600`.

1. Create a unique hidden temporary file named `.pf-tmp-XXXXXX` in the
   target's existing parent directory. The name does not embed the target, so
   every basename valid under `NAME_MAX` can be persisted.
2. Write the complete new byte sequence; flush userspace buffers and `fsync`
   the temporary file.
3. Rename the temporary file over the target (same-directory rename), then
   `fsync` the containing directory.
4. Return success only after the directory sync. On an error after rename, the
   caller must reread and validate the target; the rename may already have
   committed even though durability could not be confirmed.

The test-only fault points stop after writing the temporary file (before its
`fsync`) or immediately before rename. Tests replace the syscalls through a
private seam (`sdk/src/storage_hooks.h`; `unittest.mock` in Python) to assert
the order write, file `fsync`, rename, directory `fsync`, and to inject
failures at each stage: before the rename the old target is intact and the
temporary file is removed; after it the new content is visible and the error
reports lost durability only. A crash may leave a hidden `.pf-tmp-*` file. Readers open only
the exact committed target and validate its complete schema/checksum; they
never discover state by globbing temporary files. Incomplete/corrupt target
content is rejected, never partially applied. Startup cleanup of abandoned
temps is not implemented in Q07; a future cleaner may remove only recognized
temporary names after excluding active writers.

The primitive does not create backups. A structured store that needs rollback
must keep its prior complete generation separately until the new generation
is fully written, schema-validated, and atomically committed; readers select
the highest generation that passes full validation and fall back only to a
retained valid generation. Never overwrite the sole valid generation before
its replacement commits. Q07 provides bytes-level atomic replacement, not a
multi-file transaction or a generation manager.

Both Python writers accept bytes, bytearray and memoryview inputs that can be viewed as a
contiguous sequence of bytes. They return `invalid` for strided buffers before creating a
temporary file. Each writer sets mode `0600` on its open temporary file before writing,
so a restrictive umask cannot remove owner access from a published file. A failure to set the
mode follows the pre-rename error policy.

The Python `atomic_write_at(parent_fd, name, data, protected)` entry point accepts a borrowed
integer directory descriptor suitable for `fsync`, one safe basename, bytes-like data and a set
of protected (device, inode) pairs. It checks the destination type and identity before creating
a temporary file and again before replacement. The optional keyword `require_single_link=True`
also rejects an existing destination with more than one hard link at both checks (`invalid`).
Use it when the set of protected input identities may be incomplete.
A descriptor for a regular file returns
`invalid`. OS failures use section 5's errno mapping, including an invalidated descriptor
(`EBADF` → `io`). After exclusive creation succeeds, cleanup on failure is best effort.
If unlink also fails, the primary error is reported and the temporary file may remain.
Directory-relative replacement pins the parent object. Another process can move the pinned parent
after the caller validates its ancestry, including into a protected tree. A hard link inserted
after the final check can be replaced, removing that name while preserving the input inode's
bytes. Callers must coordinate directory moves and destination-name changes from validation
through replacement when these guarantees depend on tree location or link identity.
See the [app registry contract](APP_REGISTRY.md) for directory traversal and listing semantics.

## 5. Missing, read-only, and ownership behavior

Both implementations report the same five outcomes (`PF_STORAGE_*` in C,
`StorageError.status` in Python) with one errno policy for every stage:

| Status | Meaning |
|---|---|
| `ok` | Written and durable (or joined). |
| `invalid` | Unsafe argument, invalid root/ROM root ID, symlink, or wrong entry type. |
| `io` | Missing or non-directory root, missing parent, `ENOSPC`, `EIO`, `EXDEV`, `ENAMETOOLONG`, `ELOOP`, any other errno. |
| `read_only` | Parent directory without write bits (checked first, so running as root does not change the answer), or `EROFS`, `EACCES`, `EPERM` at any stage. |
| `interrupted` | A test fault point was reached. |

A missing root or unmounted SD is an explicit unavailable-storage condition:
read operations report unavailable; writes fail without creating the root or
redirecting elsewhere. ROM discovery may report no available roots but must
not mutate them. On read-only media, permit reads and report writes as
read-only/unavailable; do not silently queue writes for later or write into
staging, cache, packages, firmware, or a different app's directory. Existing
user saves and unowned app data must remain byte-identical.

The atomic primitive enforces containment beneath the root it is given but
cannot infer product ownership. Its caller is responsible for choosing that
root from a writable logical root and an app-ownership grant. ROM roots and other protected inputs must never be passed
as writable targets. `safe_join` is a containment check, not an authorization
check.

## 6. Schema and migration policy

Every durable structured store must carry an explicit positive integer
`schema_version`; generation-aware stores also carry a monotonic generation.
A reader must reject malformed data and unknown future schema versions without
rewriting them. Migrations are explicit, sequential, deterministic, and
idempotent. Write and validate the new version separately, commit atomically,
then retain the prior valid version until success is confirmed. Never silently
reinterpret bytes or discard unknown fields. Catalog files continue to follow
PFC1's independent magic/version compatibility rules.

Q07 does not define the serialization formats for settings, app data,
favorites/history, logs, or save states; it does not perform migrations.

## 7. Implementation boundary

`sdk/include/pf_storage.h` with `sdk/src/storage_id.c` (pure C11 ID derivation
and path validation, linked by the portable launcher) and `sdk/src/storage.c` (POSIX
file primitives, linked by apps) are the on-device primitives; they do not depend
on SDL or host libraries. The
stdlib-only `src/pocketforge/storage.py` mirror serves host tooling;
`tests/test_storage_parity.py` loads the C code through `ctypes` and compares
both on the shared vectors, about a thousand seeded random paths over a tree
with every entry type, root edge cases, game IDs, and atomic writes. `make
check`, `make test-sanitize`, and `make test-sdk-mipsel` exercise the C code on
the host, under sanitizers, and in QEMU respectively; QEMU is not physical
device evidence.

## 8. Explicitly not decided

- HC1600 live mount points, which mount is writable, root selection, and the
  final device-specific `PF_ROOT` mapping (Q12).
- Whether one configured ROM root or several should be the default on device.
- Structured encodings, size/retention limits, and generation/backup formats
  for each store.
- App ID grammar and package ownership details (Q06 / later app lifecycle work).
- Save-state naming, ownership grants, backup/restore UX, and migration between
  existing emulator save layouts (G08).
- Stale temporary-file cleanup, concurrent-writer locking, and stronger
  descriptor-based race resistance.
- Case-insensitive filesystem policy beyond preserving exact path spelling.
- Any physical-device durability, media-removal, or power-loss behavior.
