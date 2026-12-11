# PF-CONNECTED-001 — R1 Connected USB discovery

Status: R2.0 physical USB enumeration and hotplug PASS; R2.1a physical CDC diagnostics complete; R2.1b physical USBFS metadata 6/6 PASS; R2.1c1 physical node validation 4/4 PASS; R2.1c2 physical live USB descriptor 5/5 PASS; R2.1c3 Mac visual LED test PASS; R2.1c4 fixed local LED diagnostic candidate in review. No new deploy authorization. Parent C01/C02/W05/W08 remain open.

## Motivation and scope

The maintainer reports the existing SD1 launcher works and Connected is empty. The R1 source checkpoint at `experiments/pf-launcher-001-r1` pins SDK `e93c23b3604520a60b532ffd5f6c9e108b0661ee`. Its core renders the pinned SDK and the Connected mode is a placeholder. Do not equate reported SD1 behavior with a verified binary identity. Do not overwrite that checkpoint or transplant the newer desktop Connected backend wholesale.

Use an isolated derivative of R1, preserving Gaming, catalog, native input, RGB565/1555, Libretro ABI and B-to-Home lifecycle. Add a read-only diagnostic view inside Connected, with explicit A refresh and B back, using shared SDK palette, text and 640x480 layout. No network requirement or claims of remote connectivity. Do not expose private device identifiers, names, credentials or URLs.

## Acceptance criteria

- Inspect only local USB metadata and serial-node existence. Separate unavailable inventory, no matching device, possible match, and unknown. Report USB enumeration, CDC ACM driver evidence and serial node presence independently; never infer that a node belongs to the ESP32 without binding evidence.
- No serial open or write in this slice. No configuration mutations, remote actions, network probes or filesystem writes.
- Bounded discovery, no unbounded per-frame scan; absent sysfs and permission errors are valid diagnostic outcomes. No module loading or privileged operations.
- Host fixtures cover empty, missing, unrelated and matching devices, partial metadata and absent serial node. Test Connected entry, refresh, B return, reset/unload/relaunch; preserve existing Home, Gaming and catalog frame regression.
- Cross-build and MIPS/QEMU, stock libc import/ISA audit, exact candidate hash and documented rollback required before any deployment.
- Identify the actual SD and installed core by read-only Mac checks first. Preserve original SD and NOR; do not write to the current card unless it is a verified stable replacement baseline and the owner explicitly approves the exact target. Prior Bliksem freeze gate remains in force.

## Follow-up

After physical enumeration evidence, review a separate local transport slice and keep remote service access blocked until authorization gates are met. Current gateway visibility and OTG power are not evidence of USB data transport.


## R2.0 physical checkpoint — 2026-12-10

PR #65 merged as `d186b92`, CI 14/14 PASS on `cf58879` (host and MIPS/QEMU). Maintainer reports local build/checksum and stock ABI audit PASS (35 versioned imports, 25 Libretro exports; readdir64@GLIBC_2.2 available). The working replacement SD's installed R1 hash matched the checkpoint, catalog and rollback copies were verified, and R2.0 candidate SHA-256 was `c31e8a9fe982b555b79991af97573ae9e1f684a243dd7e0aebaf135d85403170`. Deployment explicitly approved; photographs confirm execution of the R2.0 diagnostics UI. Exact installed post-deploy hash log not supplied.

| Observation | Result |
| --- | --- |
| USB inventory | PRESENT |
| ESP USB candidate | PRESENT |
| CDC ACM binding | UNKNOWN |
| ACM node path | NOT FOUND |
| Hotplug and manual refresh | PASS (maintainer confirms unplug/replug detected) |
| Serial transport | NOT TESTED |

