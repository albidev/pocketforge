#!/bin/sh
# The pinned toolchain has QEMU but no Python dependency. Check the same
# stream oracle and compare directly with host captures when available.
set -eu
export LC_ALL=C
mkdir -p build/mips
cases=0
while read -r name report count ids length receipt; do
    cases=$((cases + 1))
    case "$name" in
        bad-ready) banner=BAD ;;
        *) banner=PF5 ;;
    esac
    rc=0
    printf '%s\n' "$banner" | timeout -k 2s 12s "$QEMU" -cpu 74Kf build/lab-mips "$name" \
        > "build/mips/$name.wire" 2>build/mips/log || rc=$?
    cat build/mips/log
    if test "$report" = complete; then test "$rc" = 0; else test "$rc" = 1; fi
    grep -Fxq "R9 $name retained=$count report=$report reaped=1" build/mips/log
    awk -v ids="$ids" -v n="$count" -v bytes="$length" 'BEGIN {
        if (length(ids)!=n) exit 1
        for (i=1;i<=n;i++) {
            id=index("123456789ab",substr(ids,i,1))
            if (!id) exit 1
            wire=wire sprintf("R5:%02d:%02d\n",i,id)
        }
        printf "%s", substr(wire,1,bytes)
    }' >build/mips/expected
    cmp build/mips/expected "build/mips/$name.wire"
    if test -f "build/host/$name.wire"; then
        cmp "build/host/$name.wire" "build/mips/$name.wire"
        echo "[PASS] R9 MIPS $name identical to host capture ($length bytes)"
    else
        echo "[PASS] R9 MIPS $name exact stream ($length bytes)"
    fi
done <cases.txt
test "$cases" = 11
