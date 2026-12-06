# CONNECTED roadmap

Optional connectivity. No assumption of onboard Wi-Fi. Gaming and local apps remain fully functional offline.

Status: planned unless explicitly validated in the root roadmap. Dependencies are task IDs, not GitHub issue numbers. Each task requires tests, documentation and evidence before completion.

## C01 — Capability discovery

- Dependencies: D01,W05
- Scope: Detect actual USB host/gadget roles, interfaces, adapters and network availability.
- Acceptance criteria: Report only observed capabilities; absent hardware is not an error.
- Status: [ ] Pending completion gate

## C02 — USB transport

- Dependencies: C01,W08
- Scope: Test MTP, ADB and USB networking independently where supported; explicit enable/disable.
- Acceptance criteria: Physical evidence per transport; no unauthenticated service enabled by default.
- Status: [ ] Pending completion gate

## C03 — Network manager

- Dependencies: C01,W08
- Scope: Connection state, optional supported USB Wi-Fi, timeouts, retry/backoff and offline mode.
- Acceptance criteria: No network dependency at boot; disconnect does not block launcher or games.
- Status: [ ] Pending completion gate

## C04 — Service client contracts

- Dependencies: C03,W08
- Scope: Provider-agnostic HTTPS/transport clients, credential provisioning, certificate validation and cancellation.
- Acceptance criteria: Mock server tests; credentials excluded from logs and packages.
- Status: [ ] Pending completion gate

## C05 — Hermes integration

- Dependencies: C04,A07
- Scope: Remote agent status, notifications and explicitly approved actions via service adapter.
- Acceptance criteria: Read-only default; actions require confirmation; no local LLM requirement.
- Status: [ ] Pending completion gate

## C06 — Local device integrations

- Dependencies: C04
- Scope: Optional Home Assistant and local services with least-privilege tokens and discovery controls.
- Acceptance criteria: No unsolicited LAN scanning; disconnected UI graceful; permissions documented.
- Status: [ ] Pending completion gate

## C07 — Connected UI

- Dependencies: C03,C04,W02
- Scope: Connection status, service cards, pairing, privacy settings and disconnect controls.
- Acceptance criteria: Actual state displayed; no fake online/battery indicators; D-pad operable.
- Status: [ ] Pending completion gate

## C08 — Background policy

- Dependencies: C05,C06,W04
- Scope: Bounded polling, pause during games, battery and memory budgets, opt-in notifications.
- Acceptance criteria: Gaming regression gate passes with connectivity enabled and disabled.
- Status: [ ] Pending completion gate

## C09 — Release security

- Dependencies: C07,C08,W09
- Scope: Threat model, credential rotation, transport tests and privacy documentation.
- Acceptance criteria: No default open debug ports; offline release remains usable.
- Status: [ ] Pending completion gate

## Exit gate

All applicable acceptance criteria pass; integration contracts are exercised; hardware claims require physical evidence. See [Wiring roadmap](WIRING.md) and [root roadmap](../../ROADMAP.md).
