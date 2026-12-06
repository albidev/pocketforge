#!/bin/sh
# Clean-build repeatability for the MIPS cross artifacts: builds them twice from scratch
# and requires byte-identical outputs; prints a sha256 manifest that can be compared
# across hosts (for example local arm64 versus CI amd64). Run inside the toolchain image.
# Usage: toolchain/repro.sh [MANIFEST_OUT]   (default build/repro/cross.sha256)
set -eu
MAKE=${MAKE:-make}
OUT=${1:-build/repro/cross.sha256}
ARTIFACTS="build/hello-mipsel build/probe-mipsel build/graphics-test-mipsel build/launcher-test-mipsel build/catalog-test-mipsel"
mkdir -p build/repro

build_once() {
    for a in $ARTIFACTS; do rm -f "$a"; done
    "$MAKE" -s native probe test-sdk-mipsel >/dev/null
    for a in $ARTIFACTS; do [ -f "$a" ] || { echo "toolchain-repro: missing $a" >&2; exit 2; }; done
    sha256sum $ARTIFACTS
}

build_once > build/repro/run1.sha256
build_once > build/repro/run2.sha256
if ! diff -u build/repro/run1.sha256 build/repro/run2.sha256; then
    echo "toolchain-repro: NOT repeatable (two clean builds differ)" >&2
    exit 1
fi
mkdir -p "$(dirname "$OUT")"
cp build/repro/run1.sha256 "$OUT"
cat "$OUT"
echo "toolchain-repro: OK (two clean builds byte-identical, $(wc -l < "$OUT" | tr -d ' ') artifacts)"
