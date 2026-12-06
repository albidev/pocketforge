#!/bin/sh
# Run only from an explicitly authorized Linux shell on the test device.
# stdout only; caller chooses where to store the report.
set -eu
printf 'PF-000 Linux diagnostics v1\n'
for p in /proc/cpuinfo /proc/meminfo /proc/version /proc/bus/input/devices; do
    printf '\n=== %s ===\n' "$p"
    if [ -r "$p" ]; then head -c 8192 "$p" || printf '\nREAD ERROR\n'; else printf 'UNAVAILABLE\n'; fi
    printf '\n'
done
for d in /sys/bus/usb/devices/*; do
    [ -r "$d/idVendor" ] && [ -r "$d/idProduct" ] || continue
    printf 'USB %s ' "${d##*/}"
    head -c 8 "$d/idVendor" | tr '\n' ':'
    head -c 8 "$d/idProduct"
done
for d in /sys/class/graphics/fb*; do
    [ -d "$d" ] || continue
    printf '\nFRAMEBUFFER %s\n' "${d##*/}"
    for k in virtual_size bits_per_pixel stride; do
        if [ -r "$d/$k" ]; then printf '%s: ' "$k"; head -c 128 "$d/$k"; fi
    done
done
printf '\nEND PF-000\n'
