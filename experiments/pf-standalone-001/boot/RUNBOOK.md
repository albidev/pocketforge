# PF-BOOT-001 — Validation Runbook

## Historical evidence verification

Run:

    ./verify-evidence.sh

This validates recorded boot markers and golden frame
parity against the versioned launcher and core fixtures.

It does not execute QEMU or rebuild the kernel.

## Build environment

    docker build -t pocketforge-kernel:dev .
    docker build -f Dockerfile.qemu -t pocketforge-kernel:qemu .

Kernel revision and historical configurations are
recorded in evidence/.

Full automated kernel and initramfs reproduction
remains an open engineering task.

## Physical acceptance

Physical execution remains gated on verified board
compatibility, memory ownership, UART availability
and a supported boot path.

Do not write NOR or the original SD card.

## B07 reproducible build

Two independent workspaces produced nine byte-identical
artifacts and passed QEMU system-mode acceptance.

The recorded Docker image identities and pinned Git sources
are required. The historical kernel volume is mounted read-only.

Run from the repository root:

    bash experiments/pf-standalone-001/boot/repro/rebuild.sh

The wrapper creates a fresh workspace, rebuilds artifacts,
compares their hashes and runs virtual boot acceptance.

The individual build stages and independent comparison
were validated by the maintainer. The consolidated wrapper
also passed an end-to-end run on 2026-12-09, including the
nine-artifact SHA-256 comparison and QEMU boot acceptance.
Three QEMU boot acceptance runs passed in total.

Reconstructing the Docker images from scratch remains open.
Physical deployment is not supported by this pipeline.

See HARDWARE_COMPATIBILITY.md for target bring-up gates.

## B09 physical evidence handoff (read-only)

1. Identify PCB revision from photographs of the actual unit, using existing photos where available. Record board label, SoC marking if visible, and panel marking if available without further disassembly. Do not infer these from the shell or stock DTB.
2. Record the experimental card identity, currently retained R2.2c18 candidate, and recent successful cold boots. Do not remove or overwrite the known-good operational candidate. If the media baseline is uncertain, stop before additional boot trials or any writes.
3. If UART access is available, establish ground, TX pad identity and signal level from board-specific evidence before attaching a compatible receive-only adapter. Do not connect its power or transmit pins. If pinout or voltage is unknown, stop; use photographs and documentation first. Do not send bootloader commands.
4. Capture an ordinary boot log on the host. Retain the raw transcript locally; record a SHA-256 and sanitized observed boot stages, actual memory reports, and any device discovery lines. Unknown or absent evidence remains unknown. No firmware, secrets or private logs committed.
5. Review the observed boot route and resource ownership before proposing any native ELF physical test. If no supported route exists, record BLOCKED. No boot image, integrity bypass, NOR writes or original SD writes.

B09 is evidence collection, not deployment. No serial connection or cold boot is required merely to record existing evidence. The software candidate manifest remains separately available in native-launcher.

## B09-M — SanDisk 32 GB replacement-media baseline (2026-12-13)

Maintainer reports a separate SanDisk 32 GB microSD available; UART adapter is not yet available. Neither the new card identity nor its contents, capacity, integrity or boot stability have been verified. UART evidence is deferred, not waived. Preserve the existing Bliksem R2.2c18 operational candidate and original XB-6 card unchanged.

First gate (read-only host inspection): disconnect other removable cards, insert only the SanDisk in the Mac reader, run `diskutil list external physical`, then `diskutil info /dev/diskN` using the newly observed whole-disk identifier. Record reported capacity, external/removable status, device name and existing partition layout. Disk numbers are not persistent; never reuse disk12 by assumption. If the device is ambiguous, stop. Do not initialize, erase or repair the card.

Second gate (plan only, separate explicit authorization): select an existing verified factory backup, verify its recorded SHA-256 and exact byte length, confirm target capacity and current target identity, and obtain owner approval to overwrite only the SanDisk. Use a reviewed reversible media procedure and verify the image-sized readback before any boot trial. Preserve any pre-existing SanDisk data before writing. No partition expansion, kernel replacement or upstream port at this stage.

Third gate: with the unchanged stock baseline on the SanDisk, record repeated cold boots, menu navigation, representative stock game launch and return, and any splash freeze. Stop on first unexpected failure. Media acceptance does not establish independent native execution, AVP ownership, or a supported custom boot path.

Initial disposition: READY for read-only identification only; subsequent authorized acceptance recorded below.

### B09-M acceptance — 2026-12-13

Maintainer reports SanDisk identified as the sole external physical removable whole disk (disk8 at inspection, USB reader generic Micro SD/M2, 31,914,983,424 bytes, 512-byte sectors, initial MBR/FAT32). Factory source original.img: 15,728,640,000 bytes; recorded checksum verification reported OK. Maintainer explicitly authorized overwrite of the SanDisk. Controlled image write and image-sized SHA-256 readback script reported SANDISK FACTORY BASELINE READY, including successful eject. Exact digest and full write transcript not supplied; no claim about unused card capacity or pre-existing data backup.

