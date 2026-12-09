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

## B07 reproducible build

Two independent workspaces produced nine byte-identical
artifacts and passed QEMU system-mode acceptance.

The recorded Docker image identities and pinned Git sources
are required. The historical kernel volume is mounted read-only.

Run from the repository root:

    bash experiments/pf-standalone-001/boot/repro/rebuild.sh

The wrapper creates a fresh workspace, rebuilds artifacts,
compares their hashes and runs virtual boot acceptance.

The individual build stages and independent comparison
were validated by the maintainer. The consolidated wrapper
also passed an end-to-end run on 2026-12-09, including the
nine-artifact SHA-256 comparison and QEMU boot acceptance.
Three QEMU boot acceptance runs passed in total.

Reconstructing the Docker images from scratch remains open.
Physical deployment is not supported by this pipeline.

See HARDWARE_COMPATIBILITY.md for target bring-up gates.
