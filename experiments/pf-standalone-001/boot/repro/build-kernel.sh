#!/usr/bin/env bash
set -euo pipefail

BOOT=/repo/experiments/pf-standalone-001/boot
PROFILE="${1:?Expected malta or hcdiag}"

case "$PROFILE" in
    malta|hcdiag) ;;
    *) echo "Invalid profile"; exit 2 ;;
esac

export LC_ALL=C
export TZ=UTC
export SOURCE_DATE_EPOCH=0
export KBUILD_BUILD_TIMESTAMP="Thu Jan 1 00:00:00 UTC 1970"
export KBUILD_BUILD_USER=pocketforge
export KBUILD_BUILD_HOST=builder
export KBUILD_BUILD_VERSION=1

export ARCH=mips
export CROSS_COMPILE=mipsel-linux-gnu-

REV=$(cat "$BOOT/repro/kernel-revision.txt")

SRC=/tmp/pf-kernel-repro/source
BUILD=/tmp/pf-kernel-repro/build
DEST="/out/kernel-$PROFILE"

test ! -e "$DEST"

mkdir -p "$SRC" "$BUILD"

git init -q "$SRC"

git -C "$SRC" fetch --no-tags --depth=1 \
    /history/linux "$REV"

git -C "$SRC" checkout --detach FETCH_HEAD

test "$(git -C "$SRC" rev-parse HEAD)" = "$REV"

cp "$BOOT/evidence/$PROFILE.config" "$BUILD/.config"

"$SRC/scripts/config" \
    --file "$BUILD/.config" \
    --disable LOCALVERSION_AUTO

if [[ "$PROFILE" == hcdiag ]]; then
    "$SRC/scripts/config" \
        --file "$BUILD/.config" \
        --set-str INITRAMFS_SOURCE \
        "$BOOT/repro/output/rootfs.cpio"
fi

make -C "$SRC" O="$BUILD" olddefconfig

make -C "$SRC" O="$BUILD" -j4 vmlinux

if [[ "$PROFILE" == hcdiag ]]; then
    make -C "$SRC" O="$BUILD" -j4 dtbs
fi

mkdir -p "$DEST"

cp "$BUILD/vmlinux" "$DEST/vmlinux"
cp "$BUILD/.config" "$DEST/kernel.config"

cd "$DEST"

if [[ "$PROFILE" == hcdiag ]]; then
    mapfile -t DTBS < <(
        find "$BUILD/arch/mips/boot/dts" \
            -name '*sf3000*.dtb' -type f
    )

    test "${#DTBS[@]}" -eq 1

    cp "${DTBS[0]}" sf3000.dtb
fi

mipsel-linux-gnu-readelf -h vmlinux > ELF.txt

if [[ "$PROFILE" == hcdiag ]]; then
    sha256sum vmlinux kernel.config sf3000.dtb > SHA256SUMS
else
    sha256sum vmlinux kernel.config > SHA256SUMS
fi

sha256sum -c SHA256SUMS

echo "[PASS] Kernel build: $PROFILE"
