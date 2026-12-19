# Project state — handoff baseline

## ESP32 physical checkpoint — 2026-12-10

- PF-ESP-HW-001 / PF-ESP-CLI-001: maintainer-reported XIAO ESP32-S3 Development RC1 flash, boot, USB serial, Wi-Fi scan, provisioning and post-power-cycle Wi-Fi/IP (`NET 1 1 0`) PASS. [Evidence and limitations](ESP32_RC1_PHYSICAL_2026-12-10.md). Consolidated host CLI PR #61 merged as `0018f0f`; CI 14/14 and maintainer-reported physical provisioning/power-cycle regression PASS. Steady-state status 90/90 `NET 1 1 0` over 178.5 seconds. Startup recovery observed; access-point-loss reconnect DEFERRED (home AP cannot be interrupted). Interactive Tailnet login, `STATUS ONLINE` / `NET 1 1 1`, and one post-power-cycle recovery PASS (Wi-Fi/IP at 8.1 s, Tailnet at 14.2 s relative to serial monitor start). Existing owner Tailnet used; isolated acceptance, authorization review, independent device inventory and service connectivity remain open. Protected hardware security and physical R36S transport/gaming remain open; no parent release gate closed.


- PF-CONNECTED-001: maintainer reports R36S OTG power/LED/console stability/menu controls 4/4 PASS and independent Mac client visibility of an active direct gateway connection. R2.0 (#65, d186b92) host/MIPS CI 14/14 and maintainer-reported stock ABI audit PASS. Photos confirm Connected UI and ESP USB candidate present; hotplug refresh PASS. CDC binding UNKNOWN, ACM path NOT FOUND, serial untested. R2.1a (#67, 16aa8d9) CI, ABI, deploy readback and physical diagnostics PASS; CDC interface PRESENT, registered driver/module NOT FOUND, binding UNKNOWN, ACM path NOT FOUND. Inspected stock module manifests negative; local HiChip source 7.2.0-rc5 is not stock 4.4.186 ABI. R2.1b (#68, 97e4e20) CI and stock ABI PASS; photo USBFS metadata 6/6 PASS, installed readback/rollback log pending. R2.1c1 initial ABI rejection (#69) resolved by #70 (a5903d5): applicable CI 6/6, stock ABI 40 imports/25 exports PASS, physical cached node validation 4/4 PASS. Installed readback/rollback transcript pending. R2.1c2 (#71, 6d806ac) CI 14/14, stock ABI 41 imports/25 exports and physical fixed live USB descriptor 5/5 PASS. R2.1c2 deploy readback/catalog/rollback PASS. R2.1c3 (#72, 8bf86e0) CI 15/15, app-only flash reported PASS, Mac LED ACK/busy 5/5, physical blink confirmed, Wi-Fi/Tailnet status preserved. R2.1c4 (#73, fb048e7) CI 15/15, stock ABI 43 imports/25 exports PASS, maintainer-reported fixed local application exchange and physical LED/navigation 10/10 PASS. Deployment readback/rollback transcript not supplied. No new network I/O or general transport acceptance. Repeatability FAILED (alternating LED REQUEST UNKNOWN/PASS reported); R2.1c5a (#75, 746cf283) CI/stock ABI PASS; physical sequence existing data/PASS/zero bytes repeated twice (2/6 PASS). R2.1c5b (#76, 317803ac) CI/stock ABI PASS; 4/6 physical PASS, subsequent warm tests all PASS (count unknown), reconnect reproduced two RX EXISTING DATA before PASS. R2.1c5c (#77, fd5476b6) CI/stock ABI PASS; RX QUIET preparation and four consecutive physical blinks confirmed, exact first two outcomes not fully recorded. R2.1c6 initial hotplug acceptance 3/3 cycles, 15/15 checklist items and 15 successful LED sequences reported, no freeze/crash; larger repeatability/soak, in-flight disconnect, RTT and full gaming/lifecycle/save regression remain open. PF-POWER-001 (#79): display standby not observed while PocketForge was open, followed by console power-off; cause and elapsed duration unknown, soak unverified. Background speaker hiss reproduced in stock game at zero volume and with ESP32 disconnected (#66); no audio code change. [Candidate scope](PF_CONNECTED_001.md).

- PF-CONNECTED-001 R2.2a (#80, 277a326c): CI 15/15, stock ABI 43 imports/25 exports PASS; photo shows five positive local status indicators and maintainer reports seven regression checks PASS (12/12). Five consecutive refreshes, disconnected refresh without stale online status, reconnect, LED and B navigation confirmed. Readback/rollback transcript and independent Mac comparison pending. Board telemetry only; no console network, pairing or configuration acceptance. [Evidence](PF_CONNECTED_R22A.md#physical-acceptance--2026-12-11).

- PF-CONNECTED-001 R2.2b (#82, cf329fb2): CI/stock ABI PASS, new development app flash reported complete, Mac status/details and console seven-field photo observed; remaining regression, exact security type, SSID/Tailnet address and deployment transcript pending. R2.2c1 (#83, c1589471) CI 6/6 and host/MIPS policy PASS; R2.2c2 (#84, 5c3e6b9f) CI 6/6 PASS, standalone synthetic worker host/MIPS PASS. R2.2c3a (#85, 83b3386a) CI 6/6 PASS; maintainer stock-loader QEMU probe 32/32, 3/3 hashes and 17/17 versioned imports PASS. Isolated executable only; R2.2c3b (#87, 79dddc01) CI 6/6 PASS; maintainer stock-linked QEMU shared-object lifecycle 16/16, 3/3 hashes, 12/12 shared imports and 11/11 harness imports PASS. R2.2c3c (#89, 29f845f3) CI 15/15 PASS, optional freshness UI; R2.2c4a (#90, e975c048) CI 6/6, stock candidate 20 imports/25 exports PASS, maintainer physical synthetic frontend checklist 8/8 PASS; R2.2b RESTORE COMPLETE reported, full transcript and normal launcher regression pending. R2.2c4b (#92, 15390f97) CI 6/6 PASS, integrated synthetic controller. R2.2c4c (#93, 95a439d) DONE for scoped manual timing diagnostic: CI 6/6, stock ABI 44 imports/25 exports, maintainer physical checklist 9/9, observed 50 ms/CLOSE OK, restore hash/readback/catalog PASS. Detailed timing extrema and hard teardown bound pending. R2.2c5a (#94, 9e2154b) DONE for isolated typed local status callback, CI 6/6 PASS, no runtime linkage. R2.2c5b (#95, bbc430a) DONE for callback/worker/policy/controller composition with stub USB functions, CI 6/6 PASS. R2.2c5c (#96, 76b2689) DONE for isolated stock-linked composition executable, CI 6/6 and maintainer stock loader test PASS (3 hashes, 17 versioned imports, ten pthread imports). R2.2c5d (#97, 4addff6) DONE for separate manual async status frontend: CI 6/6, stock ABI 43 imports/25 exports, maintainer physical checks 7/7 including ten reads, cancellation and hotplug, rollback/readback/catalog PASS. R2.2c6a (#98, f60fcdf) DONE for manual asynchronous launcher candidate, CI 15/15, stock ABI 52 imports/25 exports and maintainer physical checks PASS; R2.2b rollback/readback/catalog PASS. R2.2c7 (#99, 4ad88b6) DONE for gated automatic controller integration, CI 6/6 PASS. PF-POWER-001 (#100, 916b1b9) merged for read-only observer only, CI 6/6 and stock ABI 7 imports/25 exports PASS; IPC attachment observed, sleep/wake inconclusive, R2.2b baseline and catalog verified. R2.2c8 (#101, ffd8c36) DONE for bounded session integration, combined CI 15/15 PASS. R2.2b short POWER blanks screen and wake returns to PocketForge; callback continuity unknown. PF-POWER-001 combined lab (#102, a69a461) DONE for scoped observation: CI/stock ABI PASS; photo sleep/wake YES, frame gap 5817 ms, thread gap 101 ms, 58 ticks; rollback reported. R2.2c9 (#103, fa16918) DONE for scoped sleep veto integration, CI 6/6 PASS. R2.2c10 (#104, b24c246) DONE for locked lifecycle inputs, CI 6/6 PASS and maintainer-reported stock runtime/build GREEN (transcript/hash not supplied). R2.2c11 (#106, 080778f) DONE for scoped supervisor/client contract and synthetic process lease, CI 6/6 PASS. R2.2c12 (#107, a1e94ee) DONE for scoped standalone synthetic supervisor fixture; CI 6/6 PASS. R2.2c13 (#108, 6d639be) DONE for scoped nonblocking private fixture client, CI 6/6 PASS. R2.2c14 (#109, f62746a) DONE for test-only launcher composition, CI 6/6 PASS. R2.2c15 (#110, 502c4a8) DONE for synthetic stock-loader supervisor/client preflight: CI 6/6, three pinned hashes, 21/21 and 16/16 imports, both QEMU runtime tests PASS. R2.2c16 (#112, 8435f3f) DONE for scoped supervised walk test: CI 6/6 PASS, maintainer reports physical live RSSI change/no normal refresh flicker and RESTORE COMPLETE; intermittent READ FAILED around 60s tracked in #113. R2.2c17 (#114, 6ce46a2) DONE for five-minute supervised lab polling: CI 15/15, maintainer physical 6/6 and RESTORE COMPLETE; #113 closed. R2.2c18 (#115, 5d6a520) DONE for scoped opt-in continuous lab polling: revised HEAD be6416d CI 15/15 PASS, maintainer physical 7/7 PASS (>15 min, RSSI updates, Y stop). Maintainer elected to retain candidate on experimental SD; final restore not performed. Revised stock ABI transcript/artifact hash not supplied; indefinite reliability and production teardown remain unverified. PF-STANDALONE #111: S02-R1/R2 and S03-S05 software gates PASS; final S05 HEAD f6530d7 CI #1013 and Native Launcher #147 PASS. Separate static MIPS candidate manifest verified by CI; no physical provider or supported native execution route. PF-BOOT B09-M DONE for scoped stock replacement-media baseline (2026-12-13): maintainer reports SanDisk 32 GB, factory source checksum and image-sized readback PASS; physical checklist 8/8 PASS (five cold boots, menu, stock game launch/return). Exact digest/full write transcript not supplied. B09 (2026-12-17): PCB R36S-V3.0 (2026.07.20) recorded in [lab](HC1600_HARDWARE_LAB.md#hardware-identity-and-platform). [Stock boot snapshot](../experiments/pf-standalone-001/boot/b09/README.md) host fixtures PASS. Maintainer reports B09 offline stock ABI and CI digest match PASS at 8898873 (2026-12-17). SanDisk factory file comparison and synthetic NES PASS reported at 799e1de. Historical R1 FC output mismatch stopped planning. Pin the observed factory CSV and verify one appended row. Maintainer reports SanDisk four-file plan and local rollback PASS (9113a5a, CI #1026 and Native Launcher #155 PASS). Maintainer reports exact FAT32 local restore PASS at d8b8584 (2026-12-17). [B09 R1 SanDisk stock snapshot](../experiments/pf-standalone-001/boot/b09/README.md#physical-snapshot-on-2026-12-17) photographed with all seven fields. Live DT length 0x02f91e50, Linux MemTotal 43,160 KiB. B09 R1 stock diagnostic DONE: [5/5 PASS reported](../experiments/pf-standalone-001/boot/b09/README.md#physical-acceptance-on-2026-12-17) for Quit, menu navigation, game launch, return and B09 relaunch. Preserve SanDisk and backup. B09 consolidated in #117 (60e316c). [B10 R1](../experiments/pf-standalone-001/boot/b10/README.md) implements a manual child ELF probe under the stock frontend. At b18819e CI 6/6 PASS, MIPS helper 3/3 PASS, maintainer Mac stock ABI (16 imports, 25 exports) and both hashes PASS. Maintainer reports f0852ae B09 live hashes and exact local B10 rollback PASS (41 sectors in six ranges). [B10 R1 physical acceptance FAILED](../experiments/pf-standalone-001/boot/b10/README.md#physical-acceptance-failed-on-2026-12-17). ELF PASS photographed (PIDs 578/605, exit 61). Maintainer reports stock menu froze on Quit after X. Stop R1 trials. SanDisk comparison 11492aa reported 4 sectors changed in plan, 1,435 outside. Old rollback blocked. At b17fc38 maintainer confirmed private capture, FAT mirrors, 8/8 file hashes and exact local undo PASS (37 sectors, 5 ranges). [Guarded B09 recovery](../experiments/pf-standalone-001/boot/b10/README.md#guarded-b09-recovery-from-the-preserved-partition) at 468a808 PASS with matching full partition readback, eject and confirmed clean B09 Quit. [B10 R2 no-child Quit control](../experiments/pf-standalone-001/boot/b10r2/README.md) implemented. At dda22b1 CI 6/6 PASS, host and MIPS lifecycle x32 PASS. Maintainer confirmed fresh B09 capture, protected files, no helper and exact local undo (28 sectors in five ranges). Maintainer reported [R2 physical acceptance 6/6 PASS](../experiments/pf-standalone-001/boot/b10r2/README.md#physical-acceptance-on-2026-12-17) including responsive Quit before and after X, stock play and relaunch. Preserve R2. R1 remains blocked with cause unknown. [B10 R3 file verification](../experiments/pf-standalone-001/boot/b10r3/README.md) implemented with no child or signal query. Host and MIPS x32, I/O and CI PASS at 29dc819. Maintainer reported exact R3 local undo from R2, 39 sectors in six ranges, no card writes. [R3 physical acceptance BLOCKED](../experiments/pf-standalone-001/boot/b10r3/README.md#intermittent-quit-freeze-on-2026-12-17). Maintainer reported 6/6 first pass, then intermittent stock Quit freezes even before X, requiring power-off or restart. Block R3 reapply. Preserve the SanDisk. Cause open. [R4 offline Quit observer and passive reader](../experiments/pf-standalone-001/boot/b10r4/README.md) implemented. Host R2/R3 mock x32 each and pseudo-terminal tests passed. SH-U09C2 reported available. Adapter-only macOS check reported PASS. Board TX and voltage unverified. [B10 R5 OTG trace lab](../experiments/pf-standalone-001/boot/b10r5/README.md) implemented for the R2 control. Mac discovery passed at 6ca2f9f. At 0da0d72 the maintainer reported USB development handshake and NET 1 1 1 PASS after 64 pending bytes. CI 6/6 PASS. At aec6f4a the maintainer confirmed EMPTY with the local reader. CI 6/6 PASS. Owner approved one development XIAO destination and synthetic Mac receipt test. Guarded setup and clear implemented. d6a4e84 stopped before staging. NET later passed. 5e165bb stopped on 9,127 pending bytes before staging. Maintainer confirmed stored MATCH MAC TCP 43105. Smoke-only reached NET then stopped on a long serial line. At 334ad25 the maintainer confirmed Mac receipt of one synthetic SMOKE and EOF from the expected gateway, with four OPEN and one CLOSE diagnostic lines filtered. Preserve the matching endpoint. At d6a9141 CI 6/6 and [maintainer stock-loader QEMU](../experiments/pf-standalone-001/boot/b10r5/README.md#stock-loader-result-on-2026-12-19) PASS with both teardown orders, idle cleanup and rebind under synthetic USB. Maintainer reported static startup inventory PASS at 15df002. [B10 R6 read-only PID 1 observer](../experiments/pf-standalone-001/boot/b10r6/README.md) implemented with synthetic host checks. At 5a470f7 maintainer stock QEMU PASS for 3/3 factory references, 25 exports, 13 core imports and 32 synthetic cycles. At 46f9308 CI 6/6 PASS in #118. [R6 physical snapshot](../experiments/pf-standalone-001/boot/b10r6/README.md#physical-observation-on-2026-12-19) shows PID 1 root RAMFS, all three files MATCH / FAT / UNKNOWN. Maintainer reports one clean Quit. Mount IDs and script execution remain unknown. [Offline init review](../experiments/pf-standalone-001/boot/b10r6/INIT_FLOW.md) confirms the Buildroot 2021.05 rcS/rcK pair. Factory inittab maps sysinit to rcS (28) and shutdown to rcK (37). [Seven factory services](../experiments/pf-standalone-001/boot/b10r6/INIT_FLOW.md#seven-factory-services) reviewed. S10 and S41 lack visible stop dispatch. The cubevol respawn row redirects to the console. Keep R6 installed. [Offline hcdaemon review](../experiments/pf-standalone-001/boot/b10r6/INIT_FLOW.md#offline-s41-target-review) found a single candidate in the checked paths with /dev/mem and mapping indicators. Single-instance handling unknown. Preserve S41. [B10 R7](../experiments/pf-standalone-001/boot/b10r7/README.md) passed synthetic host timing tests including delayed gateway readiness and delivery before Quit. [B10 R8](../experiments/pf-standalone-001/boot/b10r8/README.md) retained all 11 markers during simulated USB stalls in host tests. Missing worker reports leave delivery unconfirmed. [B10 R9](../experiments/pf-standalone-001/boot/b10r9/README.md) passed 11 host cases with the R5 frontend, R8 collector and Mac parser. A complete report and a complete receipt can diverge. [B10 R10](../experiments/pf-standalone-001/boot/b10r10/README.md) passed independent host launch, lazy worker and shutdown checks. At 719db03 (PR #118), stock.py passed with the factory loader in QEMU, including duplicate rejection, idle, both 11/11 teardown orders and rebind after an unconfirmed stall. [B10 R11](../experiments/pf-standalone-001/boot/b10r11/README.md) reviewed stock launch options. Factory image inventory passed. Five scripts absent, one empty autorun and 136 file entries with core attributes in UTF-8 fragments. No verified independent per-game trigger. [B10 R12](../experiments/pf-standalone-001/boot/b10r12/README.md) combines the missing frontend ancestry and USB interface observations in one read-only candidate. Synthetic host tests passed. Next check the factory loader offline. Independent H.OS relay startup, USB ownership and physical tracing remain open. Independent boot BLOCKED on supported execution route and memory ownership. Keep R6 on the SanDisk. No further writes or R1/R3 retries. Preserve Bliksem R2.2c18 and the original SD. Bounded baseline retained; stop and cleanup guards unchanged. Production automatic gate locked; standalone is not a prerequisite for this lab slice. Real supervisor startup/transport, positive foreground, board identity and teardown remain unresolved; stock auto gate locked. Stock provider remains fail-closed. Actual hardware auto activation blocked on verified provider (#79) and real bounded teardown; manual fallback retained. No live runtime adapter binding. Real I/O cleanup, actual frontend lifecycle beyond scoped synthetic trial and physical standby gate remain open. No live I/O. Manual baseline retained pending ABI/standby gates. [Polling scope](PF_CONNECTED_R22C.md).

Snapshot: 2026-12-06. Reconcile with current git and test evidence at session start.

## Physical lab handoff — 2026-12-08
- REA-056 R0: maintainer reports PF-LAUNCHER-001 physical acceptance 9/9 PASS, including navigation, X isolation, FN, stock Quit/relaunch and stock game launch. Real shared SDK Home works under H.OS. Catalog, actual Play, save preservation, exact artifact readback and stable boot remain open. See [R0 acceptance](HC1600_EXPERIMENTS.md#rea-056--pf-launcher-001-r0-physical-acceptance-99-pass).

- REA-056 earlier milestone: the maintainer photo shows all four Home cards on physical HC1600.
  The photo verifies rendering only; the later R0 result above covers navigation and lifecycle
  for that reported session. See [first-render evidence](HC1600_EXPERIMENTS.md#rea-056--first-shared-sdk-launcher-render-on-physical-hc1600).

- REA-055: physical DIAG-006 photos confirm empty proc input/sysfs input inventories, absent /dev/input (ENOENT), zero evdev/joystick scan, and registered major 13 INPUT in /proc/devices. IPC attached. Standard Linux analog discovery negative on this runtime; proportional analog capability remains unknown. Preserve DIAG-004 digital checkpoint, continue launcher integration; see [runtime evidence](HC1600_EXPERIMENTS.md#rea-055--diag-006-physical-runtime-inventory-2026-12-08).

- REA-053: maintainer confirms left thumbstick mirrors D-pad, right mirrors ABXY (up X/down B/left Y/right A); down-right B+A. Native digital aliases cannot recover independent stick identity or proportional axes. See [confirmed mapping](HC1600_EXPERIMENTS.md#rea-053--integrated-thumbstick-digital-aliases-maintainer-confirmed). Analog capability discovery remains open.
- REA-052: DIAG-004 physical digital decoder 19/19 reported PASS (15 independent controls including FN and four simultaneous pairs). FC Libretro aliases no longer block native digital input on this unit. Analog axes, physical lifecycle and storage reliability remain open; see [experiment ledger](HC1600_EXPERIMENTS.md#rea-052--diag-004-physical-digital-decoder-acceptance).
- REA-050: DIAG-003 native IPC ATTACHED on real hardware; 15 distinct physical digital bit labels reported (ABXY, shoulders, D-pad, SELECT/START/FN). See [native mapping](HC1600_HARDWARE_LAB.md#rea-050--physical-native-input-milestone-2026-12-08). Word identity, simultaneous/release behavior, proportional analog axes and DIAG-003 lifecycle remain open. No general compatibility or storage stability claim.
- REA-044: local DIAG-002 passed reported host and MIPS/QEMU checks and rendered on real FC profile. Digital L2/R2 observed, X/Y/L1/R1 zero in photo; analog SEEN flags but stationary crosshairs reported. Proportional input, exact physical mapping and V4 lifecycle remain open. No storage stability claim.
- Maintainer reports content-mode PF-000 V2 9/10 hardware checks (stock Quit/relaunch and stock game PASS, app shutdown FAIL); local DIAG-001 V3 rendered on R36S-V3.0 HiChip with X->A and Y->B under FC. Not the merged Q25 no-content build; no full launcher/SDK physical acceptance.
- REA-042 A/B experiment blocked at recurring stock splash freeze on Bliksem even after rollback. Later boot and DIAG-001 FC launch recovered; read-only checks confirmed V3 hash and FC-only configuration. Stable boot remains unproven. Original XB-6 consistently boots. No new physical writes until stable replacement-media baseline and approval. UART, analog axes, save regression and USB remain open.
- Exact artifacts, positive/negative experiments and mandatory safety handoff: [hardware lab](HC1600_HARDWARE_LAB.md), [experiment ledger](HC1600_EXPERIMENTS.md). Local experimental source import still pending.

## Observed / reported evidence
- PF-INTEGRATION-001 is an experimental desktop gateway candidate; R36S physical runtime and
  gaming regression are still merge gates. See [integration handoff](ESP32_INTEGRATION.md).
- Q26 (DONE, PR #42 `0a675a8`) merged after review approved fix round 9. Host, sanitizer and
  pinned QEMU evidence is recorded below; the sidecar format stays `format_version: 1` and is
  frozen at the first release (a v2 needs a new contract). No UI consumes PFM1 yet.
- Q26 fix round 9 (REVIEW, `q26-metadata-index`) rejects four malformed sidecars. Public
  compiler tests killed 44/44 compound-condition mutants and 43/43 caller and field-kind mutants.
  Six conditions admit only constrained truth pairs. Host and sanitizer suites passed 417,465
  PFM1 checks each. Round-9 QEMU and physical validation remain open. [PFM1](contracts/PFM1.md)
- Q26 fix round 8 (REVIEW, `q26-metadata-index`) covers provider and catalog cycles, registry
  references and malformed sidecars. Public CLI tests killed 96/96 guard mutations across
  77 source locations. All 28 earlier and current review replays failed at runtime. Host
  and sanitizer gates passed 417,465 PFM1 checks each. Round-8 QEMU and physical validation
  remain open. [PFM1](contracts/PFM1.md)
- Q26 fix round 7 (REVIEW, `q26-metadata-index`) covers six builder-generated cycle shapes,
  region and language set validation, and exact catalog digest binding. Host and sanitizer
  gates passed 417,465 PFM1 checks each. The maintainer accepted the bounded host compiler's
  depth-test memory profile. Round-7 QEMU and physical validation remain open.
  [PFM1](contracts/PFM1.md)
- Q26 fix round 6 (REVIEW, `q26-metadata-index`) covers all 12 region-source/cardinality
  and eight parent-candidate/child-count combinations. All 17 mutants failed at runtime.
  Host and sanitizer suites passed 417,465 PFM1 checks each. The 65,535-record depth test
  still exceeds 256 MiB with the full JSON decoder. Round-6 QEMU and physical validation
  remain open. [PFM1](contracts/PFM1.md)
- Q26 fix round 5 (REVIEW, `q26-metadata-index`) covers all six region bits, combined masks,
  arcade-only parent resolution and the depth-65,534 boundary at the compiler entry point.
  All ten replayed mutants failed at runtime. Host and sanitizer gates passed 417,465 PFM1
  checks each. Round-5 QEMU and physical validation remain open. [PFM1](contracts/PFM1.md)
- Q26 fix round 4 (REVIEW, `q26-metadata-index`) preserves quoted host compiler arguments.
  Conflict tests check complete PFM1 records and sidecar provenance. All six replayed
  mutants failed at runtime. Both host compiler invocations passed 417,465 PFM1 checks.
  The round-4 QEMU run and physical validation remain open. [PFM1](contracts/PFM1.md)
- Q26 fix round 3 (REVIEW, `q26-metadata-index`) covers both MAME provenance tie orders and
  parent-only and language-only conflict flags. All three mutants failed runtime assertions.
  The depth test passed with the selected Clang on a PATH without `cc`. Pinned QEMU at
  `df197d7` passed 417,465 checks. Round-2 and round-3 reruns and physical validation remain
  open. [PFM1](contracts/PFM1.md)
- Q26 fix round 2 (REVIEW, `q26-metadata-index`) rejects impossible MAME short-name conflicts.
  The host C reader verified a Python-compiled chain of depth 299. All nine round-2 mutants
  failed runtime tests. The maintainer passed 417,465 checks in pinned QEMU at `df197d7`.
  The round-2 QEMU run and physical validation remain open. [PFM1](contracts/PFM1.md)
- Q26 fix round 1 (REVIEW, `q26-metadata-index`) freezes filename stems across Python versions
  and rejects contradictory filename/conflict evidence. Host and sanitizer suites passed 417,465
  PFM1 checks. All 39 mutants failed at runtime. The maintainer passed 417,339 checks in pinned
  QEMU at `3225810`. The expanded QEMU suite and hardware validation remain open.
  [PFM1](contracts/PFM1.md)
- Q26 (REVIEW, `q26-metadata-index`) compiles Q08b sidecars and binds the portable PFM1 reader
  to exact catalog bytes. Host and sanitizer suites passed 417,339 checks, including 4,000
  seeded mutations. All 23 mutants failed runtime tests. MIPS/QEMU, region/clone UI and
  physical validation remain open. [PFM1](contracts/PFM1.md)
- Q15b (DONE, PR #40 `79d8b04`) merged after review round 9 approved fix round 8. Host,
  sanitizer and pinned QEMU evidence is recorded below; device rendering and input remain open.
- Q15b fix round 8 (REVIEW, `q15b-apps-list`) checks all nine Details capability slots for
  four sparse masks. Host and sanitizers passed 15,840 Applications checks and 72 frame hashes.
  All 25 mutations failed at runtime. Pinned QEMU at `abba28d` passed 15,294 checks and
  72 hashes per the maintainer. [Run 48081095845, job 147529051387][q15b-r7-mips]
- Q15b fix round 7 (REVIEW, `q15b-apps-list`) covers all eight displayed registry fields
  on reload. Host tests passed 15,294 Applications checks and killed all 16 runtime mutants.
  The maintainer reported 10,956 Applications checks and 72 frame hashes in pinned QEMU at
  `02afc32`. [Run 48078148811, job 147518583111][q15b-r6-mips]
- Q15b fix round 6 (REVIEW, `q15b-apps-list`) covers six Details reload transitions and all
  five index states alone and in both catalog argument orders. Round-5 pinned QEMU passed
  10,669 Applications checks at `953864f`. [Run 48075609903, job 147510711588][q15b-r5-mips]
- Q15b (REVIEW, `q15b-apps-list`) passed 10,512 Applications checks under QEMU at `a1bd7f1`
  in pinned run 48065875660. Round 2 passed 10,545 on host and caught all four reviewer mutants
  covering catalog and index coexistence, directory identity, focus and read-error cleanup.
  At `1bf999a`, pinned CI ran `qemu-mipsel build/test-apps-list-mipsel` and passed 10,545
  checks. [Run 48068478948, job 147484674564][q15b-r2-mips]
  Round 3 covers both catalog/index argument orders and in-range focus after a list shrinks.
  At `8df409f`, pinned CI ran `qemu-mipsel build/test-apps-list-mipsel` and passed 10,554
  Applications checks. [Run 48070649737, job 147492305103][q15b-r3-mips]
  Round 4 host tests cover a new directory at the retained slot and Gaming with a missing index.
  At `dc3480e`, pinned QEMU passed 10,554 Applications checks. [Round-4 job][q15b-r4-mips]
  Round 5 checks each replacement row's directory and label and exercises both catalog argument
  orders with a selected or missing index. Host tests passed 10,669 Applications checks and all
  seven Applications SDL sessions. Physical validation and app execution remain open.
  [Registry and launcher](contracts/APP_REGISTRY.md)
- Q27 (DONE, PR #39 `40005db`) merged after review round 9 approved fix round 8 and the
  maintainer's SDK wording fix. Host, sanitizer and pinned QEMU evidence is recorded below;
  device execution remains open. [SDK](SDK.md)
- Q27 fix round 7 (REVIEW, `q27-sample-app`) tests immediate stdout write failure and both
  final-flush paths. All 25 mutants failed runtime assertions. The maintainer reported a
  pinned QEMU pass at `7f94d27`. Round-seven QEMU and physical execution remain open.
  [Queue evidence](EXECUTION_QUEUE.md#q27-fix-round-7-2026-12-08-q27-sample-app-review)
- Q27 fix round 6 (REVIEW, `q27-sample-app`) checks continued delivery of all nine actions
  and documents SIGPIPE on a closed stdout pipe. Host and sanitizer suites matched 16 sample
  and 63 launcher hashes. All 21 sampled stale replays failed at presentation. The pinned QEMU
  job passed at `64bef38`. Round-six QEMU and physical execution remain open.
  [Queue evidence](EXECUTION_QUEUE.md#q27-fix-round-6-2026-12-08-q27-sample-app-review)
- Q27 fix round 5 (REVIEW, `q27-sample-app`) distinguishes all 595 earlier-poll replays.
  Every compiled replay failed at presentation. Host and sanitizer suites matched 16 sample
  and 63 launcher hashes. The pinned QEMU run for this revision remains open.
  [Queue evidence](EXECUTION_QUEUE.md#q27-fix-round-5-2026-12-08-q27-sample-app-review)
- Q27 fix round 4 (REVIEW, `q27-sample-app`) reserves four distinct actions for polls 32–35.
  All three stale-action replays failed at presentation. The host suite matched 16 sample frames
  and 63 launcher hashes.
  [Queue evidence](EXECUTION_QUEUE.md#q27-fix-round-4-2026-12-08-q27-sample-app-review)
- Q27 fix round 3 (REVIEW, `q27-sample-app`) checks all 35 delivered actions at presentation.
  Three boundary mutants failed the new assertion. On PR merge `bd87256`, run 48068273447
  passed the pinned QEMU and SDL jobs. Physical execution and the wider D03 workflow remain open.
  [Queue evidence](EXECUTION_QUEUE.md#q27-fix-round-3-2026-12-08-q27-sample-app-review)
- Q27 fix round 2 (REVIEW, `q27-sample-app`) covers 35 actions, SDL expose and wait failure,
  and a failed final flush. At `acbb4da` [CI][q27-mips] verified all 13 toolchain lock entries,
  ran both static mipsel sample binaries under `qemu-mipsel` and matched the shared 16-frame
  fixture. Physical execution remains open.
- Q27 fix round 1 (REVIEW, `q27-sample-app`) moves both backends into the SDK loop.
  Host and sanitizer checks passed 16 sample frames, 12/12 lifecycle phase/events, 14 SDL key
  bindings and an 800×480 letterbox readback. All 18 behavioral mutants failed at runtime.
  The revised loop passed pinned QEMU at `acbb4da`. Device execution remains open. [SDK](SDK.md)
- Q27 (REVIEW, `q27-sample-app`) shares one v0 scoreboard between the SDL and headless runners.
  Host and sanitizer runs matched 16 hashes at both SDL sizes and covered 12/12 lifecycle pairs.
  At `89e9198` the maintainer and CI run 48062769476 passed the pinned QEMU sample gate.
  A02 is desktop + QEMU verified at that head. Device execution remains open.
  [SDK](SDK.md)
- Q15c (DONE, PR #41 `ea4ec9e`) merged after review round 8 approved fix round 7 (both
  generations damaged during `ready`/`committed` recovery). Physical durability and the
  FAT/exFAT device strategy remain open. [Recovery evidence](Q15C_RECOVERY_TESTS.md)
- Q15c fix round 6 (REVIEW, `q15c-package-manager`) preserves the ready journal when a
  displaced generation or retained backup fails recovery validation. macOS passed all 431
  package and deploy fsync fault rows, 80 package tests and 49 deploy tests. Two Linux tests
  skipped locally. Strict Ubuntu ext4 and pinned MIPS/QEMU passed at `eaf9291`. Round-six CI
  and physical durability remain open. [Recovery evidence](Q15C_RECOVERY_TESTS.md)
- Q15c fix round 5 (REVIEW, `q15c-package-manager`) isolates the CI ext4 fixture and verifies
  failure and retry for all staged-file and discard paths. macOS installed one-record and empty
  payload fixtures and passed 65 package tests with two Linux skips. At `dfa4c6c`, both Ubuntu
  jobs exercised real immutable and append-only saves with zero skips and pinned MIPS/QEMU passed.
  Round-five CI and physical durability remain open. [Packages](contracts/PACKAGES.md)
- Q15c fix round 4 (REVIEW, `q15c-package-manager`) verified `IO_ERROR` at all ten package
  sync calls on macOS, including install retry and recovery with a retired backup. All 42
  deploy tests passed. Ubuntu CI now requires real immutable and append-only save checks on
  disposable ext4. That run, round-four MIPS/QEMU and physical durability remain open.
  [Packages](contracts/PACKAGES.md)
- Q15c fix round 3 (REVIEW, `q15c-package-manager`) syncs the target before an install retry
  journals and syncs a retired backup before recovery reclaims it. macOS passed 60 package
  tests, including the legacy root repair, and all 42 deploy tests. Two native Linux tests
  skipped on macOS. Round-three Linux, pinned MIPS/QEMU and physical durability remain open.
  [Packages](contracts/PACKAGES.md)
- Q15c fix round 2 (REVIEW, `q15c-package-manager`) preserves a pending purge on rollback
  refusal and checks immutable data before detachment. macOS passed 57 package tests, including
  first-install mkdir interruptions and both directory-sync ordering regressions. At `bf76ae9`,
  CI run 48070815624 passed [Ubuntu job 147492887774][q15c-r2-host] and
  [pinned MIPS/QEMU job 147492888184][q15c-r2-mips]. Real Linux immutable and append-only
  checks and physical durability remain open. [Packages](contracts/PACKAGES.md)
- Q15c fix round 1 (REVIEW, `q15c-package-manager`) repairs aborted package stages and permits
  software rollback after partial data reclamation. The macOS host suite passed 48 package
  tests across 84 transaction seams, six recovery seams and 9/9 recovery state pairs.
  At `a8247d4`, CI passed update/rollback exchange on Ubuntu (`renameat2`) and macOS
  (`renamex_np`), and the pinned MIPS SDK job. FAT/exFAT, device storage strategy,
  physical durability and Q10/Q21 update coordination remain open. [CI run][q15c-ci]
  [Packages](contracts/PACKAGES.md)
- Q15c (REVIEW, `q15c-package-manager`) adds host package install, update, removal and rollback
  on marked directories. All 38 package tests passed, including 68 interruption points and 9/9
  recovery state pairs. All 22 mutants failed runtime assertions. Linux exchange, pinned QEMU,
  physical validation and A05/W07 remain open. [Packages](contracts/PACKAGES.md)
- Q24 (DONE host, PR #36 merge `4fdd710`) runs explicitly mapped host emulators from Details;
  only a clean exit updates history. Merge head `ea4fc04` passed host, sanitizer, desktop,
  GCC 15 and pinned-image `test-sdk-mipsel` gates plus all 16 CI rows. Wave 1 is complete.
  Q14 physical launch, stock arguments and G08 saves remain open. [Play](contracts/PLAY.md)
- Q24 fix round 4 (REVIEW, `q24-play-details`) rejects non-regular emulator maps promptly and
  handles launcher-window close during Play and in the main loop. Host and sanitizer suites
  passed 1,090 Play checks and 18 SDL sessions each. All ten mutants failed runtime checks.
  Pinned MIPS/QEMU and physical handoff remain open. [Play](contracts/PLAY.md)
- Q24 fix round 3 (REVIEW, `q24-play-details`) drains SDL payloads behind Quit. A missed Escape
  timed out in 1.94 s in the scratch mutant run. Host and sanitizer suites passed 1,075 Play
  checks and 13 SDL sessions each. All five behavioral mutants failed runtime assertions.
  Pinned MIPS/QEMU and physical handoff remain open. [Play](contracts/PLAY.md)
- Q24 fix round 2 (REVIEW, `q24-play-details`) frees owned SDL input and preserves history
  when Quit arrives after EXITED. Clock read failure times out the active Play request.
  Host and sanitizer suites passed 1,068 Play checks and 13 SDL sessions each. All 12 mutants
  failed runtime checks. Pinned QEMU and physical handoff remain open. [Play](contracts/PLAY.md)
- Q24 fix round 1 (REVIEW, `q24-play-details`) discards input during host Play and cancels on
  Quit or Escape. Host and sanitizer suites passed 1,063 Play checks and eight SDL runs each.
  Twelve PFEM file statuses agree with Python. All eight review mutants failed runtime assertions.
  The pinned MIPS/QEMU gate and physical handoff remain open. [Play](contracts/PLAY.md)
- Q24 (REVIEW, `q24-play-details`) runs explicitly mapped host emulators from Details.
  Only a clean exit updates history for the captured Q07 ID. Host and sanitizer suites passed
  262 process cases each. Five SDL dummy-driver runs covered persistence, invalid PFEM and the
  six-hour deadline. MIPS/QEMU, physical handoff and saves remain open. [Play](contracts/PLAY.md)

- Wave 1 (2026-12-08) merged Q20, Q21, Q22, Q23, Q15a and Q25 into `main` (`e988a8d`) with
  host and sanitizer gates, pinned-image `test-sdk-mipsel` and all 16 required CI rows green.
  Q21 is host-tested only (its process suite skips under QEMU). Q24 Play is READY. No physical
  validation in this wave; PF-000 gate 1 and gates 3–5 remain open.
- Q25 round 4 (`q25-pf000-core`, REVIEW). At `efc489a` the maintainer reported the pinned pass
  `q25 r4 check=0 san=0 desk=0 gcc15=0 mips=0 long=0 status=0 head=efc489a`.
  Round-4 host and sanitizer tests passed all eight callback subsets (236 frames and polls).
  Both locale runs passed 23 ELF tests. The pinned rerun for the round-4 changes remains open.
  Gate 1 stock file-list/export inspection remains open. Physical gates 3–5 await approval.
- Q25 (REVIEW, `q25-pf000-core`) checks single-line ELF names, raw dynamic string bytes,
  flags2 and mixed frame callback registration across init and load. Host and sanitizer runs
  passed 230 frames and polls with 20 frozen vectors. The maintainer reported
  `check=0 san=0 desktop=0 gcc15=0 mips=0` at `82d2215` and `9125dbc`, including
  `make test-sdk-mipsel` in the pinned `pocketforge-mips:dev` image. Gate 1 stock file-list/export
  inspection and physical gates 3–5 remain open. See [PF-000](NATIVE.md).
- Host firmware inspection and manifest verification exercised on local stock data; original SD image preserved privately.
- Target profile: HiChip HC1600 family, MIPS32r2 LE, stock kernel reported 4.4.186; board string hc1600a@dbE3100v20. See boards/hichip-hc1600/profile.json. XB-6 is card label, not confirmed PCB.
- Static firmware ELF hard-float o32; C hello-world ran in QEMU. Physical ABI, RAM, framebuffer format/stride, input and USB roles unverified.
- macOS SDL2 renderer, launcher, PFC1 game list and platform browser visually verified by maintainer screenshots. Latest pixel icons/right alignment committed, not visually confirmed.
- Q08a search/filter (DONE, PR #21; review round 1 fixed and maintainer-verified): portable Games tools row, D-pad virtual-keyboard Search screen, `PF_LAUNCHER_QUERY_MAX` = 32 ASCII characters, language visibility filter and caller-owned match-index buffer. Review round 1 restores be26ea1 Mode/Platforms normalization fallbacks, including the stale empty-platform Games+UP regression from 7d4c7a9; documents/test-freezes the nested-Search back-stack exception, shares the SPACE insert predicate between editing/footer, and exposes filter navigation on later pages. Coverage includes 782 query/filter cases, all keyboard movement/actions, stale-state screen/hash differentials, and stratified valid/invalid/per-screen fuzz plus 2,000 random iterations. Host, ASan/UBSan, mipsel QEMU, desktop and 107 Python tests passed; the 23 frames preserve eight existing Home/Platforms/Mode hashes. Reviewer and round-1 fix mutations: 18/18 killed (maintainer-verified). Host/simulator/QEMU evidence only; no physical validation. Region/clone filtering (now unblocked by Q08b metadata), diacritic folding and physical typing remain open; G04 is not complete.
- Q08c (DONE, PR #23; two independent Codex review rounds): platforms-wide search and mixed results
  with platform subtitles; result-to-platform focus; Y search; L1/R1 paging/indicator.
  Caller-owned catalog-sized storage; absent/undersized buffers disable search safely.
  Home/Mode hashes remain unchanged. Synthetic frames cover changed/new states.
  Host verification is in the queue entry; no HC1600 mapping or physical validation.
- Q08d (DONE, PR #24 merged `ca234b4`): Platforms total ROM count and tools-row
  summaries right-aligned to the row-count edge (x=604); Home/Mode hashes unchanged.
- Local scanner reported 10,437 candidate paths across 14 systems. Not unique verified games. Catalog stays private.
- PFC1 frozen (Q01, PR #7) and fully validated at open (Q02, PR #8, merged): explicit system ID table in Python/C, golden + 60-case shared malformed corpus, `make test-catalog`, `pf catalog-info`. Host-tested on macOS (clang 17, Python 3.11) and QEMU-tested (mipsel cross-build); not physically validated.
- Q06 app-manifest v1 draft and stdlib host validator: synthetic valid/malformed fixtures, stable validation codes, `pf manifest-check` (PR #15); host-tested only, no registry/runtime or device parser.
- Q15a (REVIEW, `q15a-app-registry`) adds host discovery, PFA1 compilation and a portable
  validating reader. Python parity loads an unsanitized shared library. Both readers agree on
  4,000 seeded mutations. The separate C sanitizer run passed 12,082 registry assertions.
- Q15a review round 1 (REVIEW, `q15a-app-registry`) checks each output path hop and maps
  pinned-write failures to Q07 statuses. Host gates passed with 197 Python tests, 16 killed
  mutants and 46 launcher hashes. At `2651f15` the maintainer reported a pinned-image
  `make test-sdk-mipsel` QEMU pass and gate exits `check=0 san=0 desktop=0 gcc15=0 mips=0`.
- Q15a review round 2 (REVIEW, `q15a-app-registry`) fixes typed-buffer short writes and
  protects hard-linked outputs when input metadata is inaccessible. Tests cover FIFO refusal
  and mode 0600 under umask 022. Physical validation, launcher integration and packages remain open.
- Q15a review round 3 (REVIEW, `q15a-app-registry`) rejects strided buffers before staging
  and publishes mode 0600 under umask 0777. Three hard-link regressions killed all three review
  mutants. Host checks passed with 208 Python tests. The maintainer reported a pinned-image pass
  at `02d061c`. Round-3 QEMU and physical validation remain open.
- Q16 (DONE, PR #19 merged as `3ab666e`) adds a host-only mock transport/trust policy contract and portable C11 coordinator (`docs/contracts/TRANSPORT.md`, `pf_transport`): default-deny app+capability authorization, opaque credential handles, offline result, injected clock/adapter, deterministic disconnect retry, terminal trust/auth failures, explicit expiring pairing, remote disabled-by-default policy, and bounded redaction. Review rounds 1–3 enforce deadline after every pre-submit callback, make authorization denial win over an immediately following expired-clock sample, preserve coordinator bytes for rejected submissions, validate every header, base backoff after disconnect callback return, and propagate all close failures. `make check`, ASan/UBSan, mipsel QEMU, and the 107-test Python suite pass; 29 transport scenarios report 2,588 assertions and 8/8 state/event pairs; all 62 reviewer/fix-regression mutants are killed; round 3 was verified by the maintainer replaying the reviewer's probes and mutations. All 13 launcher frame hashes remain unchanged. No TLS/network manager, credential root/storage encryption, hardware transport, UI, or physical validation is implemented; W08/C04 remain open.
- Real private catalog (10,437 records) re-read on the maintainer's Mac (Q03): strict Python validator and C validating reader accept it, recompile is byte-identical, launcher counts match for all 14 systems, open 7–9 ms on host. Host evidence only; catalog stays private.
- Launcher platform browser covered by deterministic C tests and 13 frozen frame hashes (Q03, PR #11 merged), QEMU-tested, and driven end-to-end through the real SDL app with cua-driver on macOS. Not physically validated.
- Shared UI SDK extracted from the launcher (Q05, PR #13 merged): theme tokens, text, input actions, header/footer/list widgets; launcher pixels unchanged (13 frame hashes, 3,494-state old/new comparison). Host- and QEMU-tested.
- Toolchain pinned and byte-repeatable across arm64/amd64 (Q11, PR #12 merged).
- Q07 (PR #14) adds a normative storage-root/identity/atomic-write contract and C/Python primitives with root-qualified game IDs, one errno policy, and a C↔Python parity test; storage C tests passed on host, under ASan/UBSan, and in QEMU (245 assertions). Device mount mapping and physical durability remain unverified.
- Q09a (DONE, PR #25 merged `18945be`) adds Q07-ID favorites and successful-play history
  under caller-selected `data/gaming/`; two CRC-checked generations, bounded state, C/Python
  implementations and synthetic host tests. Q09b (DONE, PR #26 merged `8f7c1d9`) adds the
  portable Details screen and opt-in desktop favorites wiring after six review rounds;
  host-tested (ASan/UBSan) and QEMU-tested, 46 launcher frame hashes; see the queue log for
  exact gates. Not physically validated. The larger G05/G06 acceptance remains open:
  device metadata reader, emulator adapter/Play and physical validation remain open.
- Q22 (REVIEW, `q22-favorites-lists`) adds opt-in Favorites and newest-first Recent, exact-ID
  Details return, and confirmed removal of missing favorites. Host and sanitizer suites passed
  with 62 frozen frames and 27/27 saved-list state/event pairs. QEMU and physical gates remain open.
- Q22 review fixes preserve platform and saved-game focus across store and scratch replacement.
  The confirmation footer now shows B CANCEL. Host, sanitizers and 163 Python tests passed,
  with 62 frozen frames and 6/6 scratch mutants killed. MIPS/QEMU and physical gates remain open.
- Q22 review round 2 retains Atari across a temporary catalog detach and store change.
  Early and mid-navigation snapshot attachment now render identical Atari Games frames.
  Host and sanitizer suites passed with 63 frozen frames. Tests caught both prior surviving
  behavioral mutants. MIPS/QEMU for this revision and physical validation remain open.
- Q23 (REVIEW, `q23-gaming-revision`) detects gaming-state API edits in Details even when an
  outside caller restores the same favorites between frames. The in-memory revision preserves
  PFGS 1. Host and sanitizer suites passed, including 7,025 store assertions and 46 launcher
  hashes. All 24 mutants were killed.
- Q23 review round 1 (`q23-gaming-revision`, REVIEW) gives each Python store independent
  mutable data and documents unsupported-ID precedence. Host and sanitizer gates passed with
  7,037 C store assertions and 46 frozen launcher hashes. The Python store suite passed 34
  tests. All seven additional review mutants failed runtime assertions.
- Q23 review round 2 (`q23-gaming-revision`, REVIEW) preserves input history fields across
  subclass constructors and tests fresh revisions on copies, tied-slot loads and repeat plays.
  All four additional mutants failed both suites. Host check, sanitizers, desktop and GCC 15
  passed with 7,042 C store assertions, 35 Python store tests and 46 frozen launcher hashes.
  At `d6a97e1` the maintainer's pinned-image MIPS/QEMU gate and CI's merge replay passed,
  including the portable link without libatomic. At `ec62087` the maintainer reported check=0,
  san=0, desktop=0, gcc15=0 and mips=0 (pinned-image `make test-sdk-mipsel`). CI's merge replay
  passed the portable link and QEMU SDK tests. [MIPS CI job][q23-r2-mips]
  Physical validation and G05/W03 remain open.
- Q23 review round 3 (`q23-gaming-revision`, REVIEW) checks history isolation on both Python
  copy paths and the C/Python revision advance when a repeat play promotes an older game.
  All three reviewer mutants failed runtime assertions. Host and sanitizer checks passed
  with 7,042 C store assertions and 46 launcher hashes. All 35 Python store tests passed.
- Q20 (REVIEW, `q20-emulator-map`) adds the PFEM v1 map, pure C/Python argv and cwd builders,
  and `pf emulator-check`. Review round 1 passed 402 C checks on host and under ASan/UBSan,
  11 emulator Python tests and the host frame gate. Tests killed all 13 review mutants and one
  extra storage cleanup mutant. At `75e2629`, the maintainer passed `make test-sdk-mipsel` in the
  pinned image and reported `check=0 san=0 desktop=0 gcc15=0 mips=0`.
  Round 2 adds two shared CORRUPT vectors and checks every output field after early failure.
  Host and ASan/UBSan passed 677 emulator C checks. All four round-2 mutants were killed.
  At `bb606d4`, the maintainer passed `make test-sdk-mipsel` under QEMU in the pinned image
  and reported `check=0 san=0 desktop=0 gcc15=0 mips=0`.
  Round 3 covers invalid UTF-8 in a duplicate row and output cleanup after UNSUPPORTED and INVALID.
  All four round-3 mutants failed. Host and ASan/UBSan passed 957 emulator C checks each.
  The local round-3 Docker invocation exited 126 before QEMU started.
  Stock launch arguments, physical handoff and return remain unverified.
- Q21 (REVIEW, `q21-process-adapter`) adds a host POSIX adapter with explicit argv, cwd and
  environment, descriptor and signal isolation, verified exec, and bounded group cancellation.
  Round three frees stdin before descriptor enumeration and decodes Linux records through bytes.
  macOS check and ASan/UBSan passed 102 process scenarios each. Three remaining mutants failed
  assertions and one equivalent flag was removed. At `84a874c`, both hosts passed 98 per suite.
  CI cross-built the adapter and skipped the QEMU process suite on nested-exec ENOEXEC.
  Ubuntu and pinned MIPS gates for round three and physical handoff remain open.
- Q21 review round four (REVIEW, `q21-process-adapter`) uses the Darwin phase's host deadline
  to confirm an exiting group after EPERM. All 59 observed denials in 500 baseline fast cancels
  came from SIGKILL. Host and sanitizer checks passed 106 process scenarios. Four mutants failed
  assertions. Ubuntu, pinned MIPS/QEMU and physical handoff remain open for this revision.
- Q10 runtime coordinator (PR #17 merged `f7d799c`): portable C11 fake-adapter lifecycle with injected clock, single foreground ownership, masked display/input/audio leases, deterministic cleanup and launcher-restored result semantics. Fixes from two independent review rounds are covered by 19 scenarios / 9,022 assertions / 300 seeded sequences (re-entry rejected from every callback and the clock; every callback return domain table-tested); random exploration observed 608 continuing polls and 300 relaunches, and lifecycle matrix coverage is 11/11 reachable state/event pairs. LLVM runtime.c coverage: 100% lines, 97.17% branches. `make check`, ASan/UBSan, and mipsel QEMU gates pass; 13 launcher frame hashes unchanged. No real process adapter or physical restoration is implemented or validated; W04/A04 remain open.
- Q08b (DONE, PR #20; review rounds 1–2 fixed, formatting-only follow-up, symlinked-TMPDIR test fix): offline provider contract and host sidecar include full provenance registry references, ROM-path filename evidence, exact arcade/file-key matching, filesystem-identity output guards and dirfd-bound atomic replacement, surrogate-safe CLI JSON, empty path rejection, and retained provider checksums. `make check`, 135-test discovery and hash-seed determinism pass; 48/48 review/original mutants killed. Parent-retarget race test changed from RED (catalog overwritten on 736007d) to GREEN (JSON `OUTPUT_INVALID`, catalog byte-identical). G03 remains open; no device representation, licensed-DAT converters, G04 device filters, or physical validation.
- Q13 host-only deploy transaction (PR #16 merged `15ad760`): `docs/contracts/DEPLOY.md`, stdlib `src/pocketforge/deploy.py`, explicit marked host-directory target and target ID, manifest SHA-256/size validation, dry-run, immutable generations, retained backup, journaled activation and rollback/recovery. `make check` passed including 41 deploy tests (after five independent review rounds: state-tree symlink escape, strict JSON and complete record schemas, payload namespace, case/Unicode-aliased names (canonical caseless matching), record sizes within read limits, overlap and protected mount roots compared by file-system identity (case/NFC aliases), exact verify that fails on unlistable directories, and recovery that never reports success without a verified generation; `plan_id` binds apply to the reviewed plan). Every apply and rollback seam interruption recovers to whole-old or whole-new state; unrelated synthetic saves remain byte-identical. Mutation checks: 21/22 (round 1, one equivalent), 22/22 (round 2), 16/16 (round 3), 7/7 (round 4) and 5/5 (round 5) reintroduced defects caught. Host software evidence only; no physical SD/NOR writes or hardware validation, and HC1600 mount mapping remains unconfirmed.
- Stock/TreeFrogUI staging prepared; physical boot, emulator launch/return and saves not verified. HCLinux is experimental; no NOR writes.

[q15b-r2-mips]: https://github.com/albidev/pocketforge/actions/runs/48068478948/job/147484674564
[q15b-r3-mips]: https://github.com/albidev/pocketforge/actions/runs/48070649737/job/147492305103
[q15b-r4-mips]: https://github.com/albidev/pocketforge/actions/runs/48072748607/job/147499634420
[q15b-r5-mips]: https://github.com/albidev/pocketforge/actions/runs/48075609903/job/147510711588
[q15b-r6-mips]: https://github.com/albidev/pocketforge/actions/runs/48078148811/job/147518583111
[q15b-r7-mips]: https://github.com/albidev/pocketforge/actions/runs/48081095845/job/147529051387
[q15c-ci]: https://github.com/albidev/pocketforge/actions/runs/48067329540
[q15c-r2-host]: https://github.com/albidev/pocketforge/actions/runs/48070815624/job/147492887774
[q15c-r2-mips]: https://github.com/albidev/pocketforge/actions/runs/48070815624/job/147492888184
[q23-r2-mips]: https://github.com/albidev/pocketforge/actions/runs/48018257642/job/147312573404
[q27-mips]: https://github.com/albidev/pocketforge/actions/runs/48065347856/job/147473845595

## Code map
| Path | Responsibility |
|---|---|
| src/pocketforge/cli.py | Host CLI entrypoint |
| src/pocketforge/intelligence.py | Firmware inspection/fingerprint/doctor |
| src/pocketforge/gaming.py | ROM discovery and filename metadata |
| src/pocketforge/catalog.py | PFC1 compiler |
| sdk/include/, sdk/src/ | C graphics, shared UI SDK (pf_theme, pf_text, pf_input, pf_widgets; docs/GRAPHICS.md), launcher, catalog, storage, fake runtime coordinator (`pf_runtime`; docs/contracts/RUNTIME.md), and mock transport/trust policy (`pf_transport`; docs/contracts/TRANSPORT.md) |
| src/pocketforge/manifest.py | Q06 app-manifest JSON host validator |
| src/pocketforge/metadata.py | Q08b offline metadata provider validator and sidecar builder |
| src/pocketforge/deploy.py | Q13 host-only staging/deploy transaction; see docs/contracts/DEPLOY.md |
| apps/graphics-demo/desktop.c | SDL2 adapter |
| apps/hello-world/ | MIPS probes |
| toolchain/Dockerfile, Makefile | Pinned cross image (`versions.lock`, `verify.sh`, `repro.sh`); build targets (`make check`, `test-sanitize`, `test-sdk-mipsel`, `toolchain-verify`, `toolchain-repro`) |
| .github/workflows/ci.yml, docs/CI.md | CI jobs and required checks |
| tests/ | Python and C tests (including `tests/runtime_test.c`); tests/fixtures/catalog holds synthetic PFC1 fixtures, tests/fixtures/launcher frame hashes |
| tests/tools/launcher_snap.c, tests/e2e/launcher_cua.py | Launcher state renderer (PPM, e2e oracle) and cua-driver desktop e2e (local, macOS) |
| docs/contracts/PFC1.md | Normative catalog wire contract and validation status |
| docs/contracts/STORAGE.md, sdk/include/pf_storage.h, sdk/src/storage_id.c, sdk/src/storage.c, src/pocketforge/storage.py | Q07 storage contract: pure C11 ID derivation (`storage_id.c`), POSIX file primitives (`storage.c`), host mirror |
| boards/ | Board evidence and profiles |

## Known gaps
PFC1 C reader tolerates title-order and duplicate-path violations by design (documented in PFC1.md;
host validator rejects them). Launcher relies on contiguous groups, now guaranteed by open-time
validation. G01 host gate passed on the real catalog (Q03); device read not done. UI font covers
ASCII letters, digits and common punctuation; other characters render as a visible box (no Unicode
font). Long list titles are truncated with `...` (no marquee); Details (Q09b) shows the full scale-3
title only when it fits, otherwise the same ellipsis. Desktop e2e runs only on macOS with
cua-driver, not in CI. Device lifecycle, emulator integration, HAL and connected services are open.
Q10's fake coordinator is portable-state-machine evidence only and does not restore physical
input/display/audio. CI gates (docs/CI.md) are required in branch protection on `main`: Python
3.11/3.13, C/sanitizers, desktop and qemu-mipsel, all on Ubuntu. macOS (clang) runs only on `main`
pushes and nightly, so a macOS-only regression surfaces after merge. Toolchain pinned by image
digest and Debian snapshot with a verified lock and byte-repeatable cross builds (Q11,
docs/TOOLCHAIN.md); QEMU emulates a 74Kf, while device FPU presence (74Kc) is unverified. No
physical deployment approval implied.
Package store placement is a hypothesis until device logs exist: packages and rollback need a
filesystem with atomic rename (ext4); FAT/exFAT is treated as an import inbox only (Q15c).

## Next
See EXECUTION_QUEUE.md. Host tasks can proceed without device. Update this document with evidence after each completed slice; do not erase unresolved risks.

## Latest firmware discovery (2026-12-06)
See [HC1600 firmware findings](HC1600_FIRMWARE_FINDINGS.md) for static evidence, ABI, USB, memory profiles, manifest/container format, SPI NOR layout and Libretro candidate. PF-000 is a proposed alternative native smoke test; no physical execution or keyboard validation yet. Existing TreeFrogUI route remains open.
