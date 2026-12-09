# HC1600 lab experiment ledger — 2026-12-06 to 2026-12-08

Historical record from maintainer reports, command logs and project chat. Some
early work is grouped because individual REA numbers were not preserved.
PASS means the stated check passed only; BLOCKED means the relevant downstream
check was not reached. No new tests were run while writing this document.
See [hardware handoff](HC1600_HARDWARE_LAB.md) for current decisions and hashes.

## Media, firmware and boot reconnaissance

| Experiment | Observation | Decision / limitation |
|---|---|---|
| Factory acquisition | 15,728,640,000-byte original image, verified SHA256, made read-only; original card boots | Preserve physical original; no writes |
| Factory catalog inspection | 14 systems; allfiles.lst 21,597 rows / 10,305 unique paths; invalid UTF-8 and duplicate rows present | Preserve raw bytes; do not commit personal catalog |
| Stock ELF/DTB | MIPS ABI and two memory profiles identified; static firmware corpus inspected | Live root, actual RAM, loader ownership unknown |
| TreeFrogUI v2.0.0_f | R36SX overlay assembled on replacement SD; frog splash freeze; no hijack log or marker | Splash is not evidence that custom code ran; don't apply runtime patch or kill supervisor |
| TreeFrog MD core isolation | Replacement core coincided with freeze; stock core restored menu; dummy content loading stuck | Causality confounded by SD instability |
| F3 Bliksem A | Full capacity write/read, no corrupt/lost sectors, 29.10 GiB usable in test | Capacity PASS does not establish device compatibility |
| Raw stock clone | 15,728,640,000 bytes written and exact SHA readback; clone froze while original booted | File changes alone cannot explain all failures |
| Standard FAT32 stock copy | Manifest checks, clean fsck, verified core inventory; freeze | No repeat format/copy loop |
| Minimal H.OS | 14 retained indexed games, other support assets preserved; boot and game successful, next boot froze | Catalog size not proven cause |
| Offline FAT32 builder | Roundtrip 29,462 entries, zero missing/extra/changed after correcting five mangled filenames; clean fsck | Host correctness only; device image boot froze |
| NZEUS beta.5 HiChip | Release checksums and 8 selected roundtrip files passed; offline 8 GiB image exact readback; NZEUS Starting splash freeze; postboot image unchanged | V2.7 support is not V3.0 validation; no kernel-execution proof; no NOR changes |
| REA-001..004 (storage) | OEM BPB micro-delta failed; short/LFN metadata and boot file contiguity checked; USB direct/hub no enumeration | No repeat speculative layout mutations |
| Factory live snapshot (REA-017) | Second verified image; 78,983 changed sectors, FAT metadata and data; 15 selected firmware/catalog/settings hashes same | Runtime writes occur; not evidence of firmware corruption |
| REA-021/022 | Minimal stock game + Quit PASS; subsequent cold boot freeze | Gaming and storage boot gates separate |
| REA-030 | 8/10 boot successes on Bliksem A; original reported always OK | Intermittent; sample not controlled enough for reliability claim |
| REA-032 | Forced off then immediate restart recovered some freezes | Recovery is not a fix; no endless cycles |
| REA-033/034 | Ghidra export 27 power-related functions including external stubs; normal sleep/wake/standby/LED test 4/4 | Static power paths differ; forced path unknown |
| REA-036/037 | GPIO mapping, SD detection and duplicated MMC nodes; no direct userspace sdio-det reference found | Linux/HCRTOS ownership unverified |
| REA-038 | Offline DTB 20 -> 10 MHz, 33,251 bytes unchanged length, only four byte differences; dtb.bin integrity-listed | BLOCKED for hardware deploy, no manifest or DTB writes |
| REA-039 | Proposed 5s/120s crossover | Not executed as a complete controlled test; original consistently good |

