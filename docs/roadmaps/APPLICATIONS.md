# APPLICATIONS roadmap

Native applications are first-class but never compete with a foreground game. Start with small C apps and explicit capabilities.

Status: planned unless explicitly validated in the root roadmap. Dependencies are task IDs, not GitHub issue numbers. Each task requires tests, documentation and evidence before completion.

## A01 — App manifest

- Dependencies: W01
- Scope: Versioned app ID, entrypoint, ABI, capabilities, version, minimum runtime and assets.
- Acceptance criteria: Schema rejects unsafe paths, unknown required capabilities and incompatible ABI.
- Status: [ ] Pending completion gate

## A02 — SDK and widgets

- Dependencies: W02
- Scope: Public graphics, text, input, layout, theme and lifecycle API; desktop backend; sample app.
- Acceptance criteria: Same sample source runs on desktop and MIPS target; API documented.
- Status: [ ] Pending completion gate

## A03 — App registry

- Dependencies: A01,W03
- Scope: Discover installed apps, validate manifests, list applications, handle disabled and incompatible entries.
- Acceptance criteria: Deterministic discovery; malformed app cannot crash launcher.
- Status: [ ] Pending completion gate

## A04 — Lifecycle runtime

- Dependencies: A01,W04,W05
- Scope: Launch, suspend policy, exit, crash handling, resource leases and return to launcher.
- Acceptance criteria: Normal exit and crash restore input/display/audio; no concurrent foreground owners.
- Status: [ ] Pending completion gate

## A05 — Package manager

- Dependencies: A03,W07
- Scope: Versioned packages, checksums, staging, install/update/uninstall, rollback and data retention.
- Acceptance criteria: Interrupted install leaves previous version usable; no arbitrary install scripts by default.
- Status: [ ] Pending completion gate

## A06 — Reference apps

- Dependencies: A02,A04
- Scope: System Monitor, file browser restricted to user data, notes and simple offline utilities.
- Acceptance criteria: Each app works offline and exits cleanly; destructive file operations require confirmation.
- Status: [ ] Pending completion gate

## A07 — Hermes Pocket client

- Dependencies: A04,C04
- Scope: Optional remote agent client with read-only status first, explicit action confirmation and offline fallback.
- Acceptance criteria: No embedded secrets; disconnected state clear; remote actions auditable.
- Status: [ ] Pending completion gate

## A08 — Community SDK

- Dependencies: A05,W09
- Scope: Templates, API compatibility policy, package signing policy and contributor docs.
- Acceptance criteria: Third-party sample builds from clean checkout; package trust boundaries documented.
- Status: [ ] Pending completion gate

## Exit gate

All applicable acceptance criteria pass; integration contracts are exercised; hardware claims require physical evidence. See [Wiring roadmap](WIRING.md) and [root roadmap](../../ROADMAP.md).
