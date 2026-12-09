# PF-INTEGRATION-001 — ESP32 gateway source integration

- Target baseline: `1d842340b74a3168902c4d713b609d9300901cc0` (`main`).
- Feature baseline: `e9f077d5a468cfdffee511107cbe1c4fd0a2dc02` (`feat/esp32-tailnet-gateway`).
- Common ancestor: `548c463018b4832cb67c2b939eadb539f00d2cba`.
- Staging branch: `integration/esp32-tailnet-gateway`. Supersedes [draft #50](https://github.com/albidev/pocketforge/pull/50), which targeted staging from the protected source history.
- Strategy: two-parent merge, current `main` first and the exact feature tip second. The remote staging branch was already at `main`. With 329 feature-only and 437 main-only commits, replay would repeatedly collide with launcher changes and replace feature commit identities; the merge resolves the final trees once and retains both histories. No rebase or force-push.
- Backup: create-only annotated tag `backup/esp32-tailnet-gateway/e9f077d5a468cfdffee511107cbe1c4fd0a2dc02` (keep the original source branch as well).

## Conflict resolution

| Path | Main behavior / conflict cause | Feature behavior | Resolution and regression evidence |
| --- | --- | --- | --- |
| `Makefile` | Split portable launcher, persistent store and SDL/standalone runtime; save/trace/frame gates | Base graphics plus Connected/QR/keyboard and a single older SDL entry point | Add only portable UI to `LAUNCHER_SRC`; keep SDK file-symbol and frame checks; link serial worker in desktop adapter, crypto only with `PF_SECURE_CLIENT=1`; retain existing targets and add PTY coverage. |
| `apps/graphics-demo/desktop.c` | `pf_desktop_run`, options, registry, favorites, Play/POSIX lease lifecycle, SDL event and cleanup ownership | Older `main` directly owned serial worker, Connected snapshots and masked owner entry | Keep current event loop and lifecycle, with an opt-in adapter tick after events; main thread does not exchange serial messages. PTY test, SDL dummy Play and host trace oracle cover the boundary. |
| `sdk/include/pf_launcher.h` | Public launcher fields and stable screen enum; portable state snapshots | Embedded a large credential-bearing Connected menu before the old members | Append one borrowed, optional pointer, preserving existing members and enum values; avoid copying secrets into screen/draw snapshots. Existing source users must rebuild; no binary ABI claim for `pf_launcher`. |
| `sdk/src/launcher.c` | Main has normalized draw split, Applications routing, saved lists and foreground Play | Older normalization/copy, Connected input and rendering | Keep main validation/draw/route logic; dispatch only an attached Connected menu, otherwise keep the old Mode screen. Launcher tests retain existing goldens and test opt-in Back/navigation. |
| `tests/launcher_test.c` | Auto-merged; default Connected originally exited with one B | New test expected a submenu in the default path | Preserve the default test and test the submenu separately with explicit state attachment. |

Main's `.github/workflows/ci.yml`, standalone engine, app sample, platform toolchain and storage/packaging implementations are unchanged. Vendored QR source remains byte-for-byte unchanged from the feature, including its original whitespace. The dedicated ESP32 workflow also covers changes to the host adapter, shared SDK, relevant tests and toolchain.

## Opt-in and boundaries

Default `make desktop` has no ESP-IDF or mbedTLS dependency. No configuration is loaded or device discovered automatically. Only an explicit nonempty `PF_GATEWAY_DEVICE` opts the desktop into lab Connected settings. Use only a separately selected lab target and disposable credentials. No pairing or mutation is automatic. `PF_GATEWAY_PROTECTED=1` requires a binary built with `PF_SECURE_CLIENT=1`; unsupported or invalid protected-mode settings do not fall back to lab provisioning. The protected build is for software testing, not for flashing. The desktop trace omits Connected frames/actions when the adapter is enabled, including the pairing and credential entry views.

The worker exclusively owns the serial client and one request. A missing or unresponsive device does not stall rendering or prevent backing out. Leaving the view discards stale snapshots; it does not cancel an already submitted device operation or retry a mutation. No new polling is scheduled during foreground Play. An already submitted exchange may finish in the background; process shutdown may wait for the bounded serial request. This is not a native R36S driver or proof of the stock runtime's USB/lifecycle behavior.

## Evidence and gates

- Branch protection requires `test (ubuntu-latest, 3.11)`, `test (ubuntu-latest, 3.13)`, `c-host (ubuntu-latest)`, `desktop-build`, and `mipsel-qemu`, on current `main`. Also require all eight jobs of the ESP32 gateway workflow on the candidate. See the integration PR for exact run IDs/results.
- The workflow exercises discovery and protected ESP32-S3 builds with ESP-IDF 5.3.3, the protected configuration assertions, synthetic encrypted bootstrap, host and MIPS/QEMU protocol/crypto suites, strict TLS negatives, and the optional secure desktop build. ESP-IDF image and ESP32-S3 component resolution are pinned. The protected build publishes no flash artifacts.
- ESP32-S3 is the baseline target. ESP32-C3 development compile is exploratory only; the S3 flash/PSRAM, partitions and security assumptions do not qualify another board. A compile or emulator result does not validate physical hardware.
- Protected source retains the V2 device challenge proof, separate key domains and envelope checks. This is possession of provisioned key material, not proof of board identity or live-relay resistance. Unencrypted development NVS is unsafe for production credentials. TLS reachability does not authenticate Hermes, and protected mutation authorization, clock/bootstrap and device-specific key provisioning still require the [security gate](ESP32_SECURITY_RELEASE_GATE.md).
- **Software source candidate:** tracked separately from merge approval and hardware. **Hardware validated:** no. ESP32-S3, ESP32-C3 and R36S operation have not been tested on physical devices in this integration. **Production release ready:** no.
- **Merge blocker:** the existing security gate requires physical R36S runtime integration and full gaming regression before merge; keep the draft until there is approved evidence. Follow the [RC1 lab gates](ESP32_DEVELOPMENT_RC1.md); nothing here authorizes flashing, provisioning, touching original SD/NOR, or enabling eFuses/flash protection.

## Rollback

Before merge, abandon the draft or use the unchanged `main`; leave source and backup refs intact. At runtime, stop the test application and unset `PF_GATEWAY_DEVICE` and `PF_GATEWAY_PROTECTED` to restore the stock offline desktop behavior. This does not undo an already authorized device-side mutation. If later merged and a rollback is needed, open a separate PR reverting the GitHub merge commit relative to its main parent (`git revert -m 1` on a new branch). Re-run main gates. No history rewrites or automated hardware rollback.
