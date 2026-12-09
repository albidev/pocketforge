#!/usr/bin/env bash
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
ORIG="$(git -C "$HERE" rev-parse --show-toplevel)"

BOOT=experiments/pf-standalone-001/boot
NATIVE=experiments/pf-standalone-001/native-launcher
REPRO="$BOOT/repro"

REV=$(cat "$HERE/SOURCE_REVISION")

APP_IMAGE=$(awk 'NR==1 {print $1}' "$HERE/application-image.txt")
BUILD_IMAGE=$(awk 'NR==1 {print $1}' "$HERE/build-image.txt")
QEMU_IMAGE=$(awk 'NR==1 {print $1}' "$HERE/qemu-image.txt")

for IMAGE in "$APP_IMAGE" "$BUILD_IMAGE" "$QEMU_IMAGE"; do
    test "$(docker image inspect "$IMAGE" --format '{{.Id}}')" = "$IMAGE"
done

WORK=$(mktemp -d "$HOME/Projects/pf-repro.XXXXXX")

echo "Build workspace: $WORK"

git clone --no-hardlinks --no-checkout "$ORIG" "$WORK/repo"

cd "$WORK/repo"

git checkout --detach "$REV"

mkdir -p "$REPRO/output"

for FILE in build-initramfs.sh build-kernel.sh test-boot.sh \
    kernel-revision.txt; do

    cp "$HERE/$FILE" "$REPRO/$FILE"
done

make -C "$NATIVE" bootstrap

docker run --rm --network none \
    -v "$PWD:/work" -w /work \
    "$APP_IMAGE" \
    sh -ec '
        make test-probe
        make -C experiments/pf-standalone-001/native-launcher cross
        make -C experiments/pf-standalone-001/emulator-runtime cross
    '

docker run --rm --network none \
    -v "$PWD:/repo" \
    "$BUILD_IMAGE" \
    bash "/repo/$REPRO/build-initramfs.sh"

for PROFILE in malta hcdiag; do
    docker run --rm --network none \
        -v pf-kernel-work:/history:ro \
        -v "$PWD:/repo:ro" \
        -v "$PWD/$REPRO/output:/out" \
        "$BUILD_IMAGE" \
        bash "/repo/$REPRO/build-kernel.sh" "$PROFILE"
done

bash "$HERE/artifact-manifest.sh" "$PWD" \
    > "$REPRO/output/ARTIFACT_SHA256SUMS"

diff -u \
    "$HERE/ARTIFACT_SHA256SUMS" \
    "$REPRO/output/ARTIFACT_SHA256SUMS"

docker run --rm --network none \
    -v "$PWD:/repo" \
    "$QEMU_IMAGE" \
    bash "/repo/$REPRO/test-boot.sh"

echo "[PASS] Reproducible PocketForge build"
echo "Artifacts preserved in: $WORK/repo/$REPRO/output"
