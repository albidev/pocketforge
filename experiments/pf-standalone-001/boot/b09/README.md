# B09 R1 — Stock boot snapshot without UART

This diagnostic runs **inside** the stock FC frontend through the existing
content-mode Libretro ABI. The aim is to observe the running Linux environment
on the lab R36S-V3.0 without serial access. It cannot run an independent ELF,
identify the bootloader, grant display ownership or establish AVP boundaries.

## Offline checks

From the repository root run `make -C experiments/pf-standalone-001/boot/b09 test`.
The parser, mock lifecycle and frame test use synthetic fixtures. The macOS
test mocks attachment and verifies read-only mode, failure cleanup and symlink
rejection. The native launcher CI also invokes `test-qemu` in the pinned
toolchain, which executes the fixture as MIPS code, builds the separate stock
core, inspects the ELF and prints its SHA-256. No hardware runs in CI.

On a Mac with Docker, Homebrew LLVM, Python 3 and the existing regular file
`~/Projects/r36s-lab/decoded.img`, use a fresh checkout of the reviewed commit.
Leave removable cards disconnected. Run from the checkout root:

    bash experiments/pf-standalone-001/boot/b09/offline.sh

This creates a host build directory, builds the pinned toolchain image, then
runs the cross-checks with the checkout read-only except the new output directory.
Only the host mounts the **local decoded image** read-only. The preflight checks
the historical config and registry hashes, checks for name collisions, prints
hashes and reuses the R1 ABI audit against stock libc. It never invokes the R1
deployment routine. It does not authenticate the entire decoded image. Stop if
any check fails, including detach. Share only the hashes and pass/fail results.
Match the core digest with the Native Launcher CI log before considering a trial.

## Interpreting a future photograph

A successful load samples a fixed list once. Each read is limited to 32 calls
and at most 8192 bytes plus an EOF check. Values are reduced to fixed categories
or bounded numbers. No raw boot arguments, mount records, logs or files are saved
by the core. The stock OS can still update its own files.

| Field | Meaning and limit |
| --- | --- |
| LINUX MEMTOTAL | First MemTotal in /proc/meminfo in KiB. Linux-managed memory only. |
| DT LENGTH HEX | Big-endian size in the single zero-based memory or memory@0 reg pair with 1+1 cells. Compare 0AF91E50 and 02F91E50. A match does not establish physical RAM or identify the loaded file. |
| CMD ROOT / CMD INIT | Exact root=/dev/ram0 and init=/linuxrc tokens from /proc/cmdline. Arguments are not proof of the effective root or executable. |
| PID 1 NAME | Allowlisted /proc/1/comm name, not a path or proof of ownership. |
| ROOT FS | Filesystem type for the exact / entry of /proc/self/mounts. |
| SD NOEXEC | Exact noexec option at /mnt/sdcard in that namespace. NOT LISTED gives no execution permission or startup guarantee. |

UNKNOWN includes unavailable, unsupported or incomplete sources. MULTIPLE means
ambiguous records. Never choose a firmware or infer a safe RAM region from this screen.

## Separate physical gate

The physical trial requires separate explicit authorization on the Mac. The factory
SanDisk does not have the Connected card's prepared FC entry. Do not run its
core replacement script. Before any trial, require a freshly identified
experimental target, current file fingerprints and backups, an exact dry-run
diff and tested rollback of the FC entry, per-content mapping, synthetic fixture
and diagnostic. Obtain explicit owner approval for that target and diff.
Preserve global config, integrity metadata, stock cores, games, saves, original
media, retained Bliksem and NOR. No UART, shell, boot override or power control.

If separately approved and staged, capture one readable frame, use the normal
stock menu to quit, verify stock gaming and restore the pre-trial state.
Stop on unexpected behavior. Do not repeat forced boots or swap powered media.

## Card plan

The maintainer reported B09 R1 offline ABI PASS (15 stock imports and 25 exports)
and a SHA-256 match to the Native Launcher #152 core at 8898873. The ejected
device in that check was the local decoded image. This check preceded the physical trial.

