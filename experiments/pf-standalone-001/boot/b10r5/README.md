# B10 R5 — OTG Quit trace lab

Question: which callbacks of the simulated R2 control does the stock frontend
reach around Quit without X? The stock menu may consume the keys itself.
R5 never runs a child. It cannot observe the inside of H.OS, the bootloader,
a return after dlclose or which component froze. Keep R1/R3 blocked.

## First physical step: XIAO alone on the Mac

Disconnect the console and other boards. Use the existing development XIAO
ESP32-S3, USB data cable, no TTL leads. Wait for login to settle. Close serial
monitors. Run from this directory on the Mac with Python 3, no dependencies.

    python3 -B bridge.py --detect
    python3 -B bridge.py --check

The first command reads the USB registry without opening a serial port.
It distinguishes no matching USB identity, a missing modem callout and
multiple distinct matching ports. Earlier builds used one generic message
for all three cases. On macOS request descendant properties with ioreg -l
so the serial child can provide its IOCalloutDevice. Never substitute an
unrelated serial adapter. The second command rechecks selection after the
operator confirms the board.

Confirm XIAO only for the expected device. The utility requires one USB modem
callout under 303a:1001 in IORegistry. This is a shared identifier, not proof
of identity. An exclusive raw serial session restores its settings on exit.
Only HELLO 1, CFG MODE and NET STATUS are sent. Expect NET 1 1 1 and PASS.
No endpoint probe, config mutation, flash, card, private logs or login link.
Before the first request discard pending bytes privately until 400 ms
of quiet, with a 3 s, 128 read and 16 KiB budget. A disconnect or exhausted
budget stops the session before any command. The reply parser stays strict.
On persistent input close competing tools and wait. Report only status or STOP.

## Optional stored destination check on the owner's development XIAO

When provisioning history is unclear, the owner can explicitly authorize
one local USB read and reset. Keep the console unplugged. Use macOS with
the trusted esptool 5 Python environment (5.7.0 in the lab). For pyenv,
select the interpreter beside the real executable, outside the shims.

    "$(dirname "$(pyenv which esptool)")/python" -B endpoint.py

Confirm XIAO only for the known unprotected lab board. The command repeats
the application handshake, checks the serial device and enters the S3 ROM.
It rejects secure download, secure boot, encrypted flash and mismatched
partition layouts. It requests a hard reset on leaving the ROM session.
If interrupted, unplug and reconnect the XIAO alone. The gateway may
resume its normal Wi-Fi and Tailnet activity on boot.

The reader checks the known single-app table and scans live NVS headers,
skipping unrelated payloads. It checks the gateway namespace, blob index,
chunks, lengths and CRCs. The current record takes priority. A corrupt or
ambiguous current key blocks legacy fallback. The selected blob contains
private Wi-Fi data in process memory. Use a trusted Mac without tracing.
No dump, address, credential or driver exception goes to the terminal or
a log. Python cannot guarantee erasure of every in-memory copy. No stub,
flash program, erase, CFG mutation, OPEN or PROBE. The comparison uses
local Tailscale IPv4 if available. Only the stored destination is checked.
Profile validity, effective connectivity and receipt remain untested.

- EMPTY means both address and port are unset. Stop before provisioning.
- MATCH MAC TCP 43105 means the saved pair matches this Mac. Check lab
  authorization and the receiver before a separate transport test.
- OTHER TARGET, MAC IP UNKNOWN or STOP means preserve settings and stop.

## Owner-approved Mac trial with automatic readback

Use a trusted lab Mac with Tailscale CLI, esptool 5 and only the authorized
development XIAO attached. Keep console and storage disconnected. Do not
change USB devices or use a second client during the trial. The local
inspection privacy and reset constraints above apply to every mode.

    py="$(dirname "$(pyenv which esptool)")/python"
    "$py" -B mac_trial.py setup

