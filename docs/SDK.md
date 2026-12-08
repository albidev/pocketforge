# Build an app with the PocketForge SDK

The public v0 headers for writing an in-process UI app live in `sdk/include/`. They may change
in source or binary layout before a stable SDK release.

| Header | Use |
|---|---|
| `pf_app.h` | Bind app state and callbacks, run a session or step one action |
| `pf_graphics.h` | Draw and hash a caller-owned RGB surface with stride in pixels |
| `pf_text.h` | Draw bitmap text, fit labels and right-align counts |
| `pf_input.h` | Use logical handheld actions independently of backend key codes |
| `pf_theme.h` | Use mode accents, palette, 640×480 surface and layout tokens |
| `pf_widgets.h` | Draw shared headers, footers and list rows, and move list focus |

The scoreboard in `apps/sample/sample.c` implements init, handle, draw and exit_requested.
Each backend supplies a surface, app state and input/presentation callbacks to `pf_app_run`.
The SDK initializes the app, presents each drawn frame and dispatches input until the app exits,
the input ends or a callback fails. `pf_app_frame` remains available for single stepping.
See the [app contract](contracts/APP.md) for ownership, return codes and re-entry rules.

## Desktop

From the repository root, build with a C11 compiler, SDL2 and pkg-config.

```sh
make sample-desktop
./build/sample-desktop
```

Up and Down select a player. Left and Right jump to the ends, as do Page Up and Page Down
(or Q and W). Enter or Z adds a point. Backspace, X or Escape exits. Y leaves the score
unchanged. Closing the sample window, SDL Quit and the exit keys end the process with code 0.
A video or input failure exits 1. Resizing the window preserves the logical aspect ratio.

## Scripted host and mipsel

```sh
make sample-headless
./build/sample-headless 'DAB'
make test-sample
```

`DAB` prints three hashes for the opening scoreboard, selecting player two and adding a point.
B exits before drawing. Quote scripts containing `<` or `>` so the shell passes them literally.
After a deliberate visual change, `make sample-golden` regenerates
`tests/fixtures/sample/frames.txt` from the host runner. Review the visual change and hash diff.
With SDL2 installed, `make test-sample-desktop` compares native and double-size SDL readbacks
with that same fixture.

To build and run just the sample suite in the pinned toolchain image, use the repository root
as the container working directory.

```sh
docker run --rm -v "$PWD:/work" -w /work pocketforge-mips:dev make test-sample-mipsel
```

The full `make test-sdk-mipsel` target includes this run. It links three static cross binaries:
`headless`, `headless-unbuffered` (test-only stdout error checks) and `sample-test`.
The host shell in the container drives the mipsel headless executable and lifecycle tests through
qemu-user with the Makefile's `QEMU_CPU=74Kf`. At `acbb4da` the [pinned CI job][q27-mips]
verified all 13 toolchain lock entries, ran `headless` and `sample-test` under `qemu-mipsel`
and matched the shared 16-frame fixture. The lifecycle suite passed 12/12 phase/events.
At `dab4db0` the [pinned CI job][q27-mips-r8] ran all three and passed the three stdout error
cases. A02 has desktop and QEMU evidence at those revisions. Device execution, framebuffer, input
and ABI validation remain open. See the [toolchain guide](TOOLCHAIN.md).

[q27-mips]: https://github.com/albidev/pocketforge/actions/runs/48065347856/job/147473845595
[q27-mips-r8]: https://github.com/albidev/pocketforge/actions/runs/48079847793/job/147524602460
