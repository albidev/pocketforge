# Project state — handoff baseline

Snapshot: 2026-12-06. Reconcile with current git and test evidence at session start.

## Observed / reported evidence
- Host firmware inspection and manifest verification exercised on local stock data; original SD image preserved privately.
- Target profile: HiChip HC1600 family, MIPS32r2 LE, stock kernel reported 4.4.186; board string hc1600a@dbE3100v20. See boards/hichip-hc1600/profile.json. XB-6 is card label, not confirmed PCB.
- Static firmware ELF hard-float o32; C hello-world ran in QEMU. Physical ABI, RAM, framebuffer format/stride, input and USB roles unverified.
- macOS SDL2 renderer, launcher, PFC1 game list and platform browser visually verified by maintainer screenshots. Latest pixel icons/right alignment committed, not visually confirmed.
- Local scanner reported 10,437 candidate paths across 14 systems. Not unique verified games. Catalog stays private.
- PFC1 frozen (Q01, PR #7) and fully validated at open (Q02, branch q02-pfc1-validation, stacked): explicit system ID table in Python/C, golden + 60-case shared malformed corpus, `make test-catalog`, `pf catalog-info`. Host-tested on macOS (clang 17, Python 3.11) and QEMU-tested (mipsel cross-build); not physically validated.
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
| toolchain/Dockerfile, Makefile | Build targets (`make check`, `test-sanitize`, `test-sdk-mipsel`) |
| .github/workflows/ci.yml, docs/CI.md | CI jobs and required checks |
| tests/ | Python and C tests; tests/fixtures/catalog holds synthetic PFC1 golden fixtures |
| docs/contracts/PFC1.md | Normative catalog wire contract and validation status |
| boards/ | Board evidence and profiles |

## Known gaps
PFC1 C reader tolerates title-order and duplicate-path violations by design (documented in PFC1.md; host validator rejects them). Launcher relies on contiguous groups, now guaranteed by open-time validation. Platform navigation regression tests missing (Q03). Golden fixtures exist but the real 10,437-entry local catalog has not been re-read with the validating reader (not on the agent host; run `pf catalog-info` or the desktop app locally) (G01 gate stays open). UI font lacks Unicode/punctuation coverage. No real app lifecycle, emulator adapter, HAL or connected services. CI C/sanitizer/desktop/qemu-mipsel gates proposed in Q04 (docs/CI.md); not required in branch protection yet. Toolchain packages not pinned. No physical deployment approval implied.

## Next
See EXECUTION_QUEUE.md. Host tasks can proceed without device. Update this document with evidence after each completed slice; do not erase unresolved risks.

## Latest firmware discovery (2026-12-06)
See [HC1600 firmware findings](HC1600_FIRMWARE_FINDINGS.md) for static evidence, ABI, USB, memory profiles, manifest/container format, SPI NOR layout and Libretro candidate. PF-000 is a proposed alternative native smoke test; no physical execution or keyboard validation yet. Existing TreeFrogUI route remains open.

## PF-000 branch handoff
Initial core, mock frontend and isolated CI workflow implemented; checks pending CI evidence. See [PF-000 protocol](experiments/PF-000.md). Diagnostics logging, staging and physical gates remain open.

PF-000 CI run 47653064908 (6085a02): host lifecycle, MIPS build, QEMU dynamic load, zero dependency audit and artifact upload passed. Added read-only staging planner and standalone shell diagnostics; helper CI pending. Integrated logging and physical activation remain blocked.

## Synthetic transaction rehearsal
CI run 47655424098 at 5aef3cc passed additive registry and recovery checks. New lab_transaction.py owns a fresh temporary tree, accepts no SD target, rehearses four additive writes with atomic per-file replacement and journal, and verifies rollback against original bytes. Tests inject interruptions after each completed write, exercise idempotent rollback and reject collisions/unexpected edits. This is not power-loss durability or physical deployment validation; no real target writer yet. New CI pending.
