# Gaming Runtime — Q30 contract

Q31b sidecar parsing and PFEM cross-checks are specified in [EMULATOR_META.md](EMULATOR_META.md).

Status: Q30 review draft. **Host-tested and QEMU-tested only.** Nothing here has
run on an HC1600 or R36S. Physical emulator launch, return and save regression
remain Q14 and are not claimed.

Q30 adds three layers on top of the existing gaming stack. It does not replace
any of them:

| Existing contract | Q30 relies on it for |
|---|---|
| [EMULATOR.md](EMULATOR.md) (Q20) | Launch vectors: exe, optional core, args, no shell |
| [PLAY.md](PLAY.md) (Q24) | Details Play request, `play_id`, outcomes, history |
| [RUNTIME.md](RUNTIME.md) (Q10) | One foreground owner, leases, restoration, results |
| [PROCESS.md](PROCESS.md) (Q21) | fork/execve, TERM/KILL, `LANG=C`, 1023-byte strings |
| [STORAGE.md](STORAGE.md) (Q07) | Game ID, relative path rules, symlink-free joins |
| [GAMING_STATE.md](GAMING_STATE.md) | History keyed on the same Q07 game ID |

| Q30 part | Header | Source | I/O |
|---|---|---|---|
| Q30a emulator registry | `pf_gaming_registry.h` | `gaming_registry.c` | none (caller probe) |
| Q30b save directories | `pf_save.h` | `save_path.c`, `save_posix.c` | path: none; POSIX: host |
| Q30c game session | `pf_game_session.h` | `game_session.c` | none (injected `pf_game_host`) |
| host backend | `pf_game_posix.h` | `game_posix.c` | host only |

`make test-gaming-runtime-portable` fails if `gaming_registry.o`,
`save_path.o` or `game_session.o` imports any file call from the launcher
`FILE_SYMBOLS` list or any process call (`fork`, `execve`, `posix_spawn`,
`system`, `popen`, `access`, `chdir`, ...). Device builds supply their own
`pf_game_host`; they never inherit the POSIX backend by accident.

This API is pre-1.0. Enum values are explicit and asserted in
`tests/sdk_headers_test.c`; they are never reused. Struct layouts carry no ABI
promise.

## Q30a — Emulator registry

A registry holds at most `PF_EMU_MAX_EMULATORS` (32) records. Each record is
a PFEM row plus metadata that the PFEM v1 file cannot express:

| Field | Rule |
|---|---|
| `id` | 1–32 bytes, `[a-z0-9][a-z0-9._-]*`, unique (`DUPLICATE`) |
| `map` | parsed PFEM map that outlives the registry |
| `system` | `< PF_CATALOG_SYSTEM_COUNT`; a system without a PFEM row is `NO_ADAPTER` |
| `abi` | `UNKNOWN`, `HOST`, `MIPSEL_O32_HF` |
| `source` | `CONFIGURED` (PocketForge emulator root) or `STOCK` (stock firmware binary or core) |
| `stock_load_verified` | nonzero only after an independent-process load test; stored 0/1 |
| `resources` | nonzero subset of `PF_RUNTIME_RES_ALL` (display, input, audio) |
| `priority` | 0–255, lower preferred; PFEM import uses 128 |
| `extensions` | 0–8 entries, 1–15 bytes `[a-z0-9]+`, unique; zero entries accept every ROM |

`pf_emu_registry_add_pfem()` imports one record per PFEM row, using the system
key as ID (`nes`, `snes`, ...). It is all-or-nothing: a duplicate or a full
registry adds no record.

### Discovery

`pf_emu_registry_discover(registry, emulator_root, probe)` takes an absolute
root (≤ 1023 bytes, Q07 relative-path rules after the leading `/`) and a
caller probe. Argument errors change nothing. Otherwise every record is
re-evaluated; the first failing check wins and no probe runs for a record that
fails a static check:

| Order | Check | State |
|---|---|---|
| 1 | record ABI is `UNKNOWN` | `ABI_UNKNOWN` |
| 2 | record ABI differs from the registry host ABI | `ABI_MISMATCH` |
| 3 | `STOCK` source without `stock_load_verified` | `UNVERIFIED_STOCK` |
| 4 | declared resources not all available on the host | `RESOURCES_UNAVAILABLE` |
| 5a | executable probe: missing | `MISSING_EXECUTABLE` |
| 5b | executable probe: not a regular file | `EXECUTABLE_NOT_REGULAR` |
| 5c | executable probe: not executable | `EXECUTABLE_NOT_PERMITTED` |
| 5d | executable probe: error or unknown result | `PROBE_ERROR` |
| 6a | core probe (rows with a core only): missing | `MISSING_CORE` |
| 6b | core probe: not a regular file | `CORE_NOT_REGULAR` |
| 6c | core probe: any other result | `PROBE_ERROR` |
| — | all passed | `AVAILABLE` |

