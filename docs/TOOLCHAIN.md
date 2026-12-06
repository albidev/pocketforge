# MIPS cross toolchain

`toolchain/Dockerfile` builds the image used for every MIPS build and QEMU run, locally and in
CI (`mipsel-qemu` job). It is a host-emulation toolchain from Debian, not the vendor SDK.

## What is pinned

| Input | Pin |
|---|---|
| Base image | `debian:bookworm-slim@sha256:e67eeead…` (multi-arch OCI index: linux/amd64 and linux/arm64 resolve the same release) |
| Package archive | `snapshot.debian.org` at `SNAPSHOT=20261201T000000Z` (bookworm, bookworm-updates, bookworm-security) |
| Packages | Explicit versions in the Dockerfile, for example `gcc-12-mipsel-linux-gnu=12.2.0-14cross5`, `qemu-user=1:7.2+dfsg-7+deb12u18+b3` |
| Expected identity | `toolchain/versions.lock`: Debian 12.15, GCC 12.2.0, binutils 2.40, glibc 2.36 (as reported by a static target binary under QEMU), QEMU 7.2.22, CPU model `74Kf` available |

`make toolchain-verify` (inside the image) prints the live identity with `toolchain/verify.sh`
and diffs it against the lock. Any drift fails the CI job. A tampered lock is rejected (exit 1).

```sh
docker build -t pocketforge-mips:dev toolchain
docker run --rm -v "$PWD:/work" -w /work pocketforge-mips:dev make toolchain-verify
docker run --rm -v "$PWD:/work" -w /work pocketforge-mips:dev make test-native test-probe test-sdk-mipsel
docker run --rm -v "$PWD:/work" -w /work pocketforge-mips:dev make toolchain-repro
```

## Repeatability

`make toolchain-repro` builds the five cross artifacts (`hello-mipsel`, `probe-mipsel`, and the
graphics, launcher and catalog test binaries) twice from scratch and requires identical sha256.
It writes the manifest to `build/repro/cross.sha256` and prints it, so manifests from different
hosts can be compared. The CI job prints the amd64 manifest.

The probe was not repeatable before this pin: GNU as recorded the random temporary object name
(`ccXXXXXX.o`) as the `STT_FILE` symbol of `probe.S`. The source now declares `.file "probe.S"`.
The C artifacts were already deterministic.

Artifact hashes depend on the source tree, so they are not committed as goldens. Compare them for
the same commit.

## QEMU verification

The Makefile exports `QEMU_CPU=74Kf`, which qemu-user reads, so every `make test-*` target under
QEMU emulates a MIPS 74Kf. The device DTB reports a 74Kc core (see
[firmware findings](HC1600_FIRMWARE_FINDINGS.md)). In MIPS naming the `c` variant has no FPU and
`f` has one. The stock cores are hard-float, so either the device has an FPU or the kernel
emulates it. This is unverified until `/proc/cpuinfo` is read on the device (Q12). Override with
`make test-sdk-mipsel QEMU_CPU=24Kf` to test another model.

What QEMU user-mode shows: the binaries are valid MIPS32r2 LE o32 hard-float executables, the
portable C core passes the same tests as the host build (launcher, graphics and the 60-case
catalog corpus; with Q03 also the launcher frame hashes) and the static glibc 2.36 starts.
QEMU translates syscalls to the host kernel, so it says nothing about the stock 4.4 kernel.
What it does not show: the stock kernel's ABI quirks, FPU presence or speed, framebuffer, input,
memory limits, timing or the boot path.

## Known limits

- glibc 2.36 is newer than the stock userland (libc strings reach GLIBC_2.19; the stock NES core
  needs GLIBC_2.0/2.2). Static executables avoid the mismatch. Shared objects such as a Libretro
  core for the stock frontend (Q20) must not link against symbols newer than the stock libc.
  Check `readelf --version-info` before any physical test.
- Debian bookworm is the last Debian release with the mipsel architecture. Point releases may
  remove old package versions from the live mirror; the snapshot keeps them available.
- `snapshot.debian.org` is slow and occasionally rate-limited. The Dockerfile retries five times.
  A CI failure in "Build toolchain image" is infrastructure until proven otherwise.

## Updating the pin

1. Choose a new snapshot timestamp and confirm the three `dists/*/Release` files return 200.
2. Update the base digest with `docker buildx imagetools inspect debian:bookworm-slim` (use the
   index digest, not a per-architecture manifest).
3. Update the package versions in the Dockerfile, build, then run `toolchain/verify.sh print` and
   copy the result into `versions.lock`.
4. Run `make toolchain-verify test-native test-probe test-sdk-mipsel toolchain-repro` in the new
   image and record the results in the execution queue log.
