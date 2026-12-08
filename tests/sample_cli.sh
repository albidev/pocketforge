#!/bin/sh
# Remaining arguments launch the headless binary, optionally through qemu-user.
set -eu
capture=$(mktemp -d build/sample-cli.XXXXXX)
cleanup() {
    rm -f "$capture/stdout" "$capture/stderr"
    rmdir "$capture"
}
trap cleanup 0

reject() {
    label=$1
    shift
    rc=0
    "$@" >"$capture/stdout" 2>"$capture/stderr" || rc=$?
    bytes=$(wc -c <"$capture/stdout")
    if [ "$rc" -ne 2 ] || [ "$bytes" -ne 0 ] || [ ! -s "$capture/stderr" ]; then
        echo "$label: expected exit 2, empty stdout and diagnostic (rc=$rc, bytes=$bytes)" >&2
        exit 1
    fi
}

limit=UUUUUUUUUUUUUUUUUUUUUUUUUUUUUUUU
reject missing "$@"
reject extra "$@" U D
reject empty "$@" ''
reject unknown_first "$@" '?A'
reject unknown_second "$@" 'A?'
reject unknown_after_exit "$@" 'B?'
reject lowercase "$@" u
reject non_ascii "$@" "$(printf '\377')"
reject too_long "$@" "${limit}U"

frames=$("$@" "$limit")
count=$(printf '%s\n' "$frames" | wc -l)
if [ "$count" -ne 33 ]; then
    echo "maximum_script: expected 33 frames, got $count" >&2
    exit 1
fi
before=$("$@" B)
after=$("$@" BAA)
if [ "$before" != "$after" ] || [ "$(printf '%s\n' "$after" | wc -l)" -ne 1 ]; then
    echo 'exit_suffix: expected only the initial frame' >&2
    exit 1
fi
rc=0
"$@" B 1<"$capture/stdout" 2>"$capture/stderr" || rc=$?
if [ "$rc" -ne 1 ] || [ -s "$capture/stderr" ]; then
    echo "flush_failure: expected exit 1 and empty stderr (rc=$rc)" >&2
    exit 1
fi
echo 'sample CLI: 9 rejected scripts, 32/33-byte boundary, exit suffix, flush failure'
