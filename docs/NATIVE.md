# Native development (experimental)

The initial target is Linux MIPS32r2 little-endian, o32 ABI. A static executable avoids reliance on stock dynamic libraries. The Debian cross-toolchain is a candidate, not the vendor SDK; its libc may require a different floating-point ABI or kernel features. The initial soft-float C build failed with missing gnu/stubs-o32_soft.h on Debian. The C target now uses hard-float for host emulation only; the freestanding probe retains soft-float. No physical compatibility is claimed.

Build on macOS with a running Docker-compatible engine:

    docker build -t pocketforge-mips:dev toolchain
    docker run --rm -v "$PWD:/workspace" pocketforge-mips:dev make inspect-native test-native

Run make inspect-probe test-probe first. Before physical deployment, inspect the stock ELF ABI and select a matching sysroot; hard-float QEMU success is not proof of device compatibility.

Inspect ELF class, endianness, machine, ABI flags and absence of an interpreter. QEMU user-mode execution is not hardware validation. Copy only to a tested experimental SD after shell access is established. Never write internal NOR or the original SD.

The image is pinned (base digest, Debian snapshot, package versions) and verified against `toolchain/versions.lock`; clean builds are byte-repeatable. See [TOOLCHAIN.md](TOOLCHAIN.md) for the pin, the QEMU CPU model and what QEMU evidence does and does not show.

## PF-000 diagnostic core

PF-000 exercises the standard Libretro frontend boundary with a no-game RGB565 pattern. The
[PF-000 contract](contracts/PF000.md) defines the callback order, frame and ELF checks.

`make test-pf000` runs the host frontend and fixture checks. `make check` includes this target.
`make test-sanitize` runs the same C frontend with ASan/UBSan. In the pinned Q11 image,
`make test-sdk-mipsel` builds and checks the shared object, then uses a dynamically linked
frontend under `qemu-mipsel -L /usr/mipsel-linux-gnu` to open it and run the same vectors.

Q25 host evidence covers direct linkage, macOS dlopen/dlclose, 20 frozen vectors, 224 frames
and polls, two log messages, four callback lifetime checks and 16/16 load-state/event pairs.
A captured host frame was reviewed at 320 × 240 and scaled to 640 × 480. An independent LLVM
cross-build passed the o32 layout assertions and produced this exact ABI check output:

```text
PF-000 ABI: ELF32 LE ET_DYN EM_MIPS o32 PIC MIPS32r1 hard-float double FP32
exports=25 DT_NEEDED=none
version needs=none imports@version=none
```

Q25 pinned GCC and QEMU execution remain open. The local Docker socket denied access.
The stock `filelist.xml` and exact NES exports were unavailable and still require inspection
for gate 1. Gates 3–5 remain blocked. Stock loader acceptance, physical display and input,
return to the stock launcher, gaming and saves, and physical USB remain unvalidated.
