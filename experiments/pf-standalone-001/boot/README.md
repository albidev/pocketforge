# PF-BOOT-001 — Independent Linux Boot

Status: Virtual acceptance PASS.
Physical hardware acceptance PENDING.

## Objective

Establish an independent PocketForge Linux environment
without relying on H.OS or the stock application runtime.

## Validated baseline

- Linux 7.2.0-rc5, upstream revision 60c6f073a.
- MIPS32r2 little-endian, O32 ABI.
- HC16xx reference kernel compilation.
- HC16xx kernel with embedded R0 initramfs.
- QEMU Malta system-mode boot.
- PocketForge init R0 and R1 running as PID 1.
- Native ELF child process execution.
- Native launcher execution.
- PF000 diagnostic Libretro core execution.
- Launcher and core golden frame parity.
- Artifact SHA-256 verification.

## Architecture

Linux kernel
  -> PocketForge init
  -> Native launcher
  -> Diagnostic emulator runtime

R1 executes diagnostic applications sequentially using
fork, execv and waitpid. It is not a production supervisor.

## Upstream

https://github.com/SiarheiVolkau/linux-hichip

The upstream kernel is maintained separately.
Kernel sources are not vendored into this experiment.

## Hardware findings

Target board: hc1600a@dbE3100v20.

- CPU: MIPS 74Kc.
- Display: 640x480, nominal 60 Hz.
- Stock framebuffer: declared 32 bpp.
- Stock UART reference: 0x18818600.
- Static memory lengths: 0x0af91e50 and 0x02f91e50.
- [B09 R1 stock session](b09/README.md#physical-snapshot-on-2026-12-17):
  live DT 0x00000000 + 0x02f91e50, Linux MemTotal 43,160 KiB.
- Vendor bootmem overlaps the declared Linux memory.
- AVP memory ownership remains unresolved.
- R63311 panel support has not been identified upstream.
- GPIO serializer compatibility remains unverified.

## Evidence

The evidence directory contains historical build
configurations, artifact hashes and regression logs.

Historical hashes identify observed artifacts.
They do not establish bit-for-bit build reproducibility.

Stock DTBs, vendor binaries, ROMs and SD images
are intentionally excluded.

## Hardware safety

- No NOR writes.
- No original SD writes.
- No vendor integrity bypass.
- No unverified memory ownership assumptions.
- No physical boot without a supported boot path.
- Preserve rollback and known-good artifacts.

## Open gates

- Reproducible build automation.
- Independent evdev input backend.
- Physical UART validation.
- AVP memory ownership.
- R36S-specific board support.
- Display and audio bring-up.
- Supported autonomous SD boot.

Virtual acceptance does not imply physical compatibility.
