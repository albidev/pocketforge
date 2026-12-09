#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")"

LOG="evidence/BOOT_R1.log"

grep -Fx "PID: 1" "$LOG"

for app in probe native-launcher core; do
    grep -Fx "[PASS] /pocketforge/$app-mipsel" "$LOG"
done

grep -Fx "[PASS] PocketForge system ready" "$LOG"

if grep -Eq '\[FAIL\]|Kernel panic|Oops:' "$LOG"; then
    echo "[FAIL] Boot evidence contains errors"
    exit 1
fi

diff -u \
    <(sed -n '2,8p' ../native-launcher/fixtures/golden-frames.txt) \
    evidence/LAUNCHER_R1.frames

echo "[PASS] Launcher golden frame parity"

diff -u \
    ../emulator-runtime/fixtures/golden-frames.txt \
    evidence/CORE_R1.frames

echo "[PASS] Core golden frame parity"

echo "[PASS] PF-BOOT-001 historical evidence verification"
