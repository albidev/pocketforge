# B10 R6 — PID 1 startup file observer

This separate content-mode diagnostic follows the B09 screen and callback
contract. It answers two questions for each of three fixed files. Does it
match the factory SD copy byte for byte by SHA-256? Does its open descriptor
refer to the same mount as the root directory of PID 1? Neither result proves
which scripts ran or whether changing a file would affect startup.

## Physical observation on 2026-12-19

The maintainer photographed B10 R6 on the console. The screen showed
`RAMFS` for the root of PID 1 and `SCRIPT EXECUTION UNKNOWN`.

| Path relative to PID 1 root | VS FACTORY | FILESYSTEM | MOUNT |
| --- | --- | --- | --- |
| /etc/inittab | MATCH | FAT | UNKNOWN |
| /etc/init.d/rcS | MATCH | FAT | UNKNOWN |
| /etc/init.d/rcK | MATCH | FAT | UNKNOWN |

All three files resolved to FAT at observation time and matched the
factory hashes. The open root and the files therefore have different
filesystem types. R6 reports the mount column independently using the
two descriptor mount IDs. UNKNOWN means the observer could not compare
the pair. A missing root ID alone could explain all three rows. The
screen does not identify a physical volume, reveal the mount layout
or show which files init used earlier in the boot sequence.

The maintainer reported one successful SELECT + START → Quit without
a freeze. This is a pass for this exit only. The intermittent R1/R3
failure remains unresolved. The deployment log and partition readback
digest were not supplied with this observation. CI and Native Launcher
passed all six jobs for 46f9308 in PR #118.

Keep R6 installed. No repeated Quit test, restore or script edits.
The [offline init review](INIT_FLOW.md) identifies the two Buildroot
dispatchers and the relay timing constraints.
Factory inittab maps sysinit to rcS (28) and shutdown to rcK (37).
Seek independent evidence of execution and USB release before any trial.

## Reference and scope

The maintainer observed the following static references with R5 startup.py
at 15df002 on 2026-12-19. factory.h pins the three SHA-256 values.

| SD copy under rootfs/etc | Literal references |
| --- | --- |
| inittab | sysinit, rcS, shutdown, rcK, respawn, cubevol, init.d |
| init.d/rcS | init.d, S glob, start |
| init.d/rcK | init.d, S glob, stop |

rc.local was missing. All seven Snn candidates were text. Five mentioned
start, three stop and three both. One mentioned mdev. This is a static
inventory. The B09 RAM root observation is why a live comparison matters.

## What the screen means

One snapshot at content load. No refresh or retry on reset, frame, key,
unload or deinit. The core leaves menu handling to the stock frontend.
Read the root filesystem and all three rows together.

- VS FACTORY shows MATCH or DIFFERENT only after a stable, complete read.
  MISSING means an absent path component below the opened root.
  UNREADABLE includes an inaccessible root, unsafe type, permission or
  read failure, oversize, metadata change and cleanup errors.
- FILESYSTEM uses fstatfs64 on the descriptor. RAMFS, TMPFS, FAT, EXT,
  OVERLAY and SQUASHFS identify filesystem families. OTHER is an unmapped
  type. UNKNOWN means the type was unavailable. A type cannot identify a
  physical card or distinguish the Linux rootfs label from ramfs.
- MOUNT compares mnt_id fields in /proc/self/fdinfo for the pinned file
  and PID 1 root descriptors. ROOT means equal IDs, OTHER means different
  IDs, UNKNOWN means no usable comparison. A bind mount can have a different
  ID and the same filesystem type. An identical RAM copy can match a hash.
  No raw descriptor, path, digest, command line or file content is displayed.

The core opens /proc/1/root once and descends through etc and init.d with
directory descriptors. Only the trusted procfs root and self descriptor
references are followed. O_PATH and O_NOFOLLOW pin the fixed leaf before
the regular-file check. The reader reopens the pinned descriptor read-only
with O_NOATIME and no fallback. It compares identity, size and timestamps
and requires EOF within 128 reads and 128 KiB per file. Mount metadata
is limited to 1024 bytes and eight reads per descriptor. Bounds on calls
do not guarantee wall time on a failing filesystem. Each file is observed
separately. There is no atomic snapshot across files.

No process, USB, shell, script execution, writes, log, network, worker or
automatic launch. The observer never loads the R1/R3 helper or R5 relay.

## Verification

