#!/bin/sh
set -eu
export LC_ALL=C
phase=setup
trap 'rc=$?; if [ "$rc" -ne 0 ]; then echo "STOP R12 $phase ($rc)" >&2; fi' EXIT
. ../b10r5/abi.sh
phase=compile
compile -shared -fPIC -fvisibility=hidden -Wl,--version-script="$r1/exports.map" \
    core.c observe.c "$sdk/src/graphics.c" "$sdk/src/text.c" "$lib/libc.so.6" -lgcc -o "$out/r12.so"
program frontend load.c -L"$out" -l:r12.so
program test test.c "$sdk/src/graphics.c" "$sdk/src/text.c"
verify_abi r12.so frontend test
phase=imports
awk '$7=="UND" && ($5=="GLOBAL"||$5=="WEAK") {
    sub(/@.*/,"",$8)
    if ($8 !~ /^(__gmon_start__|__errno_location|open|openat|fstatfs64|read|close|opendir|fdopendir|dirfd|readdir64|closedir|readlinkat|getpid|memcmp|memchr|memcpy|memset|memmove|snprintf|strchr|strrchr|strlen|strcmp|strncmp|strcpy)$/) {
        print "STOP unexpected core import",$8; bad=1
    }
} END {exit bad}' "$out/r12.so.symbols"
echo "[PASS] R12 $1 ABI / 25 exports / restricted imports"
(cd "$out"; sha256sum r12.so)
phase=fixtures
here=$PWD
tmp=$(mktemp -d "$out/fixtures.XXXXXXXX")
trap 'rc=$?; rm -rf "$tmp"; if [ "$rc" -ne 0 ]; then echo "STOP R12 $phase ($rc)" >&2; fi' EXIT
cd "$tmp"
sh "$here/fixtures.sh"
for name in frontend test; do
    phase="QEMU $name"
    timeout -k 2s 20s qemu-mipsel -cpu 74Kf -E LD_BIND_NOW=1 \
        "$lib/ld.so.1" --library-path "$lib:$out" "$out/$name"
done
echo "[PASS] R12 $1 QEMU / synthetic ancestry and USB files only"
