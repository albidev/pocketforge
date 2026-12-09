# PF-DIAG-004 — Native digital decoder

Based on the original DIAG-003 source package. On an attached, sampled IPC
segment, the digital grid uses only the REA-050 mapping of word 0. No OR with
Libretro digital IDs. Raw Libretro bits remain visible as LR RAW (hex), and
analog readings remain raw Libretro values. FN remains separate on bit 16.
L3/R3 are unassigned in native mode. When IPC is unavailable the grid uses
Libretro fallback and is labeled accordingly. An attachment does not prove
producer liveness. This board mapping is experimental and assumes the reported
bit labels are decimal word-0 indices. Word 1 is displayed but not decoded.
No shutdown commands, GPIO access, IPC creation or writes in the core.

## Build and tests

Verify SHA256SUMS. `make test` and `make sanitize` passed in Linux GCC.
`make test-qemu` and `make inspect` must be run in the existing MIPS Docker
image before any hardware trial. Tests deliberately supply incorrect aliased
Libretro input while sampling native X/Y, check all 32 word-0 bits, all 64 raw
bit cells, simultaneous pairs and release, ignored word 1, missing/wrong IPC,
FN and lifecycle. Test fixtures own their synthetic IPC segments.

No new SD writes, no stock config changes, no safe-area change. DIAG-003 remains
rollback baseline. Physical simultaneous input, release, exact word identity,
analog proportionality and DIAG-004 hardware acceptance remain pending.
