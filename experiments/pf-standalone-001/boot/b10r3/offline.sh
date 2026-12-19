#!/bin/bash
# Run from a fresh checkout. No card, root privileges or Docker access to the lab.
set -euo pipefail
[[ $# == 1 && "$1" =~ ^[0-9a-f]{64}$ ]] || { echo "Expected R3 CI digest"; exit 1; }
cd "$(dirname "$0")"
repo="$(git rev-parse --show-toplevel)"
rel=experiments/pf-standalone-001/boot/b10r3
test "$(uname -s)" = Darwin
test -f "$HOME/Projects/r36s-lab/decoded.img"
test -x "$(brew --prefix llvm)/bin/llvm-readelf"
docker info >/dev/null
mkdir build
docker build -t pocketforge-mips:b10r3 "$repo/toolchain"
docker run --rm --network none -v "$repo:/work:ro" -v "$PWD/build:/work/$rel/build" \
    -w "/work/$rel" pocketforge-mips:b10r3 make test-qemu
printf '%s  build/libemu_pocketforge.so\n' "$1" | shasum -a 256 -c -
printf '%s  build/pfb10.elf\n' 61091ed07ac240f7ce2f2b943b78e4f5dd7972bcabf1da881f3428d366f9a36b | shasum -a 256 -c -
python3 -B - <<'PY'
from pathlib import Path
import sys
here = Path.cwd()
sys.path.insert(0, str(here.parent / "b09"))
import preflight
preflight.main(here, "B10 R3")
(here / "build/stock-ok").write_text(preflight.digest(here / "build/libemu_pocketforge.so") + "\n")
PY
echo "[PASS] B10 R3 FILE CHECK VERIFIED / NO CARD ACCESS"
pwd
