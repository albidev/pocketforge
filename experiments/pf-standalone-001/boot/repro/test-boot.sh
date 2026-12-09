#!/usr/bin/env bash
set -euo pipefail

BASE=/repo/experiments/pf-standalone-001
OUT="$BASE/boot/repro/output"

export LC_ALL=C

(cd "$OUT" && sha256sum -c SHA256SUMS)
(cd "$OUT/kernel-malta" && sha256sum -c SHA256SUMS)

LOG="$OUT/boot.log"

echo "=== QEMU SYSTEM BOOT ==="

RC=0

timeout 90s qemu-system-mipsel \
    -M malta \
    -cpu 74Kf \
    -m 256M \
    -nic none \
    -vga none \
    -display none \
    -serial stdio \
    -monitor none \
    -kernel "$OUT/kernel-malta/vmlinux" \
    -initrd "$OUT/rootfs.cpio" \
    -append "console=ttyS0,115200 rdinit=/init loglevel=5" \
    -no-reboot \
    > "$LOG" 2>&1 || RC=$?

# R1 PID1 intentionally remains alive after diagnostics.
test "$RC" -eq 124

tr -d '\r' < "$LOG" > "$OUT/boot-normalized.log"

LOG="$OUT/boot-normalized.log"

grep -Fx "PID: 1" "$LOG"

for APP in probe native-launcher core; do
    grep -Fx "[PASS] /pocketforge/$APP-mipsel" "$LOG"
done

grep -Fx "[PASS] PocketForge system ready" "$LOG"

if grep -Eq '\[FAIL\]|Kernel panic|Oops:' "$LOG"; then
    echo "[FAIL] Boot contains errors"
    exit 1
fi

awk '
    /^\[EXEC\] \/pocketforge\/native-launcher-mipsel$/ {
        active=1; next
    }
    /^\[PASS\] \/pocketforge\/native-launcher-mipsel$/ {
        active=0
    }
    active
' "$LOG" > "$OUT/launcher.frames"

awk '
    /^\[EXEC\] \/pocketforge\/core-mipsel$/ {
        active=1; next
    }
    /^\[PASS\] \/pocketforge\/core-mipsel$/ {
        active=0
    }
    active
' "$LOG" > "$OUT/core.frames"

diff -u \
    <(sed -n '2,8p' \
      "$BASE/native-launcher/fixtures/golden-frames.txt") \
    "$OUT/launcher.frames"

echo "[PASS] Launcher golden frame parity"

diff -u \
    "$BASE/emulator-runtime/fixtures/golden-frames.txt" \
    "$OUT/core.frames"

echo "[PASS] Core golden frame parity"

echo "[PASS] B07.5 automated QEMU boot acceptance"
