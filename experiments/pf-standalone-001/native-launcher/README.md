# PocketForge Native Launcher R0

Experimental standalone Linux launcher for HC1600/MIPS32r2.

## Status

Software checkpoint: PASS.
Physical execution: NOT VALIDATED.

## Architecture

- Existing PocketForge SDK application runner.
- R1 launcher UI and catalog integration.
- Portable RGB565 and XRGB8888 conversion.
- Bounds-checked framebuffer blitter.
- Linux fbdev adapter.
- Read-only stock input IPC adapter.
- Simulated end-to-end application lifecycle.

No Libretro frontend is required by the standalone executable.
The native input adapter still requires the stock input producer.

## Build prerequisites

- Prepared PF-LAUNCHER-001 R1 SDK snapshot.
- R1 catalog test fixture.
- Python 3 and Clang on the host.
- pocketforge-mips:dev Docker image.

## Build and test

    make clean
    make prepare
    make test-host

Run make test-qemu inside the MIPS toolchain container.

The preparation script applies an isolated SDK enum collision
workaround without modifying the original SDK snapshot.

## Verified evidence

- Clean build: PASS.
- Four reproducible MIPS artifact hashes.
- Host/MIPS frame parity: 13/13.
- Pixel conversion: 12/12.
- Invalid framebuffer geometry rejection: 6/6.
- Framebuffer adapter failure paths: PASS.
- Native input regression groups: 7/7.
- End-to-end lifecycle reference frames: 7/7.
- Input and presentation failure propagation: PASS.
- Runner termination in STOPPED state: PASS.
- Non-executable ELF stack: PASS.

## Open gates

- Actual framebuffer geometry and pixel format.
- Display ownership and stock service coexistence.
- Physical input producer liveness.
- Full converted framebuffer golden hashes.
- Physical interactive execution.
- Autonomous SD boot.
- Fresh-clone prerequisite automation.
- Upstream SDK enum collision resolution.

The interactive executable currently exposes a gated
integration checkpoint, not a physical interactive runtime.

Do not deploy the framebuffer launcher until display ownership
and hardware compatibility have been established.

No NOR or original SD writes are authorized.

## Coordinated native runtime

The native runtime integrates the existing SDK foreground
coordinator with the application frame runner.

Implemented:

- Resource lease guard with FREE, HELD and UNCERTAIN states.
- Fail-closed behavior after unsuccessful resource release.
- Checked framebuffer cleanup.
- Non-blocking application event dispatch.
- Executable simulated native launcher.
- Native input mapping and RGB565 framebuffer rendering.
- Automated host and MIPS golden regressions.

Reported local validation:

- Resource guard: 7/7.
- Runtime coordinator integration: 8/8.
- Coordinated launcher golden frames: 13/13.
- End-to-end acquisition, input, presentation and release
  fault injection: PASS.
- Full host and MIPS regression: PASS.

Physical display ownership remains unverified.
The simulated executable does not access physical devices.
Logical launcher restoration is not proof of physical
resource restoration.

Remote CI and physical acceptance remain separate gates.


## Current SDK lane — standalone continuation

The historical R0 pinned SDK and boot reproducibility artifacts remain unchanged.
The new targets `make test-current-sdk-host` and `make test-current-sdk-qemu` build the existing coordinated native runtime and independent evdev backend directly against the current repository SDK, without stock input IPC. They use the existing simulated framebuffer/input backend; current Connected status screens have no hardware backend and explicit refresh fails unavailable. No auto polling or stock supervisor startup is enabled. Original HEAD `d198bdb` passed CI and Native Launcher workflows; reconciliation HEAD `5f5a0c3` passed CI and Native Launcher workflows. Physical execution remains gated on a supported boot path, display/input ownership and target compatibility.