The offline experiments show that verified images can still fail before menu.
No root cause, NOR failure, filesystem corruption, cryptographic mechanism or
MMC timing defect is proven. Original-vs-replacement media is the highest-value
controlled comparison, not another speculative patch. Related upstream projects:
[TreeFrogUI](https://github.com/tzubertowski/TreeFrogUI),
[HCLinux](https://github.com/ozkaoz/r36sx-hclinux),
[Linux HiChip](https://github.com/SiarheiVolkau/linux-hichip),
[NZEUS Deck](https://github.com/nzeuslab/nzeus-deck),
[R36S-H add games](https://github.com/iwiitv/r36s-h-add-games).
These are references, not verified support or permission to flash.

## Physical application experiments

### PF-000 V1 — first native execution

Local PR #10 lineage, content-mode, freestanding Libretro. Host/QEMU passed.
Adding global config.xml and per-game association coincided with freeze; with
stock config.xml, per-game association and FC CSV entry, the synthetic NES
content launched. Photo showed PocketForge HELLO WORLD on the real device;
heartbeat and A input worked. SELECT+START opened the stock menu.
B did not produce confirmed shutdown; stock Quit froze. Later stock-only
boot also froze. Do not claim V1 had a clean lifecycle.

### PF-REA-001 / REA-040 — V2 lifecycle fix

Separate local source copy, regression first failed on retry after rejected
shutdown; fixed edge detection and latch-on-acceptance. Host and GCC/QEMU passed.
V2 on card confirmed by exact SHA256. Per-game registry was already the expected
extended hash; do not overwrite it with an older baseline or append twice.
Reported hardware acceptance:

| Check | Result |
|---|---|
| Boot H.OS | PASS |
| Catalog entry | PASS |
| HELLO WORLD | PASS |
| Heartbeat | PASS |
| Input A | PASS |
| Input B / app shutdown | FAIL |
| SELECT+START | PASS |
| Stock Quit to menu | PASS |
| Second PocketForge launch | PASS |
| Stock game | PASS |

9/10 on this session, not a boot reliability result. V1 Quit failure did not
recur; fix causality not established. Save preservation was not tested.

### PF-DIAG-001 — V3

Same ABI and video surface; 16 digital IDs, rising-edge counters, frame counter,
format and callback status, X+Y app shutdown, no filesystem/device access.
Host regression and GCC MIPS/QEMU passed three reported groups:
16 IDs/live cells/edge counts/B independent; rejection/retry/acceptance latch;
reset/unload/relaunch/fallback/missing environment/silent audio.
Single binary upgrade from V2, exact V3 readback, rollback backup created.
Maintainer photo confirmed first render of diagnostic screen on device.
X -> A, Y -> B observed; shoulder behavior mentioned but exact per-button
mapping unspecified. Remaining individual IDs, analog axes, physical shutdown
callback result, V3 Quit/relaunch not confirmed. Maintainer explicitly declined
safe area change. Preserve full 640x480 layout.

### REA-042 — NES/SNES profile A/B

Package changed declared extensions from nes to nes|sfc, added a synthetic
32 KiB SFC content and updated per-game registry and SFC CSV. Initial setup
stopped because extraction directory already existed and the card was not
mounted; no writes in that attempt. Later maintainer reported successful
deploy and stock splash freeze on three reboots. Rollback was requested
and maintainer reported the same freeze afterward. The card subsequently booted
and showed DIAG-001 in FC, with no PocketForge entry in SFC. A later read-only
inspection confirmed the installed core SHA256 f3f2f7b55b37c416804c38512142103fe233f844c8bea6e2950d02f9123bf212,
FC-only registry entry, stock-only SFC CSV and no SFC PocketForge content.
The locally built A/B candidate SHA256 is
53257cb038df4eff5c59c71a043178cb46ce0c9610f3d0cf7da9ff7db736dba7.
Rollback is confirmed for these inspected components; full-media equality and
repeatable boot are not established. No SNES app execution or input result. Do not label profile
unsupported or assume rollback failed. Four concurrent changes reduced
diagnostic isolation; later experiment must start with stable media and
one controlled variable at a time.

### REA-044 — PF-DIAG-002

Maintainer reported source archive verification, host and GCC MIPS/QEMU PASS
for digital IDs, signed analog values, endpoints, reset and shutdown lifecycle.
The real device displayed DIAG 002 in RGB565. A/B counts 23/30, L2/R2 12/10,
X/Y/L1/R1/L3/R3 zero, all D-pad directions nonzero. Both stick groups and both
trigger channels latched SEEN; instantaneous values all zero in the photo.
User reports continuing aliases and no visible crosshair motion. The source
queries standard analog device 5, stick indices 0/1 and analog button index 2.
SEEN is a nonzero history flag, not proof of proportional motion or correct
physical assignment. Exact held values and per-control digital aliases remain
open. No SNES test or confirmed application shutdown; no boot reliability
claim. See hardware handoff for artifact hashes. Next: test while holding each
control, no SD writes. Source import pending separate review.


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


### REA-048 — Stock libc IPC symbol inspection

Maintainer readelf output confirms stock cubegm libc exports ftok, shmget,
shmat, shmdt and __errno_location at default GLIBC_2.0, and shmctl at
GLIBC_2.0 (nondefault) and GLIBC_2.2 (default). cubevol imports ftok,
shmget and shmat at GLIBC_2.0. LLVM reports a DT_MIPS_UNREFEXTNO warning
for cubevol; no loader failure established. Symbol availability is not
full ABI compatibility: inspect exact candidate imports, version needs,
MIPS ABI and shmid_ds layout before integration. Generic joystick.cpd
profile 0000_0000 repeats a 13-entry sequence with distinct A/B/X/Y and
TL1/TR1 labels; ui.cfg contains two numeric rows and a final 1. Their
runtime applicability is unknown. No configuration edits, hardware writes
or new physical tests. Next gate: synthetic host and MIPS/QEMU reader tests,
standalone shared-library import audit, then stock ABI validation.


### REA-049 — IPC reader MIPS regression and DIAG-003 integration

The maintainer's first container command stopped because native cc was absent;
no MIPS test had run at that point. The corrected cross-only command passed
all three synthetic IPC regression groups under qemu-mipsel. Standalone reader
ELF32 LE MIPS32 O32 PIC hard-float double FP32, DT_NEEDED libc.so.6 only.
Six imports match stock: ftok, shmdt, __errno_location, shmat, shmget at
GLIBC_2.0 and shmctl at GLIBC_2.2. Stock shmid_ds layout and loader/runtime
compatibility remain open. No live IPC or physical test performed.

PF-DIAG-003 source package integrates the existing read-only reader and
Libretro probe. Linux native GCC and ASan/UBSan tests passed synthetic cases:
missing segment fallback, wrong size refusal, each of 64 native bits,
FN bit 16 candidate indicator, logical inputs, no application-driven shutdown,
and detach/relaunch. Production uses one attach attempt per load; test-only
build uses a temporary key path. It shows both raw words, latest nonzero XOR
delta and Libretro analog values. Attached does not prove producer liveness.
Source archive SHA256 a1908099b6a67d21e5ab1bad8cc23136d2a851441554f53b3c87f9f339e81225.
Integrated MIPS/QEMU, stock ABI layout and physical validation remain pending.
No deployment, source publication, or SD writes in this step. FN mapping
remains a hypothesis; do not intercept or remap stock shortcuts.


### REA-050 — DIAG-003 integrated MIPS preflight

Maintainer reports integrated core and standalone IPC reader regression PASS
under QEMU, including all 64 bits, FN candidate, fallback and detach/relaunch.
Candidate SHA256 9b13e9b45cc159b24c13607c6d1f5223a363a99159da41aa4cae47dc93a4bd34.
25 Libretro exports; only libc.so.6 and six expected GLIBC_2.0/2.2 imports.
ABI probe: shmid_ds 72 bytes, ipc_perm 36, shm_segsz offset 36, nattch offset
60, size_t/time_t 4. Upstream Linux v4.4 MIPS shmbuf.h and generic ipcbuf.h
(Kbuild selects generic ipcbuf) agree with these O32 offsets. Stock shmctl
GLIBC_2.2 disassembly forwards the buffer and sets IPC_64. This is static
compatibility evidence, not proof of vendor kernel or loader behavior.
Installed DIAG-002 hash ab1fd897508bd8d67b3ae070a405e1dd1426b3ba47113593910d577c9f9ac6d5
confirmed before proposed single-core replacement. No new physical test or
SD write yet. A controlled maintainer-approved trial must preserve V4 backup;
stop on recurring splash freeze and do not infer IPC failure before launch.
FN bit 16 and producer liveness still unverified.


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


### REA-052 — DIAG-004 native decoder regression

Maintainer clarified that DIAG-003 still displayed X/Y as A/B in its
Libretro grid despite the distinct native bit observations. DIAG-004 changes
the diagnostic digital display to use the decoded native word 0 when IPC
is available, with separate Libretro fallback. No merging of aliased masks.
The maintainer verified source package hashes and reports GCC MIPS/QEMU
PASS for missing IPC fallback, independent X/Y and shoulders, simultaneous
pairs, release, ignored word 1/unknown bits, all 64 raw bits, FN candidate,
no shutdown, detach/relaunch, and standalone IPC reader tests. Candidate
SHA256 13e1678d996abbdfe814914e549a71ad5c44b8266f7fec94e519ce6a0f702a3f.
Physical decoder behavior, analog proportional axes and latest lifecycle
remain open. No new physical test or SD write performed by this documentation
update. Do not equate synthetic mapping tests with physical acceptance.


### REA-052 — DIAG-004 physical digital decoder acceptance

Maintainer reports all 15 individual controls PASS on physical hardware:
A, B, X, Y, L1, R1, L2, R2, UP, DOWN, LEFT, RIGHT, SELECT, START and FN.
Four simultaneous pairs also PASS: A+X, B+Y, L1+L2 and R1+R2.
This is 19/19 reported acceptance checks for the native digital display
in DIAG-004 (candidate SHA256 13e1678d996abbdfe814914e549a71ad5c44b8266f7fec94e519ce6a0f702a3f).
The earlier FC Libretro aliases are no longer a blocker for PocketForge's
native digital decoder on this unit. Keep native and Libretro masks separate;
there is no need to change emulation profiles solely to obtain these controls.
Do not claim the stock frontend mapping itself was fixed. No independent
post-deploy binary readback, raw-word capture, physical release test,
long-duration liveness, analog axis support, latest Quit/relaunch or stock
save regression is reported in this acceptance result. No storage stability
claim. Next: use the currently running diagnostic to record native stick
bits and held raw axis values, then verify stock Quit/relaunch. Preserve the
working DIAG-004 artifact and import its original source/tests in a separate
reviewed change. No further SD writes required for these checks.


### REA-053 — Integrated thumbstick digital aliases (maintainer confirmed)

Follow-up on 2026-12-08: the maintainer explicitly confirmed the proposed
thumbstick mapping while running the DIAG-004 native decoder. The left stick
replicates D-pad directions; the right stick replicates ABXY. The earlier
lower-right observation B+A is consistent with the right-stick mapping.

| Stick | Direction | Native digital alias | Derived word 0 mask |
|---|---|---|---|
| Left | Up | UP | 0x00000010 |
| Left | Down | DOWN | 0x00000040 |
| Left | Left | LEFT | 0x00000080 |
| Left | Right | RIGHT | 0x00000020 |
| Right | Up | X | 0x00001000 |
| Right | Down | B | 0x00004000 |
| Right | Left | Y | 0x00008000 |
| Right | Right | A | 0x00002000 |
| Right | Down-right | B+A | 0x00006000 |

The direction mapping is maintainer-confirmed; hex masks are derived from
REA-050's reported bit indices, not newly captured raw words. Other diagonals,
neutral/release, intermediate travel and stick-click events are not independently
recorded. This is native DIAG-004 behavior, distinct from the earlier FC
Libretro alias observations in REA-044. No proportional axes were demonstrated.

Static analysis of cubevol joystick_key_task identifies a panel serial GPIO
path assembling digital bits, followed by OR of ReadUSBJoy(0) into word 0;
word 1 holds the second joystick mask. Neither word contains a proportional
axis field in this observed layout. The supplied factory DTS disables six
key_adc nodes; enabled check_adc1/5 are referenced for battery/charging.
These static observations do not exclude an independent hardware or AVP
path or prove where the integrated stick conversion occurs.

**Input HAL contract:** treat these aliases as the same digital actions,
not separate physical events. Never synthesize analog position or independent
stick identity from D-pad/ABXY masks. Do not combine native and aliased
Libretro masks. Report proportional analog capability as unverified, not
supported and not definitively absent. The native digital decoder remains
19/19 PASS; stick aliases are a separate additional observation, not eight
new independent controls.

Next discovery: approved bounded read-only Linux input capability inspection
(event devices EV_ABS and joystick axes), and center/half/full-travel raw
measurements if available. Preserve DIAG-004; no new SD writes, no GPIO
polling, IPC mutation or firmware edits needed for this documentation step.


### REA-054 — DIAG-004 source checkpoint and DIAG-005 analog discovery

Exact original DIAG-004 source and regression harness are now checkpointed in
[PR #46](https://github.com/albidev/pocketforge/pull/46), commit cfd1891082f11be6b99a659517d1ed35259b29c0,
under experiments/pf-diag-004. All 12 original file blob hashes match the
maintainer package; original SHA256SUMS preserved. CHECKPOINT.md records the
later 19/19 physical digital acceptance. This is separate from main/Q25 and
not yet merged. Preserve it unchanged.

DIAG-005 is a separate local source candidate. Source archive SHA256
19b1456980e47f57f15e822ccad1c10d11b56d964b706b9132680363de44cb8b.
Native decoder and IPC reader remain byte-identical to DIAG-004. Bounded
read-only scan of event0..15 and js0..3, EVIOCGVERSION/EVIOCGBIT/EVIOCGNAME,
EVIOCGABS for up to three displayed axes per frame, JSIOCGAXES metadata.
No device grabs, event-stream reads, GPIO, IPC mutation or shutdown requests.
Raw digital/FN and Libretro readings stay visible; middle panel rotates every
300 submitted frames. No inferred analog position. Linux GCC native and
ASan/UBSan regression tests passed (synthetic IPC, injected evdev operations,
missing/denied nodes, JS axis counts, axis pages, signed endpoints, failure,
close/reopen, digital decoder regression). Production host compilation also
passed. Mac deploy helper syntax checked only; no physical SD access from
this environment. MIPS/QEMU, new libc import audit, real input capabilities,
physical trial and source publication remain open. No result from this probe
yet. A negative scan does not prove analog hardware is absent.


### REA-054 follow-up — Negative Linux input discovery on hardware

Maintainer reports DIAG-005 discovery display "all zero and UNKNOWN". This
is negative evidence for the bounded runtime scan, not proof of hardware
absence. Reinspection of the exact source archive confirms scan of event0..15
and js0..3 once at load; ENOENT/ENODEV/ENXIO are not counted as errors.
JS UNKNOWN indicates no successful JSIOCGAXES; LIVE UNKNOWN is an intentional
IPC liveness label, not a discovery error. If opened, denied and other-error
counts are all zero, the attempted opens fell in the uncounted missing-device
category. Exact screen fields, installed binary hash, MIPS regression output,
IPC status and digital regression were not supplied in this report; do not
mark those gates PASS. No proportional axes demonstrated. Factory DTS has
six disabled key_adc nodes, an empty gpio-keys node and a gpio_key_group
node with a misspelled 'statsu' property; do not infer driver state from the
latter. Keep DIAG-004 as the validated digital baseline. Next confirm IPC
attached, digital buttons/FN still respond, and capture discovery summary;
then consider bounded read-only proc/sysfs inventory (no event grabs or
GPIO changes). No further deployment needed for current checks.


### REA-055 — DIAG-006 physical runtime inventory (2026-12-08)

DIAG-006 original package passed integrated digital/IPC and evdev MIPS/QEMU
regressions but the directory inventory fixture failed its two-entry assertion.
R1 switched to readdir64 and added fixture diagnostics; EOVERFLOW was a
candidate explanation, not established from the original failure. Maintainer
subsequently confirmed readiness and provided seven photos of the physical
DIAG-006 display. Exact R1 QEMU log and installed SHA256 not supplied.

| Runtime source | Observed display |
|---|---|
| /proc/bus/input/devices | OPEN, ERR 000, ROWS 00 |
| /sys/class/input | OPEN, ERR 000, ROWS 00 |
| /dev/input | FAIL, ERR 002 (ENOENT), ROWS 00 |
| /proc/devices | OPEN, ERR 000, ROWS 64 |
| bounded evdev scan | EVENT NODES 00, OPENED 00, DENIED 00, OTHER ERRORS 00, ABS DEVICES 00 |
| bounded joystick scan | JS OPENED 00, JS0–3 AXES UNKNOWN |
| native IPC | ATTACHED READ ONLY, LIVE UNKNOWN |

Proc devices page 002 shows character major 13 INPUT; registration of the
input subsystem does not imply registered input devices. Other observed
registrations include 180 USB, 189 USB_DEVICE, 204 TTYHC, 229/230
HC_CHECKADC_CLASS, 231 GE, 232 MMZ, 233 MIPI, 234 BACKLIGHT, 235 ZZ D2C
(displayed ZZ D2C without a space), 236 STANDBY, 237 HDMI, 238 HDMI_RX.
These are driver registration observations, not proof of usable interfaces
or authorization to access them. Inventory is bounded to 64 rows; photos
show pages 001–005, not the complete list. All four axis and both trigger
values are zero in these neutral snapshots. Word 0/1 zero, FN off, and last
nonzero word-0 delta 0x20 are visible. No complete new digital regression,
release timing or proportional travel test is implied by these photos.

Decision: close standard Linux analog discovery for this observed stock
runtime as negative; retain proportional analog capability UNKNOWN, not
physically absent. The native digital decoder remains the independently
validated DIAG-004 19/19 baseline. Both integrated thumbsticks mirror digital
controls (REA-053). Do not synthesize axes, create device nodes, enable ADCs,
probe vendor ioctls or mutate GPIO/IPC. Further analog research should be
noninvasive PCB/controller identification and approved UART or documented
hardware interfaces, not another speculative SD diagnostic. Continue launcher
integration with the existing digital HAL. Storage reliability, complete
latest lifecycle and USB connectivity remain open.


### REA-056 — PF-LAUNCHER-001 R0 stock frontend bridge

After negative standard Linux analog discovery, proceed with the actual
shared launcher SDK (main pin e93c23b3604520a60b532ffd5f6c9e108b0661ee),
not a separate mock UI. Local source package SHA256
4e500e7358ba393770ade383a0d1acb4e8e7590ea1cbc4af3f0e8e127f4b58e0.
The adapter uses the DIAG-004 native map and read-only IPC reader unchanged;
converts the SDK 640x480 RGB888 surface to RGB565 or 0RGB1555 on redraw.
Nine SDK actions, one unambiguous action per press, neutral gating on
backend switch and observed FN/SELECT/START, no held repeats. Native input
has precedence; fallback limited to D-pad/A/B and still subject to aliases.
Stock menu owns exit. No shutdown request, GPIO, IPC mutation or storage
writes by the application. First slice attaches no catalog, registry,
emulator map or persistence: real Home and four truthful unavailable mode
screens, not playable gaming/application handoff. No new UI redesign.

Author environment passed native control tests with GCC and ASan/UBSan and
existing IPC fixture tests. Python helper syntax and package manifest checked.
Full SDK integration compile, exact-frame oracle, MIPS/QEMU, new libc import
audit and hardware remain unrun here. The package extracts the pinned SDK
from the maintainer's local Git object database without altering its checkout.
Mac/Docker must pass all build and frame-parity gates before any approved
single-binary trial; preflight requires exact DIAG-006 R1 old hash and existing
stock registry/catalog/content hashes. Keep DIAG-004 checkpoint #46 unchanged.
No deployment, source publication, new physical test or merge yet.


### REA-056 follow-up — Launcher ELF ISA preflight

The original package checksum printed in chat was truncated; actual archive
SHA256 is 4e500e7358ba393770ade383a0d1acb4e8e7590ea1cbc4af3f0e8e127f4b58e0.
Maintainer produced a launcher ELF, but dry-run stopped at the exact
0x50001007 flags requirement, before SD writes. Readelf comparison: DIAG-006 R1
and stock NES core 0x50001007 MIPS32; launcher 0x70001007 MIPS32r2. All three
ELF32 LE O32 PIC/CPIC, hard-float double with 32-bit CPR1. Launcher has 25
retro exports and 23 GLIBC imports, libc.so.6 only, GLIBC_2.0/2.2. The
74Kc CPU implements MIPS32r2; libgcc linking is a possible source of the ISA
increase, not yet isolated. Proposed target-specific preflight accepts only
these two exact flags with matching ISA and 32-bit register attributes;
require MIPS32r2 evidence in the stock libc for the r2 candidate. Retain all
symbol/export, target, hash and rollback checks. Never patch ELF metadata.
Full stock symbol audit and integrated test logs still required, no hardware
acceptance or SD writes. Stock loader compatibility remains unproven.


### REA-056 — First shared SDK launcher render on physical HC1600

Maintainer reports PF-LAUNCHER-001 running and supplied a physical photo
showing the actual PocketForge Home on R36S-V3.0: Gaming, Applications,
Developer and Connected cards, Gaming focused, A SELECT/B BACK footer.
The existing DESKTOP badge remains visible; replace with a truthful
platform label in a subsequent reviewed SDK change. Empty/unconnected
sections reported, consistent with the first slice having no attached
catalog, app registry, emulator map or persistence. Photo confirms native
launcher rendering, not the contents of individual mode screens.
The ISA preflight issue was resolved sufficiently for this observed launch;
exact final preflight log, installed SHA256, full SDK/QEMU frame parity logs,
physical navigation, X isolation, FN and stock Quit/relaunch/game/save checks
are not yet supplied. Do not mark those gates PASS. This is a separate
experimental content-mode bridge, not full production launcher acceptance.
Next: complete current-session navigation and lifecycle checks without
additional SD writes; record candidate hash and import exact adapter source
and tests separately. Then attach a real read-only catalog through the
existing SDK and keep Play disabled until a safe stock handoff is verified.
No speculative analog research, firmware edits or additional media writes
required for current-session testing. DIAG-004 source checkpoint #46 remains
unchanged. No release or merge performed by this evidence update.


### REA-056 — PF-LAUNCHER-001 R0 physical acceptance (9/9 PASS)

Maintainer reports all nine planned physical checks PASS on the R36S-V3.0
stock H.OS content-mode bridge:

| Acceptance check | Result |
|---|---|
| D-pad navigation across four Home cards | PASS |
| A opens modes | PASS |
| B returns to Home | PASS |
| X is not interpreted as A | PASS |
| FN causes no unintended action | PASS |
| SELECT+START opens stock menu | PASS |
| Quit returns to H.OS | PASS |
| PocketForge relaunch | PASS |
| Stock game launch | PASS |

This completes the R0 physical navigation/lifecycle acceptance for the
reported session, in addition to the earlier Home render photo. It does not
establish full production launcher acceptance, save preservation, repeated
cold-boot stability, actual game launching from PocketForge, catalog loading,
application registry, transport or proportional analog input. Exact installed
binary hash and full integrated build/QEMU logs remain to be collected.
The existing DESKTOP label is a known UI issue. Preserve this working R0
source and binary checkpoint before any next experiment. Next slice R1:
read-only catalog attachment through the existing SDK, with Play disabled
until stock handoff is separately validated. No further SD writes, firmware
changes or merge performed by this documentation update.


### REA-057 — PF-LAUNCHER-001 R1 read-only Gaming browse candidate

Maintainer requested the Gaming navigation flow before implementing Play.
R1 is derived from the exact R0 source archive, retaining its native controls,
IPC and pinned shared SDK e93c23b3604520a60b532ffd5f6c9e108b0661ee.
R1 source ZIP SHA256 5243de78cc03bc2d314e18822882b7e0c58420ce62350a47bebefd2973635067.
Uses the upstream gaming.scan and PFC1 compiler/validator to privately build
an inventory of supported local ROM files, excluding the PocketForge synthetic
NES content. No personal catalog or ROM is included. The core opens a separate
cubegm/cores/pocketforge.pfc via the existing read-only SDK reader; content path
root is preferred when the expected suffix matches, otherwise /mnt/sdcard.
Static match capacity 16384, closes catalog at unload, preserves at reset;
missing/invalid catalog leaves the unavailable Gaming state. No emulator map,
process adapter, app registry or persistence. Play remains disabled. The UI
and DESKTOP badge are unchanged. Author native controls and IPC tests PASS;
Python syntax and package manifest PASS. New synthetic catalog frame-parity
test authored, not run against full SDK here. Host SDK/QEMU, stock libc
import audit, on-card path and physical browse remain pending. Deployment
requires verified R0 hash and rollback backup; only core and new private
sidecar are touched, no vendor catalog/config/ROM changes. Do not boot a
partially applied transaction. No new physical write or source PR performed.

## Private local lab artifact locator

Relative to maintainer's LAB (local r36s-lab directory, not repo). These are
recovery pointers, not files included in this PR. Other agents must ask for
an approved sanitized source import rather than fabricate these artifacts.
Do not publish proprietary data or screenshots containing personal catalog.

| Path relative to LAB | Purpose |
|---|---|
| original.img | Read-only factory snapshot SHA256 35943003b760767237ba92af9f45336df60e493e2329f3007db2adbdce72ff8d |
| factory-live-20261208.img | Read-only later snapshot SHA256 af48e773cb8195cb1a8213aac761abfd8600f493c2489c537bd0aa4466141583 |
| staging/pf000-hardware-v1 | Local synthetic-content bundle / registry preview / original backups |
| staging/pf000-baseline-v1 | V1 setting/catalog snapshots |
| staging/minimal-reference.a4hii7 | Minimal stock reference |
| staging/nzeus-beta5/offline-build | Verified offline images, not a supported release |
| reverse-engineering/ | Private corpus, static reports and Ghidra project |
| reverse-engineering/rea-decompiled-v1.tar.gz | Local decompilation archive; not redistributable firmware |
| reverse-engineering/rea-power-management.tar.gz | Local targeted power analysis |
| reverse-engineering/pf-lifecycle.DT5Yjq | V2 core.c, retro.h, mock.c, Makefile, build |
| reverse-engineering/patches/PF-REA-001-shutdown.patch | V2 lifecycle delta |
| reverse-engineering/pf-diag-001 | V3 sources, mock, manifest and build |
| staging/pf-diag-001-rollback.e2_qry86 | V2 binary backup, exact V2 hash |
| reverse-engineering/pf-diag-profile-ab | Experimental A/B package, do not redeploy yet |
| staging/pf-diag-profile-ab-rollback.* | A/B rollback backups, inspect manifest before using |
| reverse-engineering/experiments/REA-038-mmc-clock | Offline DTB baseline/candidate, no deployment |

Factory dtb.bin SHA256 1fe3c74f776ec2991cde0c13b041ab92cf04f744b33eb1fad2de9f32f66bf543.
REA-038 candidate SHA256 92b67aa8a48607922b30740ea6f29b37f6cf3d4083b051dd26a611f208e1ff05.
Bubbles.scr SHA256 69b97c429782cf739629a8cb919446483b8b35f96964ad79cc0caedcd600bfb6.
Do not deploy the candidate. The selected DTB and active MMC driver are unknown.

## Operational lessons / mandatory stopping conditions

- Never target original media or NOR. Verify replacement card identity, mount,
  capacity and current file hashes; device node numbers change. On the Mac,
  NO NAME was a mounted read-only image, PFGAMING was the experimental card;
  neither mount name alone identifies a safe target. Use explicit approval.
- Dry-run, backup outside SD, exact pre/post hash and controlled eject; stop
  on a mismatch. Do not remove stale files blindly or treat FAT rename/fsync
  as proven power-loss durability. Keep a recovery journal/manifest.
- Preserve all unknown vendor formats, stock configuration and saves. No
  changes to boot integrity/authentication, no proprietary code/dumps in repo.
- A clean host/QEMU/CI result is not hardware evidence. Identify exact build,
  card, boot stage, screen, command results, and what was not observed.
- No more repeated reformat/reflash/power-cycle experiments on Bliksem. Stop
  on recurring splash freeze; do not hot-swap powered cards or use raw GPIO.
- Continue independent host work. Do not duplicate main Q25 or Q27; integrate
  the lab adapter separately, with source review and regression tests.
- Next physical work: known-good replacement media with verified stock-only
  baseline, then V3, then one controlled profile change; UART receive-only
  diagnostics after pin/voltage verification. Keep all untested gates open.
