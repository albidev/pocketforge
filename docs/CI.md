# Continuous integration and required checks

CI is defined in `.github/workflows/ci.yml` and runs on pull requests, on pushes to `main` and on
manual dispatch. All jobs are offline apart from fetching packages, and none needs credentials,
ROMs, firmware or hardware.

A pushed branch without a pull request gets no CI run; open the PR (a draft is enough). Each PR
commit runs once, and a newer commit on the same PR cancels the older run. Before this change every
PR commit started two identical runs (push and pull request) that queued for the same macOS
runners; jobs that never got a runner ended `cancelled` with no steps and needed a rerun.

macOS runners are scarce, so each run uses one macOS job: `c-host (macos-latest)`. Its
`make check` also runs the Python suite with Python 3.11, so Python on macOS stays covered; the
stdlib-only Python matrix (3.11, 3.13) runs on Ubuntu. The `test (macos-latest, …)` checks no
longer exist and must not be required in branch protection.

| Job | Runner | Command | What it proves |
|---|---|---|---|
| `test (<os>, <python>)` | Ubuntu × Python 3.11, 3.13 | `python -m unittest discover -s tests -v`, `pf --help` | Host tooling, PFC1 compiler/validator, shared malformed corpus, fixture freshness |
| `c-host (<os>)` | Ubuntu (gcc), macOS (clang) | `make check PYTHON=python`, `make test-sanitize` | C SDK graphics/launcher/catalog, storage, runtime and Q16 transport tests with `-Wall -Wextra -Werror`, PFC1 golden + corpus, ASan + UBSan clean. See [TRANSPORT.md](contracts/TRANSPORT.md) for Q16's host-only trust contract. |
| `desktop-build` | Ubuntu | `make desktop test-desktop-frames` | SDL2 build and stack bounds |
| `desktop-build` | Ubuntu | `make test-desktop-play-trace` | Play with the SDL dummy driver |
| `desktop-build` | Ubuntu | `make test-desktop-play-trace-san` | Same trace under ASan/UBSan |
| `mipsel-qemu` | Ubuntu + `toolchain/Dockerfile` image (Debian bookworm, pinned) | `make toolchain-verify`, `make test-native test-probe test-sdk-mipsel`, `make toolchain-repro` inside the image | Toolchain identity matches the lock; portable C core cross-built for MIPS32r2 LE hard-float, run under `qemu-mipsel` (CPU 74Kf); two clean builds byte-identical |

## Required checks before review
A PR is ready for review only when every CI job above passes. Locally, run at least:

```sh
. .venv/bin/activate                     # Python >= 3.11
python -m unittest discover -s tests -v
make check PYTHON=python                 # test-graphics test-launcher test-catalog
make test-sanitize
make desktop                             # requires SDL2 + pkg-config
# Cross target (Docker image from toolchain/Dockerfile or distro packages):
docker run --rm -v "$PWD:/work" -w /work pocketforge-mips:dev make toolchain-verify test-native test-probe test-sdk-mipsel toolchain-repro
```

If a check cannot run locally (for example no Docker or SDL2), say so in the PR. CI remains the
gate. Do not report unrun checks as passing.

## Local desktop e2e (not in CI)
`make test-launcher-e2e PYTHON=python` runs `tests/e2e/launcher_cua.py`: it starts the real SDL
desktop app on synthetic catalogs with `PF_DESKTOP_TRACE`, sends keys through
[cua-driver](https://cua.ai/docs/cua-driver) (background delivery, no focus steal) and checks every
reported frame hash against `build/launcher-snap`, which renders the same state with the portable
core, including the startup frame, sequence numbers and no trailing lines. Two scenarios walk every
non-empty platform (built from per-platform counts) and assert that coverage. The oracle logic itself
is tested without a GUI in `tests/test_e2e_trace.py` (`make test-e2e-oracle`, part of `check`). It
needs a macOS GUI session, SDL2 and cua-driver (`CUA_DRIVER` overrides the binary), so CI
cannot run it. Options: `E2E_ARGS="--shots DIR"` saves final screenshots (DIR must not exist);
`--catalog PATH` also browses a private catalog. Keep those screenshots out of Git.

## Evidence levels
- **Host-tested:** `test`, `c-host`, `desktop-build`, and the local desktop e2e.
- **QEMU-tested:** `mipsel-qemu`. This uses user-mode emulation with the distro toolchain. It
  does not show that the stock kernel ABI, framebuffer, input or performance work on the device.
- **Physically validated:** never produced by CI. It requires device logs under the W06 rules.

## Known limits
- The cross job uses the same `toolchain/Dockerfile` image locally and in CI, because Ubuntu 26.04
  runners no longer package the mipsel cross toolchain. The image is pinned by digest and Debian
  snapshot (Q11, [TOOLCHAIN.md](TOOLCHAIN.md)). A failure while building it is usually
  snapshot.debian.org availability; rerun before investigating.
- Branch protection settings live in GitHub and are not visible from the repository. Making these
  jobs required is a maintainer action.
