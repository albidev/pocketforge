# HC1600 physical lab handoff — 2026-12-08

This is the maintainer's physical experiment record for one R36S clone, not a release
compatibility claim. Read this and [experiment ledger](HC1600_EXPERIMENTS.md) before any
HC1600 hardware task. The [static discovery baseline](HC1600_FIRMWARE_FINDINGS.md)
remains useful but predates this session. Evidence is maintainer terminal output,
physical observations and a photo of DIAG 001 running; this PR does not rerun them.
No vendor binaries, personal catalog, dumps, or ROM images are published here.

## B10 R12 process ancestry and USB snapshot — 2026-12-19

[Offline candidate and test procedure](../experiments/pf-standalone-001/boot/b10r12/README.md).
R1 identified the frontend as a parent of its test child. Neither R1
nor R6 identified the frontend's own parent. R12 combines a bounded
PID / PPID walk with sysfs interface and driver link metadata for one
303a:1001 match. No USB claims, subprocesses or per-frame reads.
Host fixtures passed including cycles, missing entries, duplicate USB
matches, both pixel formats and 32 load cycles. ASan and UBSan passed
with leak detection disabled. The preview is synthetic. Next check
the stock loader offline. No console observations or physical access.
Keep R6 installed and R1/R3 blocked.

## B10 R11 independent launch review — 2026-12-19

[Launch decision and inventory](../experiments/pf-standalone-001/boot/b10r11/README.md).
The external lab supervisor can order the launch. The matching R6
startup files alone do not establish an equivalent mechanism on this
console. A separate R36SX trace motivates checking icube.sh separately
from the switching scripts. Owner Mac inventory passed at 3e0ed56.
All five scripts were absent. Driver and hcprojector literals alone
do not establish a caller. The separate read-only diagnostic found three
UTF-8 XML fragments. The sole factory autorun had empty file and driver
attributes. 136 file elements carried a core attribute. No independent
pre-launch route was verified. The integrated fragment reader passed
11 synthetic tests. R12 follows up on the missing parent evidence. Keep R6 installed, R1/R3 blocked and stock
services unchanged. No physical deployment or USB access.

## B10 R10 independent relay lifecycle — 2026-12-19

[Launch contract and resource measurements](../experiments/pf-standalone-001/boot/b10r10/README.md).
The external Linux test driver launches a one-shot listener before
the R5 frontend. Only a valid first marker starts a worker. Local
tests covered idle, invalid input, partial trace, both teardown orders
and a stuck synthetic worker. Six host tests passed including ELF
accounting and the mocked stock preflight. ASan and UBSan passed
with leak detection disabled. Ordinary host PSS samples were 167–169
KiB armed and 239–254 KiB active. These are not console measurements.

