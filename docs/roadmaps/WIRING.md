# Wiring & Integration roadmap

The four vertical tracks are peer capabilities, not independent products. This track owns shared contracts and end-to-end gates. Gaming remains the release-critical baseline. Dependency IDs refer to roadmap tasks.

## W01 — Shared contracts and versioning
- Dependencies: none.
- Define stable PFC1 system IDs, app manifest schema, capability vocabulary, error codes, runtime ABI and compatibility policy.
- Gate: golden fixtures, malformed input tests, documented version negotiation. Never silently reinterpret existing IDs.

## W02 — Shared UI and input
- Dependencies: W01.
- Extract graphics primitives, font, widgets, focus/back stack and theme tokens into public C SDK. Keep 640x480 logical surface, minimal pixel icons, no console photographs. Right-align counts.
- Wire all four launcher routes to real screens or explicit unavailable states.
- Gate: desktop navigation tests, screenshot checks, D-pad-only flows and physical input mapping once available.

## W03 — Storage and identity
- Dependencies: W01.
- Define read-only ROM roots, writable app data, catalog, favorites, history, settings and logs; stable IDs; atomic writes and migration. Keep user data separate from packages and firmware.
- Gate: interrupted write tests, missing SD handling, path traversal tests and save preservation.

## W04 — Runtime coordinator
- Dependencies: W01, W02, W03.
- Define foreground lifecycle: launcher -> prepare -> acquire resources -> run -> release -> restore launcher; crash/timeout recovery. Gaming and apps use same coordinator; connected work pauses or is bounded.
- Gate: fake process adapter tests for success, failure, crash and cancellation; no double ownership.

## W05 — Hardware abstraction and stock integration
- Dependencies: W01, D01.
- HAL for display, input, audio, storage, power and USB capability discovery. Desktop backend first; stock Linux backend only after live evidence. Document TreeFrogUI handoff and AVP constraints.
- Gate: physical probes and exclusive ownership verified; unknown hardware status stays unknown.

## W06 — Physical validation and regression
- Dependencies: W04, W05, D02, D05.
- Test separate SDs, stock boot baseline, TreeFrogUI compatibility, native probes, resource use and recovery. No internal NOR writes. Experimental OS validation is separate.
- Gate: board-specific logs, save compatibility, rollback and gaming regression evidence. No physical support claim from QEMU alone.

## W07 — Deployment and package transaction
- Dependencies: W01, W03.
- Shared staging, manifest, checksum, explicit target, dry run, atomic activation where supported, backup and rollback. Developer deploy and application packages share validation primitives.
- Gate: synthetic interruption and wrong-target tests; physical SD deployment only with explicit approval.

## W08 — Connectivity and trust boundary
- Dependencies: W01, W03.
- Transport abstraction, credential storage, capability grants, explicit pairing, timeout/cancellation, redacted logs and offline fallback. Developer shell and Connected services share security policy.
- Gate: mock transport tests, disabled-by-default remote access, no secrets in repository, no network dependency for gaming.

## W09 — Release integration
- Dependencies: W01–W08.
- CI, compatibility matrix, release manifests, reproducible artifacts, documentation and cross-track smoke tests. Apply gates per release scope; unsupported features remain disabled.
- Gate: traceable evidence for every claimed feature, rollback instructions, no proprietary assets.

## Wiring matrix

| Producer | Consumer | Contract | Integration test |
|---|---|---|---|
| Host catalog compiler | Gaming UI | PFC1 | Golden binary + real local catalog counts |
| Gaming UI | Runtime coordinator | Game launch request | Explicit argv, exit and failure |
| App registry | Runtime coordinator | App manifest + launch request | ABI/capability rejection |
| Runtime coordinator | HAL | Exclusive resource lease | Crash restores launcher |
| Developer deploy | Storage/package manager | Transaction manifest | Interrupted deploy rollback |
| Connected transport | Applications / Developer | Authenticated service API | Disconnect, cancellation, redaction |
| Connected scheduler | Runtime coordinator | Foreground policy | Pause polling during game |
| All verticals | Shared UI | Navigation and status | D-pad/back stack |
| All verticals | Release pipeline | Evidence and compatibility | Cross-track smoke tests |

## Dependency sequencing

1. Foundation: W01, D01, W02, W03, W07, W08; G01/G02 and A01/A02 may progress against agreed contracts.
2. Runtime: W04/W05, D02/D03/D05, A03/A04, G03–G07, C01–C04.
3. Physical gate: W06, G08/G09; validate gaming before enabling optional background services.
4. Product integration: A05–A08, C05–C09, D06–D09, G10, W09. D08 is optional and isolated.

## Agent handoff

Every change names task IDs, contract versions, dependencies, tests, hardware evidence (or explicit pending status), risks and rollback. Contract changes require coordinated consumer updates. Do not mark a task complete merely because code was committed. Prefer small PRs; no agent may bypass AGENTS.md.

## UI design contract

All UI work must follow [UI / UX Design Guidelines](../UI_DESIGN.md). Read it before modifying screens, rendering, navigation, typography or shared widgets. Apply its UI acceptance checks before handoff.
