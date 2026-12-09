# Native development (experimental)

The initial target is Linux MIPS32r2 little-endian, o32 ABI. A static executable avoids reliance on stock dynamic libraries. The Debian cross-toolchain is a candidate, not the vendor SDK; its libc may require a different floating-point ABI or kernel features. The initial soft-float C build failed with missing gnu/stubs-o32_soft.h on Debian. The C target now uses hard-float for host emulation only; the freestanding probe retains soft-float. No physical compatibility is claimed.

Build on macOS with a running Docker-compatible engine:

    docker build -t pocketforge-mips:dev toolchain
    docker run --rm -v "$PWD:/workspace" pocketforge-mips:dev make inspect-native test-native

Run make inspect-probe test-probe first. Before physical deployment, inspect the stock ELF ABI and select a matching sysroot; hard-float QEMU success is not proof of device compatibility.

Inspect ELF class, endianness, machine, ABI flags and absence of an interpreter. QEMU user-mode execution is not hardware validation. Copy only to a tested experimental SD after shell access is established. Never write internal NOR or the original SD.

The image is pinned (base digest, Debian snapshot, package versions) and verified against `toolchain/versions.lock`; clean builds are byte-repeatable. See [TOOLCHAIN.md](TOOLCHAIN.md) for the pin, the QEMU CPU model and what QEMU evidence does and does not show.

## Physical content-mode lab (separate from Q25)
See [HC1600 hardware lab](HC1600_HARDWARE_LAB.md) and [experiment ledger](HC1600_EXPERIMENTS.md). The local PR #10 lineage V2 and DIAG-001 V3 ran on real H.OS via a synthetic NES content association. Q25 below is a different no-content core; its physical gates remain open. Current replacement-media boot instability blocks further physical deployment, and the lab source import is pending separate review.

## PF-000 diagnostic core

PF-000 exercises the standard Libretro frontend boundary with a no-game RGB565 pattern. The
[PF-000 contract](contracts/PF000.md) defines the callback order, frame and ELF checks.

`make test-pf000` runs the host frontend and fixture checks. `make check` includes this target.
`make test-sanitize` runs the same C frontend with ASan/UBSan. In the pinned Q11 image,
`make test-sdk-mipsel` builds and checks the shared object, then uses a dynamically linked
frontend under `qemu-mipsel` to open it and run the same vectors. Set `QEMU_LD_PREFIX` to
override the default loader prefix of `/usr/mipsel-linux-gnu`.

Q25 host evidence covers direct linkage, macOS dlopen/dlclose, 20 frozen vectors, 230 frames
and polls, two log messages and 16/16 load-state/event pairs. The mock also checks delayed
registration, clearing and restoring all three frame callbacks, and four deinit lifetime cases.
A captured host frame was reviewed at 320 × 240 and scaled to 640 × 480. An independent LLVM
cross-build passed the o32 layout assertions and produced this exact ABI check output:

```text
PF-000 ABI: ELF32 LE ET_DYN EM_MIPS o32 PIC MIPS32r1 hard-float double FP32
exports=25 DT_NEEDED=none
version needs=none imports@version=none
```

The maintainer reported `check=0 san=0 desktop=0 gcc15=0 mips=0` at both `82d2215` and `9125dbc`,
including `make test-sdk-mipsel` in the pinned `pocketforge-mips:dev` image.
The earlier pinned run at `5639b0e` produced the following output.

```text
PF-000 ABI: ELF32 LE ET_DYN EM_MIPS o32 PIC MIPS32r1 hard-float double FP32
qemu-mipsel -L /usr/mipsel-linux-gnu build/pf000-test-mipsel ... ./build/pf000_libretro.so
PF-000: 224 frames, 224 polls, 20 frozen vectors, 2 logs
```

The frozen `tests/fixtures/pf000/mipsel.readelf` is the 3,868-byte GNU report from that build.
The round-2 host checks cover init before delayed registration, exact dependency and export
names, and independent ISA-extension and ASE words using synthetic readelf reports.
Round 3 adds video before init with both input callbacks after load, single-line table records,
raw dynamic string validation and an independent flags2 test. The Clang/LLD o32 build passed
the updated ELF gate. For round 3 at `efc489a`, the maintainer reported the pinned rerun:
`q25 r4 check=0 san=0 desk=0 gcc15=0 mips=0 long=0 status=0 head=efc489a`.
Round 4 exercised all eight pre-init callback subsets on host and under ASan/UBSan. Both
runs passed 236 frames and polls. The versioned LLVM report at GLIBC_2.2 passed the raw
string gate. GLIBC_2.19 and trailing spaces failed for both the import and version need.
The stock `filelist.xml` and exact NES exports were unavailable and still require inspection
for gate 1. Gates 3–5 remain blocked. Stock loader acceptance, physical display and input,
return to the stock launcher, gaming and saves, and physical USB remain unvalidated.
