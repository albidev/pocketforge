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
| RAM | Live DT 47.57 MiB, Linux MemTotal 42.15 MiB | 256 MiB declared | Physical capacity and AVP ownership unknown |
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

- Stable replacement SD baseline (B09-M scoped PASS; see acceptance below).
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

## B09 — independent execution readiness (2026-12-13)

S05 current SDK software candidate on #111 (head `f6530d7`) passed CI #1013 and Native Launcher #147. No physical native launcher, ownership provider or target boot image is validated.

External reference review: [NZEUS Deck](https://github.com/nzeuslab/nzeus-deck) documents independent Linux on the V2.7 HC16E3100V20 clone; its stated target does not establish V3.0 compatibility. [r36sx-hclinux](https://github.com/ozkaoz/r36sx-hclinux/blob/main/docs/ARCHITECTURE.md) documents a V2.6 E3100 board with separate Linux/AVP memory ownership and panel-specific hardware. Both are comparative references only. The stock DTB board name alone is not sufficient to select an image. No external installer, boot packaging or firmware modification is approved.

B09 gate: confirm the physical PCB revision and markings from existing or new photographs; verify an actual replacement-media baseline independently of the Connected acceptance; if safe UART access is available, collect passive boot logs after verified pinout and electrical levels. Record only observed hardware identifiers and boot milestones. Keep the two static RAM profiles distinct from measured RAM. Do not infer a supported boot path from a reference port. See RUNBOOK.md.

### B09-M media-first disposition

Maintainer reports a separate SanDisk 32 GB microSD available and UART hardware unavailable (2026-12-13). Prioritize read-only identification and a separately authorized, unchanged stock replacement-media baseline on the SanDisk. Preserve the original SD and retained Bliksem R2.2c18 candidate. Card availability is not proof of capacity, identity, integrity or boot stability. UART capture deferred; bootloader policy, AVP ownership and native startup remain unresolved. See RUNBOOK.md, B09-M.

### B09-M scoped physical acceptance

2026-12-13: maintainer-reported factory image source checksum and image-sized readback PASS on separate SanDisk 32 GB (31,914,983,424 bytes reported by host). Physical checklist 8/8 PASS: five cold boots, menu navigation, stock game launch and return. Replacement-media baseline gate satisfied for these trials; not a claim of long-term reliability or custom boot compatibility. UART, supported native startup and RAM/AVP ownership remain unresolved. No new image or physical deployment approved.

### B09 without UART — 2026-12-17

The [physical lab handoff](../../../docs/HC1600_HARDWARE_LAB.md#hardware-identity-and-platform)
records PCB silkscreen R36S-V3.0 dated 2026.07.20. No independent chip or panel
marking confirmation from the exterior photos. The [TreeFrogUI compatibility guide](https://tzubertowski.github.io/TreeFrogUI/guides/r36s-clones/)
warns against applying its V2.7 setup on R36SX V3.0. This is a compatibility
warning, not proof our PCB is that variant. No supported independent boot route
established. [B09 R1](b09/README.md) targets Linux-visible evidence under stock
only. Offline tests do not establish active DT memory, AVP ownership, early boot
policy, physical input or launch authority. UART deferred.

### B09 R1 physical observation — 2026-12-17

[SanDisk stock snapshot](b09/README.md#physical-snapshot-on-2026-12-17)
shows the smaller DT range `0x02f91e50` and Linux MemTotal 43,160 KiB.
The 175.57 MiB range in the primary static DTB is unsuitable as an assumption
for this session. Stock content-mode display observed. The maintainer reports
[5/5 stock integration checks passed](b09/README.md#physical-acceptance-on-2026-12-17).
Independent boot,
loaded DTB identity, physical capacity and AVP boundaries remain open.
