# B10 R2 — stock Quit control without UART

The maintainer confirmed the recovered B09 returned to a responsive stock
menu via Quit after the verified 37-sector recovery at 468a808. The earlier
R1 result remains blocked. Its ELF completed, then the stock menu froze
on Quit. Do not retry R1.

## Question

Does the same menu transition stall after pressing X when no child exists?
R2 builds the shared B10 Libretro core with control.c in place of probe.c.
It retains the button mapping, neutral input requirement, one-shot gate,
frame and audio callbacks, WAITING redraw, result redraw and unloading.
The control completes on the next frame and displays SIMULATED with one run.
The PID shown belongs to the stock frontend. No child PID or exit is invented.

R2 removes helper file access, signal checks, fork, exec and wait together.
The linked .so is checked against an import allowlist. Timing and the binary
footprint also differ. A clean Quit would narrow the investigation to the
differences between builds. It would not prove fork caused the R1 freeze.
A freeze in R2 would show that child execution is unnecessary to trigger it.

## Offline first

From this directory, Linux `make test` exercises both pixel formats, held and
combined keys, the no-X and X paths, early unload, reset, deinit and reopening
over 32 cycles. Native Launcher also runs `make test-qemu` on MIPS and checks
the actual shared library. Simulated menu input does not run H.OS Quit.

On the Mac, leave the card disconnected, start Docker and use a clean R2
build directory in the updated checkout. From this directory run

    bash offline.sh R2_CI_SHA256

Use the digest printed on the B10 R2 NO CHILD line, never the R1 build
digest. The script checks the candidate and the stock ABI via the read-only
local decoded image. It creates a local stock-ok marker on success.

## Optional read-only SanDisk rehearsal

After the offline check, power the console off before removing the experimental
SanDisk. Ignore requests to initialize the card. Confirm the whole disk with
`diskutil list external physical`. On the lab Mac with APFS and mtools, run

    python3 -B plan.py diskN b10-plan.NAME R2_CI_SHA256

The prior plan only supplies a seed image for APFS cloning. No R1 sectors
are applied. Read the entire live partition, update a private clone and
verify the complete digest. Require the recovered B09 core, the six known
protected files, matching FAT mirrors and absence of pfb10.elf. Change just
the core on a second private clone. Check permitted FAT changes, protected
files, unrelated directory entries, full partition diff and exact local undo.
Keep the capture and reports private. Stop on any mismatch.

## Controlled trial

At dda22b1 the maintainer reported the fresh B09 readback, protected
file checks, helper absence and exact local undo passed. The rehearsal
covered 28 sectors across five ranges (14,336 bytes). Use only the
reviewed B10 R2 core from Native Launcher #171, SHA-256
`6473d0183ceb138b721186768547ad8f51171c1da44e8168debece285fe4b812`.

Keep the SanDisk connected and preserve the private plan and backups.
Supply both SHA-256 values independently from the rehearsal output.
From this directory the default checks local files only.

    python3 -B run_r2.py diskN b10r2-plan.NAME PARTITION_SHA256 TRIAL_SHA256

For the selected experimental SanDisk only, append `--apply` to request
a physical trial. The command reconstructs the exact local delta from
before.fat and candidate.bin and verifies the whole live partition before
prompting. Check the target, plan, 28 sectors, five ranges and a single
core replacement. The typed authorization is `APPLY B10 R2 diskN`.
Keep the card connected throughout the journaled writes, file checks,
full partition readback and automatic eject. Power loss may damage FAT32.

A separately authorized rollback uses the same inputs with `--restore`.
It rejects changes outside the plan and unknown bytes in the selected
sectors. Boot or saves may invalidate this rollback. Never force it.
On a failure stop, preserve the card, plan and journal and do not boot
or retry. Keep original SD, Connected Bliksem and NOR untouched.

If separately approved, stop immediately on the first failure.

1. From FC open PocketForge. Confirm B10 R2, READY, NO CHILD and count 0.
2. Without X, use SELECT + START, Quit and confirm stock menu navigation.
3. Reopen, release the buttons and press physical X once. Expect SIMULATED,
   count 1, no child PID or exit. Capture the result.
4. Press X again and confirm that the count stays at 1.
5. Use SELECT + START, Quit and confirm stock menu navigation.
6. Check a stock game round trip and reopen PocketForge to READY at count 0.

A freeze ends testing. Preserve the card and reassess it read-only. Never
force an earlier rollback across changed saves or repeat the failed R1 path.

## Physical acceptance on 2026-12-17

The maintainer reported **6/6 PASS** on the experimental SanDisk without
UART. This record covers console behavior. No R2 write or readback log
was supplied with the report.

1. PocketForge opened at READY with NO CHILD and count 0.
2. SELECT + START and Quit before X returned to a responsive stock menu.
3. After reopening, one X press showed SIMULATED with count 1.
4. A second X press left the count at 1.
5. SELECT + START and Quit after X returned to a responsive stock menu.
6. A stock game opened and exited. PocketForge reopened at READY with count 0.

The R1 freeze did not recur in this control. R2 omits several operations
together and changes timing, so this result cannot identify the cause.
Keep R1 blocked and preserve R2 and the private backups. The next proposed
offline test would open, read, compare and close a fixed synthetic helper
without checking signals, creating a child or executing the helper.

