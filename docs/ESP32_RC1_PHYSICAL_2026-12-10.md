# ESP32 Development RC1 — physical bring-up (2026-12-10)

Task: PF-ESP-HW-001 / PF-ESP-CLI-001. Scope: one Seeed XIAO ESP32-S3 connected directly to a Mac. Evidence is maintainer-reported terminal output, not a new physical run by the PR author.

## Identity and artifact

- Firmware source baseline: `0629f6bc8543f3be15c9d23b0c57b6db19f90668`; [CI artifact esp32s3-discovery](https://github.com/albidev/pocketforge/actions/runs/48109254290), ESP-IDF 5.3.3.
- ESP32-S3 QFN56 revision v0.2, 240 MHz, 8 MiB flash, 8 MiB embedded PSRAM, USB Serial/JTAG. esptool 5.7.0. Secure Boot and Flash Encryption disabled. USB download enabled.
- Full original flash read: 8,388,608 bytes; local SHA-256 check PASS. Backup retained read-only outside the repository. Restore not exercised.
- Artifact local SHA-256 checks PASS; bootloader/application internal checksums and validation hashes PASS. Local hashes do not independently authenticate provenance.
- Bootloader 21,648 bytes at 0x0; partition table 3,072 bytes at 0x8000; application 1,104,464 bytes at 0x10000. 8 MiB, DIO, 80 MHz. Factory partition size 0x177000. All three writes reported hash verified. USB serial reappeared after reset. No erase-all or eFuse changes reported.

## Sanitized physical observations

| Check | Result |
| --- | --- |
| Bootloader loads application at 0x10000 | PASS |
| USB application RX/TX | PASS |
| HELLO 1 | OK 1 |
| CFG MODE | CFG DEVELOPMENT |
| STATUS before Wi-Fi setup | STATUS OFFLINE |
| NET STATUS before setup | NET 0 0 0 |
| SCAN START | OK SCAN |
| SCAN STATUS | SCAN 3 |
| Target SSID matched locally | PASS (RSSI -72 dBm, AUTH=4) |
| Wi-Fi-only provisioning with local Python patch | Configuration saved. Power cycle the ESP32. |
| NET STATUS after power cycle | NET 1 1 0 |
| Association, IP acquisition, configuration persistence across power cycle | PASS |

No SSID, MAC, password, pairing URL, private endpoint, dump or local environment file is included. The maintainer explicitly accepted the development credential-storage risk and used an owner-controlled home network rather than the prescribed isolated lab network. This is limited functional evidence, not acceptance of the security gate or a recommended production procedure.

## Findings and follow-ups

- Serial framing: interactive terminal input produced no response until a LF-delimited request; first Python request returned ERR FRAME, subsequent clean HELLO returned OK 1. Parser source rejects CR/control characters. The exact original terminal byte sequence was not captured; CR contamination remains an explanation, not a proven trace. Keep CRLF compatibility as a separate protocol decision.
- Console multiplexing: ESP-IDF Wi-Fi warnings appeared before NET responses. A host reader that consumes only one line can mistake a diagnostic for a reply.
- Legacy setup CLI required a service IP and port even for Wi-Fi-only setup; empty IP raised AddressValueError before opening serial. A local patch added optional Wi-Fi-only mode, used environment credentials and skipped interleaved diagnostics. The consolidated implementation is distinct from that locally exercised patch; its subsequent CI and physical retest passed (see below).
- Wi-Fi-only means no service endpoint mutation; it does not guarantee network isolation or prevent MicroLink initialization after Wi-Fi comes up. Separate Wi-Fi/MicroLink lifecycle remains a follow-up.
- Still open: disconnect/reconnect without power cycle, repeated boot/persistence trials, isolated Tailnet acceptance and authorization review (see functional pairing checkpoint below), secure provisioning and protected storage hardware validation, R36S USB host enumeration/serial permissions and gaming regression. No remote service or R36S validation claimed. No protected build flash authorization.

## Consolidated host CLI and Wi-Fi stability — 2026-12-10

Host source: `0018f0f3005c6b3b8ee202f61b683437b261683a` (PR #61, head `9ed7a6f8da18217599bba6b247250ba54542e4cd`). [General CI](https://github.com/albidev/pocketforge/actions/runs/48527608865), [Native Launcher](https://github.com/albidev/pocketforge/actions/runs/48527608927) and [ESP32 gateway CI](https://github.com/albidev/pocketforge/actions/runs/48527608818) all passed (14/14 checks). Firmware remained the original Development RC1.

| Physical check (maintainer-reported) | Evidence | Result |
| --- | --- | --- |
| Consolidated CLI availability | `--wifi-only` shown by help at the merged commit | PASS |
| Consolidated Wi-Fi provisioning and power-cycle regression | `NET 1 0 0`, nine `NET 0 0 0`, then `NET 1 1 0`; `MAIN RC1 REGRESSION: PASS` | PASS |
| Recovery during startup | Wi-Fi/IP available at the eleventh reported sample without manual intervention | PASS for this trial |
| Steady-state Wi-Fi/IP status | 90/90 samples of `NET 1 1 0`, from 0.0 to 178.5 seconds, approximately two-second cadence | PASS |
| Serial status polling during steady-state test | 90 valid reported status replies | PASS |
| Recovery after deliberate access-point loss | Access point remained on; maintainer cannot interrupt home network | DEFERRED / not exercised |

The cause and precise duration of the transient startup loss are unknown; the first regression log has no timestamps. The stability result is sampled status, not proof of continuous packet delivery or long-term reliability. No Tailnet connection was reported during the Wi-Fi-only test. No new firmware flash, eFuse modification or R36S operation was reported.

## Tailnet interactive pairing and power-cycle persistence — 2026-12-10

Same physical XIAO ESP32-S3 and unchanged Development RC1 firmware. Maintainer-reported evidence only. Before pairing, USB handshake returned `OK 1`, gateway status `STATUS OFFLINE`, and network status `NET 1 1 0`. The maintainer reported successful interactive login for the expected gateway device; subsequent serial checks returned `OK 1`, `STATUS ONLINE`, and `NET 1 1 1`.

| Physical check | Evidence | Result |
| --- | --- | --- |
| Interactive login | Owner reports successful login confirmation | PASS |
| Gateway online status | `STATUS ONLINE` | PASS |
| Tailnet connection status | `NET 1 1 1` | PASS (device-reported) |
| Power-cycle recovery without new login | See samples below; `TAILNET PERSISTENCE: PASS` | PASS for one reported trial |

Sanitized post-power-cycle serial observations:

```text
[0.0s] NET 0 0 0
[2.0s] NET 0 0 0
[4.0s] NET 0 0 0
[6.0s] NET 0 0 0
[8.1s] NET 1 1 0
[10.1s] NET 1 1 0
[12.2s] NET 1 1 0
[14.2s] NET 1 1 1
TAILNET PERSISTENCE: PASS
```

Times are relative to the serial monitor start, not physical power-on; sampling interval approximately two seconds. Wi-Fi/IP was first reported ready at 8.1 s and Tailnet online at 14.2 s. The observed interval between those samples is 6.1 s. No new interactive login was reported. This establishes functional recovery in the reported trial, not independent proof of device-key continuity, data-plane connectivity, long-term reliability or secure storage.

The device was enrolled in the owner's existing Tailnet, not the prescribed isolated test Tailnet. No independent device inventory or access-policy review was supplied; isolation and authorization acceptance therefore remain OPEN. Do not treat successful enrollment as approval to access private services. No identity, Tailnet address, authentication URL or credentials are recorded. No production service access, protected firmware validation, R36S connection or new flash is claimed.

Next: review device authorization and keep remote service tests blocked until an isolated authorized environment is available. Read-only R36S USB discovery remains an independent hardware task, subject to existing media and power safety gates. Access-point-loss reconnect remains deferred; all protected and production release gates stay open.

## R36S OTG power and gateway visibility — 2026-12-10

Maintainer reports the XIAO ESP32-S3 disconnected from the Mac and connected to the R36S OTG port with the console running its existing launcher SD. Four observations passed: ESP32 powered, LED observable, console did not freeze/reboot, and menu/controls remained usable. The Mac Tailscale client subsequently listed the expected gateway as active with a direct connection and nonzero transmit/receive counters. Addresses, account identity and LAN details are omitted.

This is evidence of OTG power and gateway visibility in the reported session, not a measurement of current draw, endurance, USB data enumeration, serial availability, R36S application traffic or service authorization. No new deployment or storage write was reported. USB data and runtime integration remain unverified. Existing Tailnet isolation/authorization and protected firmware gates remain open.

Next candidate: [PF-CONNECTED-001](PF_CONNECTED_001.md), a read-only discovery view in a derivative of the existing R1 launcher. Preserve the existing working SD and original source checkpoint; no deployment before review, stock libc audit, verified replacement-media baseline and explicit approval.