Check 3 is the guard for this rule: a stock frontend's emulator or core is
**never** assumed loadable by an independent PocketForge process. No stock
record is verified today, so every stock record is `UNVERIFIED_STOCK`.

Probe callbacks cannot reenter the registry: add, discover and select return
`REENTRANT` while discovery runs. The host probe (`pf_game_posix_probe`) joins
through `pf_storage_join`, so a symlink hop or an unusable path is
`NOT_REGULAR`, a missing root or file is `MISSING`, and executables also need
`X_OK`.

### Selection

`pf_emu_select(registry, system, relative, emulator_id, &selection)`:

1. Validates the system and the Q07 relative ROM path (`INVALID`).
2. With an explicit `emulator_id`: `NOT_FOUND`, `WRONG_SYSTEM`,
   `UNSUPPORTED_FORMAT`, `UNAVAILABLE` (with `blocker`), or `OK`. It never
   falls back to another emulator.
3. Otherwise: no record for the system → `NO_EMULATOR`; none accepts the
   ROM extension → `UNSUPPORTED_FORMAT`; none of the format matches is
   `AVAILABLE` → `NONE_AVAILABLE` with the preferred blocked record as
   `blocker`; else the `AVAILABLE` match with the lowest priority, then the
   bytewise-smallest ID. The result does not depend on insertion order.

The extension is the bytes after the last `.` of the last path component,
compared ASCII case-blind. Hidden names (`.nes`) and trailing dots have no
extension.

## Q30b — Save directories

### Path derivation (portable)

`pf_save_path(save_root, root_id, system, relative, ...)` produces:

```text
<save_root>/<rom root ID>/<system key>/<dir>/.../<leaf>%save
```

Every component of the ROM path is encoded independently. Bytes `a-z`, `0-9`,
`_`, `-` and dots that are neither first nor last stay raw; every other byte,
including uppercase letters, becomes `%XX` (uppercase hex). The ROM file's
component gets the `%save` suffix. Consequences:

- Distinct ROM paths map to distinct directories on case-insensitive or
  normalizing filesystems (`A` is `%41`, `a` stays `a`).
- `%` is always encoded, so no ROM name can impersonate the suffix.
- Directory and file names never begin or end with `.`.

| Bound | Value | Status past bound |
|---|---|---|
| save root | absolute, ≤ 1023 bytes (`PF_SAVE_MAX_ROOT`) | `INVALID` |
| encoded component | ≤ 255 bytes (`PF_SAVE_MAX_COMPONENT`) | `LIMIT` |
| whole path + NUL | ≤ 4096 bytes (`PF_SAVE_PATH_CAPACITY`) or the caller's buffer | `LIMIT` |
| `PF_SAVE_DIR=` + path | ≤ 1023 bytes (Q21 string bound) | `PLAN` / `PF_EMULATOR_LIMIT` |

On every error the output is `""` and the offset is 0.

### POSIX backend (host)

`pf_save_prepare(root, relative, &created)`:

- The caller's complete relative suffix is checked before filesystem access: no empty, `.` or
  `..` component; every encoded component is 1–255 bytes; no component is truncated. Length
  violations return `LIMIT`, while grammar violations return `INVALID` from both APIs.
- The root must already be a directory; missing or non-directory roots return `ROOT_MISSING`.
  The root is canonicalized once with `realpath`, so an explicitly configured symlinked root is
  accepted and resolved. No symlink is allowed below that canonical root: each component is
  opened with `O_DIRECTORY | O_NOFOLLOW` relative to the previous descriptor. A symlink or
  non-directory below the root is `UNSAFE`.
- The canonical root and complete suffix together must fit `PF_SAVE_PATH_CAPACITY`; the backend
  accepts the longest suffix that `pf_save_path` can produce without imposing Q07's raw-ROM
  1023-byte limit on its encoded output.
- Creates missing components with mode `0700` and counts them in `created`, including partial
  progress on error.
- `EROFS`, `EACCES`, `EPERM` → `READ_ONLY`; other errors → `IO`.