Use the same lab checkout with its verified build. Recheck the sole external
physical disk first. From this directory, as your normal macOS user, run
`python3 -B card_plan.py diskN` with the freshly confirmed identifier.
The only privileged I/O is bounded dd input from the USB reader. No output
device, mount, partition edit, automatic application or physical restore.
Do not swap media or initialize an unrecognized disk.

The inspector expects the lab SanDisk size, 512-byte blocks, and the same
factory sector zero and FAT boot sector as original.img. It decodes the MBR
in memory only, checks FAT chains used for the selected files, compares stock
config, DTB, libc, CSV and per-game XML to the original, rejects existing
destinations and pins the B09, synthetic NES and extended XML digests.
The maintainer's 2026-12-17 run at 799e1de matched the factory FC CSV against
original.img but could not reproduce the historical R1 output digest. Pin the
observed input SHA-256 (04ee303729cc3b3b7fdf79820077b08c20250a0be9436e189a4c947698def365).
Append exactly one PocketForge row using the last observed line ending and
preserving the entire input prefix and final newline convention. Recheck the
staged copies and record both digests. The new CSV needs physical review.
It uses only local historical lab assets. Stop on any discrepancy.

The private b09-plan.* directory in lab staging contains the original two
files, four proposed files and plan.json. Keep it off GitHub. The check
simulates replacing and restoring files in a temporary Mac directory only.
It does not check all sectors, prove FAT write or power-loss safety, or
create a full disk backup. A physical trial still needs a reviewed write
method, fresh target and before-hash verification, recovery plan and explicit
approval. Share the console output only.

## Volume rehearsal (Mac, no physical writes)

On 2026-12-17 the maintainer reported the four-file plan and local file
rollback PASS. The verified FC output was
`0f46ac81c201f73b85fdccac29a9fe3d9ffc52cda9ce4b229780463d95c88bc0`.
CI #1026 and Native Launcher #155 passed at 9113a5a. The file plan did not write the card.

With Homebrew mtools, an APFS staging directory and at least 17 GB free, run
`python3 -B volume.py diskN b09-plan.XXXXXXXX` here as a normal macOS user.
Use the same plan name and freshly confirmed whole-disk ID. Re-run the file
plan on any identity change. Do not initialize, mount or swap the card.

The command validates the four input files and two backups, rechecks the
current card against original.img and reads just the FAT32 partition (start
2048, 30533632 sectors) into a private before.fat. It never outputs to a
device. An APFS clone receives the four changes using mcopy. The check compares
both volumes, limits the changed sectors to the selected file and directory
extents, their FAT links and FSInfo counters, and checks unrelated directory
entries and protected files. It saves the local delta, restores the clone and
requires its full SHA-256 to equal the backup. Only the clone is then removed.

Keep the private volume.* directory with before.fat, candidate.bin and
volume.json outside Git. Share only the summary. This is a partition backup,
not a device image. Never flash those files directly. The trial digest may
vary with mtools timestamps. The rehearsal never applies the patch. See the separate physical procedure below.

## Guarded SanDisk trial