The USB candidate follows physical attachment; no ttyACM0–7 path was observed. Binding unknown is not proof of driver absence. Full stock gaming/lifecycle and save regression remain pending. Audio hiss also occurs with ESP32 removed and stock game at volume zero: [PF-AUDIO-001 #66](https://github.com/albidev/pocketforge/issues/66), no PocketForge-specific reproduction yet.

## R2.1a — local CDC metadata

Extend the shared Diagnostics view with candidate CDC ACM control-interface evidence (class 02/subclass 02), visible cdc_acm USB driver registration, and visible sysfs module entry. These are independent observations; no module entry is not proof of absent kernel support. The same bounded inventory and explicit refresh remain; no serial device open, driver loading, kernel changes or network operation. Eleven synthetic scenarios and UI refresh regression are prepared for CI. No claim of physical verification or stock ABI acceptance for the new candidate until retested. Retain R2.0 rollback and exact media verification before further deployment.


## R2.1a physical checkpoint — 2026-12-10

PR #67 merged as `16aa8d9`; CI 14/14 PASS on `a434b2a`. Maintainer reports candidate SHA-256 `2c1dc669845b3b38e0618df039f2328b8a72e20ba74f5369883841675622ebdf`, stock ABI audit (35 imports / 25 exports), approved deployment, installed readback, preserved catalog and verified R2.0 rollback, all PASS. Photograph confirms:

| Observation | Result |
| --- | --- |
| USB inventory / ESP candidate / CDC ACM interface | PRESENT |
| CDC ACM registered driver / sysfs module | NOT FOUND |
| CDC ACM binding | UNKNOWN |
| ACM node path | NOT FOUND |
| Serial transport | NOT TESTED |

Offline maintainer search found no matching CDC ACM module filename or manifest entry in the inspected stock staging trees (4.4.186-release). The local HiChip source checkout is `hc16xx-7.2`, commit `60c6f073a`, Linux 7.2.0-rc5; it contains CDC ACM source but is not the stock kernel source/ABI. Do not load a module built from this tree into stock. Missing live registration and staged files are negative evidence, not proof of stock compile-time configuration.

## R2.1b — USBFS capability metadata

Keep CDC page and add a second USBFS diagnostic page (LEFT/RIGHT, A refresh, B back). For a single unambiguous candidate with complete inventory, read bounded sysfs busnum/devnum and the first 18 bytes of its sysfs device descriptor. Check corresponding USBFS path existence and advisory real-UID read/write access. Report only metadata; no raw USB device opens, transfers, interface claims, permission changes, driver loading or network operations. Multiple candidates or incomplete inventory leave candidate-specific checks unknown. A positive access check is not proof of a usable USB character device, effective-UID access, driver/API compatibility or successful I/O. Synthetic fixtures use ordinary files; no hardware claim. Existing gaming, stock ABI, rollback and explicit approval gates apply before deployment.


## R2.1b physical checkpoint — 2026-12-10

PR #68 merged as `97e4e20`; CI 14/14 PASS on `8542680`. Maintainer local build and SHA-256 verification PASS (`fe8442eb028ad2ffc43c8ea8830825323f74c30b1bc24f9b87766a798cc5ff9f`); stock audit PASS (35 versioned imports, 25 Libretro exports). Photo confirms the USBFS Diagnostics page on physical console:

| Observation | Result |
| --- | --- |
| USBFS root / bus-device address / corresponding path | PRESENT |
| Advisory read and write access | ALLOWED |
| Sysfs device descriptor header | PRESENT |

All six metadata indicators positive. No R2.1b installed readback/rollback transcript supplied yet. No actual USB node open, device I/O, protocol handshake, or remote connectivity proven. Physical gaming/lifecycle and save checks remain open.

## R2.1c1 — explicit local node descriptor read

Add a third Diagnostics page. Only A on that page triggers a fresh inventory and one read-only probe of a single unambiguous local candidate. Validate expected Linux USB character-node type and device number before opening; reject symlinks and ordinary files; recheck opened handle. Open read-only, nonblocking, close-on-exec, no-follow. Read at most 18 cached descriptor bytes once, compare with sysfs header, close immediately. No interface claim, USB control/bulk commands, serial payload, network access, permission changes, driver loading or firmware mutation. Positive result means only local node access and descriptor consistency, not live protocol transport. Navigation invalidates probe status; no automatic probe when entering the screen or on frames. Synthetic cases reject ordinary files, symlinks, missing nodes, invalid descriptors and ambiguous inventory; pure header tests cover exact match, mismatch, truncation and null. Positive real character-device path remains hardware-only; nonblocking flag is not a general kernel latency guarantee. New stock libc imports must pass the existing audit before any deployment. Full gaming and storage gates unchanged.

## R2.1c1 stock ABI rejection — 2026-12-10

PR #69 merged as `9df2729`; CI 14/14 PASS on `c1799bc`. Maintainer local build/checksum PASS, candidate SHA-256 `14749331dd9b69a43abfa20bc224fb745f36f942e986f2c34fe725a1ce770cc3`. Stock audit stopped at missing `fstat64@GLIBC_2.33`; candidate rejected, no deployment authorized. R2.1b remains the working physical baseline. The audit stopped early, so other imports were not fully checked.

Fix candidate: retain both large-inode stat checks and bind MIPS O32 glibc compatibility entry points `__fxstat64@GLIBC_2.2` and `__lxstat64@GLIBC_2.2`, with historical MIPS stat version 3 and compile-time layout checks. Other hosts retain ordinary stat64 calls. Sources: [glibc 2.19 MIPS stat layout/version](https://sources.debian.org/src/glibc/2.19-13/ports/sysdeps/unix/sysv/linux/mips/bits/stat.h), [glibc 2.36 MIPS O32 ABI list](https://sources.debian.org/src/glibc/2.36-8/sysdeps/unix/sysv/linux/mips/mips32/fpu/libc.abilist/). Cross-build rejects imports beyond GLIBC 2.19 and requires both compatibility symbols; host/QEMU tests exercise both wrappers using ordinary synthetic files and symlink metadata. The vendor libc's actual export availability remains unverified until the full stock audit is rerun. No ABI checks bypassed, no device commands or writes added. CI, full stock audit and hardware deployment pending.

PR #70 initial CI: native-launcher cross compilation and ELF inspection completed, then the Makefile inline AWK recipe failed because the field reference was consumed by Make. Replace the recipe with a standalone Python validator and synthetic positive/negative checks; remove stale checksum before rebuilding. No compatibility or safety gate waived. MIPS runtime wrapper regression and vendor ABI audit still pending.

PR #70 second CI on `92d2347`: cross compilation and ELF inspection PASS, validator failed to start because the pinned MIPS Docker image does not contain Python. Move the validator to a standalone POSIX AWK file and run the same eight synthetic acceptance/rejection cases with POSIX shell in both host and cross targets. Local shell/AWK tests 8/8 PASS; full CI, MIPS wrapper runtime and vendor audit remain pending. No changes to the pinned toolchain or safety checks.


## R2.1c1 physical checkpoint — 2026-12-10

PR #70 merged as `a5903d5`; six applicable CI checks PASS on `d498ae9`. Native Launcher logs confirm ABI gate 8/8, GLIBC ceiling, host and MIPS wrapper tests, USB fixtures and Connected UI regression. Maintainer local build/checksum and complete stock ABI audit PASS (40 versioned imports, 25 Libretro exports), candidate SHA-256 `2565bca2b79955f6235bf0052ee8ca36a9dbe775919c6b071e4918ed0b641433`. Both legacy stat imports verified on stock libc. Photograph confirms four PASS indicators: USB character node, read-only open, cached descriptor match and handle closed. The installed readback and rollback transcript for this deployment was not supplied; preflight transcript for R2.1b also not supplied. No live transfer, serial payload or firmware handshake established. Full gaming/lifecycle and authorization gates remain open.

## R2.1c2 — fixed live USB descriptor diagnostic

Fourth page, explicit A only. Reuse the unique-candidate and node checks from R2.1c1 and require the cached header to match before one standard device descriptor IN request with a 200 ms USB timeout. The kernel USBFS API requires a read/write handle for control requests; no write syscall, vendor request, interface claim, configuration change, bulk traffic, application payload or network access is implemented. No generic command interface. Compare the returned 18 bytes against the cached expected header and close immediately. A negative return is UNKNOWN, a truncated or mismatched response is FAIL. Navigation clears results. The USB timeout is not a universal bound on syscall latency. Synthetic tests exercise rejection of ordinary/symlink/missing nodes, ambiguous inventory and invalid metadata without touching actual hardware; header comparison tests cover positive, short and mismatched responses. Positive active I/O is hardware-only. This is a USB-level diagnostic, not a firmware application protocol or identity authentication. No serial or network capability is enabled. Existing ABI audit and media/rollback gates remain mandatory; new ioctl import must be verified against stock libc.


## R2.1c2 physical checkpoint — 2026-12-10

PR #71 merged as `6d806ac`; CI 14/14 PASS on `2635404`. Maintainer local build/checksum and stock ABI audit PASS (41 imports, 25 Libretro exports, including ioctl@GLIBC_2.0); candidate SHA-256 `df5bcbfc7de370f3b04ea111bb6c27b33e2dd2636390474546827adcd633eb4c`. Photo confirms all five positive indicators: USB character node, device open, cached descriptor, live descriptor and handle closed. The fixed standard USB request returned the matching device descriptor. This establishes active USB control communication, not application-level serial data or identity authentication. Installed readback/rollback transcript not supplied. Full gaming/lifecycle and authorization gates remain open.

## R2.1c3 — local visual diagnostic, firmware preparation

Opt-in XIAO ESP32-S3 development-only LED lab variant: exact local USB serial command `LED TEST` schedules three 300 ms ON/OFF pulses on the board user LED, active-low GPIO21, then requests OFF. Reply `OK LED SCHEDULED` means task scheduled, not completion or physical observation. Concurrent pulses rejected as busy; invalid commands retain existing behavior. No generic GPIO command, no arbitrary duration, no persistent changes. Default and protected firmware builds exclude the diagnostic, protected command policy remains unchanged. Board reference: [Seeed XIAO ESP32-S3 user LED](https://wiki.seeedstudio.com/xiao-esp32s3_pin_multiplexing/). Do not use this variant with a Sense SD expansion sharing GPIO21.

Host tests cover exact command, fixed pattern and protected rejection; opt-in firmware compile in separate CI job. Existing RC1 flash remains unchanged until candidate/partition-layout review, backup, explicit approval and a safe app-only update plan. First validate the LED visually over a direct Mac USB connection, then evaluate a separately reviewed, fixed local-only console diagnostic. This PR adds no console USB payload transport, no network commands or bridge. The actual R36S-to-firmware application exchange is still pending.


## R2.1c2 deployment and R2.1c3 physical LED checkpoint — 2026-12-10

Maintainer supplied explicit R2.1c2 deployment approval, readback PASS, unchanged catalog, preserved R2.1c1 rollback and successful eject. PR #72 merged as `8bf86e0`; CI 15/15 PASS on `883e096`; LED lab artifact run 48583547478. Local app SHA-256 `c0ae9adcb02aea3c0de2a7a17f3f83e856338249a40951c9f662498ffafacd50`. Manifest layout matched RC1, 8 MiB flash, application at 0x10000 with 0x177000 capacity, development security state. First LED command failed while stock RC1 was still installed; read-only verify confirmed RC1, then owner reported successful app-only flash. Post-flash direct Mac test: HELLO OK, LED ACK, CFG DEVELOPMENT, STATUS ONLINE and NET 1 1 1. Initially blink not observed; repeat test accepted five commands and rejected five concurrent requests with ERR LED_BUSY; maintainer then confirmed physical blinking. No further firmware update needed for LED diagnostic. Full backup transcript and isolated Tailnet acceptance remain open.

## R2.1c4 — fixed console LED lab diagnostic

Fifth diagnostics page, explicit A only. Uses fresh unique candidate and matching cached and live device headers, bounded cached CDC data-interface metadata, and one fixed LED diagnostic request. No caller-supplied payload, generic serial API, network transport, JTAG actions, driver detach, reset, configuration or control-line change. Require a clean input session; unexpected existing data or I/O error stops the trial, no automatic retries. Check exact firmware ACK, release interface and close handle. An ACK is not proof of physical blinking; owner must observe the LED. The shared USB VID/PID is not unique identity proof; owner must connect only the verified lab board. Synthetic ACK and negative UI tests; actual positive I/O, latency and physical acceptance remain open. No new firmware flash. Existing stock ABI, media/rollback and gaming regression gates apply. Do not extend the fixed diagnostic into general-purpose network or command forwarding.

The LED page separately reports CDC interface selection, live USB descriptor, interface claim, fixed request, firmware ACK, release and handle close. Added synthetic CDC/vendor/truncated configuration fixtures; even the valid metadata fixture is an ordinary file and must not be opened as USB. This does not emulate positive USB I/O.


## R2.1c4 physical checkpoint — 2026-12-10

PR #73 merged as `fb048e7`; CI 15/15 PASS on `86f10a9`. Initial secure-runtime job failed at APT dependency installation, before tests; retry passed. Native launcher logs confirm MIPS/QEMU, synthetic LED metadata rejection and fixed ACK tests, Connected UI regression and stock ABI ceiling. Maintainer local build/checksum and complete stock libc audit PASS (43 versioned imports, 25 Libretro exports). Candidate SHA-256 `8d9d09d97e208e344e63a1838f489436de3f89c70fc2091d1d2aa92d934d28f3`.

Maintainer-reported physical acceptance, 10/10 PASS:

| Check | Result |
|---|---|
| CDC data interface | PASS |
| Live USB descriptor | PASS |
| Interface claim | PASS |
| LED request | PASS |
| Firmware ACK | PASS |
| Interface release | PASS |
| Handle closed | PASS |
| Three physical ESP32 LED flashes | PASS |
| LED off at completion | PASS |
| B navigation | PASS |

This establishes a bidirectional fixed local application exchange on the tested R36S and XIAO ESP32-S3 development firmware, with an observed physical effect. It does not establish a general serial transport, device authentication, R36S network access or protected-mode acceptance. The installed readback/rollback/eject transcript for R2.1c4 has not been supplied; no independent post-deployment hash verification is claimed. Full gaming/save/lifecycle regression, repeated hotplug and unplug-during-test behavior, latency and independent isolation/authorization acceptance remain open. No new firmware flash or network feature is required for consolidation.

Recommended next gate: preserve this exact checkpoint, record the deployment transcript if available, verify repeatability and disconnected behavior of the existing fixed diagnostic, and complete stock gaming/lifecycle/save regression before expanding functionality. Keep original SD and NOR untouched. No new transport functionality is added by this documentation change.

## R2.1c5a — alternating LED test result investigation

Maintainer reports a reproducible alternating LED REQUEST UNKNOWN / PASS on successive A presses after the initial physical acceptance. Repeatability gate FAILED; bidirectional fixed LED exchange remains demonstrated. Existing code treats only a receive timeout as a clean preflight; a successful zero-length receive, existing nonempty data and other receive errors are indistinguishable in the old UI. A send failure also maps to UNKNOWN. Zero-length completion is a hypothesis, not hardware evidence. Add a diagnostic hint classifying these cases without exposing payloads, changing the transfer policy, adding retries or extending functionality. The same fixed command and acceptance checks remain in place. Synthetic classifier tests cover seven cases, CI and physical retest pending. Capture the hint on alternating outcomes before deciding whether a behavior change is warranted.


## R2.1c5a physical diagnostic and R2.1c5b candidate — 2026-12-10

PR #75 merged as `746cf283`; CI 15/15 PASS, host/MIPS classifier tests 7/7 PASS. Maintainer local build/checksum and stock ABI audit PASS (43 versioned imports, 25 Libretro exports), candidate SHA-256 `433383abb519a9521cf1c70f8d4317771b43bbd569c776c3d808fc11cf52b540`. Physical results in order: RX EXISTING DATA, PASS + Blink, RX ZERO BYTES, RX EXISTING DATA, PASS + Blink, RX ZERO BYTES. Two successful requests out of six; repeatability FAIL. No TX error or short transmission reported in this sample. Actual residual contents, reason for the repeating sequence and deployment readback/rollback transcript not supplied.

R2.1c5b is a narrowly scoped LED lab candidate: a zero-length preflight completion permits at most one further 50 ms receive; only the original timeout condition permits the fixed LED command. A second zero, nonempty data or any other error still stops the attempt. Exact residual LED acknowledgement is classified separately as RX OLD LED ACK, never counted as a fresh acknowledgement or authorization to transmit. Other data is not logged or interpreted. No command resend, generic payload interface, network change or firmware change. Ten synthetic policy/classification assertions added; not a positive USB I/O simulation. This may address zero-length preflight failures but does not yet resolve arbitrary residual data. CI, ABI and physical repeatability gates pending.


## R2.1c5b physical follow-up and R2.1c5c candidate — 2026-12-10

PR #76 merged as `317803ac`; CI 15/15 PASS, host/MIPS policy tests 10/10 PASS. Maintainer local build/checksum and stock ABI audit PASS (43 versioned imports, 25 Libretro exports), candidate SHA-256 `16c0e781177f755df614b7f6975b1c66bef3141cf0d5cef8dc99ac43463f1a25`. Physical sequence: RX EXISTING DATA twice, then PASS + Blink four times (4/6 PASS). After leaving and reentering the menu, all reported subsequent tests passed (count not supplied). After disconnect/reconnect and 20 seconds wait, first two A presses again reported RX EXISTING DATA and third PASS + Blink. Boot output is a hypothesis; actual residual contents not established. Deployment readback/rollback transcript not supplied. Warm-session improvement observed; reconnect gate not met.

R2.1c5c changes only the fixed LED lab action. A clean receive preflight retains the existing command and ACK behavior. If nonempty data is seen, that action becomes receive-only session preparation: at most five total 50 ms receive calls, bounded to 64 bytes per call; data discarded without logging or interpretation beyond existing exact old LED ACK classification. Only a receive timeout can establish a quiet preflight; reaching the limit or another I/O error stops. After preparation, display RX QUIET - A TO BLINK only when interface release and handle close also succeeded. Request and ACK remain UNTESTED; a new explicit A must pass fresh preflight before sending the same fixed LED diagnostic. No persisted ready state, command resend, generic payload interface, network change or ESP32 firmware change. A timeout is not device authentication or proof that later input cannot arrive. Seventeen synthetic policy assertions added. CI, stock audit and hardware retest pending. Target: at most one preparation action after reconnect, then a successful blink on each spaced A; if preparation limit/error is observed, report it rather than relaxing bounds. No universal syscall latency guarantee.


## R2.1c5c physical follow-up and R2.1c6 reliability gate — 2026-12-10

PR #77 merged as `fd5476b6`; CI 15/15 PASS, host/MIPS preparation policy 17/17 PASS. Maintainer local build/checksum and stock ABI audit PASS (43 versioned imports, 25 Libretro exports), candidate SHA-256 `8b4365a3c048741eff486bc09ba89385b17e9d865037358369dc3a7bc4635a02`. After reconnect, attempts 1 and 2 were initially unrecorded; attempts 3–6 were PASS + Blink. Maintainer subsequently confirmed seeing RX QUIET - A TO BLINK in response to a question about the first two attempts. Exact per-attempt ordering and success on the second press remain unconfirmed. Preparation and four successive physical blinks observed; full reconnect acceptance remains open. Deployment readback/rollback transcript not supplied.

R2.1c6 is an acceptance-only gate on the unchanged R2.1c5c core and LED Lab firmware. Keep the owner-connected local board and experimental SD; no new software deployment or network functionality is required. Begin with three controlled reconnect cycles: unplug outside active I/O, test A while disconnected (no success or freeze), reconnect, wait 20 seconds, then record each A at intervals of at least five seconds. At most one RX QUIET preparation is acceptable per reconnect; the very next A must produce a valid ACK and three observed flashes, with clean release/close. Test five successful blink actions per cycle. Stop and record any unexpected result before increasing the sample. Then extend to 20 total reconnect cycles, 100 observed blink actions in a warm session, and a 60-minute connected soak with periodic manually initiated LED checks. Count preparation separately; no automatic command retries or unobserved successes. Record exact counts, unexpected hints, navigation responsiveness and any reboot/freeze. Separately test stock menu return, stock gaming and a disposable test save/reload; do not overwrite existing saves. RTT instrumentation remains pending (not measured from subjective observations). This gate applies only to the fixed LED diagnostic, not general USB transport, device authentication or networking. Original SD and NOR remain untouched.


### R2.1c6 initial hotplug physical acceptance

Maintainer reports all five checklist items PASS in each of three controlled reconnect cycles (15/15 checklist items): correct disconnected behavior, at most one RX preparation action, successful first request after preparation, five successful physical LED sequences, and no freeze or crash. This establishes 3/3 initial reconnect cycles and 15 successful blink sequences on the reported unchanged lab configuration. Exact number of preparation actions and per-request timing were not supplied. The initial reconnect gate passes; the larger 20-cycle sample, separate 100-action warm-session sample, 60-minute soak, in-flight disconnect behavior, RTT measurement, deployment transcript and full gaming/lifecycle/save regression remain open. No general-purpose transport or network acceptance is claimed.

### Duration trial interruption — 2026-12-11

Maintainer reports display did not enter standby while PocketForge was open and console subsequently powered off; otherwise considers the current behavior satisfactory. Elapsed duration, battery level and shutdown cause were not supplied. Record PF-POWER-001 (#79) separately; compare stock menu/game idle behavior before changing any power policy. The 60-minute soak is not verified; no further transport failures were reported, but the complete reliability gate remains open. Preserve the current development baseline and all existing deployment, gaming and security gates.
