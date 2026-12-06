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
| ROM roots | `roms/<root-name>/` (one or more explicitly configured roots) | Read-only inputs. Never create, rename, delete, or write ROM files. Catalog paths are relative to the selected ROM root, as in PFC1. |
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

Resolve only beneath the configured root. The C and Python helpers reject an
existing symlink in any requested path component, including the final entry;
path traversal and symlink escape are errors. A join failure is not permission
to retry against a broader root. The portable join helper's lstat-then-use
check is not a defense against a concurrently malicious filesystem actor;
callers must use private application data roots, and a future adversarial
multi-process threat model requires directory-descriptor/openat-style access.
Never pass catalog or storage paths through a shell.

## 3. Stable game identity

The stable key is the literal UTF-8 string:

```
game:v1:<PFC1-system-id>:<canonical-relative-ROM-path>
```

`<PFC1-system-id>` is the existing frozen decimal ID from PFC1 (0 through 13).
The path is the validated, case-preserving, slash-separated path relative to
its selected ROM root. `v1` identifies this identity rule, not a file format.
The C SDK and Python host tooling must produce byte-identical values; shared
vectors live in `tests/fixtures/storage/identity.tsv`.

This selects path identity rather than content hashing: renaming or moving a
ROM changes its ID and needs an explicit consumer migration; identical bytes
at two paths remain distinct games; no ROM reads or cryptographic-library
dependency are needed. System IDs prevent the same path under different
systems from colliding. Titles and metadata never participate. Paths are not
case-folded, so case-only renames are different identities on every platform.
A future content-derived identity requires a new version and a migration, not
silent reinterpretation of `game:v1`.

Migration rule: when a catalog refresh detects a path rename/move, preserve the
old record as unmatched and do not transfer favorites, history, or saves based
on title similarity. A future explicit, user-visible migration may map the old
ID to the new ID only with authoritative evidence. Duplicate-content detection
may be advisory but must not merge identities automatically.

## 4. Atomic persistence and recovery

The portable C SDK and Python mirror provide atomic replacement for a file
under a caller-authorized writable root:

1. Create a unique hidden temporary file in the target's existing parent
   directory, with restrictive permissions.
2. Write the complete new byte sequence; flush userspace buffers and `fsync`
   the temporary file.
3. Rename the temporary file over the target (same-directory rename), then
   `fsync` the containing directory.
4. Return success only after the directory sync. On an error after rename, the
   caller must reread and validate the target; the rename may already have
   committed even though durability could not be confirmed.

The test-only fault points stop after writing the temporary file or immediately
before rename. A crash may leave a hidden `.pf-tmp-*` file. Readers open only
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

## 5. Missing, read-only, and ownership behavior

A missing root or unmounted SD is an explicit unavailable-storage condition:
read operations report unavailable; writes fail without creating the root or
redirecting elsewhere. ROM discovery may report no available roots but must
not mutate them. On read-only media, permit reads and report writes as
read-only/unavailable; do not silently queue writes for later or write into
staging, cache, packages, firmware, or a different app's directory. Existing
user saves and unowned app data must remain byte-identical.

The atomic primitive accepts a target path and cannot infer product ownership.
Its caller is responsible for constructing it from a writable root and an
app-ownership grant. ROM roots and other protected inputs must never be passed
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

`sdk/include/pf_storage.h` and `sdk/src/storage.c` are the on-device portable
POSIX C11 primitives; they do not depend on SDL or host libraries. The
stdlib-only `src/pocketforge/storage.py` mirror serves host tooling. `make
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
