#!/bin/sh
set -eu
base='1: 00000000 0 FUNC GLOBAL DEFAULT UND __fxstat64@GLIBC_2.2 (2)
2: 00000000 0 FUNC GLOBAL DEFAULT UND __lxstat64@GLIBC_2.2 (2)'
accept() {
    printf '%s\n' "$1" | awk -f check_stock_abi.awk >/dev/null
}
reject() {
    if accept "$1"; then
        echo 'Unexpected ABI gate acceptance' >&2
        exit 1
    fi
}
accept "$base"
accept "$base
3: 00000000 0 FUNC GLOBAL DEFAULT UND read@GLIBC_2.19 (3)"
reject "$base
3: 00000000 0 FUNC GLOBAL DEFAULT UND fstat64@GLIBC_2.33 (3)"
reject "$base
3: 00000000 0 FUNC GLOBAL DEFAULT UND read@GLIBC_PRIVATE (3)"
reject "$base
3: 00000000 0 FUNC GLOBAL DEFAULT UND read@GLIBC_2.19.1 (3)"
accept "$base
3: 00000000 0 FUNC GLOBAL DEFAULT 12 export@GLIBC_2.33"
reject '1: 00000000 0 FUNC GLOBAL DEFAULT UND __fxstat64@GLIBC_2.2 (2)'
reject ''
echo 'PASS stock ABI gate synthetic cases (8/8)'