`pf_save_assess(root, relative, &presence, &inventory)` never creates
anything. It reports `ABSENT`, `EMPTY` or `PRESENT` and counts files, bytes,
directories and other entries (symlinks, FIFOs, devices) without following
links or opening files. It stops after `PF_SAVE_MAX_ENTRIES` (4096) entries or
below `PF_SAVE_MAX_DEPTH` (8) levels and sets `truncated`.

**No Q30 code deletes, renames, truncates or writes a save file.** The only
filesystem mutation in the save layer is `mkdirat` of a missing directory below
an existing root.

## Q30c — Game session

### Request

| Field | Rule |
|---|---|
| `game_id` | equals `pf_storage_game_id(rom_root_id, system, relative)`, else `ID_MISMATCH` |
| `rom_root_id` | Q07 root ID; NULL means `main` |
| `system` | PFC1 system ID |
| `rom_root`, `relative` | absolute root ≤ 1023 bytes; Q07 relative path |
| `emulator_id` | NULL for automatic selection |
| `save_mode` | `REQUIRED` (absolute, existing `save_root`) or `NONE` (no `PF_SAVE_DIR`) |
| `timeout_ms` | 0 means 6 hours, the Q24 desktop deadline |

Requiring the Q07 ID means saves and history are keyed on the identity the
launcher already uses. A caller cannot create a second namespace for the same
game.

### Lifecycle

```text
IDLE/FINISHED --prepare--> READY --start--> RUNNING --step*--> FINISHED
                  |                   |                 \--cancel--/
                  +--error--> FINISHED +--cancel--> FINISHED
```

`pf_game_prepare()` performs launch eligibility checks in this order; the
first failure finishes the session without starting anything:

| Order | Check | Status | Report field |
|---|---|---|---|
| 1 | host callbacks, registry, clock, request fields | `INVALID_REQUEST` | — |
| 2 | Q07 ID equality | `ID_MISMATCH` | — |
| 3 | emulator selection | `NO_EMULATOR`¹ | `selection`, `emulator_id`, `emulator_state` |
| 4 | PFEM expansion against the discovered emulator root | `PLAN` | `plan` |
| 5 | Q21 launch vector strings, argc/cwd and `PF_SAVE_DIR` length | `PLAN` | `plan` |
| 6 | ROM probe through the host | `ROM_MISSING` | `rom` |
| 7 | save path, assessment, preparation | `SAVE` | `save`, `save_before`, `inventory_before`² |

¹ `INVALID_REQUEST` for a malformed `emulator_id`.
² Also `save_directories_created`.

Checks 1–5 touch nothing. Check 6 only probes. Check 7 assesses before it
creates, so `save_before` describes the state the player left. Check 5 applies
Q21's string bound (`PF_PROCESS_STRING_MAX`) to every argv string, `cwd`, and
`PF_SAVE_DIR=...`, and enforces the process-vector argc limit. A failure reports
`PF_GAME_PLAN` / `PF_EMULATOR_LIMIT` before the ROM callback or save callbacks.

The launch vector is the PFEM plan: `argv[0]` is the absolute executable,
`cwd` is the emulator root, and the environment is exactly `LANG=C` plus
`PF_SAVE_DIR=<absolute save directory>` when saves are enabled. No string is
passed to a shell. Catalog metadata never reaches argv except the validated
ROM path through `{rom}`.

`pf_game_start()` lets the host bind the Q10 coordinator to an adapter
(`pf_process_runtime_init` on the host), then launches with the **selected
record's** resource declaration. `pf_game_step()` polls; `pf_game_cancel()`
cancels synchronously. The session finishes only when the coordinator is
`IDLE` with the launcher restored. Then, if saves are enabled, it reassesses
the save directory.

| Coordinator outcome | Game status |
|---|---|
| launch rejected (`ARGUMENT`, `BUSY`) | `LAUNCH` |
| `FAILED` before the adapter started (prepare, lease or start failure) | `LAUNCH` |
| `EXITED` with `OK` | `EXITED` |
| `FAILED` after start (nonzero exit, adapter failure) | `FAILED` |
| `CRASHED` | `CRASHED` |
| `TIMEOUT` | `TIMEOUT` |
| `CANCELLED` | `CANCELLED` |
| `RELEASE_FAILED` (clean exit, failed release or cleanup) | `RELEASE_FAILED` |

`save_shrunk` is set when the run left fewer files or bytes than before, or
when the post-run assessment failed. PocketForge surfaces it and does not
repair or roll back. Restoring a backup is G08 work.

Host callbacks and coordinator adapter callbacks cannot reenter the session;
every entry point returns `REENTRANT` from inside them. `prepare()` is `BUSY`
while `READY` or `RUNNING`. A finished session can be prepared again, which
is how repeated launches work.

