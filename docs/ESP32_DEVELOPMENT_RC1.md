# PocketForge ESP32 Development RC1

Baseline: 0629f6bc8543f3be15c9d23b0c57b6db19f90668.
General CI #785 and ESP32 gateway #313 completed successfully.
Artifact: esp32s3-discovery from https://github.com/albidev/pocketforge/actions/runs/48109254290 .
This is a development candidate, not a production release. The protected variant is compile-only and must not be flashed.

## Phase A — Mac, read-only preflight
- Disconnect R36S; connect only the XIAO ESP32-S3 with a known data USB cable.
- Record USB enumeration (system_profiler SPUSBDataType), and serial devices (ls /dev/cu.*) before and after connection.
- Confirm the exact port and chip identity with esptool read-only chip_id and flash_id. Record existing security state with espefuse summary (read-only).
- Preserve existing flash contents where readable; verify backup size and SHA256. Stop if target identity, flash size, security state or recovery path is uncertain.
- Download the baseline artifact and record SHA256 of each file. Compare flasher_args.json to the target layout. Do not flash until the owner confirms the target and backup.

## Phase B — development firmware, after owner approval
- Use only the development artifact and its recorded flash layout. No erase-all, protected image, eFuse changes, or secure boot activation.
- Verify USB serial protocol at 115200: HELLO 1, CFG MODE, STATUS, NET STATUS, SCAN START/STATUS/GET.
- Use disposable Wi-Fi credentials and an isolated restricted test tailnet. Confirm reboot, association, IP, interactive pairing and reconnect. Do not use production credentials or public endpoints.
- Record pass/fail and sanitized logs; never record pairing URLs, keys or passwords.

## Phase C — R36S integration
- Verify physical USB host enumeration and serial access before runtime integration.
- Preserve original SD and NOR. Use a separate development SD.
- Verify input/display lifecycle, reconnect and gaming regressions. Do not claim physical integration from QEMU results.

## Open production gates
See ESP32_SECURITY_RELEASE_GATE.md. V2 device proof is implemented and tested with simulated transport; independent cross-language vectors, injected RNG failure, real serial dispatch, protected bootstrap, hardware security and authorized protected-mode pairing/profile mutations remain open. Hermes application authentication is not validated. No production secrets.

## Physical checkpoint — 2026-12-10

See [sanitized physical bring-up evidence](ESP32_RC1_PHYSICAL_2026-12-10.md). One XIAO ESP32-S3 passed development flash, boot, serial handshake, Wi-Fi scan, Wi-Fi-only provisioning with a local CLI patch, and association/IP after power cycle (`NET 1 1 0`). The consolidated host CLI (PR #61, `0018f0f`) subsequently passed CI and physical provisioning/power-cycle regression; 90/90 sampled Wi-Fi/IP statuses remained `NET 1 1 0` over 178.5 seconds. Access-point-loss reconnect is deferred because the home access point cannot be interrupted. Interactive Tailnet login and device-reported online status (`STATUS ONLINE`, `NET 1 1 1`) subsequently passed. One power-cycle trial recovered Wi-Fi/IP at 8.1 s and Tailnet at 14.2 s from monitor start without a reported new login. The owner used an existing Tailnet rather than the prescribed isolated environment: isolation, authorization review, independent inventory and remote-service acceptance remain open. R36S and protected gates remain open; the firmware baseline is unchanged.

## Separate LED lab candidate (R2.1c3)

The RC1 baseline remains pinned. A separate opt-in development build (`PF_XIAO_LED_LAB=ON`) adds only a fixed user LED pulse diagnostic on XIAO ESP32-S3 GPIO21; no protected/default command change. See [R2.1c3](PF_CONNECTED_001.md#r21c3--local-visual-diagnostic-firmware-preparation). CI artifact is not flash authorization. Compare partition layout and app offset against the known baseline, back up first and require explicit approval; do not erase NVS or reflash protected/bootloader/partition components for this diagnostic. Validate on a direct Mac USB connection first. No console application transport or live LED observation yet.

LED Lab physical follow-up: PR #72 CI 15/15, maintainer reports app-only flash complete and direct Mac command/physical LED test PASS (five accepted requests, five concurrent BUSY replies), post-flash NET 1 1 1. Keep this firmware baseline for the next local console diagnostic; no new flash needed. Full backup transcript and isolated network acceptance pending.
