# PF-EMU-001 — Emulator Runtime R0

## Objective

Validate a standalone Libretro frontend on host and
MIPS32r2 without depending on the stock frontend.

## Baseline

- Native Launcher: e92222f
- Core: existing PocketForge PF-000
- Libretro API: v1
- Target: MIPS32r2 little-endian, O32, hard float
- Static executable with non-executable stack requested

## Validated capabilities

- Core initialization, no-content loading and shutdown.
- RGB565 negotiation.
- 320x240 to 640x480 integer scaling.
- Exhaustive RGB565 round-trip validation.
- Full framebuffer pixel and hash parity.
- Shared R1 native digital input mapping.
- All 65536 physical input combinations.
- Simultaneous and held digital buttons.
- PCM stereo ring buffer and audio callbacks.
- Exact 60 FPS deadline arithmetic.
- POSIX monotonic clock and paced core execution.
- Host sanitizer and MIPS/QEMU regression parity.
- Golden fixtures and artifact SHA-256 evidence.

## Reproduction

From this directory:

    make bootstrap
    make golden-host

From the repository root:

    docker run --rm \
      -v "$PWD:/work" \
      -w /work/experiments/pf-standalone-001/emulator-runtime \
      pocketforge-mips:dev \
      make golden-qemu

## Limitations

- PF-000 is a diagnostic core, not a game emulator.
- Core linkage is static.
- No commercial ROMs or vendor binaries are included.
- Framebuffer and input are simulated.
- Audio callbacks are tested with synthetic PCM.
- No physical audio output or resampling.
- Fixed 60 FPS pacing.
- Sustained hardware performance is unverified.
- No late-frame recovery policy.
- No physical display or input ownership.
- No live IPC input integration.
- Gaming Play integration remains pending.

## Safety

No writes to the original SD card or NOR.
Physical execution requires a separate hardware gate.

## Next milestone

E08: coordinated emulator resource lifecycle.
E09: Gaming Play and launcher restoration.
E10: physical hardware acceptance.
