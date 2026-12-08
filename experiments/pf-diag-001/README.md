# PF-DIAG-001 — content-mode lab baseline

Experimental source snapshot, separate from Q25 and the production SDK. The
four build inputs and SHA256SUMS are byte-identical to the maintainer's verified
pf-diag-001-source.zip (SHA256 0b6c9b646b66717db4b1435568ddf53ef9d0551c2d313eb4643c448afa873037).
Preserve this baseline; future changes need separate review and regression tests.

## Host commands

From this directory, verify SHA256SUMS and run make test. The existing pinned
pocketforge-mips:dev Docker image can run make test-qemu and make inspect.
The Makefile builds only in the local build directory; no deployment commands.
No binaries, synthetic content files or vendor firmware are included.

## Evidence (2026-12-08)

- Maintainer reported macOS and GCC MIPS/QEMU regression PASS.
- Linux native GCC regression re-run during source import: PASS.
- Physical FC/NES launch and RGB565 display observed on R36S-V3.0 HiChip.
  X maps to A, Y maps to B; shoulder/analog/full mapping remains open.
- GCC artifact SHA256 f3f2f7b55b37c416804c38512142103fe233f844c8bea6e2950d02f9123bf212.
- Core displays 16 raw digital IDs and rising-edge counters. X+Y requests
  frontend shutdown; a true return does not prove exit. Physical shutdown
  and V3 Quit/relaunch are not fully validated.
- REA-042 alternate profile test was boot-blocked; FC-only V3 recovered and
  was verified by hash. Boot stability on replacement media is not established.

## Scope and next work

This snapshot is not the Q25 no-content core and is not a release or approved
deployment. Review the hardware lab documentation in PR #44. The source import
does not authorize SD/NOR writes. Keep the 640x480 UI with no additional safe
area. Analog input and input HAL work may proceed on host separately. Preserve
raw events rather than inventing physical input mappings. Do not infer SNES
compatibility from the offline extension change.

The V2 lifecycle baseline remains separately archived on the maintainer's Mac;
this import contains the exact V3 sources and mock, not V2's test harness.
