# Continuous integration and required checks

CI is defined in `.github/workflows/ci.yml` and runs on every push and pull request. All jobs are
offline apart from fetching packages, and none needs credentials, ROMs, firmware or hardware.

| Job | Runner | Command | What it proves |
|---|---|---|---|
| `test (<os>, <python>)` | Ubuntu, macOS × Python 3.11, 3.13 | `python -m unittest discover -s tests -v`, `pf --help` | Host tooling, PFC1 compiler/validator, shared malformed corpus, fixture freshness |
| `c-host (<os>)` | Ubuntu (gcc), macOS (clang) | `make check PYTHON=python`, `make test-sanitize` | C SDK graphics/launcher/catalog tests with `-Wall -Wextra -Werror`, PFC1 golden + corpus, ASan + UBSan clean |
| `desktop-build` | Ubuntu | `make desktop` | SDL2 adapter still compiles with `-Werror`. It is not run: there is no display in CI. |
| `mipsel-qemu` | Ubuntu + `toolchain/Dockerfile` image (Debian bookworm) | `make test-native test-probe test-sdk-mipsel` inside the image | Portable C core cross-built for MIPS32r2 LE hard-float, run under `qemu-mipsel` |

## Required checks before review
A PR is ready for review only when every CI job above passes. Locally, run at least:

```sh
. .venv/bin/activate                     # Python >= 3.11
python -m unittest discover -s tests -v
make check PYTHON=python                 # test-graphics test-launcher test-catalog
make test-sanitize
make desktop                             # requires SDL2 + pkg-config
# Cross target (Docker image from toolchain/Dockerfile or distro packages):
docker run --rm -v "$PWD:/work" -w /work pocketforge-mips:dev make test-native test-probe test-sdk-mipsel
```

If a check cannot run locally (for example no Docker or SDL2), say so in the PR. CI remains the
gate. Do not report unrun checks as passing.

## Evidence levels
- **Host-tested:** `test`, `c-host`, `desktop-build`.
- **QEMU-tested:** `mipsel-qemu`. This uses user-mode emulation with the distro toolchain. It
  does not show that the stock kernel ABI, framebuffer, input or performance work on the device.
- **Physically validated:** never produced by CI. It requires device logs under the W06 rules.

## Known limits
- The cross job uses the same `toolchain/Dockerfile` image locally and in CI, because Ubuntu 26.04
  runners no longer package the mipsel cross toolchain. The base image and its packages are not
  pinned yet (Q11). Debian bookworm is the last Debian release with mipsel.
- Branch protection settings live in GitHub and are not visible from the repository. Making these
  jobs required is a maintainer action.
