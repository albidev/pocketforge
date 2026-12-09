# PF-STANDALONE-001 — S01-R0

Date: 2026-12-09
Status: QEMU PASS / Physical validation pending

## Scope

Reuse existing standalone executables and SDK.
No production source changes.

## Validation

- make test-probe: PASS
- make inspect-probe: PASS
- make test-native: PASS
- make inspect-native: PASS
- make test-sample-mipsel: PASS
- SDK golden frames: 16/16
- Lifecycle phase/events: 12/12
- SDK actions: 9/9
- Poll replay pairs: 595
- Artifact SHA-256 verification: PASS

## Findings

- Existing assembly probe requires no libc.
- Probe is ELF32 LE, MIPS32r2, O32, soft float.
- Static C executable uses hard float.
- Static C executable has an executable stack.
- Local Docker image lacks bundled verify.sh.
- Inspected package versions match expected versions.
- Full pinned toolchain verification remains open.
- Stock kernel compatibility remains unverified.

## Open physical gates

- Authorized execution environment.
- Stable replacement SD.
- Independent process execution.
- PID/PPID and exit status evidence.
- Stock gaming regression.

## Safety and rollback

No deployment performed.
No NOR or original SD writes.
No vendor lifecycle calls.
No binaries committed.

Artifacts remain outside the repository.
Revert this documentation commit if necessary.