The script checks for one online pocketforge-gateway peer, reserves TCP
43105 only on this Mac's Tailnet IPv4, and pins the USB port and serial.
Confirm XIAO. Only EMPTY permits the dry run for setup. SAVE R5 commits
the proposed endpoint. To cancel, press Enter at the dry run prompt.
If setup finds MATCH MAC TCP 43105, it stops without saving or testing.
The earlier "unexpected stored destination" message also covered this case.
Use smoke mode below only if the expected receipt is still pending. Do not
clear an already matching destination just to repeat setup.

The firmware stages IP and port after CFG CANCEL and rewrites its NVS
configuration record once, including existing Wi-Fi profiles. No credentials
are entered or sent over the provisioning protocol. The private ROM check
verifies the stored pair and resets into the application. Do not unplug.
The trial requires NET readiness, the expected peer and address, the PF5
banner, one exact SMOKE record, clean EOF and the USB acknowledgements.
The receiver starts automatically. No console or OTG verification is implied.

The first physical attempt stopped before staging. The USB check subsequently
returned NET 1 1 1 with 292 pending bytes. The old diagnostic could mean
either a startup reply mismatch or a timeout. After a reset, allow 16 s
for boot and poll readiness for up to 150 s. Print only validated NET
transitions and periodic status. At most three retries for noisy startup
frames require a fresh read-only handshake. A bad mode or disconnect stops
the trial. No automatic retry of any save or transmission.

The next physical attempt stopped on 9,127 pending bytes before the first
post-reset request. The Mac trial now drains startup bursts privately for
up to 90 s, 16,384 reads or 512 KiB, requiring 800 ms of silence. This
also covers pending input at the next trial start. The standalone bridge
check retains its original short limits. A persistent stream still stops
the trial. No input from a drain counts as a protocol acknowledgement.

The first reported smoke-only attempt reached NET 1 1 1 after reset,
then stopped with "reply too long". The previous reader stopped at 64
bytes without LF. No command phase, line content or receipt was captured.
The Mac now separates complete ESP-IDF diagnostics from OPEN, RECV, SEND
and CLOSE replies using the development CLI log prefix. Per request the
limits are 4 seconds, 8192 bytes, 32 diagnostics and 1024 bytes per line
including LF. Protocol replies still fit in 64 bytes with LF. Unknown
oversized lines and mixed replies fail. No payload is printed. Config
and handshake exchanges keep their strict framing. A Mac receipt is
reported independently of USB cleanup. No automatic retry of any event.
The separate Linux relay still needs physical validation.

If interrupted after saving, inspect with endpoint.py first. Never repeat
an uncertain save. For a confirmed match only, repeat the transport without
a configuration write with `"$py" -B mac_trial.py smoke`. To restore the
previously empty destination on this same authorized device and Mac, use
`"$py" -B mac_trial.py clear` and confirm CLEAR R5. That separate action
requires a match, sends CFG CLEAR ENDPOINT and saves once, verifies EMPTY
and checks NET after reset. It does not open a stream. This restores the
endpoint fields, not a byte-for-byte NVS image. Stop on any other target.

## Physical Mac transport acceptance on 2026-12-19

PASS at 334ad25 for one maintainer-reported smoke-only session with the
development XIAO attached directly to the Mac. The stored destination
matched the Mac on TCP 43105. After reset the host retried two startup
handshakes, then saw NET 1 1 0 at +10 s and NET 1 1 1 at +13 s of polling.
The reader skipped four ESP-IDF lines during OPEN and one during CLOSE.
The Mac accepted the expected peer and sent PF5. The gateway verified the
banner and acknowledged the send. The receiver independently verified
one synthetic SMOKE and EOF. This test did not save any configuration.

