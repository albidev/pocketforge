# PF-BOOT-001 — Validation Runbook

## Historical evidence verification

Run:

    ./verify-evidence.sh

This validates recorded boot markers and golden frame
parity against the versioned launcher and core fixtures.

It does not execute QEMU or rebuild the kernel.

## Build environment

    docker build -t pocketforge-kernel:dev .
    docker build -f Dockerfile.qemu -t pocketforge-kernel:qemu .

Kernel revision and historical configurations are
recorded in evidence/.

Full automated kernel and initramfs reproduction
remains an open engineering task.

## Physical acceptance

Physical execution remains gated on verified board
compatibility, memory ownership, UART availability
and a supported boot path.

Do not write NOR or the original SD card.