Physical acceptance reported by maintainer: 8/8 PASS — five consecutive cold boots, stock menu navigation, representative stock game launch and return to menu. No splash freeze reported in these trials. This closes B09-M within the stock replacement-media baseline scope only. Long-term media stability, saves/performance regression, independent ELF startup, physical ownership, actual RAM/AVP ownership and bootloader policy remain open. UART unavailable/deferred. Preserve original XB-6 and retained Connected Bliksem unchanged.

Next gate: B09 hardware identity and supported execution route evidence. Reuse existing board photographs/documentation first; do not install a reference port or change the stock image merely to obtain a boot log. A further physical candidate requires its own reviewed scope, target verification, explicit approval and rollback. No new SD operation performed by this documentation commit.

### B09 without UART — 2026-12-17

The [hardware lab record](../../../docs/HC1600_HARDWARE_LAB.md#hardware-identity-and-platform)
already records the PCB marking R36S-V3.0 (2026.07.20). The four exterior views
do not establish chip, panel or pad markings. No need to repeat B09-M.
See the [B09 R1 offline check and interpretation guide](b09/README.md).
The [B09 R1 photograph](b09/README.md#physical-snapshot-on-2026-12-17)
documents all seven fields in a stock session. The maintainer confirmed
[5/5 physical checks](b09/README.md#physical-acceptance-on-2026-12-17),
including stock game return and diagnostic relaunch. Preserve the SanDisk and
backup. No further card operation needed for B09 R1.
Independent native execution remains BLOCKED. UART deferred.

### B10 R1 without UART — 2026-12-17

[B10](b10/README.md) tests a manual child ELF under the stock frontend.
At b18819e the maintainer confirmed the offline Mac stock ABI and both
candidate hashes. At f0852ae the maintainer reported the 41-sector local
rehearsal and exact restore passed. Preserve both backups.

[Physical acceptance failed](b10/README.md#physical-acceptance-failed-on-2026-12-17).
The helper passed, then the stock menu froze on Quit after X. No further
R1 launches or reapplication. The read-only comparison at 11492aa found
4 changed sectors inside the plan and 1,435 outside. Block the old restore.
The maintainer verified the fresh capture and local file-level B09 undo at
b17fc38. The [guarded recovery](b10/README.md#guarded-b09-recovery-from-the-preserved-partition)
covered 37 sectors across five ranges. At 468a808 the maintainer confirmed
the recovery, matching full partition SHA-256, eject and a responsive stock
menu after B09 Quit. Keep B10 R1 blocked.

### B10 R2 — 2026-12-17

[No-child Quit control](b10r2/README.md) shares the R1 input and teardown
path. At dda22b1 the maintainer confirmed the fresh B09 capture,
protected files, helper absence and exact local undo (28 sectors, five
ranges). The maintainer reported [6/6 physical checks passed](b10r2/README.md#physical-acceptance-on-2026-12-17).
Quit returned to a responsive menu both before and after simulated X.
The stock game round trip and clean relaunch passed. Preserve R2 and the
private backups. The R1 freeze remains unexplained. Investigate helper file
verification offline before reintroducing any child process. No additional
card operation is authorized. Autonomous boot remains blocked.

### B10 R3 — 2026-12-17

[File verification control](b10r3/README.md) keeps the R2 callbacks and
adds one read-only comparison of the fixed R1 helper through EOF and close.
There is no signal query or child path. At 29dc819 CI #1045 and Native
Launcher #174 passed, including host and MIPS lifecycle x32 and I/O tests.
The maintainer reported the fresh [local rehearsal](b10r3/README.md#optional-read-only-rehearsal)
from R2 passed with exact undo, 39 sectors in six ranges and no card writes.
At f38d69b the maintainer reported an initial 6/6, then an
[intermittent freeze on stock Quit](b10r3/README.md#intermittent-quit-freeze-on-2026-12-17),
including before X. SELECT + START opened the menu. Power-off or restart
was required. R3 acceptance is blocked. Do not retry or use earlier
installation commands. Preserve the SanDisk, R2 backup and journal.
Review the shared callback path offline. No further card operation is
authorized. The common cause, if any, with R1 remains unknown.

### B10 R4 — 2026-12-19

[Offline no-X observer and passive reader](b10r4/README.md) exercise
separate interfaces. On Linux both host libraries completed the 32-case
matrix through dlclose. Four serial tests passed on pseudo-terminals.
No real Quit or UART stream is simulated by those results.

The maintainer reports a USB serial device listed on macOS and a DSD TECH
SH-U09C2 available. Only check the disconnected adapter at this stage.
Confirm the board TX pad and logic level before proposing a connection.
The stock DTB serial path does not prove runtime output. No R1 or R3
retry, new card write, rollback, forced boot or merge.