The log traffic explains why a single short line is an unreliable framing
assumption. The earlier failed line was not captured. No cable fault is
established. The Linux relay now applies the same bounded diagnostic
filter to stream commands only. Each exchange accepts at most one 64-byte
reply including LF. Stream reads use a 3.7 s overall budget, at most 512
USB transfers, 8 KiB and 32 diagnostic lines up to 1024 bytes each. The
initial quiet check and development handshake remain strict. The stock
loader check below covers the monotonic clock dependency.
Host fixtures cover four fragmented logs at OPEN and one at CLOSE, duplicate
replies, oversized lines, flooding, malformed prefixes and embedded text.
Console OTG, callback delivery and Quit are unverified. Do not repeat
setup or clear the working endpoint for this step.

## Separate one-shot transport check

Existing development firmware implements OPEN, RECV, SEND and CLOSE against
the stored fixed Tailnet target. Wi-Fi-only provisioning can leave it empty.
NET 1 1 1 says nothing about that target. No replacement firmware is needed.
Do not test an unknown or existing unrelated endpoint. Stop if the configured
destination is unknown. Check the original provisioning record first. A change
requires a separate decision, known previous settings and rollback.
Protected firmware stays excluded. Use a dedicated test Tailnet with ACLs
restricted to this pair and port. Never forward a public port. A source
address and a protocol banner are not application authentication.

Only with the authorized lab Mac already provisioned at TCP 43105, run in
two terminals with the XIAO still connected directly to the Mac.

    python3 -B bridge.py --listen MAC_TAILNET_IPV4 ESP_TAILNET_IPV4
    python3 -B bridge.py --smoke

The listener binds only the selected Tailnet address, checks the exact peer,
and accepts one connection within 90 s. It sends a fixed PF5 newline banner.
The USB client requires the exact banner via RECV before sending one synthetic
R5:00:00 line. Only the receiver can report delivery. It prints allowlisted
events with local elapsed receive time and keeps no files. The first terminal
must report SMOKE. Stream errors terminate the test. Stop with Ctrl-C and
disconnect the XIAO. Allow firmware idle expiry after an interrupted stream.
Neither check validates a console run.

## Instrumentation and relay

The opt-in B10_R5 build of the R2 core posts two-byte sequence/event datagrams
to a Linux abstract socket. Each distinct marker tries one nonblocking send
from a temporary socket, preserves errno and ignores transport failure. There
is no queue flush, worker, USB access, fork or wait in the unloadable library.
First frame and first visible Select or Start only. END marks the end of the
callback body, before return to the caller. No child execution or file check.
The displayed READY state describes the control, not the USB link.

A separate, independently started relay owns one session. The explicit
--otg-lab mode uses Connected R2 discovery, single candidate, verified device
node and live descriptor, CDC bulk interface, claim and quiet preflight.
It never detaches a driver. It checks development mode, NET and the same
fixed banner before binding the local channel. Each accepted event becomes
one fixed nine-byte line R5:ss:ee with LF (two decimal digits per field,
nine bytes including LF). The IDs are defined in trace.h and bridge.py.
No payload, target or commands from the core or network are forwarded.
A gap, malformed reply, timeout, USB loss or failed cleanup invalidates
the session. One 20 s IPC wait per event, bounded USB exchanges, at most
12 distinct IDs. The Mac ends a capture after 28 s idle or 75 s total.
Local send loss can mimic a stall. Even a complete sequence requires
independent visual confirmation of menu return. A trusted single-user lab
is required because local datagrams do not authenticate the emitting process.

## Independent processes and stock ABI preflight

On the lab Mac use Docker Desktop with the local engine, the trusted
checkout and the existing regular ~/Projects/r36s-lab/decoded.img. Run
`python3 -B offline.py` here. There are no disk or port arguments. The
pinned public toolchain builds first. A read-only local image mount checks
the factory registries and stages only the two hash-verified stock files
libc.so.6 and ld.so.1 in a private temporary directory. The image detaches
before the test. The container has no network and reads the checkout and
the pair read-only. Its temporary builds are discarded. Keep all vendor
material private. No SD, XIAO, root permissions or live mount are needed.

