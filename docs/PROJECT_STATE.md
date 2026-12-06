# Project state — handoff baseline

Snapshot: 2026-12-06. Reconcile with current git and test evidence at session start.

## Observed / reported evidence
- Host firmware inspection and manifest verification exercised on local stock data; original SD image preserved privately.
- Target profile: HiChip HC1600 family, MIPS32r2 LE, stock kernel reported 4.4.186; board string hc1600a@dbE3100v20. See boards/hichip-hc1600/profile.json. XB-6 is card label, not confirmed PCB.
- Static firmware ELF hard-float o32; C hello-world ran in QEMU. Physical ABI, RAM, framebuffer format/stride, input and USB roles unverified.
- macOS SDL2 renderer, launcher, PFC1 game list and platform browser visually verified by maintainer screenshots. Latest pixel icons/right alignment committed, not visually confirmed.
- Local scanner reported 10,437 candidate paths across 14 systems. Not unique verified games. Catalog stays private.
- Stock/TreeFrogUI staging prepared; physical boot, emulator launch/return and saves not verified. HCLinux is experimental; no NOR writes.

## Code map
| Path | Responsibility |
|---|---|
| src/pocketforge/cli.py | Host CLI entrypoint |
| src/pocketforge/intelligence.py | Firmware inspection/fingerprint/doctor |
| src/pocketforge/gaming.py | ROM discovery and filename metadata |
| src/pocketforge/catalog.py | PFC1 compiler |
| sdk/include/, sdk/src/ | C graphics, launcher, catalog reader |
| apps/graphics-demo/desktop.c | SDL2 adapter |
| apps/hello-world/ | MIPS probes |
| toolchain/Dockerfile, Makefile | Build targets |
| tests/ | Python and C tests |
| boards/ | Board evidence and profiles |

## Known gaps
PFC1 reader validates header and individual offsets but does not fully validate sorted platform groups or strings at open. Launcher indexing assumes contiguous groups; malformed records may be skipped. Cross-language golden tests and platform navigation regression tests missing. System IDs derived from sorted names need freezing. UI font lacks Unicode/punctuation coverage. No real app lifecycle, emulator adapter, HAL or connected services. CI lacks C and cross-build gates. Toolchain packages not pinned. No physical deployment approval implied.

## Next
See EXECUTION_QUEUE.md. Host tasks can proceed without device. Update this document with evidence after each completed slice; do not erase unresolved risks.