## Desktop integration (Q24 path)

`pf_desktop_play()` now runs Details Play through the session: it imports the
loaded PFEM map into a registry with `HOST` ABI and all resources, discovers
under `--emulator-root`, and passes `--save-root` when given. For requests
that pass registry discovery but fail before launch, Q24 reports
`status=ARGUMENT result=NONE`. Discovery now also rejects unavailable executables
or cores before launch as `ARGUMENT/NONE`, instead of the Q24 adapter-time
`ADAPTER/FAILED`; this is the intentional trace change pinned below. With
`--save-root` the trace adds:

```text
action=play-saves game=<game status> emulator=<id|-> before=<presence|save status>
  after=<presence|save status|NONE> files=<n> shrunk=<0|1>
```

`--save-root` requires the `--emulators`/`--emulator-root`/`--rom-root` trio.
Without it the environment remains exactly `LANG=C`, which existing PFEM
emulators and the Q21 fixture rely on. An executable or core rejected during
registry discovery is rejected before launch as `status=ARGUMENT result=NONE`
instead of the Q24 adapter-time `status=ADAPTER result=FAILED`. A game that
starts and then fails still records `FAILED`; a discovery rejection leaves the
existing gaming-history row unchanged, and the Details frame hashes are
unchanged. The desktop trace pins this behavior for both a 0644 executable and
a missing executable.

Q31: while Details is open and no launch is pending, the desktop rediscovers the same
registry after every input and attaches it to the launcher. Details Play then names why a
game cannot start (`EMULATOR NOT INSTALLED`, `CORE NOT INSTALLED`, `FORMAT NOT SUPPORTED`,
...) instead of failing at launch. The reason table is in [PLAY.md](PLAY.md#registry-reasons-q31).
With every emulator available the frames and trace lines are those of Q24. This supersedes
the Q30 discovery rejection above on the desktop: a 0644 or missing executable now disables
Details Play (`EMULATOR NOT EXECUTABLE`, `EMULATOR NOT INSTALLED`), A launches nothing, no
`action=play` line is traced and the gaming history is unchanged. `ARGUMENT/NONE` remains the
session result for callers that start a launch without the Details registry.

## Native standalone integration path

The standalone runtime (PF-STANDALONE-001, PR #111) owns framebuffer, input,
boot and HC1600 integration. Q30 does not touch those files. The intended join
is additive:

1. The device build links `gaming_registry.c`, `save_path.c` and
   `game_session.c` unchanged.
2. The device supplies a `pf_game_host`: a ROM probe and save backend for its
   filesystem, plus `bind_runtime` that initializes the Q10 coordinator with a
   device adapter. The adapter releases and restores framebuffer and evdev
   input through the standalone runtime's own lease hooks.
3. Stock emulators enter the registry as `MIPSEL_O32_HF` + `STOCK`. They stay
   `UNVERIFIED_STOCK` until an independent-process load test on hardware or
   QEMU-with-stock-libraries is recorded and the record is built with
   `stock_load_verified`.
4. The save root on the device is a decision for that integration and is
   unconfirmed. STORAGE.md's HC1600 mapping is still *Unconfirmed*. Before
   any stock save is touched, a read-only inventory with `pf_save_assess`
   records the existing layout.

No step above requires changing a Q30 header.

## Validation

| Target | Scope | Verified on |
|---|---|---|
| `test-gaming-runtime` | portable suite, POSIX saves, real-child lifecycle | host |
| `test-gaming-runtime-san` | the same under ASan/UBSan | host |
| `test-gaming-runtime-portable` | no file/process imports in portable units | host |
| `test-gaming-runtime-frames[-mipsel]` | no frame above 4096 bytes at `-O0/-O2/-Os` | host, cross |
| `test-gaming-runtime-mipsel` | portable suite and POSIX saves, `qemu-mipsel -cpu 74Kf` | QEMU |
| `test-desktop-play-trace` | SDL dummy Details Play with `--save-root` | host |
| `test-play` | Q24 Play regression through the session (1,090 checks, host process cases) | host |
| `test-play-mipsel` | Portable Q24: 646 checks, no host process cases | QEMU |

The real-child lifecycle uses `tests/tools/fake_game_emulator.c`. The desktop trace runs the
save slice twice plus one refused save root.

Process launches are host-only. Under qemu-user, `execve` of a target binary
is not translated without binfmt, so the QEMU host test runs with
`--save-only`, the same limit Q21 documents.