The stock check links against the verified libraries with explicit startup
objects, then audits ELF format, dependency lists, versioned imports, the
25 core exports, clock_gettime and both stat64 checks. QEMU uses the
explicit loader and eager binding. The real relay must load and refuse an
invalid argument before any hardware discovery. The separate relay fixture
runs the same stream and event pump with synthetic USB and real poll/recv.
A shell starts it before an independent process loads the actual shared
core and calls the frontend callbacks. The three runs require 11 ordered
markers, a 20 s idle timeout with cleanup, then a fresh bind and 11 markers
with reversed teardown. No X or child in the core. The outer timeout is
a failure. CI exercises the same procedure with the cross-toolchain
libraries only. Its hashes do not identify a stock build.

This proves only the tested loader and process behavior when successful.
On H.OS, the B09 RAM root observation does not establish that the SD copy
of rcS runs. The script name in the driver is not a verified launch route.
Do not install startup hooks, change cubevol or invoke vendor lifecycle
functions. R1's child result does not authorize relaunch from a core.
A verified independent startup and stop route on the console remains open.

### Stock-loader result on 2026-12-19

At `d6a9141` the maintainer reported PASS on macOS with the factory
registry, loader and libc hashes verified. The private stock build passed
the clock and stat64 checks and exported 25 core functions. Versioned
import counts were 10 for the core, 41 for the relay, 23 for the mock
relay and 4 for the frontend. The two temporary build hashes were

| Test output | SHA-256 |
| --- | --- |
| r5.so | `124c3d5cf3a1f7f9ae02905df79996ef248bdf13b460ad4dec9174ca432f58fb` |
| relay | `fee05f7740d264e0218fd5777ae900fb592890020cef89bd9a8169346f5c4798` |

The real relay loaded and rejected an invalid mode. With the synthetic USB
fixture, both teardown orders delivered all 11 events. The idle session
timed out, closed and released the fixture before the next bind. The
frontend also ran without a receiver. No card or USB access. The hashes
identify these discarded test builds only. CI #1062 and Native Launcher
#189 passed at the same commit using the separate toolchain sysroot.

### Static startup inventory

Run `python3 -B startup.py` from this directory on the lab Mac. It reuses
the read-only decoded image mount and factory registry check. No Docker,
console, card or USB board is required. Only the SD copy of rootfs is
inspected. No script is executed or copied. Keep the image private.

For inittab, rcS, rcK and rc.local the output gives a SHA-256 and literal
reference tags or a file status. Snn counts init.d entries starting with S
and two digits. BOTH counts text candidates mentioning both start and stop.
The scan skips blank lines and whole-line comments. Inline comments,
quoted strings and conditional branches can match. Variables or other
naming conventions can hide references. Files with NUL bytes, nonregular
files and files over 128 KiB are skipped. The init.d limit is 128 entries.

Use the fingerprints for comparison with a future read-only observation
of the live filesystem. Even matching bytes cannot establish execution.
Require independent evidence of startup, stop and exclusive USB ownership
before considering a console trial. Do not edit the init scripts.

## Verification and holds

    make test
    make test-qemu

Linux host and pinned MIPS toolchain respectively. The original in-process fixture uses a separate
socket name. The split check uses the core's actual socket name inside
an isolated container. Both use synthetic USB. Real callbacks exercise missing and saturated
receivers, reversed teardown and the USB protocol. Host Python consumes the
C-generated bytes and rejects partial, malformed and reordered captures.
QEMU binaries are test outputs only. No SD installer or automatic relay start.
The Mac receipt and offline stock-loader checks passed. Before a console
trial require a verified way to start and stop an independent relay under
stock Linux, exclusive USB ownership, an ABI check of the actual candidate,
an approved replacement-media plan, dry run and rollback. Never launch
the relay from the observed core. No physical Quit retry is part of this step.