The maintainer reported the B09 FAT32 rehearsal and exact local restore PASS
at d8b8584 (CI #1027 and Native Launcher #156). Full hashes and range counts
are local. The rehearsal covered local recovery only.

Use this only for the already inspected SanDisk. Disconnect other storage,
keep the console off, and decline macOS initialization. Never give these tools
the original SD, a Bliksem card, NOR or a generic flash image. Do not mount,
swap or unplug media during the procedure. Keep the Mac powered and awake.
Use an interactive Terminal in this directory as the normal lab user.
Run `diskutil list external physical` again. Substitute the current whole-disk
ID and the exact private plan name. The volume report is selected only when
there is exactly one completed rehearsal.

- `python3 -B deploy.py diskN b09-plan.XXXXXXXX` checks the local plan, backup,
  approved FAT sectors, four candidate files and both volume hashes. No card I/O.
- `python3 -B deploy.py diskN b09-plan.XXXXXXXX --apply` requires the original
  plan ID, verified external disk and a full live partition hash match.
  A short isolated system Python command uses sudo to open one raw descriptor,
  drops privileges and starts the verifier as the caller. Never run the full
  script as root. The password authorizes device access. Writing requires
  a separate exact `APPLY B09 diskN` confirmation after inspection.
- Keep the backup, candidate, JSON and operation journal private. Only the
  rehearsed sectors are written. Sector zero, partition boot sector and space
  outside the FAT partition are excluded. The tool checks all changed sectors
  and selected files again before eject. This is not a power-loss-atomic update.
- On interruption, mismatch, missing eject confirmation or error, do not boot,
  reapply, format, repair or substitute an image. Keep the evidence. Recheck
  the current whole-disk ID. The recovery command is
  `python3 -B deploy.py diskN b09-plan.XXXXXXXX --restore` with the separate
  `RESTORE B09 diskN` confirmation. It accepts a renumbered SanDisk only
  after the same identity and content checks. Each affected sector must
  be the exact original or trial version. All other partition bytes must
  still match the backup. A torn sector or any unexpected writes, including
  post-boot settings or saves, require fresh read-only capture and review.
  There is no force option.

After a verified apply and successful eject, insert the SanDisk in the
powered-off console's OS slot. Boot once without ESP32. Stop at any splash
freeze or unexpected result. In stock FC, open PocketForge and photograph
the seven B09 fields. Use SELECT + START and stock Quit, then check normal
menu and stock game launch/return. Power off normally. No UART, shell,
independent boot, automated firmware changes or standalone acceptance.

## Physical snapshot on 2026-12-17

The maintainer's photograph of the R36S-V3.0 SanDisk trial shows PocketForge
B09 R1 running under the stock frontend. All seven fields are legible.
The photo is retained privately. These are displayed observations from one
session, without a UART trace or raw procfs dump.

| Display field | Observed value | Scope |
| --- | --- | --- |
| LINUX MEMTOTAL | `43160 KIB` | Linux reports 42.15 MiB total managed memory. Free memory was not sampled. |
| DT LENGTH HEX | `02F91E50` | Zero-based memory range of 49,880,656 bytes (47.57 MiB). |
| CMD ROOT | `RAM0` | Kernel command line includes `root=/dev/ram0`. |
| CMD INIT | `LINUXRC` | Kernel command line includes `init=/linuxrc`. |
| PID 1 NAME | `INIT` | PID 1 comm is `init`. Executable path unknown. |
| ROOT FS | `ROOTFS` | Mount type reported for the exact root mount is `rootfs`. |
| SD NOEXEC | `NOT LISTED` | The exact `/mnt/sdcard` mount was found. Its option list omitted `noexec`. |

The observed length matches the smaller static profile associated with
`Bubbles.scr`. The two static lengths differ by 128 MiB. Neither that
difference nor the gap between DT length and MemTotal measures installed
RAM or an AVP reservation. The loaded DTB file and any loader edits remain
unknown. Do not use the larger memory map as a runtime assumption.

The screenshot supports stock content-mode execution and the diagnostic
display. It cannot certify the deployment journal, independent ELF execution,
automatic boot or exclusive resource ownership. No SD root directory is
established as the active Linux root. The absence of a mount flag cannot
establish that a particular binary can run.

## Physical acceptance on 2026-12-17

The maintainer confirmed all five follow-up checks passed on the SanDisk
under stock H.OS. The photograph above documents the initial snapshot.
The checklist is a separate maintainer report.

| Check | Result |
| --- | --- |
| SELECT + START and Quit to the stock menu | PASS |
| Navigate the stock menu | PASS |
| Launch a stock game | PASS |
| Exit the game and return to the menu | PASS |
| Reopen PocketForge B09 R1 | PASS |

This closes the B09 R1 stock diagnostic trial (5/5). The earlier B09-M
factory-media test (8/8) remains separate. No claim about save persistence,
long-term stability, physical rollback or an independent ELF follows.

Preserve the trial and backup. Normal H.OS changes after boot
can invalidate a sector restore. Do not force the old delta onto a changed
volume. Independent boot remains blocked pending a supported startup route
and verified ownership of memory and devices.
