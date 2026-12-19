#!/bin/sh
# Pinned Linux toolchain. Real named fixture socket, simulated USB only.
set -eu
export LC_ALL=C
work=$(mktemp -d "$PWD/build/check.XXXXXXXX")
pid=
cleanup() {
    if [ -n "$pid" ]; then kill "$pid" 2>/dev/null || true; wait "$pid" || true; fi
    rm -rf "$work"
}
trap cleanup EXIT
for mode in delayed idle ready; do
    log="$work/$mode"
    scenario=$mode
    order=normal
    case "$mode" in
        delayed) order=reverse ;;
        idle) scenario=ready ;;
    esac
    timeout -k 2s 12s "$QEMU" -cpu 74Kf build/fixture-mips "$scenario" >"$log" 2>&1 &
    pid=$!
    n=0
    while ! grep -Fxq 'R7 ARMED' "$log"; do
        if ! kill -0 "$pid" 2>/dev/null || test "$n" -ge 100; then cat "$log"; exit 1; fi
        n=$((n + 1))
        sleep 0.05
    done
    if test "$mode" != idle; then
        timeout -k 2s 8s "$QEMU" -cpu 74Kf build/frontend-mips "$order"
    fi
    rc=0
    wait "$pid" || rc=$?
    pid=
    cat "$log"
    if test "$mode" = idle; then
        test "$rc" = 1
        grep -Fxq 'R7 IDLE attempts=0 claims=0 releases=0 opens=0 closes=0 sends=0' "$log"
        continue
    fi
    test "$rc" = 0
    if test "$mode" = delayed; then
        grep -Fxq 'R7 DONE attempts=3 claims=2 releases=2 opens=1 closes=1 sends=11' "$log"
    else
        grep -Fxq 'R7 DONE attempts=1 claims=1 releases=1 opens=1 closes=1 sends=11' "$log"
    fi
    awk -v rev="$order" '/^R5:/ {
        i++
        event=(rev=="reverse" && i>=8) ? (i<10 ? i+2 : i-2) : i
        if ($0!=sprintf("R5:%02d:%02d",i,event)) bad=1
    } END {if (bad || i!=11) exit 1}' "$log"
done
echo "[PASS] R7 MIPS independent relay, delayed readiness, idle with no USB, rebind, both orders"
