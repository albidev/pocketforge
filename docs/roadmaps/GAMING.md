# GAMING roadmap

Gaming first, not gaming only. Preserve existing emulator compatibility, saves and performance. Offline, English-first, minimal native pixel UI; no console photographs.

Status: planned unless explicitly validated in the root roadmap. Dependencies are task IDs, not GitHub issue numbers. Each task requires tests, documentation and evidence before completion.

## G01 — Catalog integrity

- Dependencies: W01
- Scope: Freeze PFC1 system IDs; validate bounds, ordering, UTF-8, paths and malformed files; cross-language fixtures.
- Acceptance criteria: Python compiler and C reader agree on valid and invalid fixtures; existing 10,437-entry local catalog remains readable.
- Status: [ ] Pending completion gate

## G02 — Platform browser

- Dependencies: G01,W02
- Scope: Complete platform-first navigation, counts, pagination, right alignment, category icons, empty states and back-stack.
- Acceptance criteria: All 14 platforms browse correctly; counts match catalog; no overflow at 640x480.
- Status: [ ] Pending completion gate

## G03 — Game metadata

- Dependencies: G01
- Scope: Import licensed metadata via optional host-side provider; map MAME short names, parent/clone relationships, region and language confidence.
- Acceptance criteria: Unknown language stays unknown; no automatic deletion; provenance recorded; synthetic tests.
- Status: [ ] Pending completion gate

## G04 — Search and filters

- Dependencies: G02,G03
- Scope: D-pad virtual keyboard, platform search, English-first toggle, region and clone filters.
- Acceptance criteria: Search and filters compose; unknown titles remain accessible; no destructive changes.
- Status: [ ] Pending completion gate

## G05 — Favorites and history

- Dependencies: G01,W03
- Scope: Stable game IDs, separate persistent favorites and successful-play history; migration and missing-game handling.
- Acceptance criteria: Restart preserves favorites; failed launch never records successful play; ROMs untouched.
- Status: [ ] Pending completion gate

## G06 — Game details

- Dependencies: G03,G05,W02
- Scope: Title, system, language evidence, region, core choice, favorite action and Play action.
- Acceptance criteria: Details display truthful metadata; unsupported launch is visibly disabled.
- Status: [ ] Pending completion gate

## G07 — Emulator adapter

- Dependencies: W04,W05,G06
- Scope: Investigate TreeFrogUI/PicoArch launch contract; implement explicit argv, core mapping, working directory, return and failure handling.
- Acceptance criteria: Synthetic adapter tests; physical launch and return on representative systems; no shell interpolation.
- Status: [ ] Pending completion gate
- Progress: Q20/Q21/Q24 host adapter; Q30 [Gaming Runtime](../contracts/GAMING_RUNTIME.md)
  registry and session (host + QEMU). Physical launch/return open.

## G08 — Save compatibility

- Dependencies: G07,W03
- Scope: Inventory saves and states, preserve existing naming and paths, opt-in backup and restore.
- Acceptance criteria: Existing saves load and survive roundtrip; backup restoration verified; no overwrite by default.
- Status: [ ] Pending completion gate
- Progress: Q30 per-game save directories, non-destructive assessment and post-run shrink
  detection (host + QEMU). Stock inventory, backup/restore and device roundtrip open.

## G09 — Gaming regression

- Dependencies: G07,G08,W06
- Scope: Measure boot, launch, frame pacing, audio, input latency, memory and exit against stock baseline.
- Acceptance criteria: Published device-specific measurements; no unexplained regression; rollback exercised.
- Status: [ ] Pending completion gate

## G10 — Release polish

- Dependencies: G04,G05,G09,W09
- Scope: Accessibility, error states, catalog refresh, documentation and supported-system matrix.
- Acceptance criteria: End-to-end offline gaming flow passes on supported hardware.
- Status: [ ] Pending completion gate

## Exit gate

All applicable acceptance criteria pass; integration contracts are exercised; hardware claims require physical evidence. See [Wiring roadmap](WIRING.md) and [root roadmap](../../ROADMAP.md).
