#!/usr/bin/env bash
set -euo pipefail

cd /repo

BOOT=experiments/pf-standalone-001/boot
NATIVE=experiments/pf-standalone-001/native-launcher
EMU=experiments/pf-standalone-001/emulator-runtime

export LC_ALL=C
export TZ=UTC
export SOURCE_DATE_EPOCH=0
umask 022

ROOT=$(mktemp -d)
trap 'rm -rf "$ROOT"' EXIT

chmod 0755 "$ROOT"

mkdir -p "$ROOT"/{dev,proc,sys,tmp,pocketforge}
chmod 1777 "$ROOT/tmp"

mipsel-linux-gnu-gcc \
  -march=mips32r2 \
  -mabi=32 -EL -mhard-float -mfp32 \
  -static -Os -Wall -Wextra -Werror \
  -Wl,-z,noexecstack \
  "$BOOT/init-r1.c" \
  -o "$ROOT/init"

install -m 0755 build/probe-mipsel \
  "$ROOT/pocketforge/probe-mipsel"

install -m 0755 "$NATIVE/build/native-launcher-mipsel" \
  "$ROOT/pocketforge/native-launcher-mipsel"

install -m 0755 "$EMU/build/core-mipsel" \
  "$ROOT/pocketforge/core-mipsel"

find "$ROOT" -exec touch -h -d @0 {} +

OUT="/repo/$BOOT/repro/output"

mkdir -p "$OUT"

(
  cd "$ROOT"
  find . -print0 |
    sort -z |
    cpio --null --create \
      --format=newc \
      --reproducible \
      --owner=0:0
) > "$OUT/rootfs.cpio"

cd "$OUT"

sha256sum rootfs.cpio > SHA256SUMS

sha256sum -c SHA256SUMS

cpio -it < rootfs.cpio

echo "[PASS] Deterministic initramfs generated"
