# B10 R3 — file verification without UART

The maintainer reported [6/6 R2 checks passed](../b10r2/README.md#physical-acceptance-on-2026-12-17).
R1 still froze on Quit after a successful child exit. Keep R1 blocked.

## Question

Does stock Quit still work after X verifies the same fixed helper as R1?
R3 uses the R2 input, one-shot gate, frame callbacks, result timing and
teardown. On X the core opens only `/mnt/sdcard/cubegm/cores/pfb10.elf` for
reading, compares it against the embedded bytes through exact EOF, and closes
the descriptor before returning from the callback. Up to 128 reads of 1024
bytes are permitted. This bounds attempts, not the latency of a storage read.
The next frame reports FILE MATCH, FILE MISMATCH, OPEN FAILED, READ FAILED
or CLOSE FAILED. FILE MATCH requires a successful close. No descriptor is
retained for teardown. R3 never checks signal dispositions, starts a child,
executes the file, waits for a PID or writes to the filesystem.

A successful trial would cover file verification and Quit in this build.
It would leave signal checks, process execution, timing and memory effects
open. Neither this control nor R1 demonstrates autonomous boot.

## Offline verification

On Linux run `make test` and in the pinned toolchain run `make test-qemu`.
Both exercise the shared R2 lifecycle for 32 cycles in two pixel formats.
A separate fault test checks the production path, open flags, data and EOF,
read budget, error reporting, exact close counts and one-shot behavior.
The MIPS build checks the historical synthetic helper SHA-256, ABI, 25
exports and a versioned import allowlist. The R3 tests read the fixture as
data. The separate historical R1 QEMU tests still run in their own directory.

On the Mac leave the SanDisk in the powered-off console. From a clean
checkout of this revision with Docker running, use the digest on the
B10 R3 FILE ONLY SHA256 line of the matching Native Launcher job.

    bash offline.sh R3_CI_SHA256

The offline check requires a fresh build directory. It verifies both files
and checks imports against the read-only local decoded image. Stop on errors.

## Optional read-only rehearsal

After the Mac check, power off before moving the experimental SanDisk.
Decline initialization requests. Choose its current whole-disk identifier
from `diskutil list external physical`. Never use the original card.

    python3 -B plan.py diskN b10-plan.NAME R3_CI_SHA256

The original B10 plan supplies a private B09 backup as an APFS clone seed,
as in R2. Never restore that image. The script reads the entire live
partition, verifies a fresh private capture, both FATs, the accepted R2 core,
six protected files and absence of the helper. Only a second local clone
receives the new core and fixed data file. The rehearsal checks the allowed
sector set and exact undo. Retain all backups and both new SHA-256 values.
Stop after the report. Earlier plans and writers do not apply to R3.

## Guarded R3 trial

At 29dc819 the maintainer reported a successful R3 rehearsal from R2 with
exact local undo and no writes to the experimental SanDisk. The reviewed
delta covers 39 sectors in six ranges (19,968 bytes). Keep the backup,
plan and journal private. Use the two SHA-256 values recorded separately
at rehearsal time. From this directory as a regular macOS user, run

    python3 -B run_r3.py diskN b10r3-plan.NAME PARTITION_SHA256 TRIAL_SHA256

The default only reconstructs and checks the local trial. The approved
file scope replaces the R2 core and adds the pinned synthetic pfb10.elf.
After explicit target selection, append `--apply` only for an authorized
trial on the same SanDisk. The command checks the factory MBR and full
live partition, then requires `APPLY B10 R3 diskN`. Cancel on any mismatch.
Keep the card connected during journaled writes, file and FAT checks,
full partition readback and automatic eject. Interrupted writes can
corrupt FAT32. Boot only after the verified eject message.

A separately authorized `--restore` uses the same arguments and requires
`RESTORE B10 R3 diskN`. It restores R2 and removes the helper. Unexpected
bytes or unrelated changes, including new saves, block this operation.
After any failure keep the card and journal for read-only inspection.
Never force restoration or repeat an interrupted write blindly.

## Pending physical checks

A separate review and explicit authorization are required for a physical
trial. Stop at the first discrepancy or freeze. Preserve the card and
reassess it read-only. Do not retry R1 or force rollback over changed saves.

1. Open from FC and confirm B10 R3, READY, NO CHILD, READ ONLY and count 0.
2. Before X use SELECT + START and Quit. Check stock navigation.
3. Reopen, release controls and press X once. Expect FILE MATCH, count 1
   and a dash for ERRNO. Photograph the result.
4. Press X again. The count must remain 1.
5. Use SELECT + START and Quit. Check stock navigation.
6. Start and exit a stock game. Reopen PocketForge at READY and count 0.
