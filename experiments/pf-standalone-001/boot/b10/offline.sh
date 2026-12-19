#!/bin/bash
# Run from a fresh checkout. No card, root privileges or Docker access to the lab.
set -euo pipefail
cd "$(dirname "$0")"
repo="$(git rev-parse --show-toplevel)"
rel=experiments/pf-standalone-001/boot/b10
test "$(uname -s)" = Darwin
test -f "$HOME/Projects/r36s-lab/decoded.img"
test -x "$(brew --prefix llvm)/bin/llvm-readelf"
docker info >/dev/null
mkdir build
docker build -t pocketforge-mips:b10 "$repo/toolchain"
docker run --rm --network none -v "$repo:/work:ro" -v "$PWD/build:/work/$rel/build" \
    -w "/work/$rel" pocketforge-mips:b10 make test-qemu
python3 -B audit.py