Stock polling work is now frozen after opt-in R2.2c18 (#115, 5d6a520), CI 15/15 and maintainer physical 7/7 PASS. The experimental SD retains R2.2c18 by owner decision; R2.2b remains the rollback option; supervisor/client architecture has passed synthetic stock-loader QEMU acceptance. The independent runtime is the continuation target, not a reason to repeat the stock synthetic gates. Actual native service lifetime, USB identity/ownership and physical acceptance remain open.

### S02-R2 — read-only capability preflight

`make test-current-sdk-preflight-qemu` builds the new static MIPS candidate and checks synthetic framebuffer geometry, candidate key map validity, invalid device rejection, CLI rejection and non-executable stack. It does not modify the historical B07 artifact manifest. CI and Native Launcher workflows PASS on `b8d0e1a`.

`native-current-preflight-mipsel --check` uses synthetic data only. The optional `--probe FB_PATH EVENT_PATH` requires explicitly identified absolute paths and queries framebuffer metadata and the existing evdev candidate key capabilities read-only. No mmap, frame presentation, input event polling, exclusive grab, USB or stock IPC. Return 0 means both compatibility checks passed, 1 means a capability query/check failed, 2 means invalid arguments. A successful probe is NOT proof of physical mapping, exclusive resource ownership, independent startup, or interactive execution.

REA-055 observed no /dev/input in the stock runtime. Do not assume evdev exists on the target. An independently supported execution route and explicit approval are required before running the probe on hardware. No boot changes, physical deployment or SD writes are authorized by this slice.

### S03 — Linux interactive adapter composition

The current SDK runtime can now call the existing Linux evdev and fbdev presentation adapters through `pf_current_linux_ops`. A separate platform owner must provide acquire/release callbacks and validated device objects; a missing owner denies resource acquisition. Both resources must be held before polling or rendering. Release failure latches uncertainty and forbids reacquisition. The provider owns physical opening, exclusive ownership evidence, restoration and cleanup; this slice deliberately does not implement a physical provider or expose a hardware-run flag.

`make test-current-linux-qemu` links the actual runtime and Linux adapter functions and exercises synthetic pipe input and an in-memory framebuffer through seven lifecycle scenarios: normal exit, missing owner, partial acquisition denial, invalid framebuffer, malformed input, uncertain release and cancellation. The historical R0/B07 lane remains unchanged. CI and Native Launcher workflows PASS on `e87ce64`. No SD writes, physical execution, real foreground transfer or boot changes.

### S04 — transactional resource ownership

`pf_current_owner_ops` supplies the resource callback interface accepted by the current Linux composition. A future platform provider must implement claim, attach, detach and restore with explicit OK, clean denial or uncertainty outcomes. Claim precedes device attachment; clean attachment failure restores ownership; uncertain attachment never triggers speculative restoration. Detach must succeed before restoration. An uncertain result blocks all new acquisitions for that session, while other held resources can still be released. The tests verify callback order, no duplicate release, partial rollback and five uncertainty paths on host and MIPS.

This is a software ownership transaction, not a physical provider. No stock process termination, device ownership inference, framebuffer writes or boot hook. Physical implementation requires a supported launch/return path, board identity, independent input discovery and display ownership evidence. See ../boot/README.md and ../boot/HARDWARE_COMPATIBILITY.md. The B07 QEMU Malta boot does not establish those gates. CI and Native Launcher workflows PASS on `3592a78`.

### S05 — integrated native candidate and manifest

The Linux composition test now uses the S04 transactional owner instead of a separate boolean fake. Eight synthetic cases exercise the combined current SDK, coordinator, resource guard, transaction, evdev and fbdev presentation path. In particular, uncertain attachment must neither present frames nor restore the uncertain resource, and must deny reacquisition even when the coordinator has logically returned to idle. The platform callbacks remain synthetic.

Run `make current-candidate-manifest` in the existing MIPS toolchain after bootstrap. It runs the existing current SDK, preflight, Linux composition and ownership QEMU tests, checks static ELF program headers/non-executable stack, then creates and verifies `build/CURRENT_CANDIDATE_SHA256SUMS` for the three separate binaries. No changes to historical B07 artifact names or manifest. CI #1013 and Native Launcher #147 PASS on `f6530d7`.

This is a non-deployable software candidate: the launcher uses scripted synthetic input, the preflight is read-only, and the Linux composition is a test executable. No physical owner, launch route, boot image or SD operation is provided. A supported HC1600 execution environment is the next physical gate; see ../boot/HARDWARE_COMPATIBILITY.md. Do not equate synthetic lifecycle success with a physical launcher.

Next: PF-BOOT B09 read-only hardware evidence, not further synthetic adapter slices. See ../boot/RUNBOOK.md.
