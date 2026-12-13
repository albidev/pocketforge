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
The new targets `make test-current-sdk-host` and `make test-current-sdk-qemu` build the existing coordinated native runtime and independent evdev backend directly against the current repository SDK, without stock input IPC. They use the existing simulated framebuffer/input backend; current Connected status screens have no hardware backend and explicit refresh fails unavailable. No auto polling or stock supervisor startup is enabled. Original HEAD `d198bdb` passed CI and Native Launcher workflows; reconciliation CI pending. Physical execution remains gated on a supported boot path, display/input ownership and target compatibility.

Stock polling work is now frozen after opt-in R2.2c18 (#115, 5d6a520), CI 15/15 and maintainer physical 7/7 PASS. The experimental SD retains R2.2c18 by owner decision; R2.2b remains the rollback option; supervisor/client architecture has passed synthetic stock-loader QEMU acceptance. The independent runtime is the continuation target, not a reason to repeat the stock synthetic gates. Actual native service lifetime, USB identity/ownership and physical acceptance remain open.
