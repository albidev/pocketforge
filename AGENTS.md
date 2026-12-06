# AGENTS.md — PocketForge engineering instructions

## Mission
Gaming first, not gaming only. Build an offline-first native handheld platform with Gaming, Applications, Developer and Connected modes. Final product targets one SD; experiments remain isolated.

## Mandatory reading order
1. [Project state](docs/PROJECT_STATE.md)
2. [Execution queue](docs/EXECUTION_QUEUE.md)
3. [Agent runbook](docs/AGENT_RUNBOOK.md)
4. [Master roadmap](ROADMAP.md), relevant vertical and [Wiring](docs/roadmaps/WIRING.md)
5. Relevant source, tests and [PFC1 contract](docs/contracts/PFC1.md) for catalog work.

## Autonomous scope
Select first ready task, inspect code and dependencies, implement, test, document and prepare review. Continue independent ready work if blocked. Routine reversible software decisions need no clarification. Use branches and PRs when possible; do not merge or publish releases without approval. Explicit maintainer task takes priority over queue, never over safety rules.

## Non-negotiable safety
Preserve gaming functionality. Never write internal NOR or original SD. Never commit proprietary firmware, ROMs, BIOS, secrets or dumps. Use synthetic fixtures. Separate observed facts from hypotheses. All deploys require explicit target selection, dry run and rollback. No physical validation claims without logs. Prefer small tested changes and upstream adapters over forks.

Never write internal NOR even for experiments. Never write original SD. Physical replacement SD operations require explicit approval and verified target. No default exposed remote shell, secrets, proprietary assets or personal catalog in public repo. Do not invent hardware evidence.

## Definition of done
Acceptance criteria, relevant passing tests, documented contracts and evidence, reviewed diff, updated queue/state and handoff. Distinguish implemented, host-tested, QEMU-tested and physically validated. If a check cannot run, say why and keep its gate open. Do not mark parent roadmap complete from a partial slice.

## Product constraints
English UI/docs, 640x480 logical surface, D-pad/A/B, pixel icons, no console photos, right-aligned counts. Keep SDL2 desktop-specific; C core portable; Python host tooling. No mandatory connectivity or AI. Preserve gaming saves and performance.

## UI design contract

All UI work must follow [UI / UX Design Guidelines](docs/UI_DESIGN.md). Read it before modifying screens, rendering, navigation, typography or shared widgets. Apply its UI acceptance checks before handoff.

## HC1600 discovery gate
Read [HC1600 firmware findings](docs/HC1600_FIRMWARE_FINDINGS.md) before native, HAL, firmware or connectivity work. PF-000 host work may proceed; physical deployment remains blocked pending approval. Preserve existing upstream adapters and do not assume SD rootfs is live.
