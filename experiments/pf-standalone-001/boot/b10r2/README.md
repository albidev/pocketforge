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

## Hardware gate — pending

No R2 installer or write permission is included. Preserve B09, the earlier
backups, original SD, Connected Bliksem and NOR. Require a reviewed fresh
plan, rollback, live verification and explicit approval before a physical trial.

If separately approved, stop immediately on the first failure.

1. From FC open PocketForge. Confirm B10 R2, READY, NO CHILD and count 0.
2. Without X, use SELECT + START, Quit and confirm stock menu navigation.
3. Reopen, release the buttons and press physical X once. Expect SIMULATED,
   count 1, no child PID or exit. Capture the result. X again must leave count 1.
4. Use SELECT + START, Quit and confirm stock menu navigation.
5. Check a stock game round trip and reopen PocketForge to READY at count 0.

A freeze ends testing. Preserve the card and reassess it read-only. Never
force an earlier rollback across changed saves or repeat the failed R1 path.