Run make test on Linux and make test-qemu in the pinned toolchain.
Both are included in the R5 test targets. Fixtures cover SHA-256 padding,
mount parsing, missing and different files, missing root, symlinks, FIFO,
size limits, both pixel formats, 32 cycles and both teardown orders.
The synthetic preview contains invented results. The actual shared object
is audited for the 25 exports, restricted versioned imports, loader and
ELF properties. A separate loader exercise rejects absent content without
reading the machine's PID 1. The fixture binary runs the same observer and
UI against a directory of generated files.

On the owner Mac with local Docker Desktop, run python3 -B stock.py in
this directory. R5 mounts only decoded.img read-only, verifies the registry,
the three startup fingerprints and both pinned libraries. Only the loader
and libc are staged privately. The image detaches before QEMU. The container
has no network, no USB device and temporary outputs. Keep vendor files
private. CI uses the separate public toolchain sysroot.

The offline tests do not access the SanDisk. Keep all private recovery
images. R1/R3 remain blocked. The separate transition below requires
owner approval, fresh target verification, rehearsal and rollback.
Even a complete photo cannot establish independent relay startup, clean
shutdown or USB ownership. Do not edit startup scripts or change cubevol.

## Offline acceptance on 2026-12-19

At 5a470f7 the maintainer reported three matching reference hashes and
verified factory registry, libc and loader. The stock QEMU audit passed
with 25 core exports and 13/24/3 versioned imports for the core, test and
loader fixture. Temporary r6.so SHA-256 for that run only

    ab23c5900ee8f31e5c7c683b68c2a2e37cdfeb7c649950ae83ae7cecfeb25191

Eager loading and absent-content rejection passed. The fixture reported
TMPFS, a matching synthetic inittab on its root mount, negative input
checks and 32 cycles with both formats and exit orders. TMPFS describes
the test container. No console, USB or card was involved. Native Launcher
#191 stopped on a duplicate POSIX feature macro in the host test. The
follow-up guard respects the host's existing definition. The host shared
object compared byte-identical across the guard in a local build.

## One supervised R3 to R6 transition

Historical procedure for the completed trial. Do not repeat on R6.

The owner confirmed the experimental SanDisk still has R3. Keep the
console off and the XIAO disconnected. Use the reviewed checkout on the
lab Mac with local Docker Desktop, APFS staging, mtools, the original
image and the private R3 rehearsal directory. Insert only the 31.9 GB
SanDisk and decline initialization. Do not select any other device.

    python3 -B sandisk.py b10r3-plan.NAME --install

Without --install the default stops after rehearsal. An installation
includes that rehearsal, so do not run both. This uses the pinned
toolchain and runs check.sh with synthetic files in an isolated container.
The ELF must match both the stock run and Native Launcher #192 at 4068683.
No new physical deployment is needed for additional photos of this screen.

1. Select the current whole disk from the fresh external listing. Check
   the 31,914,983,424 byte size and 512 byte blocks. Abort on any doubt.
2. The R3 before image supplies an APFS seed and a hash-checked R2 fallback
   core. A fresh complete partition capture and local readback are mandatory.
   The transition requires R3, the known helper, both FATs and ten protected
   files including the three startup references. Preserve the private plan.
3. Rehearse replacing only libemu_pocketforge.so and removing pfb10.elf on
   a clone. Verify the allowed FAT changes and exact full-volume undo.
   The R6-specific limit is 256 changed sectors in at most 32 ranges.
4. The recovery engine reconstructs the trial and rechecks the full card.
   Inspect the target, changes and hashes. The explicit write prompt uses
   RECOVER B10 R6 followed by the selected disk identifier because this
   transaction retires the blocked R3 helper. No automatic write or retry.
5. Keep the card connected until full partition readback and ejection pass.
   A write interruption risks corruption. On errors preserve the capture
   and journal, do not boot or force a restore. An unsuccessful read-only
   check never authorizes a different target.

After verified ejection, insert the SanDisk with the console off. Open
FC / PocketForge once. Photograph B10 R6 including the root and all rows.
Do not press X. Then try SELECT + START and Quit once and report menu
responsiveness. Stop on the first discrepancy or freeze. No repeat R3,
boot hook, R5 relay, UART, original SD or NOR operation is part of this test.

The byte-exact undo is local only. Do not put R3 back on hardware. If a
separate recovery to the accepted R2 is explicitly approved after R6, use
--fallback instead of --install with the same seed. It takes a fresh
capture, requires intact R6 and no helper and rehearses the R2 core change
against current files, including intervening saves. It never writes the old
partition image. Interrupted or mixed states need separate read-only review.
