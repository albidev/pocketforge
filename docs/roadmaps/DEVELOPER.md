# DEVELOPER roadmap

A safe host-first developer workflow for the MIPS handheld, with reproducible builds and reversible deployment.

Status: planned unless explicitly validated in the root roadmap. Dependencies are task IDs, not GitHub issue numbers. Each task requires tests, documentation and evidence before completion.

## D01 — Hardware intelligence

- Dependencies: W01
- Scope: Extend pf inspect/fingerprint/doctor; capture live CPU, RAM, ABI, framebuffer, input and USB evidence.
- Acceptance criteria: Observed and inferred facts separated; no unsupported device claims.
- Status: [ ] Pending completion gate

## D02 — Reproducible toolchain

- Dependencies: D01
- Scope: Pin container digest and package versions; record compiler/sysroot; native C and assembly probes.
- Acceptance criteria: Clean build repeatability measured; QEMU and physical ABI probes pass before target support claim.
- Status: [ ] Pending completion gate

## D03 — Build workflow

- Dependencies: D02,A01
- Scope: pf build, app templates, dependency checks, cross-build and desktop targets.
- Acceptance criteria: One documented command builds a sample; CI validates host and cross targets.
- Status: [ ] Pending completion gate

## D04 — Simulator and diagnostics

- Dependencies: W02,D03
- Scope: SDL2 simulator, synthetic input, screenshot regression, logs and fault injection.
- Acceptance criteria: Navigation and lifecycle regressions reproducible without device.
- Status: [ ] Pending completion gate

## D05 — Safe deploy

- Dependencies: D03,W07
- Scope: pf deploy with explicit target, dry run, manifest, backup, verification and rollback.
- Acceptance criteria: Wrong target rejected; original SD and NOR never written; interrupted deployment recoverable.
- Status: [ ] Pending completion gate

## D06 — Device shell and logs

- Dependencies: C02,W08
- Scope: Read-only diagnostics first, optional authenticated development shell and log retrieval.
- Acceptance criteria: No default exposed root shell; user can disable access; logs redact secrets.
- Status: [ ] Pending completion gate

## D07 — Developer UI

- Dependencies: A04,D04
- Scope: System info, app diagnostics, build/deploy status and safe developer toggles.
- Acceptance criteria: Unavailable capabilities clearly shown; no destructive action hidden behind shortcut.
- Status: [ ] Pending completion gate

## D08 — Experimental OS lab

- Dependencies: D01,D05,W06
- Scope: Separate HCLinux SD experiment, verify kernel/DTB/AVP compatibility and rollback; no NOR flashing.
- Acceptance criteria: Physical factory-NOR SD-only boot and recovery evidence required; not a gaming release dependency.
- Status: [ ] Pending completion gate

## D09 — Contributor automation

- Dependencies: D03,W09
- Scope: CI matrix, lint, sanitizers, fuzzing, release artifacts, issue templates and agent handoff.
- Acceptance criteria: Required checks documented; no proprietary fixtures or secrets in CI.
- Status: [ ] Pending completion gate

## Exit gate

All applicable acceptance criteria pass; integration contracts are exercised; hardware claims require physical evidence. See [Wiring roadmap](WIRING.md) and [root roadmap](../../ROADMAP.md).
