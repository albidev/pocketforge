#!/bin/sh
# Prints the live toolchain identity as "key value" lines, or checks it against a lock.
# Usage (inside the toolchain image): toolchain/verify.sh print
#                                     toolchain/verify.sh check toolchain/versions.lock
# CROSS_CC, QEMU and BUILD_DIR may be overridden. Exit: 0 match, 1 drift, 2 usage/tool error.
set -eu
CROSS_CC=${CROSS_CC:-mipsel-linux-gnu-gcc}
CROSS_LD=${CROSS_LD:-mipsel-linux-gnu-ld}
QEMU=${QEMU:-qemu-mipsel}
BUILD_DIR=${BUILD_DIR:-build/toolchain}

pkg() { printf 'pkg.%s %s\n' "$1" "$(dpkg-query -W -f '${Version}' "$1" 2>/dev/null || echo missing)"; }

identity() {
    printf 'debian %s\n' "$(cat /etc/debian_version 2>/dev/null || echo unknown)"
    for p in gcc-mipsel-linux-gnu gcc-12-mipsel-linux-gnu binutils-mipsel-linux-gnu \
             libc6-dev-mipsel-cross linux-libc-dev-mipsel-cross make qemu-user; do
        pkg "$p"
    done
    printf 'gcc %s\n' "$("$CROSS_CC" --version | head -n 1)"
    printf 'binutils %s\n' "$("$CROSS_LD" --version | head -n 1)"
    # The glibc actually linked into static target binaries, reported by the binary itself.
    mkdir -p "$BUILD_DIR"
    printf '#include <stdio.h>\n#include <gnu/libc-version.h>\nint main(void){puts(gnu_get_libc_version());return 0;}\n' \
        > "$BUILD_DIR/libc-version.c"
    "$CROSS_CC" -march=mips32r2 -mabi=32 -EL -mhard-float -static -O2 \
        "$BUILD_DIR/libc-version.c" -o "$BUILD_DIR/libc-version"
    printf 'glibc %s\n' "$("$QEMU" "$BUILD_DIR/libc-version")"
    printf 'qemu %s\n' "$("$QEMU" --version | head -n 1)"
    if "$QEMU" -cpu help | grep -q "'74Kf'"; then echo 'qemu.cpu.74Kf available'; else echo 'qemu.cpu.74Kf missing'; fi
}

case "${1:-}" in
print) identity ;;
check)
    [ $# -eq 2 ] && [ -f "$2" ] || { echo "usage: $0 check LOCKFILE" >&2; exit 2; }
    actual=$BUILD_DIR/versions.actual
    mkdir -p "$BUILD_DIR"
    identity > "$actual"
    grep -v '^#' "$2" | grep -v '^$' > "$BUILD_DIR/versions.expected"
    if diff -u "$BUILD_DIR/versions.expected" "$actual"; then
        echo "toolchain-verify: OK ($(wc -l < "$actual" | tr -d ' ') entries match $2)"
    else
        echo "toolchain-verify: DRIFT against $2 (see diff above)" >&2
        exit 1
    fi
    ;;
*) echo "usage: $0 print | check LOCKFILE" >&2; exit 2 ;;
esac