[Stock loader check](../experiments/pf-standalone-001/boot/b10r10/README.md#stock-loader-result-on-2026-12-19)
passed on the lab Mac at 719db03 in PR #118. Dynamic MIPS QEMU verified
25 exports, duplicate rejection and idle expiry with no worker. Both
teardown orders completed 11/11. The stalled run retained all 11 with
delivery unconfirmed and reaped the worker before a successful rebind.
The mock relay had 18,624 PT_LOAD bytes spanning six 4 KiB pages.

R11 evaluates launch options offline. A verified H.OS launch mechanism, target memory headroom,
exclusive USB access and recovery remain open. No startup or media
change. Keep R6 installed and R1/R3 blocked.

## B10 R9 offline callback delivery — 2026-12-19

[Case table and limits](../experiments/pf-standalone-001/boot/b10r9/README.md).
The R5 test frontend, R8 collector and simulated gateway fed the R5
Mac parser on Linux. All 11 host cases passed. A lost worker report
still allowed a full 99-byte receipt. Cutting four bytes caused receiver
rejection despite a complete local worker report. An invalid banner
uncovered a lost failure report when the event queue disconnected.
The collector now uses a separate socket pair for the report. Local
ASan and UBSan passed with leak detection disabled.

No card or physical gateway access. Keep R6 installed and R1/R3 blocked.
R10 tests an independent launch and measures resources offline.
No demonstrated autonomous launch or resolution of the Quit freeze.

## B10 R8 stalled USB transport — 2026-12-19

[Experiment and verification](../experiments/pf-standalone-001/boot/b10r8/README.md).
The R7 virtual-clock control consumed one of 11 queued events when
begin took 21 s. In the independent R8 collector test, events 2–11
were generated only after OPEN or SEND stalled. The driver received
all 11 before unblocking the worker. Stalled CLOSE and release also
preserved the snapshot. All 12 host cases passed including worker exit,
partial and invalid sequences. Local ASan and UBSan passed with leak
detection disabled.

No physical tests. The snapshot is volatile and a missing worker
report leaves delivery and cleanup unknown. Keep R6 installed, leave
stock startup alone and keep R1/R3 blocked. R9 joins the frontend, collector and receiver offline.

## B10 R7 independent relay timing — 2026-12-19

[Session contract and tests](../experiments/pf-standalone-001/boot/b10r7/README.md).
The synthetic relay can arm before launch without claiming USB, retain
a complete session during gateway startup and deliver the first six
events before Quit when ready. Host virtual deadlines and eight process
tests passed, including both teardown orders and rejection of incomplete
traces. ASan and UBSan passed locally with leak detection disabled.
The Mac parser was exercised with synthetic bytes. No stock process,
real gateway, SD or boot change. Keep R6 installed and R1/R3 blocked.

R8 tests stalled transport calls offline. The R7 loop checks time between calls. It cannot interrupt a hung
adapter. Independent startup, USB ownership, physical tracing and the
cause of intermittent Quit freezes remain unresolved.

## B10 R6 observer — 2026-12-19

At 15df002 the maintainer confirmed the offline inventory of the factory
SD copy. The three hashes are pinned in [R6](../experiments/pf-standalone-001/boot/b10r6/README.md).
The separate read-only observer compares each file under PID 1's root
and checks its filesystem type and mount ID. Synthetic host checks passed
including both exit orders. At 5a470f7 the maintainer reported stock QEMU
PASS with three factory references, 25 exports, 13 core imports and 32
synthetic cycles. TMPFS describes the fixture.

The [physical R6 observation](../experiments/pf-standalone-001/boot/b10r6/README.md#physical-observation-on-2026-12-19)
followed the [single R3 to R6 transition](../experiments/pf-standalone-001/boot/b10r6/README.md#one-supervised-r3-to-r6-transition)
in #118. The photo shows RAMFS for the root of PID 1 and MATCH / FAT /
UNKNOWN for inittab, rcS and rcK. The maintainer reported one successful
Quit without a freeze. Mount IDs, physical volume and actual script
execution remain unverified. No partition readback transcript supplied.
Keep the SanDisk on R6. No R1/R3 retry, restore or startup modification.

The [offline init review](../experiments/pf-standalone-001/boot/b10r6/INIT_FLOW.md)
matched both dispatchers to Buildroot 2021.05. The factory inittab differs.
Factory inittab maps sysinit to rcS (28) and shutdown to rcK (37).
An idle R5 relay timed out after 20 s on a host with mock USB. Boot and
shutdown cannot be assumed to bracket a game session.
The [seven-service inventory](../experiments/pf-standalone-001/boot/b10r6/INIT_FLOW.md#seven-factory-services)
found console redirection on the cubevol respawn row. S10 sets up mdev
before S23 references hcmusb. S41 has one background launch and no
stop dispatch. A shutdown launch attempt is possible if interpreted.
There is no evidence for a second instance or a link to game Quit.
Keep R6 installed.

[Offline hcdaemon review](../experiments/pf-standalone-001/boot/b10r6/INIT_FLOW.md#offline-s41-target-review)
found one candidate at rootfs/usr/bin/hcdaemon among five paths. S41
uses PATH. The 6,532-byte MIPS executable contains a /dev/mem string
and imports mmap64 and munmap. No demonstrated duplicate guard, USB
ownership or connection to Quit. Preserve the service and do not run
it for diagnosis.

## B10 R5 update — 2026-12-19

The first Mac attempt stopped during discovery with one XIAO reported.
The maintainer compared IORegistry output with and without -l. Only the
full property inventory included the modem callout under 303a:1001.
The utility now requests child properties and distinguishes missing USB
identity from missing serial ports or ambiguous matches.
Inventory-only `--detect` passed on the Mac at 6ca2f9f. The subsequent
USB check stopped on pending input before HELLO. At 0da0d72 the
maintainer reported 64 bytes discarded, quiet input, development handshake
and NET 1 1 1 PASS. CI 6/6 PASS. No endpoint probe or card operation.

[OTG trace lab](../experiments/pf-standalone-001/boot/b10r5/README.md)
uses the development XIAO ESP32-S3 and a Mac receiver. The maintainer
confirmed EMPTY at aec6f4a and one online gateway with a USB serial number.
The owner approved a development settings save for this Mac and one
synthetic transmission. Setup requires a fresh EMPTY check and readback.
At d6a4e84 the dry run passed and the first post-reset readiness check
stopped before staging. The maintainer then reported 292 pending bytes,
NET 1 1 1 and gateway online. The old message did not distinguish a timeout
from unexpected serial data. The next run
at 5e165bb stopped on 9,127 pending bytes at the first reset, before staging.
The maintainer subsequently reported NET 1 1 1 and stored MATCH MAC TCP
43105. Setup stopped before saving or connecting. The saved target is
confirmed. The available transcript does not identify which run wrote it.
Smoke-only then reported two startup retries, NET 1 1 0 at +10 s and
NET 1 1 1 at +13 s. The stream check stopped with "reply too long".
The original log does not establish a cable fault, command phase or delivery.
At 334ad25 the maintainer reported Mac transport PASS with the same setup.
Two startup retries preceded NET 1 1 0 at +10 s and NET 1 1 1 at +13 s.
The reader filtered four ESP-IDF log lines during OPEN and one during CLOSE.
The Mac accepted the expected peer, sent PF5 and verified one SMOKE and EOF.
No settings write in this smoke-only session. Keep the matching endpoint.
Rollback to EMPTY was not exercised. No firmware or SD install.
The separate relay reader passed synthetic host diagnostics with fragmented
logs and invalid replies. New offline.py checks the stock
loader and libc, the clock and stat64 imports, shared core and independent
relay fixture with synthetic USB. The CI sysroot is a separate control.
No verified independent H.OS launch path. Do not assume the SD rcS runs.
At d6a9141 CI 6/6 and the maintainer's [offline stock loader check](../experiments/pf-standalone-001/boot/b10r5/README.md#stock-loader-result-on-2026-12-19)
passed with 25 exports, clock and stat64, 11 ordered markers in each
teardown order, idle cleanup and rebind. USB was simulated. The real relay
exited on an invalid mode before discovery. A read-only static inventory
of the factory SD copy can supply fingerprints for comparison. H.OS relay
startup, stop, USB ownership and physical trace remain open.
R1/R3 remain blocked. UART set aside.

## B10 R4 update — 2026-12-19

The maintainer reports a DSD TECH SH-U09C2 and a multimeter available.
macOS listed a USB serial port. No UART frames, pin assignment or signal
level have been verified. See the [adapter-only checks](../experiments/pf-standalone-001/boot/b10r4/README.md#adapter-only-checks-on-macos).
The intermittent stock Quit freeze before X keeps the SanDisk on hold.
Preserve the media and private backups. Do not retry R1 or R3.

## Executive status

- REA-056 R0: maintainer reports PF-LAUNCHER-001 physical acceptance 9/9 PASS, including navigation, X isolation, FN, stock Quit/relaunch and stock game launch. Real shared SDK Home works under H.OS. Catalog, actual Play, save preservation, exact artifact readback and stable boot remain open. See [R0 acceptance](HC1600_EXPERIMENTS.md#rea-056--pf-launcher-001-r0-physical-acceptance-99-pass).

- REA-056 earlier milestone: the maintainer photo shows the first PF-LAUNCHER-001 shared SDK Home
  render on physical HC1600 with all four mode cards. The photo alone verifies rendering;
  the later R0 result above covers navigation and lifecycle for that reported session.
  See [first-render evidence](HC1600_EXPERIMENTS.md#rea-056--first-shared-sdk-launcher-render-on-physical-hc1600).

- REA-055: physical DIAG-006 photos confirm empty proc input/sysfs input inventories, absent /dev/input (ENOENT), zero evdev/joystick scan, and registered major 13 INPUT in /proc/devices. IPC attached. Standard Linux analog discovery negative on this runtime; proportional analog capability remains unknown. Preserve DIAG-004 digital checkpoint, continue launcher integration; see [runtime evidence](HC1600_EXPERIMENTS.md#rea-055--diag-006-physical-runtime-inventory-2026-12-08).

- REA-054 follow-up: DIAG-005 maintainer reports all zero/UNKNOWN in Linux input discovery. Bounded scan negative; no proportional input demonstrated. Exact counters and digital regression still to confirm. Preserve DIAG-004 baseline; do not infer analog hardware absence.

- DIAG-004 exact source checkpoint is available in [PR #46](https://github.com/albidev/pocketforge/pull/46), commit cfd1891. Do not reconstruct or modify the hardware baseline for subsequent experiments. REA-054 DIAG-005 is a separate host-tested Linux analog capability probe; MIPS and physical gates remain open.

- REA-053: maintainer confirms native thumbstick digital aliases: left stick
  mirrors D-pad; right stick mirrors ABXY (up X, down B, left Y, right A).
  Right down-right activates B+A. Do not model these as independent controls
  or infer proportional analog positions. See [confirmed mapping and HAL rules](HC1600_EXPERIMENTS.md#rea-053--integrated-thumbstick-digital-aliases-maintainer-confirmed).
  Separate analog discovery remains open.

- REA-052: DIAG-004 native digital decoder physically passed all 15 individual
  buttons (including X/Y, all shoulders and FN) and four simultaneous pairs.
  19/19 reported checks. See [acceptance evidence](HC1600_EXPERIMENTS.md#rea-052--diag-004-physical-digital-decoder-acceptance).
  Analog axes, physical release/lifecycle and stable SD boot remain open.

- REA-050: DIAG-003 physically attaches to native read-only IPC; 15 distinct
  digital bit labels reported including FN, ABXY and four shoulders. See mapping
  below. Simultaneous input, analog axes and lifecycle checks remain open.

- Native **content-mode** Libretro execution under stock H.OS is demonstrated on one
  device and one experimental card. V2 completed 9/10 acceptance checks, including
  stock Quit, relaunch and a stock game; app-requested shutdown failed.
- PF-DIAG-001 V3 rendered its diagnostic screen on the real device. RGB565 and some
  controller callbacks work. Physical X maps to A, Y maps to B; shoulder mapping
  remains unrecorded in detail. Analog axes, full controller mapping and V3 Quit
  and shutdown are not yet established. No safe-area/inset change requested.
- Boot on replacement Bliksem cards is intermittent, including with stock-only data.
  REA-042 produced stock splash freezes after NES/SNES A/B deployment and rollback.
  The card subsequently booted and DIAG-001 ran under FC. Read-only inspection
  confirmed the exact V3 core and FC-only registry; no SFC content or catalog entry.
  This is recovery, not proof of stable boot. The SNES comparison was not reached.
  The user reports no such problem with original XB-6.
- Do not confuse local content-mode PF-000 (PR #10 lineage) with the merged Q25
  no-content core (PR #31). Q25 physical acceptance, the main launcher/SDK device
  port, saves, standalone execution, USB and connectivity remain open.
- Stop additional writes/reformatting/boot loops on Bliksem. Resume controlled
  replacement-media tests on a different known-good card and collect UART evidence
  when hardware is available. Continue unrelated host development in parallel.

## REA-044 update — DIAG-002

Maintainer reports successful macOS and GCC MIPS/QEMU regressions, followed by
physical FC-profile execution (photo shows DIAG 002 and RGB565). V4 artifact
SHA256: ab1fd897508bd8d67b3ae070a405e1dd1426b3ba47113593910d577c9f9ac6d5.
Source archive SHA256: e5ef83718e4432f2e8c2adaa2e14bdfbfb0aa01e7c4f38dee05e92bb543ba7a9.
22 queries/frame: 16 digital, four stick axes, two analog button queries.
Photo counters: A 23, B 30, X/Y/L1/R1/L3/R3 zero, L2 12, R2 10, all four
D-pad directions nonzero. Physical button aliases reportedly persist; exact
shoulder mapping not established. Both stick groups and both trigger channels
show SEEN while all raw values are zero in the photo. Source confirms SEEN
latches on any nonzero value (at least one axis per stick), not proof of
proportional analog support. User reports stationary crosshairs; collect held
raw values and digital aliases one control at a time without redeployment.
The 64-pixel axis travel quantizes small values; no calibration or full-scale
motion established. Physical shutdown and V4 Quit/relaunch remain untested.
Do not treat this successful launch as stable storage or general device support.


Follow-up REA-044 physical mapping reported by maintainer: X -> A, Y -> B,
L1 -> A, R1 -> B, L2 -> L2, R2 -> R2; left stick right -> LEFT, left stick
up -> UP, right stick right -> RIGHT, right stick up -> A. These are logical
digital events observed under FC, not verified hardware wiring. One bottom-left
stick observation displayed +00001 (axis/stick not specified); no raw held
values were recorded in the subsequent per-control table. A booleanized
analog callback is a hypothesis, not a confirmed implementation. Do not
synthesize independent physical buttons from shared IDs or scale 0/1 into
proportional motion. Prefer read-only inspection of input configuration and
separate frontend/evdev capability discovery before changing the HAL.


### REA-046 — Native cubevol input producer (static analysis)

Reviewed the 12 decompiled C exports in the maintainer's local
`reverse-engineering/rea-input-native.tar.gz` (SHA256
`bb0cbb589c62eb8b1444cbbe6221b828ea6420359cc2d6b6260113b51ffde555`).
These are static observations, not live IPC validation.

- `joypad_key_init` (0x00402dec) reads panel status and key-do, key-clk,
  key-tl1, key-tr1 and key-fn from /proc/device-tree/panel, then starts a
  detached joystick worker. `joystick_key_task` (0x00403778) clocks and
  samples the integrated GPIO controller, builds a digital bitmask and
  requests an 8-byte System V segment via `cube_shmget_init` (0x00405440).
- The key is derived from /tmp/joy_key and project ID 0x61 via ftok. The
  producer creates/attaches the segment and initializes its first word.
  This is not a regular event file. Do not invoke the producer initializer
  or vendor write APIs from PocketForge.
- Observed producer layout: word 0 receives panel mask OR ReadUSBJoy(0);
  word 1 is cleared and updated with ReadUSBJoy(1). The aggregate state
  combines both words. Updates are separate, not an atomic two-word
  snapshot. Worker sleeps 16000 microseconds after each iteration, not
  a measured sampling frequency. The alternate cubevol-yuan layout must
  not be assumed compatible.
- Direct active-low reads of the two panel shoulder GPIOs set distinct
  bits 0x200 (key-tl1) and 0x100 (key-tr1). Conditional FN branch sets
  0x10000; its decompiled call argument is missing, so verify disassembly.
  Other panel bit identities remain unverified. No proportional axes in
  this observed two-word structure. Do not infer electrical pinout.
- `get_js_number_map_table` (0x00402858) looks for
  /media/<mount>/cubegm/joystick.cpd, a ZIP-backed mapping resource, first
  by VID_PID_VERSION then VID_PID (four-digit hex fields). Default mapping
  string: Y,B,A,X,TL1,TR1,TL2,TR2,SELECT,START,0,0,0,0,0,0,0,1,0,1.
  This is a joystick mapping path, not proof it controls integrated panel
  or NES frontend aliases. Actual resource presence remains unchecked.
- Next: inspect the real cubevol ReadUSBJoy implementation and mapping
  resource offline; establish live input/IPC availability only with an
  approved bounded read-only diagnostic. No GPIO access, IPC creation,
  writes, removal, grabs, or vendor initializer calls. Missing segment
  must remain missing; fall back to Libretro. No SD writes while blocked.


### REA-047 — ReadUSBJoy disassembly and host-only IPC reader

The maintainer's stock cubevol disassembly at 0x00403240 confirms reads
of 8-byte joystick events, type 1/2 branches, signed 16-bit value loads,
and axis threshold comparisons at -0x58ef and +0x58f0. Effective integer
thresholds are <= -22768 and >= +22768. The resulting bitmask discards
proportional position in this USB joystick path. This does not establish
how the integrated sticks are wired or what the frontend callback returns.
The factory joystick.cpd is present and identified as a ZIP with nine
entries: seven apparent mapping profiles, joystick.raw and ui.cfg. Profile
contents and applicability are not yet inspected. Panel DT values key-do=9,
key-clk=8, key-tl1=11, key-tr1=7, key-fn=2 are configuration indices, not
physical pinout or permission to access GPIO.

PF-INPUT-001 host-only candidate reader was created separately from the
freestanding core. It looks up an existing SysV segment via ftok, checks
size exactly 8, attaches SHM_RDONLY, samples two separate uint32 words,
and detaches. Linux native GCC and ASan/UBSan tests passed using synthetic
segments: missing segment remains missing, 4/12-byte layouts refused,
raw words and detach/reattach verified. Test fixture alone creates/removes
its own IPC; production reader does not. No liveness or coherent snapshot
guarantee. Source archive SHA256
21944379cb18dd467ad6ed16636792a22ba789e73a1a4a2fb9322809805947ed.
Source publication, macOS/MIPS/QEMU, stock libc ABI, live IPC and physical
mapping remain open. No SD change or device access. Next inspect stock
libc imports/exports and mapping profiles offline; use synthetic host tests
only until a separately approved live diagnostic is possible.


### REA-050 — Physical native input milestone (2026-12-08)

Maintainer reports IPC ATTACHED in DIAG-003 on the physical R36S-V3.0 with
distinct native bit labels for all 15 tested digital controls. The following
interprets the two-digit labels as decimal bit indices in word 0, pending an
explicit raw-word capture. The actual reported labels are retained.

| Physical control | Reported bit | Derived mask (word 0) |
|---|---:|---|
| SELECT | 00 | 0x00000001 |
| START | 03 | 0x00000008 |
| UP | 04 | 0x00000010 |
| RIGHT | 05 | 0x00000020 |
| DOWN | 06 | 0x00000040 |
| LEFT | 07 | 0x00000080 |
| L2 | 08 | 0x00000100 |
| R2 | 09 | 0x00000200 |
| L1 | 10 | 0x00000400 |
| R1 | 11 | 0x00000800 |
| X | 12 | 0x00001000 |
| A | 13 | 0x00002000 |
| B | 14 | 0x00004000 |
| Y | 15 | 0x00008000 |
| FN | 16 | 0x00010000 |

This supersedes speculative physical shoulder assignments from static analysis:
0x100/0x200 correspond to physical L2/R2 in the reported mapping, not R1/L1.
A/B/X/Y and all four shoulders are distinguishable in these individual tests,
unlike the FC Libretro callback. FN bit 16 is physically reported, but stock
shortcut ownership is unchanged. Do not intercept FN combinations or write IPC.
The report supports live native reader operation on this unit; it does not prove
continuous producer liveness, coherent two-word snapshots, simultaneous input,
release behavior, analog proportional values, other board revisions or stable SD
boot. Bits 1/2 and 17–31 are unassigned, not assumed unused. Word 1 and external
joystick attribution remain unverified. DIAG-003 physical Quit/relaunch and
stock gaming regression remain open. No new deploy needed for follow-up.

Next: while DIAG-003 is still running, verify word 0/1 identity, neutral and
release states, A+X / B+Y / L1+L2 / R1+R2 simultaneous masks, and each stick's
native bit changes and raw analog values. Avoid stock shortcut combinations.
Then test stock Quit/relaunch. Implement a board-specific decoder behind an
explicit backend capability only after these checks; do not merge aliased
Libretro and native masks or claim analog support from digital bits. Keep the
source import, tests and physical gate distinct.

## Hardware identity and platform

| Item | Observed |
|---|---|
| PCB silkscreen | R36S-V3.0 (2026.07.20), green transparent unit |
| Firmware | H.OS V1.2; original SD label XB-6 |
| SoC / CPU | HiChip HC1600/HC1600A, MIPS 74Kc, MIPS32r2 LE |
| DT board | hc1600a@dbE3100v20 |
| Kernel / userspace evidence | 4.4.186-release modules; Buildroot 2021.05-rc2 |
| Core ABI | ELF32 LE ET_DYN, O32, PIC, MIPS32r1, hard-float double, FP32 |
| Display | 640 x 480 submitted by tested content-mode core; RGB565 observed |
| RAM | [B09 R1](../experiments/pf-standalone-001/boot/b09/README.md#physical-snapshot-on-2026-12-17) live DT length 0x02f91e50, Linux MemTotal 43,160 KiB. Physical capacity and loaded DTB file unverified |
| Shell / transport | no live shell or USB gadget enumeration demonstrated |

Not an RK3326/ArkOS target. Do not select firmware by case appearance or the
XB-6 card label. PCB photos establish the board revision, not pinout.
Battery connector JP9 and display J2 observed; UART TX/RX and test-pad functions
not verified. Do not connect adapter power or transmit into unknown pads.

## Native execution boundary

The successful route uses stock config.xml unchanged, a single per-content
association in cubegm/cores/filelist.xml, a synthetic NES file and an FC catalog
entry. The custom freestanding shared object is placed in cubegm/cores/.
A successful local experiment used:

- cubegm/cores/libemu_pocketforge.so
- FC/PocketForge.nes (synthetic 16,400 bytes, no vendor content)
- per-game association: `<file name="FC/PocketForge.nes" core="libemu_pocketforge.so" />`
- FC/filelist.csv entry: `PocketForge.nes,PocketForge,FC`

This is observed lab evidence, not an installer or approval for deployment.
The global core registry was not edited in the successful route. Earlier
global config edits coincided with splash freezes; causal attribution is not
possible given storage instability. Keep the stock kernel, AVP, DTB, manifest,
original cores, catalog entries and saves intact. Preserve byte encoding of
vendor fragments; do not normalize or replace the entire catalog.

The tested core uses 25 retro_* exports, no DT_NEEDED, freestanding C11, no
filesystem/device/process access, 640x480 16-bit frames (pitch 1280 bytes),
60 FPS requested / 48 kHz silent audio, RGB565 negotiation with 0RGB1555 fallback.
These are core-side properties, not measured display refresh or audio performance.
Toolchain flags: `-march=mips32 -mabi=32 -EL -mhard-float -mfp32 -fPIC -shared
-nostdlib -ffreestanding -fno-stack-protector -fvisibility=hidden -Wl,--no-undefined`.
Host and QEMU dlopen tests passed; QEMU does not emulate the actual frontend or SoC.

### Exact artifact identities (SHA-256)

| Artifact | SHA-256 |
|---|---|
| Q25 no-content local artifact (82d2215) | ff7506785aed4c34babc3b27b432e9db0748d02ec1fb58a545acf8478c02eeb9 |
| Content-mode V1 (PR #10 head 52d31a2) | 9aadde963cff1bb933c7bfc4e5a9ef414718081f21b974942c6f94d6080ad90a |
| Content-mode V2 (local lifecycle fix) | 82dca78cfb43d2c37172bbf36a546bc6feb2e049969066ba11635f37c5a2f0ed |
| V2 core.c | 28b1e59de584eb86aa1e313f533f4bf9684679013475774c596f934678b9f694 |
| V2 retro.h | 2555ab2f59bd01d51f2d337734abe5b5f53f55765a0da78eef1f2327f626277e |
| DIAG-001 V3 (GCC) | f3f2f7b55b37c416804c38512142103fe233f844c8bea6e2950d02f9123bf212 |
| NES/SNES A/B candidate (GCC; not currently installed) | 53257cb038df4eff5c59c71a043178cb46ce0c9610f3d0cf7da9ff7db736dba7 |
| DIAG-001 source ZIP | 0b6c9b646b66717db4b1435568ddf53ef9d0551c2d313eb4643c448afa873037 |
| Stock config.xml | 70c62ef663fb807467e41a39c567234bfa762c43e3d4aa5e2841766da8de0890 |
| Stock filelist.xml | d2f08f8a10e70d63d5aa5d90969e92315f060985628b9df0a04867ae5e466ff3 |
| Per-game extended filelist.xml | e804e24fd9602fb36560b132382a27e8c6c0f7210ce5659f655abbfbb4083ef2 |
| Synthetic NES | 1f3040b36605020b6140ab90ee770341d8ca61ef55e977e0a113a86e07a7b6b8 |

V2 and V3 are lab artifacts, not checked-in or release builds. The exact local
source and regression harness must be imported in a separately reviewed PR
before treating them as repository deliverables. Do not recreate them from
descriptions or silently replace Q25. The V2 fix tracks rising edges of B and
latches shutdown only when env(7, NULL) returns true; release/repress retries
after rejection. V3 independently polls all 16 digital IDs, counts rising edges,
renders live cells, and uses X+Y for shutdown. Its host and GCC MIPS/QEMU mocks
passed rejection/retry/acceptance, reset/unload/relaunch, fallback format,
missing environment and silent audio. See [PR #10](https://github.com/albidev/pocketforge/pull/10)
and [PF000 contract](contracts/PF000.md) for the separate repository workstreams.

## Input and graphics integration

The frontend may map controller inputs according to emulated platform.
X -> A (ID 8), Y -> B (ID 0) reported with FC/NES. A/B are not two additional
independent events from X/Y in this profile. Do not infer the exact shoulder
mapping, analog availability, or that B was not delivered from the failed V2
shutdown test. The complete 16-ID mapping and physical callback result are open.
A/B mapping does not prove the SNES profile would fix it. The comparison never
reached the launcher; treat REA-042 as boot-blocked, not an SNES incompatibility.

Maintain 640x480 logical surface and existing UI guidelines. The maintainer
explicitly declined safe-area padding; fix actual clipping/layout issues only
when reproduced. Design the Input HAL to retain raw logical IDs and signed
analog values, expose capability/unknown states and avoid synthesizing
independent buttons from aliased events. Host tests may proceed. Do not open
evdev or implement vendor IPC on hardware without a verified live interface
and approved scope. Test alternate frontend profiles only after stable media.

## Storage and boot

Factory original image is read-only and independently backed up. Factory
partition metadata has vendor-specific formatting; a byte-identical raw
clone on Bliksem A froze despite an exact readback hash. The same card passed
F3 and FAT checks. Therefore FAT correctness, image integrity and flash
capacity alone do not prove HC1600 boot compatibility. A minimal stock
catalog booted and played a game, then froze on subsequent cold boots.
Reported 10-boot sequence: PASS PASS PASS FAIL PASS PASS FAIL PASS PASS PASS.
The original XB-6 is the positive control and has not shown the issue.
Immediate restart after a forced power-off recovered some freezes, but not
reliably; a historical hot-swap observation is not an approved recovery method.
Do not repeat powered card removal. No root cause established.

Likely lines of investigation: card electrical/timing compatibility, MMC
initialization, power/reset sequencing, AVP/Linux handoff. No proof of a
particular boot stage from splash alone. Static DTs describe both Linux and
HCRTOS MMC at 0x1884c000, 4-bit, broken-cd, 200 ms detect delay, 100 kHz to
20 MHz, HCRTOS source clock 200 MHz. sdio-det is GPIO T_13 (109); userspace
search found no direct reference. Actual owner/driver consumption unknown.
An offline four-byte DTB delta for 10 MHz is prepared but NOT deployed:
dtb.bin is integrity-listed. No integrity bypass, manifest edit or alternate
DTB substitution. It may not affect the bootloader at all.

## Firmware and power static findings

- Linux root on ramfs (/dev/ram0, init=/linuxrc) is declared; SD rootfs is
  not proven live. cubevol is a supervisor/UI/power component; preserve it.
- Static analysis of driver.so and cubevol identifies SysV IPC and a 4-byte
  status object; protocol and ownership not runtime validated. Do not call
  vendor lifecycle/IPC routines based on decompilation alone.
- Normal short POWER sleeps with LED lit; second wakes to menu. Long POWER
  shows power-off screen and LED goes off (REA-034 4/4). Static inspection
  distinguishes sleep, standby with GPIO control, and watchdog reboot.
  Forced power-off path remains unknown. No direct GPIO or watchdog writes.
- DT power-button 14, power-pin 1, lcd-reset 6, sdio-det 109; GPIO numbering
  is not a verified physical pinout. AVP proxy nodes include standby,
  backlight and ZZd2C. Kernel watchdog declaration does not prove it runs.
- Direct Mac USB and hub tests did not enumerate the device in stock or
  attempted NZEUS boots; no shell, OTG gadget or ESP32 link established.
- UART next: identify ground and voltage/pinout first, use receive-only
  with no VCC/adapter TX. Stock DT mentions 115200; NZEUS developer
  documentation reports 19200 for its own environment. Neither is verified
  as our physical boot baud rate.

## Agent gates and next actions

1. Preserve original card, local backups and V2/V3 artifacts. No additional
   Bliksem writes, repeated forced boots or hot swaps. Never write NOR or
   original SD; never change authentication/integrity controls.
2. Host work: integrate reviewed content-mode adapter/diagnostic sources
   alongside Q25, test real ABI and mock lifecycle, input HAL, graphics and
   launcher reuse. Keep ESP32 transport host/mock only until approved hardware.
3. New media: verify target identity and capacity, read-only inspect original
   reference, obtain explicit approval, establish stock-only baseline on
   known-good replacement media before any app deployment. Test matched
   cold starts; record LED, elapsed time, last observable screen and result.
4. Only after stable stock baseline, install known-good V3 with a single
   binary change and verify hashes/rollback; confirm input, stock Quit,
   relaunch and gaming/save preservation. Capture evidence per artifact.
5. Then test one profile-related change per experiment, with controlled
   baseline and rollback. Treat boot failure before menu as an inconclusive
   application test. Compare NES/SNES only after both actually run.
6. UART receive-only trace may identify failing stage; no bootloader changes.
   Keep Q12, Q14, Q17, Q19 and Q25 physical gates open where unfulfilled.

See [experiment ledger](HC1600_EXPERIMENTS.md) for negative results and local
artifact recovery pointers. This record is not authorization for physical writes.
