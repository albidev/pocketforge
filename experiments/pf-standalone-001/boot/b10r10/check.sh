#!/bin/sh
# Pinned Linux toolchain. Two externally launched programs and a mock worker.
set -eu
export LC_ALL=C
phase=setup
pid=
cleanup() {
    rc=$?
    if [ -n "$pid" ]; then kill "$pid" 2>/dev/null || true; wait "$pid" || true; fi
    if [ "$rc" -ne 0 ]; then echo "STOP R10 $phase ($rc)" >&2; fi
}
trap cleanup EXIT
. ../b10r5/abi.sh
r5=../b10r5
phase=compile
compile -shared -fPIC -fvisibility=hidden -Wl,--version-script="$r1/exports.map" \
    -DR5_FIXTURE -DB10_R2 -DB10_R5 -I"$r5" "$r5/trace.c" ../b10r2/control.c \
    "$sdk/src/graphics.c" "$sdk/src/text.c" ../b10/core.c "$lib/libc.so.6" -lgcc -o "$out/r5.so"
program frontend "$r5/test_frontend.c" -L"$out" -l:r5.so
program relay -DR5_FIXTURE relay.c ../b10r7/session.c ../b10r8/collector.c -Wl,--wrap=ioctl

verify_abi r5.so frontend relay
phase=imports
for sym in fork socketpair bind recv waitpid kill clock_gettime; do
    grep -Eq "[[:space:]]${sym}@GLIBC_" "$out/relay.symbols"
done
if grep -Eq '[[:space:]](ioctl|execve|connect|system|pthread_create)@' "$out/relay.symbols"; then exit 1; fi
for name in r5.so frontend relay; do
    file="$out/$name"
    "$elf" -W -l "$file" | awk -v name="$name" -v bytes="$(wc -c <"$file")" -f loads.awk
done
(cd "$out"; sha256sum r5.so frontend relay)
echo "[PASS] R10 $1 ABI / 25 exports / isolated worker / no device ioctl"

# A host-side test driver owns the launch order. Never run a stock service.
for trial in normal idle stall reverse; do
    phase="session $trial"
    log="$out/$trial.log"
    mode=observe
    order=normal
    expected=0
    line="R10 DONE retained=11 acked=11 close=1 release=1 reaped=1"
    case "$trial" in
        idle) expected=4; line="R10 IDLE worker=0" ;;
        stall) mode=stall; expected=6; line="R10 UNCONFIRMED retained=11 queued=11 reaped=1" ;;
        reverse) order=reverse ;;
    esac
    timeout -k 2s 14s qemu-mipsel -cpu 74Kf -E LD_BIND_NOW=1 \
        "$lib/ld.so.1" --library-path "$lib:$out" "$out/relay" "$mode" >"$log" 2>&1 &
    pid=$!
    i=0
    while ! grep -Fxq 'R10 ARMED' "$log" 2>/dev/null; do
        if ! kill -0 "$pid" 2>/dev/null || test "$i" -ge 120; then cat "$log"; exit 1; fi
        sleep 0.05
        i=$((i+1))
    done
    if test "$trial" = normal; then
        rc=0
        timeout -k 2s 6s qemu-mipsel -cpu 74Kf -E LD_BIND_NOW=1 \
            "$lib/ld.so.1" --library-path "$lib:$out" "$out/relay" observe >"$out/busy.log" 2>&1 || rc=$?
        cat "$out/busy.log"
        test "$rc" = 3
        grep -Fxq 'R10 BUSY worker=0' "$out/busy.log"
    fi
    if test "$trial" != idle; then
        timeout -k 2s 8s qemu-mipsel -cpu 74Kf -E LD_BIND_NOW=1 \
            "$lib/ld.so.1" --library-path "$lib:$out" "$out/frontend" "$order"
    fi
    rc=0
    wait "$pid" || rc=$?
    pid=
    cat "$log"
    test "$rc" = "$expected"
    grep -Fxq "$line" "$log"
    echo "[PASS] R10 $trial"
done
echo "[PASS] R10 $1 QEMU / independent start, duplicate rejection, bounded stop and rebind"
