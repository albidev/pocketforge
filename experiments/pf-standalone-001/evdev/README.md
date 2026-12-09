# PF-EVDEV-001 — Independent Linux Input HAL

Experimental Linux evdev backend for PocketForge standalone.

## Architecture

- Portable input event decoder.
- Validated one-to-one button mapping.
- Existing R1 navigation state machine.
- Non-blocking Linux evdev adapter.
- Native runtime input bridge.
- Simulated framebuffer integration.

The existing H.OS IPC backend remains unchanged.

## Acceptance

- Portable decoder: 9/9 on host and MIPS.
- Mapping validation: 7/7 on host and MIPS.
- Navigation bridge: 10/10 on host and MIPS.
- Linux adapter: 15/15 on MIPS.
- Launcher golden frame parity: 13/13.
- Runtime fault injection: 4/4.
- Legacy IPC regression: PASS.
- Legacy IPC adapter symbols absent from evdev executable.

## Build and regression

From the sibling native-launcher directory,
after the existing SDK bootstrap:

    make test-evdev-host HOST_CC=clang

Inside the MIPS toolchain container:

    make test-evdev-qemu

The standard test-host and test-qemu targets
also include the evdev regression suite.

## Safety and lifecycle

- Read-only, non-blocking device access.
- No exclusive device grab.
- Explicit mapping validation.
- Bounded polling work.
- Navigation disarmed after dropped events.
- State recovery through EVIOCGKEY.
- Caller closes the device after terminal errors.

## Open hardware gates

- Physical device discovery and identification.
- Verified board-specific keycodes.
- Successful ioctl execution on a real evdev device.
- Queued-event consistency during resynchronization.
- EINTR and ENODEV fault coverage.
- Physical resource acquisition and release.
- Interactive launcher acceptance on the target board.

The integration executable uses synthetic Linux
input events and a RAM framebuffer. It is not
a physical hardware acceptance result.

No NOR or original SD writes are authorized.
