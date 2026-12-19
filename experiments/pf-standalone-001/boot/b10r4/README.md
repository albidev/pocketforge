# B10 R4 — observing the no-X Quit path

R3 remains blocked after the [intermittent stock Quit freeze](../b10r3/README.md#intermittent-quit-freeze-on-2026-12-17).
This slice provides an offline frontend and a separate passive USB serial
reader. It ships no new core, card writer, firmware or boot changes. Do not
replay R1 or R3. Keep the SanDisk, original media, prior captures and journals
intact.

## Offline lifecycle

The question is whether either shared object stalls when a synthetic caller
ends a READY session without X. Run `make test` here on Linux. For MIPS run
`make -C ../b10 test-qemu` in the pinned toolchain from this directory. The
parent target builds the two MIPS libraries first. R4 checks their accepted
hashes, then loads each with the dynamic MIPS loader under QEMU. The Linux
host builds separate libraries with a synthetic R3 fixture path.

Each library is opened, used and closed 32 times. The matrix crosses two
SELECT / START orders, RGB565 or 0RGB1555, unload-first or deinit-first and
four audio modes (batch accepted, batch returns zero, sample-only, no sink).
Deinit-first is an adverse ordering. The observer never presses X. An
unbuffered local trace records entry and return around the frame calls,
unload, deinit and dlclose. Each run has a 60-second external timeout.
Inspect `build/host-r2.log`, `build/host-r3.log` or the corresponding
`mips-*.log` in the build environment. On failure CI prints the tail.

A missing return narrows an offline failure to the last observed call.
A complete trace only establishes that this mock sequence returned. The
stock menu, device drivers, scheduling and H.OS teardown are absent.
The observer adds no messages to the real console. Its output must never
be attributed to a physical run.

## Adapter-only checks on macOS

Leave all TTL leads disconnected. With only USB attached, run:

    python3 -B uart_rx.py --list
    python3 -B uart_rx.py --check-port /dev/cu.usbserial-EXAMPLE

Listing uses device names only. Check the name against the USB adapter
by unplugging and replugging it. The second command opens the selected
adapter read-only, checks raw 8N1 settings and restores the previous
settings. Opening a serial port can change modem control lines. These
checks do not prove reception, logic voltage, pin identity or baud rate.

## Board connection remains blocked

The maintainer has a DSD TECH SH-U09C2 and a multimeter. The [manufacturer](https://deshide.com/product-details_1663169.html)
specifies jumper-selectable 1.8, 3.3 and 5 V logic. The actual R36S-V3.0
(2026.07.20) TX pad and level remain unknown. Do not infer either from
nearby rail labels or other revisions. A multimeter reading cannot prove
that a pad carries serial frames. Use board-specific evidence. Check
continuity only with all power removed, including battery and USB.

Before any future live capture, independently verify ground, board TX,
electrical compatibility and jumper setting. Only a verified board TX
to adapter RXD and a common ground are in scope. Leave VCC, TXD, RTS and
CTS disconnected. Never transmit, power the console from the adapter,
change boot arguments or repeat a frozen trial. No physical run is
authorized by this document.

## Capture contract for a separately approved session

The stock DTB has `stdout-path=serial0:115200n8` but the observed boot
arguments specify `console=tty1`. Linux serial console output and frontend
messages are unconfirmed. 115200 is the first candidate. The alternative
19200 comes from a different environment and needs independent evidence.

The future `--capture PORT` mode requires typed confirmation. It has no
terminal or transmit loop. It accepts only a selected USB serial character
device, disables echo and flow control, and reads for 90 seconds by
default (maximum 180 seconds, 2 MiB or 8192 chunks). Ctrl-C stops the
local reader. The private directory under the lab staging area holds
`rx.jsonl`. Each receive record has lowercase hex bytes and monotonic
microseconds since recording started. Times are read completion times,
not wire timings. Keep raw logs private. Do not paste raw terminal bytes.

No bytes, undecodable bytes, boot-only logs and runtime logs are distinct
outcomes. None alone identifies a Quit stall. A transport test does not
prove the frontend logs its callbacks. Only use messages that can be
attributed to the observed session and stage.
