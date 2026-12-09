#!/usr/bin/env bash
set -euo pipefail

cd "${1:?Repository root required}"

BOOT=experiments/pf-standalone-001/boot
OUT="$BOOT/repro/output"

shasum -a 256 \
    build/probe-mipsel \
    experiments/pf-standalone-001/native-launcher/build/native-launcher-mipsel \
    experiments/pf-standalone-001/emulator-runtime/build/core-mipsel \
    "$OUT/rootfs.cpio" \
    "$OUT/kernel-malta/vmlinux" \
    "$OUT/kernel-malta/kernel.config" \
    "$OUT/kernel-hcdiag/vmlinux" \
    "$OUT/kernel-hcdiag/kernel.config" \
    "$OUT/kernel-hcdiag/sf3000.dtb"
