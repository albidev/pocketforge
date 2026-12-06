# Native development (experimental)

The initial target is Linux MIPS32r2 little-endian, o32 ABI. A static executable avoids reliance on stock dynamic libraries. The Debian cross-toolchain is a candidate, not the vendor SDK; its libc may require a different floating-point ABI or kernel features. The initial soft-float build must be tested before deployment. No physical compatibility is claimed.

Build on macOS with a running Docker-compatible engine:

    docker build -t pocketforge-mips:dev toolchain
    docker run --rm -v "$PWD:/workspace" pocketforge-mips:dev make inspect-native test-native

If the soft-float build fails because the cross libc is hard-float, do not silently change ABI: use a freestanding syscall-only probe or a matching soft-float sysroot.

Inspect ELF class, endianness, machine, ABI flags and absence of an interpreter. QEMU user-mode execution is not hardware validation. Copy only to a tested experimental SD after shell access is established. Never write internal NOR or the original SD.

The image currently uses a mutable Debian tag and unpinned package versions; pin digest and package snapshot before claiming reproducibility.
