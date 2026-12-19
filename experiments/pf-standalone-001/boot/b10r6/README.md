# B10 R6 — PID 1 startup file observer

This separate content-mode diagnostic follows the B09 screen and callback
contract. It answers two questions for each of three fixed files. Does it
match the factory SD copy byte for byte by SHA-256? Does its open descriptor
refer to the same mount as the root directory of PID 1? Neither result proves
which scripts ran or whether changing a file would affect startup.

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

No installer or physical run is provided. Preserve the SanDisk and the
private recovery images. R1/R3 remain blocked. Physical work requires
separate approval, fresh target verification, rehearsal and rollback.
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
