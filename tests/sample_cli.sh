#!/bin/sh
# Remaining arguments launch the headless binary, optionally through qemu-user.
set -eu

reject() {
    label=$1
    shift
    rc=0
    output=$("$@" 2>/dev/null) || rc=$?
    if [ "$rc" -ne 2 ] || [ -n "$output" ]; then
        echo "$label: expected exit 2 and no frames, got exit $rc: $output" >&2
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
echo 'sample CLI: 7 rejected scripts, 32/33-byte boundary, exit suffix'
