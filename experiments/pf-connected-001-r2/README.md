# PF-CONNECTED-001 R2.0 — Shared Connected UI and local USB discovery

Candidate derived from R1 core lifecycle and input; R1 source checkpoint stays unchanged. Uses the shared SDK in this commit, not a copied Connected screen. Reuses `pf_connected_menu_input/draw` and existing launcher attachment. An optional discovery-only state gates all configuration, pairing and remote actions; desktop default remains unchanged. The adapter is independent of Libretro and can be reused by the standalone Linux runtime.

Only the Diagnostics entry is enabled. A enters/refreshes; B returns through the existing menu. Inventory scans at most 128 directory entries per pass, at most 16 matching candidate names, and eight ACM node paths. No serial node is opened, no commands sent, no module loaded, no network access or writes. The shared Espressif VID/PID is a candidate, not an ESP32-S3 identity proof. CDC binding and ACM path existence are independent observations; no node ownership or transport claim. Missing sysfs and incomplete metadata remain unavailable/unknown. Discovery runs on explicit UI action, not every frame; hardware latency is unverified.

Host and QEMU fixtures are synthetic. CI builds the candidate and runs the existing launcher/catalog tests against the current SDK with the optional adapter detached, plus attached Connected navigation/refresh/reset tests. This is not a byte-for-byte comparison to the historical R1 SDK. Cross-build output and ELF inspection are not stock libc acceptance.

No deployment helper or authorization in this slice. Before physical trial verify actual installed core and SD identity, stable replacement media, stock libc imports/ISA, candidate hash, rollback and explicit approval. Never write original SD or NOR. Serial transport, live network status, authorization review and full gaming regression remain open.

CI follow-up: initial host compile warning fixed in `48e8224`; all seven host inventory fixtures, launcher/catalog parity against current SDK, and Connected UI host tests subsequently passed. MIPS candidate compiled, but the first QEMU inventory assertion failed before reporting its case. This follow-up addresses possible O32 directory inode overflow with the Linux large-inode directory interface and adds actual/expected fixture reporting. The exact failing case and root cause were not captured by the original assertion; QEMU rerun and stock libc import audit remain required.

## R2.1a follow-up

Read-only CDC interface class/subclass, driver registration and sysfs module-entry evidence extend the existing view to seven rows. Absence of sysfs module evidence does not establish missing kernel support. No serial opening or driver loading; audio unchanged. See [physical checkpoint](../../docs/PF_CONNECTED_001.md). Host/MIPS CI and physical retest pending for R2.1a.

## R2.1b follow-up

Second Diagnostics page uses LEFT/RIGHT. It checks USBFS root, single-candidate bus/device metadata, corresponding path, advisory access and bounded sysfs descriptor header. No USB device opens or transfers. Eight additional synthetic cases; host/MIPS CI and hardware retest pending. See [checkpoint](../../docs/PF_CONNECTED_001.md).

## R2.1c1 follow-up

Third page: explicit A reads only the cached 18-byte device descriptor from a verified local USB character node and closes the handle. No writes, USB commands or interface claims. Synthetic rejection and header matching cases; positive character-device result requires hardware. New libc imports must pass stock audit. See [checkpoint](../../docs/PF_CONNECTED_001.md).

R2.1c1 original candidate rejected by stock audit at `fstat64@GLIBC_2.33`. Compatibility fix retains pre/post-open validation; cross-build version ceiling and stock audit both required. See [ABI checkpoint](../../docs/PF_CONNECTED_001.md#r21c1-stock-abi-rejection--2026-12-10).

## R2.1c2 follow-up

Fourth page, explicit A: one standard device descriptor IN request only, after fresh candidate, node and cached-header validation. No generic request API or serial payload. Read/write handle required by USBFS control API; no write syscall, configuration or interface claims. See physical checkpoint and limits in [PF-CONNECTED-001](../../docs/PF_CONNECTED_001.md). CI, new stock audit and physical retest pending.

## R2.1c4 follow-up

Fifth page: one fixed local LED diagnostic on explicit A, exact ACK, interface release and handle close; visual observation required. No generic payload interface, no network/remote functions. Existing firmware LED Lab validated on Mac. See [checkpoint](../../docs/PF_CONNECTED_001.md). PR #73 CI 15/15, stock ABI audit and maintainer-reported physical acceptance 10/10 PASS. Deployment transcript and broader regressions remain open; see [physical checkpoint](../../docs/PF_CONNECTED_001.md#r21c4-physical-checkpoint--2026-12-10).


## R2.2a — Local ESP32 status view

See [R2.2a scope and acceptance](../../docs/PF_CONNECTED_R22A.md). Wi-Fi and Tailscale menu entries open the same read-only board-reported status page. No configuration or pairing action is enabled, and no R36S network access is provided. CI and physical acceptance pending.
