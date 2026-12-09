# PF-BOOT B08 - Hardware Compatibility Matrix

Date: 2026-12-09
Target: R36S-V3.0 / HC1600A / dbE3100v20
Reference: upstream SF3000
Kernel revision: 60c6f073a30428ae437f431c2ccb1798e6a4fb8c

## Compatibility matrix

| Subsystem | R36S target | SF3000 reference | Physical gate |
|---|---|---|---|
| CPU | MIPS 74Kc, MIPS32r2 LE | HC16xx family | Pending |
| ABI | O32, hard float | MIPS cross build | Pending native ELF |
| RAM | 175.6 MiB declared | 256 MiB declared | Pending |
| AVP | Memory ownership unresolved | Target compatibility unknown | Blocked |
| UART | UART1, 115200 declared | SoC UART support | Pending |
| MMC | 4-bit, up to 20 MHz | 4-bit, up to 25 MHz | Pending |
| Display | R63311, 640x480 | GC9503X, 480x854 | Pending |
| Framebuffer | 32 bpp declared | DRM reference drivers | Pending |
| GPIO serializer | Clock/data configuration observed | Driver available | Pending |
| Digital input | Stock IPC tested | Linux input subsystem | Native pending |
| Evdev | Not found under stock runtime | Kernel support available | Pending |
| Analog | Digital aliases observed | Unknown target capability | Pending |
| Audio | Stock gaming works | Target driver unverified | Pending |
| USB | No enumeration established | SoC controllers available | Pending |
| Power | Stock sleep/shutdown observed | Target ownership unverified | Pending |
| Bootloader | Identity and loading policy unknown | Compatibility unknown | Blocked |

## Evidence

All four local DTB/DTS hashes verified against
evidence/BOARD_SHA256SUMS.

- Static configuration does not establish live hardware state.
- Reference kernel compilation is not target compatibility.
- QEMU acceptance is not physical hardware acceptance.
- Stock DTB/DTS files remain outside the repository.

## P0 gates

- Stable replacement SD baseline.
- Verified UART electrical characteristics and pinout.
- Passive boot log acquisition.
- Bootloader identity and supported boot policy.
- RAM and AVP ownership.
- Authorized native execution environment.

## P1 gates

- Framebuffer geometry and pixel format.
- Input identity and physical mapping.
- Display ownership and restoration.
- Storage and filesystem validation.

## P2 gates

- Audio, USB and power management.
- Performance and gaming regression.

## Safety

No NOR writes.
No original SD writes.
No integrity bypass.
No automatic physical deployment.

The reference kernel is not an approved R36S image.
