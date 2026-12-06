# PocketForge — Master Roadmap

**Play. Build. Hack.** Gaming first, not gaming only.

## Tracks

| Track | Scope | Detailed roadmap |
|---|---|---|
| Gaming | Catalog, browsing, metadata, saves, emulator integration | [GAMING](docs/roadmaps/GAMING.md) |
| Applications | Native SDK, registry, lifecycle, packages | [APPLICATIONS](docs/roadmaps/APPLICATIONS.md) |
| Developer | Toolchain, simulator, diagnostics, safe deployment | [DEVELOPER](docs/roadmaps/DEVELOPER.md) |
| Connected | Optional USB/network and remote services | [CONNECTED](docs/roadmaps/CONNECTED.md) |
| Wiring | Shared contracts, HAL, runtime, storage, security, release gates | [WIRING](docs/roadmaps/WIRING.md) |

## Current evidence

- Host-side firmware inspection and manifest verification exercised on local stock data.
- MIPS32r2 hard-float C hello-world executed in QEMU; physical execution pending.
- SDL2 desktop renderer and four-mode launcher visually verified on macOS.
- ROM scanner exercised on 14 platforms; local catalog contains 10,437 candidate paths, not verified unique games.
- PFC1 compiler/reader and platform browser exercised in desktop UI; latest icon/alignment change and full malformed-catalog tests pending.
- No physical TreeFrogUI boot, native framebuffer/input/audio or emulator handoff validation claimed here.

## Release milestones (proposed, not calendar commitments)

| Release | Scope | Exit gate |
|---|---|---|
| v0.1 | Native foundation | W01, D01/D02; physical ABI probe and reversible SD baseline |
| v0.2 | SDK/HAL | W02/W03/W05, A01/A02; shared UI and physical backend evidence |
| v0.3 | Gaming-first unified launcher | G01–G10, W04/W06; gaming launch/return and saves validated |
| v0.4 | Application and developer lifecycle | A03–A06, D03–D07, W07; safe install/deploy/rollback |
| v0.5 | Optional connected services | C01–C09, A07, W08; offline and security regression gates |
| v0.6 | Experimental custom Linux | D08; isolated SD-only experiment, not required for stable release |
| v1.0 | Stable integrated platform | A08, D09, W09 and all supported-feature gates |

Milestones are scope proposals; dependencies in detailed roadmaps govern execution order. Shared infrastructure can be delivered incrementally before its full gate closes. Experimental OS work must not block stock-based gaming.

## Immediate priorities

1. Preserve original SD and validate replacement media; establish physical stock/TreeFrogUI baseline.
2. Freeze catalog and shared contracts; add cross-language and malformed-input tests.
3. Finish platform navigation, metadata, search and favorites.
4. Implement runtime coordinator and stock HAL based on observed device interfaces.
5. Validate emulator handoff, saves and gaming performance before expanding background services.

## Contribution rules

Follow [AGENTS.md](AGENTS.md) and [architecture](docs/ARCHITECTURE.md). Use task IDs in PRs; acceptance criteria and evidence determine completion. No NOR writes, proprietary firmware, ROMs, BIOS or personal catalogs in the repository. No mandatory network or AI dependency. UI and documentation in English; minimal native pixel UI, no console photographs.

## Operational execution

Use [execution queue](docs/EXECUTION_QUEUE.md) for bounded implementation slices and [project state](docs/PROJECT_STATE.md) for evidence. Follow the [agent runbook](docs/AGENT_RUNBOOK.md). Full roadmap gates remain authoritative for release claims; queue slices may deliver partial prerequisites without closing parent tasks.
