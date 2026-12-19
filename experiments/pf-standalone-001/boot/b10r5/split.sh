#!/bin/sh
# Linux container only. No USB device, network service or console required.
set -eu
export LC_ALL=C
phase=initialization
trap 'rc=$?; if [ "$rc" -ne 0 ]; then echo "STOP R5 $phase ($rc)" >&2; fi' EXIT
. ./abi.sh
# Link the loader and libc explicitly. No implicit modern startup libraries.
compile -shared -fPIC -fvisibility=hidden -Wl,--version-script="$r1/exports.map" \
    -DB10_R2 -DB10_R5 trace.c ../b10r2/control.c "$sdk/src/graphics.c" \
    "$sdk/src/text.c" ../b10/core.c "$lib/libc.so.6" -lgcc -o "$out/r5.so"
program relay -DPF_B10_R5_RELAY relay.c "$usb/usb_discovery.c"
program mock-relay -DR5_SPLIT test_relay.c -Wl,--wrap=ioctl
program frontend test_frontend.c -L"$out" -l:r5.so

verify_abi r5.so relay mock-relay frontend
phase="clock and stat64"
for sym in 'clock_gettime@GLIBC_2.17' '__fxstat64@GLIBC_2.2' '__lxstat64@GLIBC_2.2'; do
    grep -Fq "$sym" "$out/relay.symbols"
done
echo "[PASS] $1 ABI / 25 exports / relay clock and stat64"
(cd "$out"; sha256sum r5.so relay)

# Force eager binding. Real relay has only the invalid-argument path here.
run() {
    timeout -k 2s 32s qemu-mipsel -cpu 74Kf -E LD_BIND_NOW=1 \
        "$lib/ld.so.1" --library-path "$lib:$out" "$out/$1" "$2"
}
rc=0
phase="loader start"
run relay --invalid-offline-argument || rc=$?
test "$rc" = 2
echo "[PASS] real relay loaded and rejected invalid mode"
run frontend normal
for order in normal idle reverse; do
    phase="IPC $order"
    echo "=== $1 independent relay $order ==="
    log="$out/$order.log"
    run mock-relay "$order" >"$log" 2>&1 &
    pid=$!
    i=0
    while ! grep -Fxq 'R5 relay ready' "$log" 2>/dev/null; do
        if ! kill -0 "$pid" 2>/dev/null || test "$i" -ge 100; then
            cat "$log"
            exit 1
        fi
        sleep 0.05
        i=$((i+1))
    done
    if test "$order" != idle; then run frontend "$order"; fi
    wait "$pid" || { cat "$log"; exit 1; }
    cat "$log"
done
echo "[PASS] $1 independent processes / idle cleanup / rebind / synthetic USB only"
