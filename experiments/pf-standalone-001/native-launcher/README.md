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
