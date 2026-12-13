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

## B09 physical evidence handoff (read-only)

1. Identify PCB revision from photographs of the actual unit, using existing photos where available. Record board label, SoC marking if visible, and panel marking if available without further disassembly. Do not infer these from the shell or stock DTB.
2. Record the experimental card identity, currently retained R2.2c18 candidate, and recent successful cold boots. Do not remove or overwrite the known-good operational candidate. If the media baseline is uncertain, stop before additional boot trials or any writes.
3. If UART access is available, establish ground, TX pad identity and signal level from board-specific evidence before attaching a compatible receive-only adapter. Do not connect its power or transmit pins. If pinout or voltage is unknown, stop; use photographs and documentation first. Do not send bootloader commands.
4. Capture an ordinary boot log on the host. Retain the raw transcript locally; record a SHA-256 and sanitized observed boot stages, actual memory reports, and any device discovery lines. Unknown or absent evidence remains unknown. No firmware, secrets or private logs committed.
5. Review the observed boot route and resource ownership before proposing any native ELF physical test. If no supported route exists, record BLOCKED. No boot image, integrity bypass, NOR writes or original SD writes.

B09 is evidence collection, not deployment. No serial connection or cold boot is required merely to record existing evidence. The software candidate manifest remains separately available in native-launcher.

## B09-M — SanDisk 32 GB replacement-media baseline (2026-12-13)

Maintainer reports a separate SanDisk 32 GB microSD available; UART adapter is not yet available. Neither the new card identity nor its contents, capacity, integrity or boot stability have been verified. UART evidence is deferred, not waived. Preserve the existing Bliksem R2.2c18 operational candidate and original XB-6 card unchanged.

First gate (read-only host inspection): disconnect other removable cards, insert only the SanDisk in the Mac reader, run `diskutil list external physical`, then `diskutil info /dev/diskN` using the newly observed whole-disk identifier. Record reported capacity, external/removable status, device name and existing partition layout. Disk numbers are not persistent; never reuse disk12 by assumption. If the device is ambiguous, stop. Do not initialize, erase or repair the card.

Second gate (plan only, separate explicit authorization): select an existing verified factory backup, verify its recorded SHA-256 and exact byte length, confirm target capacity and current target identity, and obtain owner approval to overwrite only the SanDisk. Use a reviewed reversible media procedure and verify the image-sized readback before any boot trial. Preserve any pre-existing SanDisk data before writing. No partition expansion, kernel replacement or upstream port at this stage.

Third gate: with the unchanged stock baseline on the SanDisk, record repeated cold boots, menu navigation, representative stock game launch and return, and any splash freeze. Stop on first unexpected failure. Media acceptance does not establish independent native execution, AVP ownership, or a supported custom boot path.

Current disposition: READY for read-only identification only; media writes and physical boot trials remain separately gated. No SD or NOR operation performed by this documentation change.
