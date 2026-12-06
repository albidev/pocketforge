# Native development (experimental)

The initial target is Linux MIPS32r2 little-endian, o32 ABI. A static executable avoids reliance on stock dynamic libraries. The Debian cross-toolchain is a candidate, not the vendor SDK; its libc may require a different floating-point ABI or kernel features. The initial soft-float C build failed with missing gnu/stubs-o32_soft.h on Debian. The C target now uses hard-float for host emulation only; the freestanding probe retains soft-float. No physical compatibility is claimed.

Build on macOS with a running Docker-compatible engine:

    docker build -t pocketforge-mips:dev toolchain
    docker run --rm -v "$PWD:/workspace" pocketforge-mips:dev make inspect-native test-native

Run make inspect-probe test-probe first. Before physical deployment, inspect the stock ELF ABI and select a matching sysroot; hard-float QEMU success is not proof of device compatibility.

Inspect ELF class, endianness, machine, ABI flags and absence of an interpreter. QEMU user-mode execution is not hardware validation. Copy only to a tested experimental SD after shell access is established. Never write internal NOR or the original SD.

The image is pinned (base digest, Debian snapshot, package versions) and verified against `toolchain/versions.lock`; clean builds are byte-repeatable. See [TOOLCHAIN.md](TOOLCHAIN.md) for the pin, the QEMU CPU model and what QEMU evidence does and does not show.
