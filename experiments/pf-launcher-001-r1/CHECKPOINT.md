# PF-LAUNCHER-001 R1 — Source checkpoint

Date: 2026-12-09
Track: PF-STANDALONE-001 / S00

## Provenance

Original source archive SHA-256:
5243de78cc03bc2d314e18822882b7e0c58420ce62350a47bebefd2973635067

Pinned SDK revision:
e93c23b3604520a60b532ffd5f6c9e108b0661ee

All 16 original source file hashes verified.
Original source files preserved unchanged.

## Validation

- macOS ARM64 / Apple Clang 17: PASS.
- MIPS GCC 12.2.0 / QEMU 7.2.22: PASS.
- Controls, IPC, launcher and catalog: PASS.
- SDK frame parity and RGB1555: PASS.
- Reset, unload and relaunch: PASS.
- MIPS shared object build and inspection: PASS.

## ELF

ELF32 LE, MIPS32r2, O32, hard float.
ET_DYN, libc.so.6, GLIBC_2.0 and GLIBC_2.2.

Rebuilt binary SHA-256:
150f890318d85ede9100397f04e036fdf0e14199a560e1dbe0d1d5c4c4652466

## Findings

- S00-F001: cross-toolchain image lacks native cc.
  Run host regression on macOS.
- S00-F002: cross-toolchain image lacks Python 3.
  Generate synthetic fixture on host.
- S00-F003: original source passes Apple Clang 17.
- S00-F004: original source passes MIPS/QEMU.
- S00-F005: rebuilt core requires only GLIBC_2.0
  and GLIBC_2.2.

## Open gates

Historical hardware acceptance is maintainer-reported.
Rebuilt binary identity against the previously tested
hardware artifact has not been established.

Standalone ELF execution remains unverified.
No new physical deployment performed.
No NOR or original SD writes.

## References

- PR #44: HC1600 hardware lab handoff.
- PR #46: PF-DIAG-004 source checkpoint.

## Rollback

This checkpoint is isolated from production sources.
Revert the checkpoint commit if necessary.
No firmware or device rollback is required.
