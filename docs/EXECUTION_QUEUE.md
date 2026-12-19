# Execution queue

## ESP32 RC1 follow-up — 2026-12-10

- PF-CONNECTED-001 R2.0: physical USB inventory/candidate and hotplug PASS; stock ABI and CI PASS. CDC binding UNKNOWN, ACM path NOT FOUND. R2.1a physical diagnostic checkpoint PASS (#67, 16aa8d9); CDC interface present, registered driver/module not found, binding unknown, no ACM path. R2.1b physical USBFS metadata 6/6 PASS (#68, 97e4e20), local ABI PASS; deploy readback/rollback log pending. R2.1c1 ABI rejection resolved by #70 (a5903d5); applicable CI 6/6, stock audit and physical cached node validation 4/4 PASS. Deployment transcript pending. R2.1c2 (#71, 6d806ac) CI, ABI and physical live descriptor 5/5 PASS; deploy readback/catalog/rollback PASS. R2.1c3 (#72) CI 15/15, direct Mac ACK/busy 5/5 and physical blink confirmed; Wi-Fi/Tailnet status preserved. R2.1c4 (#73, fb048e7): CI 15/15, stock ABI 43 imports/25 exports, fixed local LED physical acceptance 10/10 PASS. Deployment readback/rollback transcript pending. Next gate: repeatability FAILED (alternating LED REQUEST UNKNOWN/PASS reported); R2.1c5a (#75) CI/stock ABI PASS; physical sequence existing data/PASS/zero bytes repeated twice. R2.1c5b (#76) CI/ABI PASS, warm improvement, reconnect still requires two failed attempts before blink. R2.1c5c (#77) CI/ABI PASS, preparation hint and four consecutive blinks observed; exact first two outcomes not fully recorded. R2.1c6 IN PROGRESS (physical acceptance only): initial reconnect 3/3, checklist 15/15 and 15 successful LED sequences reported. Continue larger reconnect, warm repeatability and soak targets on unchanged lab; no new deployment. In-flight disconnect and full gaming/lifecycle/save regression pending. No generic command/network transport; no new physical deploy before verified candidate/media/rollback and explicit approval. PF-POWER-001 #79: display standby not observed while PocketForge was open; console subsequently powered off, cause/duration unknown, soak not verified. PF-AUDIO-001 #66: stock-game hiss at zero volume, non-blocking investigation; audio unchanged. [Scope and gates](PF_CONNECTED_001.md).

- PF-ESP-HW-001: partial physical milestone recorded ([evidence](ESP32_RC1_PHYSICAL_2026-12-10.md)); steady-state Wi-Fi status 90/90 PASS over 178.5 s; startup recovery observed. Access-point-loss reconnect DEFERRED (home AP cannot be interrupted); Interactive Tailnet login, device-reported online status and one power-cycle recovery PASS (14.2 s from monitor start). Tailnet isolation/authorization and R36S integration pending.
- PF-ESP-CLI-001: DONE for Development host CLI — PR #61 merged `0018f0f`, CI 14/14 PASS, consolidated physical provisioning/power-cycle regression PASS. No firmware/protected deployment changes.
- R2.2a (#80): scoped physical status acceptance 12/12 PASS (photo and maintainer regression checklist); CI/stock ABI PASS. Preserve read-only baseline; independent Mac comparison, deployment transcript, standby and gaming/soak gates pending. [Evidence](PF_CONNECTED_R22A.md#physical-acceptance--2026-12-11).
- R2.2b (#82) CI/stock audit PASS, physical detail screen 7/7 fields observed, regression checklist pending. R2.2c1 (#83) DONE for pure policy; CI 6/6. R2.2c2 (#84) DONE for synthetic worker and lifecycle tests; CI 6/6. R2.2c3a (#85) DONE for isolated stock-loader QEMU diagnostic, CI 6/6 and maintainer 32/32 runtime cycles PASS. R2.2c3b (#87) DONE for test-only shared-object lifecycle diagnostic; CI 6/6 and maintainer stock-linked QEMU 16/16 PASS. R2.2c3c (#89) DONE for optional freshness UI, CI 15/15 PASS. R2.2c4a (#90) scoped synthetic frontend diagnostic physical checklist 8/8 PASS, CI 6/6 and stock audit PASS. R2.2b restore reported complete; full transcript and normal launcher regression pending. R2.2c4b (#92) DONE for integrated synthetic controller, CI 6/6. R2.2c4c (#93, 95a439d) DONE for scoped manual timing diagnostic: CI 6/6, stock ABI 44 imports/25 exports, maintainer physical checklist 9/9, observed 50 ms/CLOSE OK, restore hash/readback/catalog PASS. Detailed timing extrema and hard teardown bound pending. R2.2c5a (#94, 9e2154b) DONE for isolated typed local status callback, CI 6/6 PASS, no runtime linkage. R2.2c5b (#95, bbc430a) DONE for callback/worker/policy/controller composition with stub USB functions, CI 6/6 PASS. R2.2c5c (#96, 76b2689) DONE for isolated stock-linked composition executable, CI 6/6 and maintainer stock loader test PASS (3 hashes, 17 versioned imports, ten pthread imports). R2.2c5d (#97, 4addff6) DONE for separate manual async status frontend: CI 6/6, stock ABI 43 imports/25 exports, maintainer physical checks 7/7 including ten reads, cancellation and hotplug, rollback/readback/catalog PASS. R2.2c6a (#98, f60fcdf) DONE for manual asynchronous launcher candidate, CI 15/15, stock ABI 52 imports/25 exports and maintainer physical checks PASS; R2.2b rollback/readback/catalog PASS. R2.2c7 (#99, 4ad88b6) DONE for gated automatic controller integration, CI 6/6 PASS. PF-POWER-001 (#100, 916b1b9) merged for read-only observer only, CI 6/6 and stock ABI 7 imports/25 exports PASS; IPC attachment observed, sleep/wake inconclusive, R2.2b baseline and catalog verified. R2.2c8 (#101, ffd8c36) DONE for bounded session integration, combined CI 15/15 PASS. R2.2b short POWER blanks screen and wake returns to PocketForge; callback continuity unknown. PF-POWER-001 combined lab (#102, a69a461) DONE for scoped observation: CI/stock ABI PASS; photo sleep/wake YES, frame gap 5817 ms, thread gap 101 ms, 58 ticks; rollback reported. R2.2c9 (#103, fa16918) DONE for scoped sleep veto integration, CI 6/6 PASS. R2.2c10 (#104, b24c246) DONE for locked lifecycle inputs, CI 6/6 PASS and maintainer-reported stock runtime/build GREEN (transcript/hash not supplied). R2.2c11 (#106, 080778f) DONE for scoped supervisor/client contract and synthetic process lease, CI 6/6 PASS. R2.2c12 (#107, a1e94ee) DONE for scoped standalone synthetic supervisor fixture; CI 6/6 PASS. R2.2c13 (#108, 6d639be) DONE for scoped nonblocking private fixture client, CI 6/6 PASS. R2.2c14 (#109, f62746a) DONE for test-only launcher composition, CI 6/6 PASS. R2.2c15 (#110, 502c4a8) DONE for synthetic stock-loader supervisor/client preflight: CI 6/6, three pinned hashes, 21/21 and 16/16 imports, both QEMU runtime tests PASS. R2.2c16 (#112, 8435f3f) DONE for scoped supervised walk test: CI 6/6 PASS, maintainer reports physical live RSSI change/no normal refresh flicker and RESTORE COMPLETE; intermittent READ FAILED around 60s tracked in #113. R2.2c17 (#114, 6ce46a2) DONE for five-minute supervised lab polling: CI 15/15, maintainer physical 6/6 and RESTORE COMPLETE; #113 closed. R2.2c18 (#115, 5d6a520) DONE for scoped opt-in continuous lab polling: revised HEAD be6416d CI 15/15 PASS, maintainer physical 7/7 PASS (>15 min, RSSI updates, Y stop). Maintainer elected to retain candidate on experimental SD; final restore not performed. Revised stock ABI transcript/artifact hash not supplied; indefinite reliability and production teardown remain unverified. PF-STANDALONE #111: S02-R1/R2 and S03-S05 software gates PASS; final S05 HEAD f6530d7 CI #1013 and Native Launcher #147 PASS. Separate static MIPS candidate manifest verified by CI; no physical provider or supported native execution route. PF-BOOT B09-M DONE for scoped stock replacement-media baseline (2026-12-13): maintainer reports SanDisk 32 GB, factory source checksum and image-sized readback PASS; physical checklist 8/8 PASS (five cold boots, menu, stock game launch/return). Exact digest/full write transcript not supplied. B09 (2026-12-17): PCB R36S-V3.0 (2026.07.20) recorded in [lab](HC1600_HARDWARE_LAB.md#hardware-identity-and-platform). [Stock boot snapshot](../experiments/pf-standalone-001/boot/b09/README.md) host fixtures PASS. Maintainer reports B09 offline stock ABI and CI digest match PASS at 8898873 (2026-12-17). SanDisk factory file comparison and synthetic NES PASS reported at 799e1de. Historical R1 FC output mismatch stopped planning. Pin the observed factory CSV and verify one appended row. Maintainer reports SanDisk four-file plan and local rollback PASS (9113a5a, CI #1026 and Native Launcher #155 PASS). Maintainer reports exact FAT32 local restore PASS at d8b8584 (2026-12-17). [B09 R1 SanDisk stock snapshot](../experiments/pf-standalone-001/boot/b09/README.md#physical-snapshot-on-2026-12-17) photographed with all seven fields. Live DT length 0x02f91e50, Linux MemTotal 43,160 KiB. B09 R1 stock diagnostic DONE: [5/5 PASS reported](../experiments/pf-standalone-001/boot/b09/README.md#physical-acceptance-on-2026-12-17) for Quit, menu navigation, game launch, return and B09 relaunch. Preserve SanDisk and backup. B09 consolidated in #117 (60e316c). [B10 R1](../experiments/pf-standalone-001/boot/b10/README.md) implements a manual child ELF probe under the stock frontend. At b18819e CI 6/6 PASS, MIPS helper 3/3 PASS, maintainer Mac stock ABI (16 imports, 25 exports) and both hashes PASS. Maintainer reports f0852ae B09 live hashes and exact local B10 rollback PASS (41 sectors in six ranges). [B10 R1 physical acceptance FAILED](../experiments/pf-standalone-001/boot/b10/README.md#physical-acceptance-failed-on-2026-12-17). ELF PASS photographed (PIDs 578/605, exit 61). Maintainer reports stock menu froze on Quit after X. Stop R1 trials. SanDisk comparison 11492aa reported 4 sectors changed in plan, 1,435 outside. Old rollback blocked. At b17fc38 maintainer confirmed private capture, FAT mirrors, 8/8 file hashes and exact local undo PASS (37 sectors, 5 ranges). [Guarded B09 recovery](../experiments/pf-standalone-001/boot/b10/README.md#guarded-b09-recovery-from-the-preserved-partition) at 468a808 PASS with matching full partition readback, eject and confirmed clean B09 Quit. [B10 R2 no-child Quit control](../experiments/pf-standalone-001/boot/b10r2/README.md) implemented. At dda22b1 CI 6/6 PASS, host and MIPS lifecycle x32 PASS. Maintainer confirmed fresh B09 capture, protected files, no helper and exact local undo (28 sectors in five ranges). Maintainer reported [R2 physical acceptance 6/6 PASS](../experiments/pf-standalone-001/boot/b10r2/README.md#physical-acceptance-on-2026-12-17) including responsive Quit before and after X, stock play and relaunch. Preserve R2. R1 remains blocked with cause unknown. [B10 R3 file verification](../experiments/pf-standalone-001/boot/b10r3/README.md) implemented with no child or signal query. Host and MIPS x32, I/O and CI PASS at 29dc819. Maintainer reported exact R3 local undo from R2, 39 sectors in six ranges, no card writes. [R3 physical acceptance BLOCKED](../experiments/pf-standalone-001/boot/b10r3/README.md#intermittent-quit-freeze-on-2026-12-17). Maintainer reported 6/6 first pass, then intermittent stock Quit freezes even before X, requiring power-off or restart. Block R3 reapply. Preserve the SanDisk. Cause open. [R4 offline Quit observer and passive reader](../experiments/pf-standalone-001/boot/b10r4/README.md) implemented. Host R2/R3 mock x32 each and pseudo-terminal tests passed. SH-U09C2 reported available. Adapter-only macOS check reported PASS. Board TX and voltage unverified. [B10 R5 OTG trace lab](../experiments/pf-standalone-001/boot/b10r5/README.md) implemented for the R2 control. Mac discovery passed at 6ca2f9f. At 0da0d72 the maintainer reported USB development handshake and NET 1 1 1 PASS after 64 pending bytes. CI 6/6 PASS. At aec6f4a the maintainer confirmed EMPTY with the local reader. CI 6/6 PASS. Owner approved one development XIAO destination and synthetic Mac receipt test. Guarded setup and clear implemented. d6a4e84 stopped before staging. NET later passed. 5e165bb stopped on 9,127 pending bytes before staging. Maintainer confirmed stored MATCH MAC TCP 43105. Smoke-only reached NET then stopped on a long serial line. At 334ad25 the maintainer confirmed Mac receipt of one synthetic SMOKE and EOF from the expected gateway, with four OPEN and one CLOSE diagnostic lines filtered. Preserve the matching endpoint. At d6a9141 CI 6/6 and [maintainer stock-loader QEMU](../experiments/pf-standalone-001/boot/b10r5/README.md#stock-loader-result-on-2026-12-19) PASS with both teardown orders, idle cleanup and rebind under synthetic USB. Maintainer reported static startup inventory PASS at 15df002. [B10 R6 read-only PID 1 observer](../experiments/pf-standalone-001/boot/b10r6/README.md) implemented with synthetic host checks. At 5a470f7 maintainer stock QEMU PASS for 3/3 factory references, 25 exports, 13 core imports and 32 synthetic cycles. At 46f9308 CI 6/6 PASS in #118. [R6 physical snapshot](../experiments/pf-standalone-001/boot/b10r6/README.md#physical-observation-on-2026-12-19) shows PID 1 root RAMFS, all three files MATCH / FAT / UNKNOWN. Maintainer reports one clean Quit. Mount IDs and script execution remain unknown. [Offline init review](../experiments/pf-standalone-001/boot/b10r6/INIT_FLOW.md) confirms the Buildroot 2021.05 rcS/rcK pair. Factory inittab maps sysinit to rcS (28) and shutdown to rcK (37). [Seven factory services](../experiments/pf-standalone-001/boot/b10r6/INIT_FLOW.md#seven-factory-services) reviewed. S10 and S41 lack visible stop dispatch. The cubevol respawn row redirects to the console. Keep R6 installed. [Offline hcdaemon review](../experiments/pf-standalone-001/boot/b10r6/INIT_FLOW.md#offline-s41-target-review) found a single candidate in the checked paths with /dev/mem and mapping indicators. Single-instance handling unknown. Preserve S41. [B10 R7](../experiments/pf-standalone-001/boot/b10r7/README.md) passed synthetic host timing tests including delayed gateway readiness and delivery before Quit. [B10 R8](../experiments/pf-standalone-001/boot/b10r8/README.md) retained all 11 markers during simulated USB stalls in host tests. Missing worker reports leave delivery unconfirmed. [B10 R9](../experiments/pf-standalone-001/boot/b10r9/README.md) passed 11 host cases with the R5 frontend, R8 collector and Mac parser. A complete report and a complete receipt can diverge. [B10 R10](../experiments/pf-standalone-001/boot/b10r10/README.md) passed independent host launch, lazy worker and shutdown checks. At 719db03 (PR #118), stock.py passed with the factory loader in QEMU, including duplicate rejection, idle, both 11/11 teardown orders and rebind after an unconfirmed stall. [B10 R11](../experiments/pf-standalone-001/boot/b10r11/README.md) reviewed stock launch options. Factory image inventory passed. Five scripts absent, one empty autorun and 136 file entries with core attributes in UTF-8 fragments. No verified independent per-game trigger. [B10 R12](../experiments/pf-standalone-001/boot/b10r12/README.md) combines the missing frontend ancestry and USB interface observations in one read-only candidate. Synthetic host tests passed. Next check the factory loader offline. Independent H.OS relay startup, USB ownership and physical tracing remain open. Independent boot BLOCKED on supported execution route and memory ownership. Keep R6 on the SanDisk. No further writes or R1/R3 retries. Preserve Bliksem R2.2c18 and the original SD. Bounded baseline retained; stop and cleanup guards unchanged. Production automatic gate locked; standalone is not a prerequisite for this lab slice. Real supervisor startup/transport, positive foreground, board identity and teardown remain unresolved; stock auto gate locked. Stock provider remains fail-closed. Actual hardware auto activation blocked on verified provider (#79) and real bounded teardown; manual fallback retained. Actual live adapter integration not complete. #79 controlled idle baseline and actual frontend lifecycle evidence remain required before live polling activation. Runtime activation blocked on compatible status-only worker, stock ABI and verified awake/standby lifecycle (#79). [Scope](PF_CONNECTED_R22C.md).
- Next: review Tailnet device authorization; isolated Tailnet acceptance and remote-service validation remain pending. Read-only R36S USB discovery can proceed independently under existing hardware/media gates. Resume access-point-loss reconnect on an isolated lab network when available. Keep all production and media safety gates open.


This is the operational queue, not a replacement for the five roadmaps. Parent tasks remain pending until their full acceptance gates pass. READY means host work may begin after baseline checks; BLOCKED means do not fabricate missing evidence. Claim tasks before concurrent work; update status and PR/commit when done.

| Slice | Parent | Status | Depends on | Deliverable |
|---|---|---|---|---|
| Q01 | W01/G01 | DONE (PR #7 merged, 687cdf0) | none | Freeze PFC1 IDs and binary contract; golden Python/C fixture and malformed catalog tests |
| Q02 | G01/G02 | DONE (PR #8 merged, 2c9e269) | Q01 | Validate ordering, offsets, strings and platform grouping; reject malformed catalog safely |
| Q03 | G02 | DONE (PR #11, merged `dbeeabf`) | Q02 | Platform counts, navigation, empty states, back stack and bounds regression tests |
| Q04 | D09 | DONE (PR #9 merged, 4c1084d) | none | Add existing C tests to CI; add catalog tests when Q01 lands; document required checks |
| Q05 | W02 | DONE (PR #13, merged `3e5f68d`) | Q03 | Extract shared text/widgets/theme from launcher without changing visual behavior |
| Q06 | W01/A01 | DONE (PR #15 merged) | none | Draft versioned app manifest and capability schema with synthetic validation tests |
| Q07 | W03 | DONE (PR #14 merged) | Q01 | Define storage roots and stable identity; atomic persistence tests |
| Q08 | G03/G04 | DONE (Q08a search UI: PR #21; Q08b metadata contract: PR #20; G04 roadmap still open) | Q03,Q05 | Metadata provider contract, search/filter UX; no network requirement |
| Q08c | G03/G04 | DONE (PR #23 merged `548c463`) | Q08a,Q08b | Catalog search, Y search and page navigation |
| Q08d | G03 | DONE (PR #24) | Q08c | Right-aligned Platforms total and tools-row summaries |
| Q09 | G05/G06 | DONE (a #25 `18945be`, b #26 `8f7c1d9`) | Q07,Q08 | Store, details; Play off |
| Q10 | W04/A04 | DONE (PR #17 merged `f7d799c`) | Q05,Q06,Q07 | Fake process runtime coordinator and resource lease tests |
| Q11 | D02 | DONE (PR #12, merged `fa14b19`) | none | Pin toolchain inputs and document QEMU verification |
| Q12 | D01/W05 | BLOCKED | physical access | Live device probes, stock boot baseline, no writes without approval |
| Q13 | D05/W07 | DONE (PR #16 merged `15ad760`) | Q07 | Host-only staging/deploy transaction dry-run, manifest, backup, verification and rollback tests |
| Q14 | G07/G08/W06 | BLOCKED | Q10,Q12,Q13 + approval | Physical emulator handoff and save regression |
| Q15 | A03/A05/A06 | IN PROGRESS (Q15a DONE #33 `442ec87`) | Q06,Q07,Q10,Q13 | App lifecycle |
| Q16 | W08/C04 | DONE (PR #19, merge 3ab666e) | Q06,Q07 | Mock transport and trust contracts, no live credentials |
| Q17 | C01/C02/C03 | BLOCKED | Q12 + approval | Physical transport capability validation |
| Q18 | C05–C09/A07 | WAITING | Q10,Q16,Q17 | Optional connected services, gaming isolation |
| Q19 | D08 | BLOCKED | physical access + approval | Isolated SD-only experimental Linux; not stable release dependency |
| Q20 | G07/W04 | DONE (PR #30 `0d3d039`) | Q09,Q10 | PFEM v1 map and explicit argv/cwd |
| Q21 | G07/W04 | DONE (PR #34 `e988a8d`) | Q10 | Host POSIX adapter and synthetic child |
| Q22 | G05 | DONE (PR #32 `a7451c4`) | Q09 | Favorites, Recent and missing games |
| Q23 | G05/W03 | DONE (PR #29 `f32ef39`) | Q09 | Detect gaming-state changes in Details |
| Q24 | G06/G07 | DONE host (PR #36 `4fdd710`) | Q20,Q21,Q22 | Details Play, clean-exit history |
| Q25 | D01/D04 | DONE host (PR #31 `c04c037`; stock/physical open) | Q11 | PF-000 diagnostic core and host ABI checks |
| Q15b | A03 | DONE (PR #40 `79d8b04`) | Q15a,Q05 | PFA1 Applications list and Details |
| Q15c | A05/W07 | DONE (PR #41 `ea4ec9e`) | Q15a,Q13 | Host packages and rollback |
| Q26 | G03/G04 | DONE (PR #42 `0a675a8`) | Q08b | Compiled PFM1 index and strict C reader |
| Q27 | A02/D03 | DONE (PR #39 `40005db`) | Q05,Q11 | One sample for SDL and QEMU mipsel |
| Q28 | D01 | READY (host only) | none | Malformed-image fixtures for `pf inspect` (#2) |
| Q29 | W05 | READY (host only) | Q10,Q27 | Audio API, SDL backend; device needs Q12 (#6) |
| PF-INTEGRATION-001 | C01–C09/W08 | BLOCKED for merge | Q17 + owner-approved physical evidence | [ESP32 integration candidate](ESP32_INTEGRATION.md) |

## Physical lab reconciliation (2026-12-08)
The [hardware lab handoff](HC1600_HARDWARE_LAB.md) and [experiment ledger](HC1600_EXPERIMENTS.md) govern HC1600 tasks. Local content-mode V2 and V3 have partial physical evidence, not acceptance of Q25's merged no-content core or Q27 SDK. Q12/Q14/Q17/Q19 and Q25 physical gates remain open. No new Bliksem writes or speculative firmware changes. Independent host work may proceed; review/import the lab sources separately before integration. Resume physical work only with explicit approval and a stable stock-only replacement-media baseline; then repeat exact V3 and isolate profile mapping. Do not claim SNES incompatibility from the REA-042 splash freeze.

## First task specification: Q01
Inspect catalog.py, pf_catalog.h, catalog.c and current launcher consumers. Freeze the existing 14 IDs in their current order. Document PFC1 byte layout, limits, UTF-8/NUL rules, sorted group invariant, relative paths and compatibility. Add a deterministic synthetic fixture generated by Python and consumed by C, including empty catalog, multiple systems and multilingual title. Test bad magic, truncation, overflow, out-of-range system/rank/offset and unterminated strings. Separate existing failures from new regressions; Q02 may implement additional validation needed to pass negative cases. Do not change format silently. Add a make test-catalog target. No real ROMs needed.

## Scheduling
Prioritize Q01, Q02, Q03; Q04, Q06 and Q11 can proceed independently on separate branches. Once queue items finish, expand remaining roadmap work into similarly bounded slices with explicit dependencies and acceptance tests. A blocked physical gate does not block unrelated host work. Never bypass it to claim support.

Host-only expansion (2026-12-07, after Q09b): Q20-Q25 split the host part of G05-G07 and
the PF-000 host gates. None of them launches anything on a device: Q14 keeps the physical
emulator handoff, and Q25 stops before PF-000 gate 3 (replacement SD, approval). Q20/Q21/Q23/
Q25 and Q15 are independent; Q22 and Q24 touch the launcher and run one after the other.

Host-only wave 2 (2026-12-08, after Q24): Q15b lists installed apps from the Q15a index and
shows their details; launching an app is a later slice on top of Q10/Q21. Q15c installs,
updates and removes packages in an explicitly selected host directory only. Q26 decides the
compiled metadata representation that METADATA.md leaves open, so region and clone filters
can follow it. Q27 proves the A02 claim on one sample: the same source on the desktop and
under QEMU, never on the device. Q15b is the only launcher slice; the four run in parallel.

## Progress log

Newest first. Each entry: slice, branch/PR, checks actually run, open items.

### Q26 fix round 9 (2026-12-08, `q26-metadata-index`, REVIEW)

- Items 25–28 reject an empty region conflict alternative, an extra declared scalar provenance
  key, filename-derived CRC32 and an invalid root on a bound empty catalog. All four mutants
  passed the original 93 tests. Each new witness failed its mutant with `0 != 2` (make exit 2).
  HEAD returned SIDECAR_INVALID with the fresh destination absent. The four green gates passed
  94, 95, 96 and 97 tests at `0c38558`, `19ef1ba`, `e106770` and `8a1c8fd`, respectively.
- The [condition inventory](#condition-witnesses-and-mutations) records 44 compound-predicate
  conditions. All 44 forcing mutants failed a named CLI status or code assertion. A trace of
  public inputs showed 38 unique-cause pairs and six constrained operands. Another 43 caller
  and field-kind mutants failed status or code assertions. All 32 round-3–9 replays failed.
- Host check, metadata and ASan/UBSan exited 0. Check and metadata passed 110 metadata Python
  tests. All three passed 58 vectors, 4,000 parity iterations and 417,465 C checks. Check and
  sanitizers each passed 63 launcher hashes and 18 SDL sessions. All 11 fixture hashes matched.
  GCC 15 syntax and added-line width checks passed. The compiler and its contracts are unchanged.
- The shared index denied index.lock. Local commits are available in the named branch bundle.
  MIPS/QEMU was not run (no docker, socket access exited 126). Physical validation, HC1600
  timing, region/clone UI and G03/G04 remain open.

### Q26 fix round 8 (2026-12-08, `q26-metadata-index`, REVIEW)

- Item 22 (`d29a9b5`). A single provider declares both cycle edges. Only one endpoint is in
  PFC1, so its full PFM1 row is `(15, 0, 0, 65535, 0)`. With both games and one edge per
  provider, both warnings are dangling and compile returns PARENT_CYCLE with the output absent.
  The premature provider-cycle mutant failed with `2 != 0`. The compiler passed 75 tests.
- Item 23 (`a5c5278`). Asia and USA together compile to mask 17. Assigning the second value
  to a different registered provider returns SIDECAR_INVALID. Both warning and declared
  references reject -1 and the registry length. Both mutants failed with `0 != 2`.
  The compiler passed 77 tests.
- Item 24 (`824e744`). Duplicate format_version failed the mutant with
  `'KEY_DUPLICATE' != 'SIDECAR_INVALID'`. The compiler passed 80 tests. Non-object envelopes
  and warnings, foreign conflict IDs, missing and extra fields, and malformed record types
  exercise the public CLI. Record arrays include malformed elements in either position.
- Every rejection row below ran through the real compile CLI. The trace recorded the source
  line, exact error code and absence of the requested destination. A rejection after a
  successful compile also checks the previous index bytes and repeats with a fresh destination.
  The compiler, binary format and checked-in fixtures are byte-identical to round 7.
- All four named round-8 mutants passed the original 74-test target at `0499a72`.
  For each item, its new tests failed the named mutants (make exit 2) before the green run.
  The final host check, metadata and ASan/UBSan gates exited 0. Host check and metadata passed
  93 metadata Python tests. All three gates passed 58 vectors, 4,000 parity iterations and
  417,465 C checks. Check and sanitizers each passed 63 launcher hashes and 18 SDL sessions.
  All 11 fixture SHA-256s matched. GCC 15 syntax and the added-line width check exited 0.
- The guard audit killed 96/96 mutations across 77 reachable source locations. An independent
  CLI trace verified all 96 rows across 38 tests. The 28 round-3 through round-8 replays
  also failed at runtime. Both tables count a kill only when the named test failed.
  Scratch mutations that broke golden generation first were narrowed to the rejection path.
- Pinned MIPS/QEMU was not run (no docker). Docker socket access exited 126. HC1600 timing,
  physical validation, region/clone UI and G03/G04 remain open.

#### Compiler rejection inventory

Paths refer to `src/pocketforge/metadata_index.py` at `0499a72`. Each guard row identifies
one mutation and the public test that killed it.
The code column gives the error observed on the unmodified compiler for that witness.
Ranges include the conditional and raise. Repeated lines distinguish predicates or error codes.

Round 9 adds condition counts to this inventory. I denotes `metadata_index.py` and M denotes
`metadata.py`. Counts describe a decision once, including when several historical rows name
the same predicate. Calls to `keys`, `reference` and the text shape check use the shared
predicate count. Individual byte limits have a single comparison. Zero denotes a delegated
validator, call or propagation without a new local predicate. The 18 compound decisions and
their per-condition witnesses follow the reachability notes below.

|Site|Guard disabled|Error code|Round-8 witness|conditions|
|---|---|---|---|---:|
|I:20-21|require raises|SIDECAR_INVALID|test_duplicate_game_id|1|
|I:25|exact object fields|SIDECAR_INVALID|test_record_fields|2|
|I:29|array type|SIDECAR_INVALID|test_sidecar_array_types|1|
|I:34|index lower bound|SIDECAR_INVALID|test_scalar_reference_bounds|3|
|I:34|index upper bound|SIDECAR_INVALID|test_scalar_reference_bounds|3|
|I:34|integer index|SIDECAR_INVALID|test_provider_reference_bounds|3|
|I:34|registry index|SIDECAR_INVALID|test_provider_reference_bounds|3|
|I:38|set array|SIDECAR_INVALID|test_set_evidence_shapes|1|
|I:39|nonempty set|SIDECAR_INVALID|test_declared_set_rejections|2|
|I:39|set cardinality|SIDECAR_INVALID|test_evidence_count_limit|2|
|I:43|evidence fields|SIDECAR_INVALID|test_evidence_member_types|2|
|I:45|value byte limit|LIMIT_EXCEEDED|test_sidecar_text_limits|1|
|I:45|value text|SIDECAR_INVALID|test_evidence_member_types|3|
|I:47|one confidence|SIDECAR_INVALID|test_set_evidence_shapes|2|
|I:50|declared branch|SIDECAR_INVALID|test_record_fields|1|
|I:51|provenance fields|SIDECAR_INVALID|test_record_fields|2|
|I:52|declared index|SIDECAR_INVALID|test_provider_reference_bounds|3|
|I:53|one provenance|SIDECAR_INVALID|test_region_set_has_one_provider|1|
|I:54|filename context|SIDECAR_INVALID|test_conflict_claims|3|
|I:55|filename source|SIDECAR_INVALID|test_set_evidence_shapes|1|
|I:57|unknown kind|SIDECAR_INVALID|test_unknown_confidence|5|
|I:57|unknown or conflict|SIDECAR_INVALID|test_set_evidence_shapes|5|
|I:60|set validation|SIDECAR_INVALID|test_declared_set_rejections|1|
|I:61|set vocabulary/unique|SIDECAR_INVALID|test_declared_set_rejections|2|
|I:62|checksum validation|SIDECAR_INVALID|test_checksum_hex_syntax|2|
|I:64|checksum grammar|SIDECAR_INVALID|test_checksum_hex_syntax|1|
|I:71|games array|SIDECAR_INVALID|test_sidecar_array_types|1|
|I:72|game fields|SIDECAR_INVALID|test_record_fields|2|
|I:74|ID type|SIDECAR_INVALID|test_game_identity_fields|2|
|I:74|unique string ID|SIDECAR_INVALID|test_duplicate_game_id|2|
|I:78|Q07 game ID validation|Unreachable|Upstream guarantees below|0|
|I:80|catalog system|CATALOG_MISMATCH|test_game_identity_fields|3|
|I:80-81|catalog identity|CATALOG_MISMATCH|test_sidecar_structures|3|
|I:82|metadata fields|SIDECAR_INVALID|test_metadata_field_keys|2|
|I:83|game evidence|SIDECAR_INVALID|test_checksum_hex_syntax|0|
|I:86|filename check|SIDECAR_INVALID|test_filename_evidence_matches_catalog|1|
|I:87|filename tags|SIDECAR_INVALID|test_filename_evidence_matches_catalog|1|
|I:90|MAME check|SIDECAR_INVALID|test_invalid_parent_declarations|1|
|I:91|arcade stem|SIDECAR_INVALID|test_invalid_parent_declarations|2|
|I:93|named child|SIDECAR_INVALID|test_invalid_parent_declarations|2|
|I:96-97|extra game|CATALOG_MISMATCH|test_sidecar_structures|1|
|I:103|conflicts array|SIDECAR_INVALID|test_sidecar_array_types|1|
|I:104|conflict exact keys|SIDECAR_INVALID|test_conflict_record_fields|2|
|I:104|conflict fields|SIDECAR_INVALID|test_sidecar_structures|2|
|I:107|conflict ID|SIDECAR_INVALID|test_foreign_conflict_id|2|
|I:107|conflict ID type|SIDECAR_INVALID|test_conflict_record_fields|2|
|I:108|conflict field|SIDECAR_INVALID|test_mame_short_name_cannot_conflict|2|
|I:108|field type|SIDECAR_INVALID|test_conflict_record_fields|2|
|I:109|kept claim|SIDECAR_INVALID|test_conflict_claims|0|
|I:110|rejected claim|SIDECAR_INVALID|test_conflict_claims|0|
|I:111|distinct claims|SIDECAR_INVALID|test_identical_conflict_values|1|
|I:113|declared winner|SIDECAR_INVALID|test_conflict_requires_selected_declaration|0|
|I:116|registry tie|SIDECAR_INVALID|test_conflict_provenance_after_tie|1|
|I:118|selected value|SIDECAR_INVALID|test_inconsistent_conflict|1|
|I:124|warnings array|SIDECAR_INVALID|test_sidecar_array_types|1|
|I:125|warning object|SIDECAR_INVALID|test_record_fields|1|
|I:127|warning shape|SIDECAR_INVALID|test_warning_names|1|
|I:129|parent byte limit|LIMIT_EXCEEDED|test_sidecar_text_limits|1|
|I:129|parent text|SIDECAR_INVALID|test_warning_names|3|
|I:131|warning code|SIDECAR_INVALID|test_sidecar_structures|1|
|I:132|warning fields|SIDECAR_INVALID|test_record_fields|2|
|I:133|child byte limit|LIMIT_EXCEEDED|test_sidecar_text_limits|1|
|I:133|child text|SIDECAR_INVALID|test_warning_names|3|
|I:134|warning index|SIDECAR_INVALID|test_provider_reference_bounds|3|
|I:140|JSON string limit|LIMIT_EXCEEDED|test_sidecar_string_limits|1|
|I:140|strict JSON decoder|SIDECAR_INVALID|test_json_envelope|0|
|I:141|envelope object|SIDECAR_INVALID|test_json_envelope|1|
|I:142|integer version|SIDECAR_INVALID|test_sidecar_structures|1|
|I:143-144|version dispatch|SIDECAR_VERSION|test_sidecar_structures|1|
|I:145-146|legacy digest|SIDECAR_UNBOUND|test_binding_and_legacy|1|
|I:147|envelope fields|SIDECAR_INVALID|test_sidecar_structures|2|
|I:150|digest grammar|SIDECAR_INVALID|test_sidecar_catalog_digest|2|
|I:152-153|digest equality|CATALOG_MISMATCH|test_sidecar_catalog_digest|1|
|I:155|root grammar|SIDECAR_INVALID|test_sidecar_structures|2|
|I:156|registry array|SIDECAR_INVALID|test_sidecar_array_types|1|
|I:158|provider byte limit|LIMIT_EXCEEDED|test_sidecar_text_limits|1|
|I:158|schema|SIDECAR_INVALID|test_output_case_alias_and_missing_provenance|0|
|I:159|game validation|SIDECAR_INVALID|test_duplicate_game_id|0|
|I:160|conflict validation|SIDECAR_INVALID|test_foreign_conflict_id|0|
|I:161|warning validation|SIDECAR_INVALID|test_record_fields|0|
|I:164|JSON error mapping|SIDECAR_INVALID|test_strict_sidecar_json|3|
|I:164|duplicate member|SIDECAR_INVALID|test_json_envelope|3|
|I:164|no provenance|SIDECAR_INVALID|test_output_case_alias_and_missing_provenance|3|
|I:164|provider errors|SIDECAR_INVALID|test_warning_names|3|
|I:165|translate error|SIDECAR_INVALID|test_json_envelope|0|
|I:166|propagate error|LIMIT_EXCEEDED|test_sidecar_string_limits|0|
|I:180-181|active node|PARENT_CYCLE|test_builder_parent_cycles|1|
|I:189|PFC1 read bound|LIMIT_EXCEEDED|test_compiler_inputs|1|
|I:189|regular input|IO_ERROR|test_regular_inputs|1|
|I:191|PFC1 decoder|CATALOG_INVALID|test_compiler_inputs|0|
|I:192-193|PFC1 error mapping|CATALOG_INVALID|test_compiler_inputs|1|
|I:194-195|record limit|LIMIT_EXCEEDED|test_compiler_count_boundary|1|
|I:197|regular input|IO_ERROR|test_regular_inputs|1|
|I:197|sidecar read bound|LIMIT_EXCEEDED|test_sidecar_read_limit_before_json|1|
|I:198|sidecar validation|SIDECAR_UNBOUND|test_binding_and_legacy|0|
|I:205|resolved graph|PARENT_CYCLE|test_builder_parent_cycles|0|
|I:215|atomic publication|OUTPUT_INVALID|test_compiler_inputs|0|

All local rejection exits are reachable. Line 78 also calls Q07 game_id. Its independent
root rejection is unreachable here after line 155. The PFC1 reader already guarantees a
known system and a safe UTF-8 relative path of at most 1,023 bytes. The JSON reader at
line 140 always receives bytes within the file cap from line 197. Its internal non-bytes
and over-file-cap rejections cannot be reached through compile. The PFC1 reader limit test
sets the byte cap to a small valid fixture's size and then appends one byte. JSON decoding
rejects lone surrogates before text-field validation. The publication test uses a missing parent.
A directory fsync can fail after replacement, as documented in the storage contract.

#### Condition witnesses and mutations

I and M refer to the unchanged compiler and shared metadata module at `3b09c9a`. Each bit is
the truth value of an operand in source order. The checksum membership has a bit per checksum
kind. Error translation has a bit for the prefix and each of the two named error codes.
A named-set lookup contributes one Boolean. The additional field-kind mutations remove individual
members of SET_FIELDS and CONFLICT_FIELDS to check dispatch for each allowed field.
The trace evaluated the pure operand expressions on actual CLI inputs. An `x` indicates an
undefined operand on that input. Witness names in the pair table omit the common `test_` prefix.
A repeated witness exercises both inputs. Each invalid CLI observation had an exact asserted
code and an absent destination. I:80 reports CATALOG_MISMATCH. I:164 compares a propagated
LIMIT_EXCEEDED with a mapped SIDECAR_INVALID. Other rejections report SIDECAR_INVALID.

|Site|Operand|Truth pair|First witness|Second witness|
|---|---:|---|---|---|
|I:25|1|11/0x|schema_object_conditions|same|
|I:25|2|11/10|schema_object_conditions|same|
|I:34|1|111/011|empty|provider_reference_bounds|
|I:34|2|111/101|empty|provider_reference_bounds|
|I:34|3|111/110|empty|provider_reference_bounds|
|I:39|1|11/01|empty_rejected_region_set|same|
|I:39|2|11/10|evidence_count_limit|same|
|I:47|1|00/10|confidence_agreement_conditions|same|
|I:47|2|00/01|confidence_agreement_conditions|same|
|I:54|1|111/011|filename_confidence_conditions|same|
|I:54|2|111/101|compiled_region_masks|filename_checksum_source|
|I:54|3|111/110|compiled_region_masks|conflict_evidence_conditions|
|I:57|1|11111/01111|conflict_evidence_conditions|same|
|I:57|2|11111/10111|unknown_evidence_conditions|same|
|I:57|3|11111/11011|unknown_evidence_conditions|same|
|I:57|4|11111/11101|unknown_evidence_conditions|same|
|I:57|5|11111/11110|unknown_evidence_conditions|same|
|I:61|1|11/01|exact_bytes|declared_set_rejections|
|I:61|2|11/10|exact_bytes|declared_set_rejections|
|I:62|1|00/10|exact_bytes|checksum_hex_syntax|
|I:62|2|00/01|exact_bytes|checksum_hex_syntax|
|I:74|1|11/01|exact_bytes|game_identity_fields|
|I:74|2|11/10|exact_bytes|duplicate_game_id|
|I:80|1|000/1xx|catalog_row_conditions|same|
|I:80|2|000/010|catalog_row_conditions|same|
|I:80|3|000/001|catalog_row_conditions|same|
|I:91|1|11/01|parent_name_conditions|same|
|I:91|2|11/10|parent_name_conditions|same|
|I:93|1|00/10|parent_name_conditions|same|
|I:93|2|00/01|parent_name_conditions|same|
|I:107|1|11/00|conflict_reference_conditions|same|
|I:107|2|11/10|conflict_reference_conditions|same|
|I:108|1|11/00|conflict_reference_conditions|same|
|I:108|2|11/10|conflict_reference_conditions|same|
|I:150|1|11/0x|bound_envelope_types|same|
|I:150|2|11/10|empty|sidecar_catalog_digest|
|I:155|1|11/0x|bound_envelope_types|same|
|I:155|2|11/10|empty_catalog_root_grammar|same|
|I:164|1|000/100|sidecar_text_limits|strict_sidecar_json|
|I:164|2|000/010|sidecar_text_limits|json_envelope|
|I:164|3|000/001|sidecar_text_limits|output_case_alias_and_missing_provenance|
|M:110|1|000/100|text_guard_conditions|same|
|M:110|2|000/010|text_guard_conditions|same|
|M:110|3|000/001|text_guard_conditions|same|

Thirty-eight pairs differ in exactly one operand. Six have an input constraint.

- I:25, I:150 and I:155 validate a type before a method or regex requiring that type. JSON
  arrays have no `keys()`. The string patterns cannot match a non-string JSON value.
- At I:80 a missing lookup returns None. Both field comparisons require a row.
- At I:107 and I:108, the lookup domains contain only strings. A non-string cannot also be
  a member. An unhashable array additionally requires short-circuit evaluation.

The table below gives the named public assertion that killed each forcing mutant. The exact
source substitutions are in `tests/tools/metadata_conditions.py`. All 87 rows ran in separate
scratch trees through `make test-metadata`. A status or code assertion in the named test was
required even when another test also raised an exception. The Make target runs its Python
suite before regenerating vectors so a generator exception cannot hide the public result.
The three M:110 mutations affect the compiler's copy of the shared validator while the builder
continues to construct valid controls. Cases for I:109 and I:110 isolate the claim role.
I:113 revalidates the selected claim with the same conflict-mode decision as I:54 and I:57.
The graph traversal loop and PFM1 flag calculation at I:175 and I:212 are outside the
round-8 rejection predicate inventory. The cycle rejection at I:180 remains in that inventory.

Run `python tests/tools/metadata_conditions.py` to replay the table. An optional source line
selects a subset. For example, `python tests/tools/metadata_conditions.py 54` runs five mutants.

|Site|Mutated condition|KILLED by|Actual / expected|
|---|---|---|---|
|I:25|keys|test_extra_declared_scalar_provenance|0/2|
|I:25|object|test_extra_declared_scalar_provenance|2/0|
|I:34|integer|test_provider_reference_bounds|0/2|
|I:34|lower|test_scalar_reference_bounds|0/2|
|I:34|upper|test_scalar_reference_bounds|0/2|
|I:38|languages|test_conflict_evidence_conditions|2/0|
|I:38|regions|test_conflict_evidence_conditions|2/0|
|I:38|set|test_conflict_evidence_conditions|2/0|
|I:39|lower|test_empty_rejected_region_set|0/2|
|I:39|upper|test_evidence_count_limit|0/2|
|I:43|fields|test_schema_object_conditions|0/2|
|I:43|object|test_schema_object_conditions|2/0|
|I:47|first|test_confidence_agreement_conditions|2/0|
|I:47|matches|test_confidence_agreement_conditions|0/2|
|I:50|declared|test_extra_declared_scalar_provenance|2/0|
|I:51|fields|test_schema_object_conditions|0/2|
|I:51|object|test_schema_object_conditions|2/0|
|I:52|integer|test_provider_reference_bounds|0/2|
|I:52|lower|test_scalar_reference_bounds|0/2|
|I:52|upper|test_scalar_reference_bounds|0/2|
|I:54|filename|test_filename_confidence_conditions|0/2|
|I:54|languages|test_filename_confidence_conditions|2/0|
|I:54|outside-conflict|test_conflict_evidence_conditions|0/2|
|I:54|regions|test_filename_confidence_conditions|2/0|
|I:54|set|test_filename_checksum_source|0/2|
|I:57|outside-conflict|test_conflict_evidence_conditions|0/2|
|I:57|unknown-kind|test_unknown_evidence_conditions|0/2|
|I:57|unknown-value|test_unknown_evidence_conditions|0/2|
|I:58|singleton|test_unknown_evidence_conditions|0/2|
|I:58|unknown-source|test_unknown_evidence_conditions|0/2|
|I:59|set|test_unknown_evidence_conditions|2/0|
|I:60|languages|test_conflict_evidence_conditions|0/2|
|I:60|regions|test_conflict_evidence_conditions|0/2|
|I:60|set|test_conflict_evidence_conditions|0/2|
|I:61|unique|test_declared_set_rejections|0/2|
|I:61|vocabulary|test_conflict_evidence_conditions|0/2|
|I:62|crc32|test_checksum_hex_syntax|0/2|
|I:62|sha1|test_checksum_hex_syntax|0/2|
|I:63|width|test_conflict_evidence_conditions|2/0|
|I:66|set|test_extra_declared_scalar_provenance|2/0|
|I:72|fields|test_schema_object_conditions|0/2|
|I:72|object|test_schema_object_conditions|2/0|
|I:74|fresh|test_duplicate_game_id|0/2|
|I:74|string|test_game_identity_fields|CM/SI|
|I:80|missing|test_catalog_row_conditions|2/0|
|I:80|system|test_catalog_row_conditions|0/2|
|I:80|title|test_catalog_row_conditions|0/2|
|I:82|fields|test_schema_object_conditions|0/2|
|I:82|object|test_schema_object_conditions|2/0|
|I:86|inferred|test_filename_evidence_matches_catalog|0/2|
|I:90|named|test_invalid_parent_declarations|0/2|
|I:91|arcade|test_invalid_parent_declarations|0/2|
|I:91|stem|test_invalid_parent_declarations|0/2|
|I:93|named|test_parent_name_conditions|2/0|
|I:93|parentless|test_parent_name_conditions|0/2|
|I:104|fields|test_schema_object_conditions|0/2|
|I:104|object|test_schema_object_conditions|2/0|
|I:107|member|test_conflict_reference_conditions|2/0|
|I:107|string|test_conflict_reference_conditions|2/0|
|I:108|crc32|test_conflict_evidence_conditions|2/0|
|I:108|languages|test_conflict_evidence_conditions|2/0|
|I:108|member|test_conflict_reference_conditions|2/0|
|I:108|parent_short_name|test_conflict_evidence_conditions|2/0|
|I:108|regions|test_conflict_evidence_conditions|2/0|
|I:108|sha1|test_conflict_evidence_conditions|2/0|
|I:108|string|test_conflict_reference_conditions|2/0|
|I:109|kept-context|test_conflict_validation_order|LE/SI|
|I:110|rejected-context|test_conflict_evidence_conditions|0/2|
|I:127|dangling|test_empty_catalog_root_grammar|2/0|
|I:132|fields|test_schema_object_conditions|0/2|
|I:132|object|test_schema_object_conditions|2/0|
|I:134|integer|test_provider_reference_bounds|0/2|
|I:134|lower|test_provider_reference_bounds|0/2|
|I:134|upper|test_provider_reference_bounds|0/2|
|I:145|unbound|test_empty_catalog_root_grammar|2/0|
|I:147|fields|test_schema_object_conditions|0/2|
|I:147|object|test_schema_object_conditions|2/0|
|I:150|string|test_bound_envelope_types|2/0|
|I:150|syntax|test_sidecar_catalog_digest|CM/SI|
|I:155|string|test_bound_envelope_types|2/0|
|I:155|syntax|test_empty_catalog_root_grammar|0/2|
|I:164|key_duplicate|test_json_envelope|KD/SI|
|I:164|provenance_missing|test_output_case_alias_and_missing_provenance|PM/SI|
|I:164|provider|test_strict_sidecar_json|PJI/SI|
|M:110|empty|test_text_guard_conditions|0/2|
|M:110|nul|test_text_guard_conditions|0/2|
|M:110|type|test_text_guard_conditions|2/0|

SI denotes SIDECAR_INVALID, CM denotes CATALOG_MISMATCH and LE denotes LIMIT_EXCEEDED.
PJI denotes PROVIDER_JSON_INVALID, KD denotes KEY_DUPLICATE and PM denotes PROVENANCE_MISSING.
The earlier replay table below identifies the other 28 review mutants. Four more failed their
round-9 witnesses with `0 != 2`.

|Replay mutant|Site|KILLED by|
|---|---|---|
|39-empty-conflict-set|I:39|test_empty_rejected_region_set|
|51-extra-scalar-provenance-key|I:51|test_extra_declared_scalar_provenance|
|54-filename-evidence-scalar|I:54|test_filename_checksum_source|
|155-root-grammar-empty-catalog|I:155|test_empty_catalog_root_grammar|

#### Earlier survivor replay

I denotes `src/pocketforge/metadata_index.py`, M denotes `src/pocketforge/metadata.py`,
T denotes `tests/test_metadata_compile.py`, and Make denotes the Makefile. The four
round-8 mutations reproduce the behaviors described in the review. The three
compiler-environment mutants ran the existing `test-metadata-host-cc` target. All other
replays ran `test-metadata`.

|Replay mutant|File:line|Killing test|
|---|---|---|
|accept-unknown-parent-warning|I:131|test_sidecar_structures|
|first-region-only|I:208|test_compiled_region_masks|
|fresh-ambiguous-child-stem-skips-parent|I:204|test_parent_candidates_by_child_multiplicity|
|fresh-filename-region-truncation|I:89|test_region_source_by_cardinality|
|fresh-third-duplicate-resolves|I:203|test_parent_candidates_by_child_multiplicity|
|global-host-cc|Make:26|test_default_host_cc_stays_out_of_unrelated_recipes|
|ignore-host-cc|T:861|test_quoted_host_cc_without_cc_on_path|
|last-mame|M:515|test_mame_provenance_tie_in_both_orders|
|make-quoting|Make:396|test_quoted_host_cc_without_cc_on_path|
|non-arcade-parent-candidate|I:201|test_compiled_parent_resolution|
|omit-languages|I:119|test_parent_and_language_only_conflict_flags|
|omit-parent_short_name|I:119|test_parent_and_language_only_conflict_flags|
|prefer-tag-over-full-declaration|I:86|test_region_source_by_cardinality|
|r7-accept-alias-for-region|I:44|test_declared_set_rejections|
|r7-accept-duplicate-region|I:61|test_declared_set_rejections|
|r7-cycle-with-leading-edge|I:180|test_builder_parent_cycles|
|r7-digest-prefix-only|I:152|test_sidecar_catalog_digest|
|r7-empty-object-as-array|I:29|test_sidecar_array_types|
|r7-mixed-confidence|I:47|test_set_evidence_shapes|
|r7-seventh-region|I:61|test_maximum_declared_sets|
|r8-accept-duplicate-sidecar-json-member|I:164|test_json_envelope|
|r8-accept-mixed-region-provider|I:53|test_region_set_has_one_provider|
|r8-accept-negative-provider-reference|I:34|test_provider_reference_bounds|
|r8-reject-provider-cycle-warning|I:131|test_provider_and_catalog_cycles|
|reject-languages|I:162|test_parent_and_language_only_conflict_flags|
|reject-parent_short_name|I:162|test_parent_and_language_only_conflict_flags|
|self-parent-becomes-dangling|I:205|test_builder_parent_cycles|
|unchecked-parent-declarations|I:90|test_invalid_parent_declarations|

### Q26 fix round 7 (2026-12-08, `q26-metadata-index`, REVIEW)

- All four round-7 mutants passed the original 68-test metadata target. With the new tests,
  each failed with `AssertionError: 0 != 2` (make exit 2). The unchanged compiler passed
  69 tests for item 19, 71 for item 20 and 72 for item 21.
- Item 19 exercises six builder graphs in PFC1 traversal order. Each must return PARENT_CYCLE
  and leave its own output absent. The mutant published on one leading edge, two leading
  edges and two trails joining before the cycle. Direct loops of lengths 1, 2 and 3 rejected.
- Item 20 covers both vocabulary fields. The region mutants accepted US at position 1 or 2
  and Asia twice. The valid maximum test reads back all five fields of the compiled record.
- Item 21 changes a single digest digit at positions 0, 32 and 63 with the catalog held fixed.
  Comparing only 63 digits admitted the last edit. Malformed digests return SIDECAR_INVALID.

Sidecar loader branches in `metadata_index.py` map to these compiler tests. Test names below
omit the `test_` prefix.

| Lines | Branch | Test and rows |
|---|---|---|
| 24–35 | Object keys, array type, registry index | sidecar_structures, sidecar_array_types |
| 37–43 | Empty and maximum sets | declared_set_rejections, maximum_declared_sets |
| 39 | Over 32 items | evidence_count_limit (33 distinct languages) |
| 43–53 | Declared evidence and common source | declared_set_has_one_provider |
| 47–59 | Confidence and source | set_evidence_shapes, region_source_by_cardinality |
| 60–61 | Unknown, alias, case or duplicate | declared_set_rejections (both fields) |
| 60–66 | Six distinct regions plus a seventh repeat | maximum_declared_sets |
| 62–66 | Scalar checksum syntax | checksum_hex_syntax (both widths, either game) |
| 69–88 | ID and stem tags | duplicate_game_id, filename_evidence_matches_catalog |
| 89–97 | MAME stem, parent and extra game | invalid_parent_declarations, sidecar_structures |
| 101–114 | Conflict values | mame_short_name_cannot_conflict, identical_conflict_values |
| 113–120 | Selection and tie | inconsistent_conflict, conflict_provenance_after_tie |
| 123–134 | Dangling, cycle, foreign warning | compiled_parent_resolution, sidecar_structures |
| 137–148 | JSON, envelope, version and legacy | sidecar_structures, binding_and_legacy |
| 149–153 | Digest grammar and equality | sidecar_catalog_digest, binding_and_legacy (rank edit) |
| 154–166 | Root, registry and schema error mapping | sidecar_structures |
| 169–185 | Active node behind a trail | builder_parent_cycles (all six shapes) |

- Set rejection rows cover Atlantis/zz, US/eng, asia/EN and literal unknown in positions 1
  and 2, repeated Asia/en, and empty arrays. All six region bits and 32 language bits coexist.
  Providers, games, conflicts and warnings are arrays of records. The array-type rows replace
  each empty array with an empty object in an otherwise valid empty sidecar.
- Digest grammar rows cover 63/65 digits, uppercase, non-hex and a non-string value. All
  eight edited digest rows check the exact error code and absence of an output.
- Three additional mutants accepted a seventh region, a JSON object in place of each record
  array, or mixed declared and filename confidence. Each failed a runtime assertion.
- Final replay killed 24/24 mutants at runtime (17 earlier, four review, three additional).
  Every mutated make target exited 2. Host check, metadata and ASan/UBSan exited 0 with
  58 PFM1 vectors, 4,000 parity iterations and 417,465 C checks each. Host check and metadata
  each passed 74 metadata Python tests. Host check and sanitizers each passed 63 launcher
  hashes and 18 SDL sessions. The 11 compared fixture-file SHA-256s match round-6 HEAD.
- GCC 15 syntax checks passed for both Q26 C files. The added-line width check found zero.
  Pinned MIPS/QEMU was not run (no docker). Socket access exited 126. HC1600 timing,
  physical validation, region/clone UI and G03/G04 remain open.

### Q26 fix round 6 (2026-12-08, `q26-metadata-index`, REVIEW)

- Items 16–18 each passed the old 65-test metadata target as a mutant. New assertions caught
  filename mask 8 instead of 24, a third candidate resolving to index 3, and two children
  losing their sole parent at index 2. The unchanged compiler passed all 12 region and eight
  parent combinations, including every field of every emitted record.
- The following rows in `test_metadata_compile.py` exercise the decisions in
  `metadata_index.py` (line numbers refer to the unchanged compiler).
  - Lines 37–66, 85–88, 208 and 211. All three source rows at count 0 select unknown
    evidence, an empty sum and the unknown-region flag. Filename rows at 1, 2 and 6 check
    the inferred set against the stem. Declared and both-source rows at 1, 2 and 6 skip
    that check for the declared region field. All three sources check masks 0, 1, 24 and 63.
    In both-source rows the competing tags yield 0, 4, 34 and 32. The six old singleton
    rows check each bit. Forged filename evidence in `test_filename_evidence_matches_catalog`
    takes the disagreement exit. The conflict tests cover declared and rejected set evidence.
  - Lines 89–94. Candidate rows have declared arcade children and unnamed roots. The
    no-declaration row has neither name nor parent. The three invalid-declaration rows
    return SIDECAR_INVALID for a non-arcade child, a mismatched stem and a nameless child.
  - Lines 123–134. An absent parent produces a dangling warning. The self-parent and
    two-node cycle rows accept cycle warnings before reporting PARENT_CYCLE from the graph.
    The structures table rejects an unknown warning code and invalid provider references.
  - Lines 200–205. The two non-arcade cases skip NES candidates. For either child count,
    zero parents miss the name lookup, one stores the unique index, two replace it with the
    sentinel and three keep it ambiguous. Both children still resolve when there is one
    parent. Extension, case and no-declaration rows exercise exact stem and missing-key lookup.
  - Lines 172–185. Empty input skips the walk. A trail to a root or a dangling clone ends
    at the sentinel. A trail joining a completed node reuses its depth. Starting again at
    a completed node unwinds an empty trail. Self and two-node cycles revisit an active
    node and raise PARENT_CYCLE. The maximum chain unwinds all 65,535 nodes.
  - Lines 194–195 and 210–214. Depth 65,534 compiles, and one more edge hits LIMIT_EXCEEDED
    at the record-count check. The parent matrix checks root, resolved and dangling flags
    (3, 7 and 15). The parent-only conflict row sets bit 4 on a resolved child.
- Generating the two depth fixtures row by row preserves both sidecar SHA-256 digests.
  In the metadata make target, peak process RSS at the boundary fell from 747.7 to 733.0 MiB
  (5.21 to 4.51 s). In a fresh interpreter it fell from 494.3 to 443.3 MiB. Strict JSON
  decoding alone peaked at 359.7 MiB for the 40,173,267-byte valid sidecar. A 256 MiB budget
  would require a change to the compiler or its input processing. The test still compiles
  from real files, checks every record and verifies the exact over-limit code.
- All 14 review and host-compiler replays from rounds 3–6 and three additional guard and
  precedence mutants failed runtime assertions (17/17, make exit 2). The default and quoted
  Clang metadata targets passed 68 Python tests, 58 PFM1 vectors, 4,000 parity iterations
  and 417,465 C checks each (exit 0).
- Host check and ASan/UBSan each passed the same PFM1 counts, 63 launcher hashes and 18 SDL
  sessions (exit 0). Host check also passed both make environment tests. GCC 15 syntax
  checks passed for both Q26 C files. Zero added lines exceed 100 characters.
- Pinned MIPS/QEMU was not run (no docker). Docker socket access exited 126. HC1600 timing,
  physical validation, region/clone UI and G03/G04 remain open.

### Q26 fix round 5 (2026-12-08, `q26-metadata-index`, REVIEW)

- The three review mutants passed the prior 62 metadata tests. At the compiler entry point,
  the region table caught Japan+USA mask 8 (expected 24) and all-six mask 1 (expected 63).
  The clone table caught a self-parent succeeding and an NES-only stem resolving to index 1.
  The expected results are PARENT_CYCLE and a dangling clone with flags 15 and depth zero.
- Eleven region cases and fourteen parent cases compare complete PFM1 records or exact errors.
  Two depth cases check every record in a depth-65,534 chain and LIMIT_EXCEEDED at 65,535.
  The compiler passed all cases without a production change.
- Only the metadata Python recipe sets the default HOST_CC in its environment. A separate
  make target saw `cc` before the fix and an unset variable afterward. The restricted-PATH
  metadata gate passed with both double quotes and an apostrophe in compiler arguments.
- All ten replayed round-3 through round-5 mutants failed runtime assertions (make exit 2).
  They cover region truncation, self-parent and platform selection, both rejected conflict
  values, MAME provenance ties, both omitted conflict flags, quoting and compiler selection.
- Default and quoted-Clang `make test-metadata` each exited 0 with 65 Python tests, 58 PFM1
  vectors, 4,000 seeded iterations and 417,465 checks. Host check and ASan/UBSan each
  exited 0 with the same PFM1 counts, 63 launcher hashes and 18 SDL sessions. The host gate
  also passed both make environment tests. GCC 15 syntax and added-line width checks passed.
- Pinned MIPS/QEMU was not run (no docker). Socket access exited 126. HC1600 timing,
  physical validation, region/clone UI and G03/G04 remain open.

### Q26 fix round 4 (2026-12-08, `q26-metadata-index`, REVIEW)

- At `48687ea` the restricted-PATH make test failed with `/bin/sh: two: command not found`.
  Make now exports `HOST_CC` with its quotes intact. The depth test uses `shlex.split`.
  The new regression passed with a space-bearing define and no `cc` on PATH (exit 0).
- Both rejected-value mutants passed the prior 62 tests. Whole-record comparisons now catch
  rejected parent index 2 (expected 1) and language bit 74 (expected 37). The tests compare
  all five PFM1 fields and check selected, kept and rejected provenance in the sidecar.
- Runtime assertions killed six mutants covering make quoting, both rejected values,
  last-provider MAME selection and omission of either isolated conflict flag.
- Default and quoted-Clang `make test-metadata` each exited 0 with 62 Python tests,
  58 PFM1 vectors, 4,000 seeded iterations and 417,465 checks.
- `make check` and `make test-sanitize` each exited 0 with the same PFM1 counts,
  63 launcher frame hashes and 18 SDL sessions. The host gate also ran the new make test.
  GCC 15 syntax checks passed for both Q26 C files. The added-line width check found zero.
- Pinned MIPS/QEMU was not run (no docker). Docker socket access exited 126. HC1600 timing,
  physical validation, region/clone UI and G03/G04 remain open.

### Q26 fix round 3 (2026-12-08, `q26-metadata-index`, REVIEW)

- Both provider orders select MAME provenance index 0. The real builder and compiler produce
  flags 23 for a resolved parent-only conflict and 17 for a language-only conflict.
  All three mutants passed the prior 60 metadata tests and failed the new runtime assertions.
- The depth-299 test failed with a missing `cc` on PATH. With the Makefile's selected Clang,
  the same gate passed 62 metadata tests and 417,465 PFM1 checks (exit 0).
- `make check` and `make test-sanitize` each exited 0 with 58 PFM1 vectors, 4,000 seeded
  iterations, 417,465 checks, 63 launcher frame hashes and 18 SDL sessions. The default
  `make test-metadata` also exited 0 with 62 Python tests and the same PFM1 counts.
- At `df197d7` the maintainer's pinned QEMU run reported
  `PFM1: 58 vectors, 4000 seeded parity iterations, 417465 checks`. Pinned reruns are pending
  for `ddf0450` and the round-3 head (code at `08d9631`). Docker socket access exited 126.
  HC1600 timing, physical validation, region/clone UI and G03/G04 remain open.

### Q26 fix round 2 (2026-12-08, `q26-metadata-index`, REVIEW)

- The compiler rejects a declared `mame_short_name` conflict with SIDECAR_INVALID (exit 2).
  Two providers matching `a.zip` by short name both declare `a`. The builder selects the
  lowest registry index for their shared value. [Metadata contract](contracts/METADATA.md)
- Item 7 first returned exit 0 for a forged conflict keeping `a` and rejecting `b`.
  The regression covers that conflict both alone and after a valid CRC32 conflict.
- All four item 8 mutants passed the prior metadata suite and failed the new assertions.
  Python compiled a 300-node chain with depth 299. C accepted it and rejected depth 43
  at the same node. Other tests cover the stem of `.hidden.zip`, isolated SHA-1 and CRC32
  conflicts, and file-size rejection before JSON decoding. [PFM1](contracts/PFM1.md)
- Host check and ASan/UBSan each passed 58 vectors, 4,000 seeded iterations, 417,465 PFM1
  checks, 63 launcher hashes and 18 SDL sessions. Python 3.11.11 and 3.14.3 each passed 60
  metadata tests and 284 discovery tests. Desktop build and GCC 15 syntax checks passed.
  These gates exited 0. The line-width check found zero added lines over 100 characters.
- All nine mutations failed at runtime. The five additional mutations admitted a short-name
  conflict at either position, retained the first provenance on a tie, compared only the low
  depth bytes or omitted the CRC32 conflict flag.
- Maintainer pinned QEMU at `df197d7` reported
  `PFM1: 58 vectors, 4000 seeded parity iterations, 417465 checks` under qemu-mipsel.
  Round-2 MIPS/QEMU: not run (no docker). Docker socket access exited 126.
  Device timing, physical validation, region/clone UI and G03/G04 remain open.

### Q26 fix round 1 (2026-12-08, `q26-metadata-index`, REVIEW)

- Builder and compiler share an explicit PFC1 filename-stem rule. Python 3.11.11 and 3.14.3
  produced identical sidecars and compiled either one to the same parent index 0 and depth 1.
- The compiler checks filename tags, declared conflict winners and provenance tie-breaks.
  Build reports the destination selected by its pinned writer. The contracts describe legacy
  regeneration, both byte budgets and view reuse. A generated 79,230,180-byte sidecar built
  successfully and compile returned LIMIT_EXCEEDED. [PFM1](contracts/PFM1.md)
- Host check and ASan/UBSan each exited 0 with 58 PFM1 vectors, 4,000 seeded iterations,
  417,465 checks, 63 launcher hashes and 18 SDL sessions. Both Python versions passed 56
  metadata tests. Python 3.11 discovery passed 280 tests. GCC 15 syntax and added-line width
  checks exited 0, with zero long lines.
- All nine reviewer survivors reproduced at `3225810`. All 39 final mutations failed at
  runtime (23 earlier, 12 reviewer, four additional). Shared C tests now include direct
  empty-message and abc SHA-256 checks.
- Maintainer pinned QEMU at `3225810` ran
  `qemu-mipsel build/metadata-test-mipsel tests/fixtures/pfm1` and reported
  `PFM1: 54 vectors, 4000 seeded parity iterations, 417339 checks`.
  Round-1 pinned MIPS/QEMU: not run (no docker). Socket access exited 126.
  Device timing, physical validation, region/clone UI and G03/G04 remain open.

### Q26 compiled metadata (2026-12-08, `q26-metadata-index`, REVIEW)

- The compiler binds each index to the count and SHA-256 of exact PFC1 bytes. Its C reader
  validates every row and clone edge before exposing constant-time access. Legacy sidecars
  need regeneration. [PFM1](contracts/PFM1.md)
- Initial RED had one failure and five errors in six compiler tests and a missing C header.
  A later symlink/parent-path regression returned success for a protected output alias.
- Host check and ASan/UBSan each passed 417,339 PFM1 checks, including 54 shared vectors,
  4,000 seeded mutations and a 65,535-record chain. Host metadata tests passed 46 cases.
  Python discovery passed 270 tests. The portable launcher link and all 63 frame hashes passed.
  GCC 15 syntax on both C files passed. All these gates exited 0.
- All 23 scratch mutants failed runtime assertions (18 reader and five compiler). The table
  names the first failing vector or test. Source lines refer to the reviewed implementation.

| Mutation | Source line | Killed by |
|---|---|---|
| Limit version width | metadata.c:115 | future11111111111 |
| Treat future as v1 | metadata.c:121 | future2 |
| Ignore digest | metadata.c:130 | digest |
| Compare one digest word | metadata.c:89 | seeded fuzz |
| Pad 56-byte SHA tail in one block | metadata.c:80 | sha56 |
| Accept 65,536 records | metadata.c:178 | record count and maximum depth |
| Allow trailing bytes | metadata.c:178 | trailing |
| Skip last row | metadata.c:184 | flags3 |
| Accept reserved flag | metadata.c:144 | flags0 |
| Accept reserved region | metadata.c:144 | regionbits |
| Ignore unknown region | metadata.c:145 | regionunknown |
| Ignore unknown language | metadata.c:146 | languageunknown |
| Allow missing dangling flag | metadata.c:153 | danglingmissing |
| Allow non-arcade clone | metadata.c:153 | nonarcadeclone |
| Ignore root depth | metadata.c:157 | rootdepth |
| Allow non-arcade parent | metadata.c:159 | parentlast |
| Ignore parent depth | metadata.c:160 | self |
| Drop last language byte | metadata.c:201 | golden |
| Ignore sidecar digest | metadata_index.py:141 | test_binding_and_legacy |
| Resolve ambiguous parent | metadata_index.py:192 | test_conflict_and_ambiguous_parent |
| Drop conflict flag | metadata_index.py:201 | test_conflict_and_ambiguous_parent |
| Reverse language bits | metadata_index.py:198 | test_all_vocabulary_bits |
| Accept parent cycle | metadata_index.py:170 | test_invalid_second_and_cycle |

- Docker socket access exited 126. Pinned MIPS/QEMU, physical validation, G03/G04 integration,
  region/clone UI and licensed DAT conversion remain open. Local commits use the bundle handoff.

### Q15b fix round 8 (2026-12-08, `q15b-apps-list`, REVIEW)

- Finding 21 adds four in-memory PFA1 rows with two, three, four and seven required bits.
  Details checks all nine slot positions for each row, including empty slots and both wraps.
  The 72 frozen frames match `abba28d` byte for byte and retain all 63 base hashes.
- The reviewer's sparse-mask mutant passed the original 15,294 checks. Its first new failure
  was the missing NETWORK.CLIENT label at (224, 281), immediately after INPUT. The clean
  renderer passed 15,840 checks. All 21 earlier survivors, the named mutant and three
  additional grid mutations failed runtime assertions.
- The standalone Applications, launcher and SDL trace targets, host check, sanitizers,
  desktop build and GCC 15 syntax on 11 slice C files exited 0. Host and sanitizers each
  passed 27/27 Applications screen/event pairs, 20 reasons, 1,090 Play checks and 33 SDL runs.
  Both matched all 72 hashes with zero mismatches across 12,000 gaming navigation actions.
- At `abba28d`, the maintainer reported 15,294 Applications checks and 72 frame hashes in
  pinned QEMU, plus passing Ubuntu host and SDL jobs in run 48081095845.
  [QEMU 147529051387][r8-qemu], [host 147529050755][r8-host], [SDL 147529051658][r8-sdl]
  Local Docker exited 126. Round-8 QEMU, physical validation, app execution and grants remain open.

[r8-qemu]: https://github.com/albidev/pocketforge/actions/runs/48081095845/job/147529051387
[r8-host]: https://github.com/albidev/pocketforge/actions/runs/48081095845/job/147529050755
[r8-sdl]: https://github.com/albidev/pocketforge/actions/runs/48081095845/job/147529051658

### Q15b fix round 7 (2026-12-08, `q15b-apps-list`, REVIEW)

- Finding 20 adds same-slot reloads to the existing Details table. The eight fields come from
  `pf_registry_entry`, `app_title`, `draw_details` and the list draw loop. Shared widgets take
  row geometry and focus. Each surviving binding checks the new Details pixels and the focused
  title and state after B.
- Title, ID, version, entrypoint, required capabilities and reason each change independently.
  The ID row keeps ID_MISMATCH. The reason row stays INVALID. Replacing only the directory of
  an INVALID row returns focus to slot 0. A fresh A on slot 2 then opens the new directory.
  OK to DISABLED changes just the required state/reason pair. OK to INVALID and INVALID to OK
  check the directory fallback, cleared or restored manifest fields and the new reason.
- The reviewer's state-change mutant passed all 10,956 old checks. The new OK to INVALID row
  failed `pf_launcher_screen(&state) == PF_SCREEN_APP_DETAILS` on `make test-apps-list`.
  Clean code passed 15,294 checks. All seven reviewer mutants and nine field-specific variants
  failed runtime assertions. The 72-frame fixture matches `02afc32` byte for byte, including
  all 63 base rows.
- `make check`, `make test-sanitize`, the standalone list and SDL targets, the desktop build
  and GCC 15 syntax on all 11 slice C files exited 0. Host and sanitizers each passed 15,294
  Applications checks, 27/27 screen/event pairs, 20 reasons, 1,090 Play checks and 33 SDL runs
  (15 Applications and 18 Play). Each matched 72 frame hashes and reported zero mismatches
  across 12,000 gaming actions.
- At `02afc32`, the maintainer reported 10,956 Applications checks and 72 frame hashes in
  pinned QEMU, with Ubuntu host and SDL green. [Run 48078148811, job 147518583111][q15b-r6-mips]
  Local Docker exited 126. Round-7 QEMU, physical validation, app execution and grants remain open.

### Q15b fix round 6 (2026-12-08, `q15b-apps-list`, REVIEW)

- Six table rows check reloads while Details is open. They cover unchanged and renamed apps
  at the same slot, moves, removal, shrink and growth. A same-slot rename must show the new
  title in Details and on the bound row after B. Existing displaced-row checks still apply.
- The SDL trace checks all five loader states alone and in both catalog argument orders.
  A truncated PFA1 and a future envelope select their distinct error frames. OFF omits the
  index and positions the catalog on either side of the default ROM root ID option.
- RED on each real make target preceded its clean pass. The same-slot mutant closed Details.
  The desktop mutant showed Mode (`f988f4af`) for Invalid App Index (`6e856e17`). On replay
  all six mutants failed runtime assertions, including both stale rows and both lost catalogs.
- The list and SDL targets, `make check`, sanitizers, desktop build and GCC 15 syntax (11 C
  files) exited 0. Host and sanitizers each passed 10,956 Applications checks, 27/27 screen/event
  pairs, 1,090 Play checks and 33 SDL sessions (15 Applications and 18 Play). Each matched all
  72 frozen frames and reported zero mismatches across 12,000 gaming actions. The frame file
  is byte-identical to `953864f` and retains all 63 base rows.
- At `953864f`, pinned CI ran `qemu-mipsel build/test-apps-list-mipsel` and passed 10,669
  Applications checks. [Run 48075609903, job 147510711588][q15b-r5-mips]
  The local Docker command exited 126. Round-6 QEMU, physical validation, app execution and
  grants remain open.

### Q15b fix round 5 (2026-12-08, `q15b-apps-list`, REVIEW)

- Seven READY reloads cover the moved duplicate and empty list, rename and removal in Details,
  both browsing shrinks, and replacement at byte 255. Every overlapping slot must change both
  directory and label. Two scratch fixtures reused one field at slot 1 and failed the respective
  guard. The tests check both fields of every replacement row and the empty list count.
- Two SDL catalog cases (valid and missing index) each run catalog-first and index-first.
  All four visit Applications, return Home and open the populated Gaming Platforms frame.
- RED before GREEN, using the reviewer's four mutants. Both stale-byte mutants returned
  `app.022 / Demo 022` at slot 1 instead of `app.023 / Demo 023`. Both lost-catalog mutants
  reached Mode (`75b6191f`) instead of Platforms (`1a6aca38`). All four failed at runtime.
- The standalone list and trace gates, host check, sanitizers, desktop build and GCC 15 syntax
  checks (11 C files) exited 0. Host and sanitizers each passed 10,669 Applications checks,
  27/27 screen/event pairs, 1,090 Play checks and 25 SDL sessions (7 Applications, 18 Play).
  All 72 frozen frames matched, with 0 mismatches across 12,000 gaming actions. The frame file
  is byte-identical to `dc3480e` and retains all 63 base rows.
- At `dc3480e`, pinned CI passed 10,554 Applications checks under QEMU.
  [Run 48072748607, job 147499634420][q15b-r4-mips]
  Local Docker exited 126. Round-5 QEMU subsequently passed at `953864f`. [CI job][q15b-r5-mips]

### Q15b fix round 4 (2026-12-08, `q15b-apps-list`, REVIEW)

- After a four-to-three shrink, slot 1 opens the replacement directory `app.023`. The stale
  registry mutant opened `app.022` and failed the directory assertion. With a catalog and a
  missing index, the SDL trace reached the Applications error and then Gaming Platforms. The
  catalog mutant reached Mode and failed the Platforms frame assertion. Both mutants were killed.
- `make check desktop`, `make test-sanitize` and both standalone test targets exited 0.
  Host and sanitizer suites each passed 10,554 Applications checks, 27/27 screen/event pairs,
  1,090 Play checks and 24 SDL sessions (six Applications and 18 Play). Each matched all 72
  frames and reported zero mismatches across 12,000 gaming actions. The fixture is byte-identical
  to `8df409f` and retains all 63 base rows. GCC 15 syntax passed for all 11 slice C files.
- The contract, project state and round-3 entry now record 10,554 Applications checks under
  pinned QEMU at `8df409f`. [Run 48070649737, job 147492305103][q15b-r3-mips]
  Local Docker exited 126 before round-4 QEMU could start. Physical validation, app execution
  and grants remain open.

### Q15b fix round 3 (2026-12-08, `q15b-apps-list`, REVIEW)

- Both combined SDL sessions open Applications, return Home and open Gaming. Each checks the
  populated Platforms frame, once per argument order. A four-to-three registry replacement
  keeps row 1 focused and opens Details for the same directory, `app.022`.
- All five code mutants failed runtime assertions. The trace caught both dropped catalogs and
  an empty catalog. The shrink test caught forced last-row focus and a stale four-row view.
  The documentation check also caught a round-2 result attributed to the round-1 checkout.
- `make check` and `make test-sanitize` exited 0. Each passed 10,554 Applications checks,
  27/27 screen/event pairs, 1,090 Play checks and 23 SDL sessions (five Applications, 18 Play).
  All 72 frozen frames matched, including the 63 base rows. Across 12,000 gaming actions,
  the navigation test reported zero mismatches.
- The standalone app list, SDL trace and desktop gaming gates exited 0. Desktop gaming passed
  10 file cases and five read scenarios. The desktop build and GCC 15 syntax on all 11 C files
  changed since the slice base exited 0. The added-line check found zero lines over 100 characters.
- At `1bf999a`, pinned CI ran `qemu-mipsel build/test-apps-list-mipsel` and passed 10,545
  Applications checks. [Run 48068478948, job 147484674564][q15b-r2-mips]
- Local Docker exited 126. Pinned CI at `8df409f` ran `qemu-mipsel build/test-apps-list-mipsel`
  and passed 10,554 Applications checks. [Run 48070649737, job 147492305103][q15b-r3-mips]
  Physical validation, app execution and grants remain open.

[q15b-r2-mips]: https://github.com/albidev/pocketforge/actions/runs/48068478948/job/147484674564
[q15b-r3-mips]: https://github.com/albidev/pocketforge/actions/runs/48070649737/job/147492305103
[q15b-r4-mips]: https://github.com/albidev/pocketforge/actions/runs/48072748607/job/147499634420
[q15b-r5-mips]: https://github.com/albidev/pocketforge/actions/runs/48075609903/job/147510711588
[q15b-r6-mips]: https://github.com/albidev/pocketforge/actions/runs/48078148811/job/147518583111

### Q15b fix round 2 (2026-12-08, `q15b-apps-list`, REVIEW)

- The SDL trace reaches Applications with both `games.pfc` and `--apps-index`. Replacement
  tests distinguish directories at byte 255 and check row 1 and page 1 of 1 after a four-row
  list shrinks to two with row 3 focused. Both EIO cases check the actual read descriptor.
- All four reviewer mutants failed runtime assertions. The combined SDL session caught the
  Mode fallback. The replacement tests caught the prefix match and the focus reset. Both EIO
  cases caught the leaked descriptor.
- `make check` and `make test-sanitize` exited 0 with 10,545 Applications checks, 27/27
  screen/event pairs, 20 reasons and 94 distinct malformed indexes across 128 attempts each.
  Each passed 10 file cases, five read scenarios, 1,090 Play checks and 22 SDL sessions
  (four Applications and 18 Play). All 72 frozen frames matched, including the 63 base frames.
  Both suites reported zero mismatches across 12,000 gaming actions.
- `make desktop` and GCC 15 syntax on all 11 C files changed since the slice base exited 0.
  The added-line check found zero lines over 100 characters.
- Pinned run 48065875660 passed 10,512 checks at `a1bd7f1`. Local Docker exited 126.
  At the round-2 tip, pinned CI passed 10,545 checks. Physical validation, app execution and
  grants remain open. [Round 1 job][q15b-mips] and [round 2 job][q15b-r2-mips]

[q15b-mips]: https://github.com/albidev/pocketforge/actions/runs/48065875660/job/147475638864

### Q15b fix round 1 (2026-12-08, `q15b-apps-list`, REVIEW)

- The MIPS stack-frame loop now includes widgets at `-O0`, `-O2` and `-Os`.
  The SDL dummy driver checks the desktop option, second-page focus after Back, the omitted
  option and a missing index. Replacement tests follow a renamed app by directory and select
  the first remaining row when its directory disappears.
- Host `make check` and `make test-sanitize` exited 0 with 10,512 Applications checks each,
  27/27 screen/event pairs, 20 reasons, 10 file cases and five injected read scenarios.
  The tests counted 94 distinct malformed indexes across 128 corruption attempts. Both gates
  matched all 72 frames and reported zero mismatches across 12,000 gaming actions, 1,090 Play
  checks and 21 SDL sessions (three Applications, 18 Play).
- `make desktop` and GCC 15 syntax on all 11 C files changed since the slice base exited 0.
  `test-desktop-frames` compiled the three desktop sources at three optimization levels.
  The portable launcher linked. The added-line check found zero lines over 100 characters.
- All seven reviewer mutants failed runtime assertions. The SDL trace caught the omitted index.
  The replacement test caught stale metadata and last-row fallback. Loader tests caught
  truncation on a short read, skipped EINTR retry, the initial-size cap and parent-link rejection.
- The maintainer reported
  `q15b r1 check=0 san=0 desk=0 gcc15=0 mips=0 long=0 status=0 head=525c26d`.
  Pinned CI run 48062893548 ran `qemu-mipsel build/test-apps-list-mipsel` with 10,461 checks.
  At the round-1 tip `a1bd7f1`, pinned run 48065875660 passed 10,512 Applications checks.
  Device validation, app execution and grants remain open.

### Q15b — Applications list and Details (2026-12-08, `q15b-apps-list`, REVIEW)

- Applications accepts an opened PFA1 or a classified failure. Details binds the directory,
  shows manifest fields, state, reason and required capabilities, and explains disabled Launch.
  Desktop accepts an optional `--apps-index PATH`. [Registry](contracts/APP_REGISTRY.md)
- RED on the base produced three unknown screen names and one rejected desktop option.
  Two further widget assertions exposed overflow and stale-index paging at UINT32_MAX.
- Host check and ASan/UBSan each passed 10,461 app checks, 27/27 screen/event pairs, all
  20 reasons and nine desktop index cases. The two-row golden underwent 128 corruption attempts
  producing 94 distinct malformed indexes by byte offset. The CLI generated the 128-row,
  107,528-byte index. The portable link passed. The suites retained
  all 63 base hashes and added nine PNG-reviewed frames. Gaming passed 12,000 navigation
  actions with zero mismatches, 1,090 Play checks and 18 SDL sessions per suite.
- Desktop, GCC 15 syntax on ten changed C files, nine host compilations in `test-desktop-frames`
  and 252 Python tests passed. No added lines exceeded 100 characters. The maintainer later
  verified pinned QEMU at `525c26d` (see fix round 1). Device validation, launch and grants
  remain open.
- All 19 compiled scratch mutants failed runtime assertions. `label` checks rendered pixels
  against expected glyphs. The table gives production line numbers at `f5f856e`.

| Mutation | File:line | Killed by |
|---|---|---|
| Ignore directory on restore | launcher_apps.c:35 | test_identity |
| Keep stale Details | launcher_apps.c:40 | test_identity |
| B skips the list | launcher_apps.c:67 | test_identity |
| Y opens Details | launcher_apps.c:73 | test_navigation |
| R1 pages backward | launcher_apps.c:80 | test_navigation |
| Drop last page row | launcher_apps.c:147 | test_content / label |
| Invalid row uses name | launcher_apps.c:89 | test_content / label |
| Wrong runtime reason | launcher_apps.c:12 | test_content / label |
| Wrong state label | launcher_apps.c:9 | test_content / label |
| Omit network requirement | launcher_apps.c:108 | test_content / label |
| Show every capability | launcher_apps.c:109 | test_content / label |
| Enable Launch footer | launcher_apps.c:123 | test_content |
| Label launch as ready | launcher_apps.c:22 | test_content / label |
| Invalid becomes unavailable | launcher_apps.c:137 | test_errors / label |
| Move row summary edge | launcher_apps.c:155 | test_content / label |
| Drop overflow byte | desktop_apps.c:21 | test_apps_files |
| Skip descriptor type | desktop_apps.c:20 | test_apps_files |
| Accept symlink leaf | desktop_apps.c:13 | test_apps_files |
| Lose future version status | desktop_apps.c:37 | test_apps_files |

### Q27 fix round 7 (2026-12-08, `q27-sample-app`, REVIEW)

- The headless runner writes frame hashes with `printf` and calls `fflush` after BACK or
  input exhaustion. All three tests observed exit 1 and empty stderr with stdout opened
  read-only. A test-only entry point disables buffering to make the frame write fail immediately.
- Both reviewer mutants passed the old `make test-sample`. On the revised target they
  returned 0 and failed `flush_input_end` and `immediate_printf`. Ignoring the flush error
  after BACK failed `flush_app_exit`. Early BACK failed the run-result check. All 21 replay
  mutants, including 9→17, failed the delivered-action check. All 25 mutants compiled.
- At `7c16177`, `make check` passed 246 Python tests. Host and sanitizer suites passed
  3 stdout error paths, 9/9 continuing actions, 12/12 lifecycle phase/events, 595 poll pairs
  and 14 SDL key bindings. Both suites matched 16 sample and 63 launcher hashes. Both frame
  fixtures match `7f94d27` byte for byte. The check, sanitizer, sample, sample-desktop and
  desktop targets and GCC 15 syntax checks on all seven Q27 C files exited 0.
- The maintainer reported that pinned QEMU passed at `7f94d27` in CI run 48077154907,
  [job 147515065538][q27-r6-qemu]. Local Docker socket access exited 126. Round-seven QEMU,
  physical execution and the wider D03 workflow remain open.

[q27-r6-qemu]: https://github.com/albidev/pocketforge/actions/runs/48077154907/job/147515065538

### Q27 fix round 6 (2026-12-08, `q27-sample-app`, REVIEW)

- Each token in `UDLRABY<>` has a one-action run. For BACK the probe receives PF_BACK,
  keeps running, presents the second draw (hash `ebee7337`) and stops on input exhaustion.
  The early-BACK mutant passed both old sample targets and failed the new run-result check.
  Removing B from the coverage table failed the token-list check.
- With a closed stdout pipe, the host runner terminated by SIGPIPE (Python return code -13)
  with empty stderr. Ignoring SIGPIPE in a scratch build failed the new assertion with exit 1.
  The read-only stdout case still checks exit 1 when the final flush returns an error.
- The two 35-action runs distinguished all 595 poll pairs. All 21 separately compiled
  stale-action replays, including 9→17, failed the delivered-action assertion at presentation.
  All 24 round-six mutants were killed at runtime.
- `make check`, `make test-sanitize`, `make test-sample` and `make test-sample-desktop`
  exited 0. Host check ran 246 Python unit tests. Host and sanitizer suites passed 9/9
  continuing actions, 12/12 lifecycle phase/events, six exit scenarios and 14 SDL bindings.
  Both fixtures (16 sample and 63 launcher hashes) match `64bef38` byte for byte.
  The desktop build and GCC 15 syntax check exited 0.
- At `64bef38`, CI run 48074318245 passed the pinned SDK cross-build and QEMU step in
  [job 147505133688][q27-r5-qemu]. Local Docker socket access exited 126. Round-six QEMU,
  physical execution and the wider D03 workflow remain open.

[q27-r5-qemu]: https://github.com/albidev/pocketforge/actions/runs/48074318245/job/147505133688

### Q27 fix round 5 (2026-12-08, `q27-sample-app`, REVIEW)

- Two 35-action runs send the low and high base-eight digits of each zero-based poll index.
  The self-check compares all 595 pairs. Both runs check the delivered action at presentation,
  reach poll 36 and finish STOPPED after input ends.
- The round-four test accepted a 9→17 replay. The revised test failed at `present:187`
  with that mutant. Making polls 9 and 17 identical in both sequences failed the pair check
  at `test_long_runs:299` in scratch. Each binary exited 1 and `make test-sample` exited 2.
- All seven named replays (24→33, 1→33, 9→34, 16→32, 18→34, 20→35 and 9→17) failed
  at `present:187`. The exhaustive sweep separately compiled and ran all 595 substitutions at
  `sdk/src/app.c:60`. All 595 binaries exited 1 at that same presentation check.
- At `a55b835`, `make test-sample`, `make check` and `make test-sanitize` exited 0.
  Host check ran 246 Python tests. Host and sanitizer suites passed 12/12 lifecycle phase/events,
  nine actions, six exit scenarios and 14 SDL key bindings. All 16 sample and 63 launcher hashes
  matched. Both fixture files are byte-identical to `3da9719`.
- The desktop build and GCC 15 syntax check exited 0. Docker socket access exited 126.
  The pinned MIPS/QEMU run for this revision, physical execution and wider D03 remain open.

### Q27 fix round 4 (2026-12-08, `q27-sample-app`, REVIEW)

- The 35-poll sample test uses five actions in polls 1–31. Polls 32–35 each introduce one of
  the four remaining actions. All 130 comparisons with earlier polls differ at this boundary.
- The test at `d8c0906` accepted a replay of poll 24 at poll 33. With the new sequence,
  `make test-sample` failed at `present:186` for replays 24→33, 1→33 and 9→34. All three
  mutants compiled and exited 1 at that assertion (make exit 2).
- On production code, `make test-sample`, `make check` and `make test-sanitize` exited 0.
  Host check ran 246 Python tests. Host and sanitizer suites passed 12/12 lifecycle phase/events,
  nine actions, six exit scenarios and 14 SDL key bindings. All 16 sample and 63 launcher hashes
  matched. Both fixture files are byte-identical to `d8c0906`.
- The desktop build and GCC 15 syntax check exited 0. Docker socket access exited 126.
  The pinned MIPS/QEMU rerun, physical execution and the wider D03 workflow remain open.

### Q27 fix round 3 (2026-12-08, `q27-sample-app`, REVIEW)

- The 35-action test checks each handled action at its presentation, with five distinct
  actions at polls 31–35. Replaying poll 32 at poll 33 passed the old test and failed the new
  assertion. Reusing the first action at poll 32 and truncating the action at poll 34 also
  failed that assertion. All three mutants compiled and failed at runtime.
- Host check passed 246 Python tests, 16 sample frames, 63 launcher hashes and 12/12 lifecycle
  phase/events. The SDL suite matched the 16 frames at both sizes and passed all 14 bindings.
  ASan/UBSan passed the same frame, lifecycle and SDL checks. The desktop build and GCC 15
  syntax check passed. Both frame fixtures match `4d6b69e`.
- CI run 48068273447 passed on `bd87256`, the PR merge of `4d6b69e` into `97f7d40`.
  [QEMU job 147483956520][q27-r3-qemu] passed the pinned SDK gate.
  [SDL job 147483956328][q27-r3-sdl] passed the sample with and without sanitizers.
  Local Docker socket access exited 126. Physical execution and the wider D03 workflow remain open.

[q27-r3-qemu]: https://github.com/albidev/pocketforge/actions/runs/48068273447/job/147483956520
[q27-r3-sdl]: https://github.com/albidev/pocketforge/actions/runs/48068273447/job/147483956328

### Q27 fix round 2 (2026-12-08, `q27-sample-app`, REVIEW)

- The SDK test dispatches 35 actions and checks 36 presentations, 36 polls and STOPPED.
  The SDL harness checks cached pixels on expose and exit 1 on wait failure. The CLI test
  checks exit 1 and empty stderr when the last flush reaches a read-only stdout descriptor.
  All four reviewer mutants failed runtime assertions.
- Host check and ASan/UBSan exited 0. Both passed 16 sample frames, 63 launcher hashes,
  12/12 lifecycle phase/events, nine actions, six exit scenarios and all 14 SDL key bindings.
  Host check ran 246 Python tests. The desktop builds and GCC 15 checks on six C files exited 0.
  The width check found zero added lines over 100 characters.
- At `acbb4da` the [pinned CI job][q27-mips] verified all 13 toolchain lock entries and ran
  both static mipsel binaries, `headless` and `sample-test`, under `qemu-mipsel`. The shared
  16-frame fixture matched. The lifecycle suite passed 12/12 phase/events.
- The round-2 MIPS dry run includes the scoreboard in the 4 KiB frame sweep at all three
  optimization levels. Docker exited 126 on socket access. The [pinned CI job][q27-r3-qemu]
  subsequently passed on `bd87256`. Physical execution and wider D03 remain open.

[q27-mips]: https://github.com/albidev/pocketforge/actions/runs/48065347856/job/147473845595

### Q27 fix round 1 (2026-12-08, `q27-sample-app`, REVIEW)

- The SDK now initializes, dispatches and presents frames for both backends. Ten loop cases
  cover input exhaustion at 0, 1 and 4 actions, app exit, presentation and input failures.
  Both public entry points reject re-entry from app, presentation and input callbacks.
- Host check and ASan/UBSan exited 0. Both passed 16 sample golden frames, 12/12 lifecycle
  phase/events, nine actions, six exit scenarios, nine rejected scripts and 63 launcher hashes.
  Host check passed 246 Python tests and the portable launcher link.
- The SDL-enabled CI job now builds the sample and runs its normal and sanitizer tests.
  Local SDL checks passed 14 key bindings, repeat rejection, Quit, window close and an
  800×480 resize with two 80-pixel black bars. The native and double-size PNGs show the
  LEFT/RIGHT hint. Scoreboard frames 1–16 changed. All launcher fixture rows stayed identical.
- The desktop build and GCC 15 syntax checks on six C files exited 0. The width check found
  zero added lines over 100 characters. All 18 behavioral mutants failed at runtime.
  Assigning RUNNING in the invalid-action branch was equivalent for every valid entry phase.
- The maintainer verified desktop and pinned QEMU at `89e9198` (see below). Docker socket
  access exited 126 here. The pinned rerun and hosted SDL CI subsequently passed at `acbb4da`.
  Device execution and the wider D03 workflow remain open.

### Q27 — SDK sample (2026-12-08, `q27-sample-app`, REVIEW)

- One scoreboard implements the v0 app callbacks. SDL and the scripted headless runner draw
  into the same logical surface format. [SDK guide](SDK.md) and [app contract](contracts/APP.md).
- Host check and ASan/UBSan exited 0. Each passed 16 sample hashes, 12/12 lifecycle phase/events,
  nine actions, six exit scenarios, seven invalid scripts and the 32/33-byte boundary.
  SDL readbacks matched all 16 frames at 640×480 and 1280×960. All 63 launcher hashes passed
  with zero changed or added launcher fixture rows. Host check passed 246 Python tests.
- Sample and launcher desktop builds and GCC 15 syntax on all six changed C files exited 0.
  All 19 compiled scratch mutants failed runtime checks in lifecycle, input, scoring or drawing.
- Docker exited 126 on socket access before QEMU started. The pinned mipsel run, A02 physical
  execution and wider D03 workflow gates were open at local handoff.
- The maintainer subsequently reported the pinned gate at `89e9198`:
  `q27 r1 check=0 san=0 desk=0 gcc15=0 mips=0 long=0 status=0 head=89e9198`.
  `test-sdk-mipsel` ran `qemu-mipsel build/test-sample-mipsel/headless` and `sample-test`
  against the shared golden. It printed `sample golden: 16 frames` and
  `sample lifecycle: 12/12 phase/events, 9 actions, 6 exit scenarios`.
  CI run 48062769476 passed the same pinned gate. A02 is desktop + QEMU verified at that head.
  Device execution and wider D03 remain open.

Before implementation, the lifecycle probe exited 1 when the initial call failed to return
DRAWN. Each mutant below compiled with warnings as errors and then failed the named runtime test.

| Mutant | File and line | Killed by |
|---|---|---|
| Return INVALID on re-entry | app.c:6 | record |
| Return INVALID after exit | app.c:9 | test_lifecycle |
| Permit a second init | app.c:11 | test_lifecycle |
| Accept PF_ACTION_COUNT | app.c:14 | test_lifecycle |
| Forward UP for every action | app.c:20 | test_lifecycle |
| Honor only exit value 1 | app.c:24 | test_lifecycle |
| Set RUNNING on exit | app.c:25 | test_lifecycle |
| Skip draw | app.c:28 | expect_trace |
| Increment a saturated score | sample.c:18 | test_scoreboard |
| Increment player one regardless of focus | sample.c:19 | test_scoreboard |
| Page Next selects the first player | sample.c:29 | test_scoreboard |
| Shift score right by one pixel | sample.c:54 | test_full_score_draw |
| Hide the full-score reason | sample.c:58 | test_full_score_draw |
| Accept an extra argument | headless.c:33 | extra |
| Accept a prefix before an unknown token | headless.c:22 | unknown_second |
| Truncate a 33-byte script | headless.c:18 | too_long |
| Swap U and D | headless.c:12 | test_golden_frames |
| Print a hash on exit | headless.c:45 | exit_suffix |
| Map Z to UP | desktop.c:13 (sample) | desktop `cmp` at frame 5 |

### Q15c fix round 7 (2026-12-08, `q15c-package-manager`, REVIEW)

- Eight real v2 to v3 update interruptions covered both journal phases (`ready`, `committed`),
  both hidden generations (displaced v2, retained v1) and both faults (extra file, mode 0600
  on `package.json`). Each recovery returned `STATE_INVALID` and preserved the full tree,
  including the journal, index and save. Repair allowed recovery and rollback to indexed v2.
  [Recovery guards](Q15C_RECOVERY_TESTS.md)
- Both reviewer mutants returned `RECOVERED` on damaged displaced packages. Each failed two
  assertions on the package target (exit 2). The early journal write separately failed all four
  ready-phase snapshot comparisons. Production code at `cb90817` passed all eight rows.
- Of 27 mutants replayed, 26 failed runtime assertions. Only `r2-eager-packages-in-cli`
  survived (package exit 0). Moving the import to CLI startup still passed the missing-fcntl
  check because the package manager imports fcntl when taking the target lock.
- macOS check and sanitizer exited 0 with 63 frame hashes, 1,090 Play checks and 18 SDL runs
  each. Check ran 336 Python tests with two Linux skips. Package exited 0 with 80 passes,
  two skips and 9/9 phase and live-generation pairs. Deploy exited 0 with 49 passes.
  Current-head Ubuntu ext4 and pinned MIPS/QEMU await CI. Local Docker denied socket access.
  FAT/exFAT, device storage strategy, Q10/Q21 coordination and physical durability remain open.

### Q15c fix round 6 (2026-12-08, `q15c-package-manager`, REVIEW)

- At `eaf9291`, the maintainer reported strict ext4 green on Ubuntu push run 48079840260,
  job 147524576118, and PR run 48079856825, job 147524634541. Pinned MIPS/QEMU also passed.
  [Push job][r6-push] and [PR job][r6-pr].
- Aborted recovery reported `IO_ERROR` after journal unlink and `NOTHING_TO_RECOVER` on retry.
  Checksummed ABI 2.0.0 and runtime 0.1.1 packages were refused on dry run and apply.
  Rollback refused a retained descriptor at 0600 and preserved both generations and the save.
- A full-tree assertion exposed an early journal write on recovery of a damaged backup.
  Recovery now checks the displaced generation and backup before promoting a ready journal.
  The original refusal and the premature-commit mutant both failed that snapshot assertion.
- The [guard and sync tables](Q15C_RECOVERY_TESTS.md) cover 60 package and 63 deploy guards.
  The syscall matrix exercised 285 package transaction and 76 package recovery EIO rows,
  plus 48 deploy apply and 22 deploy recovery rows. Another 686 rows injected EIO on each side
  of rename, exchange, replacement or deletion. The package phase matrix passed 9/9.
- All 11 round-four through round-six survivors failed runtime assertions on the package target.
  Six additional mutations failed, including the early journal write, ignored journal unlink,
  bootstrap cleanup and deploy's activation-unlink sync.
- macOS check and sanitizer exited 0 with 63 frame hashes, 1,090 Play checks and 18 SDL runs.
  Check ran 336 Python tests with two Linux skips. Package exited 0 with 80 passes and those
  two skips. Deploy passed 49/49. The fixture target passed both planted-link invocations.
  Current-head Ubuntu ext4 and pinned MIPS/QEMU await CI. Local Docker denied socket access.
  FAT/exFAT, device storage, Q10/Q21 coordination and physical durability remain open.

### Q15c fix round 5 (2026-12-08, `q15c-package-manager`, REVIEW)

- At `dfa4c6c`, the maintainer verified both strict ext4 tests with zero skips on Ubuntu for
  [push job 147512870663][r5-push] and [PR job 147512921820][r5-pr]. These runs exercised
  immutable and append-only saves. The [pinned MIPS/QEMU job 147512921111][r5-mips] passed.
- CI now allocates its image and mountpoint in a fresh mode-0700 directory. The old path
  selected a planted symlink. Two unprivileged setup invocations preserved the outside sentinel.
  Cleanup stubs covered three setup outcomes. [Packages](contracts/PACKAGES.md)
- Injected EIO at staged executable, manifest and descriptor syncs, and after deleting purge
  data, a retired tree and an aborted stage. All six cases checked generation bytes and modes,
  journal state, index rows and saves before and after retry. One-record and zero-byte
  payload installs passed, including registry discovery.
- All five round-five package mutants and both round-four sync survivors failed runtime
  assertions on the package target. Replaying all ten unconditional sync faults brought the
  total to 15 distinct package mutants killed. The omitted Linux loader separately failed
  the pointer check with a simulated libc export on macOS.
- Mac host check exited 0 with 314 Python tests (two Linux skips). Package and deploy gates
  exited 0 with 65 passes plus those two skips, and 42 passes respectively. The package suite
  exercised 84 transaction seams, six recovery seams and 9/9 journal state pairs. Host and
  sanitizer gates exited 0 with 63 frame hashes, 1,090 Play checks and 18 SDL runs each.
- Round-five Linux ext4 and pinned MIPS/QEMU await CI. The local Docker socket denied access.
  FAT/exFAT, device storage strategy, physical durability and Q10/Q21 coordination remain open.

### Q15c fix round 4 (2026-12-08, `q15c-package-manager`, REVIEW)

- A repeated target sync failure left the published root empty and the save intact. Install
  succeeded once the fault cleared. A failed recovery sync retained the complete retirement,
  journal and save. The next recovery returned `RECOVERED`. [Packages](contracts/PACKAGES.md)
- The trace recorded EIO at all ten direct sync calls. Each corresponding ignore-error mutant
  failed the runtime test below. Line numbers refer to `src/pocketforge/packages.py` at `6456329`.

| Line | Sync after | Covering test |
|---|---|---|
| 312 | Staged file chmod | `test_staged_file_mode_sync_failure` |
| 387 | Tree deletion | `test_all_crash_seams` |
| 392 | Journal unlink | `test_all_crash_seams` |
| 416 | Prior backup retirement | `test_all_crash_seams` |
| 420 | Inferred retirement | `test_recovery_syncs_retirement_without_displaced_active` |
| 423 | Backup rename | `test_all_crash_seams` |
| 429 | Inferred backup rename | `test_recovery_syncs_backup_before_retired_unlink` |
| 438 | Already absent purge data | `test_committed_purge_syncs_absent_data_before_forget` |
| 454 | Published root on retry | `test_retry_syncs_published_root_before_journal` |
| 477 | Activation | `test_all_crash_seams` |

- Ubuntu CI now runs the loader and flagged-save tests on a disposable ext4 loopback fixture.
  Setting `PF_REQUIRE_LINUX_FLAGS=1` on macOS produced two failures. The default produced two
  skips. Removing the statx loader failed `test_native_statx_loader` with a simulated Linux
  libc export. Workflow YAML parsing and both shell syntax checks exited 0.
- macOS host check exited 0 with 310 Python tests, including two Linux skips. The package gate
  exited 0 with 61 passes, two skips, 84 transaction seams, six recovery seams and 9/9 state
  pairs. The Q13 deploy gate exited 0 with all 42 passes. Host and sanitizer gates exited 0
  with 63 frame hashes, 1,090 Play checks and 18 SDL runs each.
- The real Linux flag run awaits CI. Docker socket access failed (126) before MIPS/QEMU ran.
  FAT/exFAT, device storage strategy, physical durability and Q10/Q21 coordination remain open.

### Q15c fix round 3 (2026-12-08, `q15c-package-manager`, REVIEW)

- Repairing a confirmed manager-owned legacy root with `chmod 700`, recovery and reinstall
  produced one OK index row and preserved the save. [Package contract](contracts/PACKAGES.md)
- Recovery now syncs a visible retirement before unlinking files when install displaced no
  active generation. Retrying after a failed target sync now syncs the target before journaling.
- macOS host check exited 0 with 309 Python tests (two Linux-only skips). The package gate
  exited 0 with 60 passes and those two skips, 84 transaction seams, six recovery seams and
  9/9 recovery state pairs. The Q13 deploy gate exited 0 with 42 passes (41 original tests).
  Host and sanitizer gates exited 0 with 63 frame hashes, 1,090 Play checks and 18 SDL runs each.
- Both omitted syncs failed syscall-order assertions. Removing the native loader failed the
  pointer assertion with a simulated Linux libc export on macOS. Real BSD flags passed.
  The new native loader check and real Linux immutable and append-only tests await Linux.
- Round-two Ubuntu and pinned MIPS/QEMU passed at `bf76ae9` (see jobs below). Local Docker
  denied socket access (126) for round three. FAT/exFAT, device storage strategy, physical
  durability and Q10/Q21 coordination remain open.

### Q15c fix round 2 (2026-12-08, `q15c-package-manager`, REVIEW)

- A first install publishes a mode-0700 package root. Recovery distinguishes an absent journal
  from an inaccessible lookup. Five first-install mkdir interruptions recovered and reinstalled.
- A claimant now stops rollback before it can cancel a committed purge. Recovery completed the
  original purge after the refusal. macOS preflight refused immutable and append-only saves.
  Linux flag checks used synthetic statx results. [Package contract](contracts/PACKAGES.md)
- Recovery synced the inferred backup rename before the first retired-file unlink. On first
  install, the package-root and target syncs preceded the first journal write.
- Host check exited 0 with 304 Python tests, including 57 package tests. Full discovery passed
  310 tests. The deploy gate exited 0 with all 41 original tests and one new regression.
  Package tests covered 84 transaction seams, six recovery seams and 9/9 recovery state pairs.
  Host and sanitizer gates exited 0 with 63 frame hashes, 1,090 Play checks and 18 SDL runs each.
- All 12 code mutants failed runtime assertions, including both reviewer survivors. The missing
  CI citation failed the separate documentation check. The added-line length gate found zero.
- Ubuntu and macOS exchange and the pinned MIPS SDK passed at `a8247d4`. [CI run][q15c-ci]
  At `bf76ae9`, CI run 48070815624 passed [Ubuntu job 147492887774][q15c-r2-host] and
  [pinned MIPS/QEMU job 147492888184][q15c-r2-mips]. Real Linux inode flag checks remain open.
  FAT/exFAT, device storage strategy, physical durability and Q10/Q21 coordination remain open.

### Q15c fix round 1 (2026-12-08, `q15c-package-manager`, REVIEW)

- Recovery repairs mode-000 directories in an aborted stage. Purge checks removal permissions
  before detaching, syncs the data parent on retry and allows software rollback if deletion fails.
- Install checks Q15a ID claims. Package commands report missing host locking and unsupported
  atomic exchange. An open directory handle can lose v1 files after v3 reclaims v1.
  [Package contract](contracts/PACKAGES.md)
- Host check exited 0 with 294 Python tests, including 48 package and 41 unchanged deploy tests.
  Full Python discovery passed 300. Tests checked 84 transaction and six recovery seams against
  expected generations, file bytes and modes, data and hidden entries. All 9/9 state pairs passed.
  The host and sanitizer gates exited 0 with 63 launcher hashes, 1,090 Play checks, 18 SDL runs,
  9,022 runtime assertions and 2,588 transport assertions each.
- All 11 reviewer mutation variants and the maintainer's backup-alias replay failed runtime
  assertions. The maintainer's edit matches the reviewer's backup-hardlink mutant. The added-line
  length check found zero over 100 characters. No C or desktop sources changed.
- The local Docker socket denied access (exit 126). Subsequent CI at `a8247d4` passed the real
  update/rollback tests on Ubuntu via `renameat2`
  and macOS via `renamex_np`, plus the pinned MIPS SDK job. FAT/exFAT, device strategy and
  physical durability remain open. A05/W07 stays open. [CI run][q15c-ci]

[r6-push]: https://github.com/albidev/pocketforge/actions/runs/48079840260/job/147524576118
[r6-pr]: https://github.com/albidev/pocketforge/actions/runs/48079856825/job/147524634541
[r5-push]: https://github.com/albidev/pocketforge/actions/runs/48076525496/job/147512870663
[r5-pr]: https://github.com/albidev/pocketforge/actions/runs/48076539889/job/147512921820
[r5-mips]: https://github.com/albidev/pocketforge/actions/runs/48076539889/job/147512921111
[q15c-ci]: https://github.com/albidev/pocketforge/actions/runs/48067329540
[q15c-r2-host]: https://github.com/albidev/pocketforge/actions/runs/48070815624/job/147492887774
[q15c-r2-mips]: https://github.com/albidev/pocketforge/actions/runs/48070815624/job/147492888184

### Q15c — host package transactions (2026-12-08, `q15c-package-manager`, REVIEW)

- Install, update, rollback and remove verify exact package trees on marked host targets.
  Native directory exchange keeps the public ID continuously resolvable during replacement.
  Uninstall retains one rollback package and keeps app data unless purge is explicit.
  [Package contract](contracts/PACKAGES.md)
- Before implementation the package import failed, then the CLI rejected `apps-install`.
  Further RED cases exposed backup deletion after corruption, a hard-linked input alias,
  a non-boolean purge and an inaccessible new directory under umask 0777.
- `make check` exited 0 with 284 Python tests, including 38 package tests and 41 deploy tests.
  Full Python discovery passed 290 tests. The package tests exercised 64 interrupted transaction
  calls, four interrupted recovery calls and all 9/9 journal phase and live-generation pairs.
  Dry-run tree snapshots matched, and interrupted updates indexed as one complete OK version.
- Host and sanitizer gates both passed 63 launcher hashes, 1,090 Play checks, 18 SDL sessions,
  9,022 runtime assertions and 2,588 transport assertions. The sanitizer gate covers native code.
  No C or desktop sources changed. The added-line length check found zero over 100 characters.
- All 22 scratch mutants failed runtime assertions. Line numbers refer to `packages.py`.

| Mutant | Line | Killing test |
|---|---|---|
| Accept future v1 grammar | 51 | test_descriptor_envelope |
| Accept 129 rows | 56 | test_count_bound |
| Count path characters | 64 | test_utf8_path_bound |
| Allow oversized file | 66 | test_file_bound |
| Allow oversized total | 74 | test_total_bound |
| Ignore sha-256 | 103 | test_size_and_digest_both_positions |
| Permit unknown mode | 70 | test_row_grammar_both_positions |
| Ignore extra entries | 88 | test_inventory |
| Ignore missing references | 139 | test_manifest_binding_and_references |
| Allow unsorted rows | 74 | test_reserved_alias_and_order |
| Stage on dry run | 422 | test_dry_runs_and_invalid_bytes_write_nothing |
| Allow downgrade | 417 | test_semver_order_and_noop |
| Purge by default | 445 | test_update_rollback_remove_and_purge |
| Skip staged reread | 283 | test_reverify_staged_generation |
| Allow active input alias | 410 | test_installed_input_alias |
| Accept stale committed state | 476 | test_live_digest_by_journal_phase |
| Allow full registry | 193 | test_index_capacity_and_spelling |
| Ignore target lock | 166 | test_all_entry_points_under_lock |
| Replace exchange with three renames | 383 | test_public_directory_at_every_rename |
| Ignore byte count | 103 | test_size_and_digest_both_positions |
| Accept disabled marker | 23 | test_disabled_marker_and_manifest_required |
| Delete backup before verification | 345 | test_recover_preserves_unexpected_backup |

- The Docker socket denied access (exit 126). Pinned MIPS/QEMU, Linux exchange and physical
  validation remain open. Package signing and app-data migration remain undecided.
  A05/W07 remains open. Worktree index locking was denied, so the commits use the bundle handoff.

### Q24 merged — wave 1 complete (2026-12-08, `main` `4fdd710`, DONE host)

- PR #36 merged with a merge commit (`4fdd710`, head `ea4fc04`) after review rounds 1-4, fix
  rounds 1-4 and the maintainer's mutant replay on every fix tip. Round 4 had minor items only;
  fix round 4 resolved them and no round-5 review ran (same rule as Q21 and Q25).
- Maintainer replay on `0d06c2c`: 1,090 Play checks and 18 SDL dummy-driver sessions; 7/7
  mutants (blocking map open, missing regular-file check, ignored or foreign window close,
  two-digit path offset, skipped drain after cancel, extra failed-Play trace) failed tests.
- Merge head `ea4fc04`: `make check`, `test-sanitize`, `desktop`, GCC 15 syntax and pinned-image
  `make test-sdk-mipsel` exited 0; all 16 required CI rows passed.
- Still open: Q14 physical launch and return, stock emulator arguments, G08 save
  compatibility, every physical validation. Q24 is host-tested and QEMU-tested (portable Play
  cases) only.

### Q24 — fix round 4 (2026-12-08, `q24-play-details`, REVIEW)

- Both PFEM readers open without waiting for a FIFO writer, check the descriptor type and
  report IO for non-regular files. Before the fix each reader hit the three-second FIFO alarm.
  With the fix, desktop startup logs IO for FIFO and directory arguments. [Play](contracts/PLAY.md)
- A close for the launcher window cancels active Play and exits the main loop. With synthesized
  Quit disabled, the old Play loop timed out and the old main loop presented another frame.
  A foreign window close during Play preserves the running game.
- The cancellation clock queues owned input at its second sample. The trace checks release
  before launcher completion, the full sequence of lines through EOF and persisted history.
  The portable launcher test checks the exact nested UTF-8 ROM path for SNES system ID 12.
- Host check and ASan/UBSan each exited 0 with 1,090 Play checks, 15 PFEM parity vectors,
  72 status/result pairs, 8/8 state/events, 20/20 disabled routes and four direct Q21 cases.
  The 18 SDL sessions covered six successes, three cancellations, four timeouts, one failed exit,
  three rejected maps and one main-loop close. Both suites passed 63 launcher hashes,
  9,022 Q10 assertions and 106 Q21 scenarios. Host check passed 246 Python tests, six desktop
  frame compilations and the portable launcher link. Portable mode on host passed 646 checks.
  Desktop and GCC 15 syntax on all four changed C files exited 0.
- Ten distinct scratch mutants failed at runtime. The blocking C open was tested twice.

| Mutant | Source line | Killed by |
|---|---|---|
| Blocking C open | desktop_play.c:43 | test_maps and SDL FIFO alarms |
| Blocking Python open | emulator.py:132 | play_fixture.generate FIFO alarm |
| Skip regular-file check in C | desktop_play.c:53 | test_maps, CORRUPT for FIFO |
| Skip regular-file check in Python | emulator.py:133 | play_fixture.generate, CORRUPT for FIFO |
| Ignore launcher close in Play | desktop.c:56 | SDL PLAY_CLOSE, TIMEOUT |
| Ignore launcher close in main loop | desktop.c:132 | SDL MAIN_CLOSE, unexpected present |
| Accept a foreign window ID | desktop.c:30 | SDL DISCARD, CANCELLED |
| Skip final drain after CANCELLED | desktop_play.c:179 | pf_test_play_finished release count |
| Shift path offset for two-digit IDs | launcher.c:146 | test_two_digit_path exact path |
| Append a record after FAILED | desktop_play.c:187 | SDL failing.pfem, expect_line |

- Docker socket access exited 126 before the pinned MIPS/QEMU gate ran. Ubuntu CI, stock
  arguments, physical launch/return and save compatibility remain open.

### Q24 — fix round 3 (2026-12-08, `q24-play-details`, REVIEW)

- Normal desktop shutdown frees payloads queued behind Quit. The terminal Play trace queues
  payloads after Quit and checks their release before Play completion and history persistence.
  Drop text is compiled from SDL 2.0.5 onward in the app and trace. [Play](contracts/PLAY.md)
- The two cancellation traces advance the injected clock to the six-hour deadline at its
  second sample. The Escape-suppression mutant took 122.11 s and returned ADAPTER/CRASHED
  before the fix. It returned TIMEOUT/TIMEOUT in 1.94 s afterward, including the build.
  Q21 retains its real one-second startup handshake and the fixture retains its 120 s alarm.
- With Play pending and the map detached, A keeps the captured ID and reports LAUNCH IN PROGRESS
  in the latch, row and footer. The portable launcher link permits read-only PFC1 catalog access.
- Host check and ASan/UBSan each exited 0 with 1,075 Play checks, 13 PFEM parity vectors,
  72 status/result pairs, 8/8 state/events, 20/20 disabled routes and four direct Q21 cases.
  Both passed 13 SDL sessions (six successes, two cancels, four timeouts, one invalid map),
  63 frame hashes, 9,022 Q10 assertions and 106 Q21 scenarios. Host check passed 246 Python
  tests, six desktop frame compilations and the portable link. Portable host mode passed 641
  checks. Desktop and GCC 15 syntax on all ten Q24 C sources exited 0.
- All five behavioral mutants failed runtime assertions. Two separate guard-removal probes
  failed compilation on undeclared SDL_DROPTEXT without `-Werror`. The guarded trace passed
  all 13 sessions using SDL 2.32.10 with a scratch header simulating 2.0.4 event availability.

| Mutant | Source line | Killed by |
|---|---|---|
| Omit shutdown drain | desktop.c:184 | SDL NORMAL / release count |
| Stop draining at Quit | desktop.c:50 | SDL EXIT_QUIT / release count before finish |
| Suppress Escape in drain | desktop.c:49 | SDL ESCAPE / TIMEOUT instead of CANCELLED |
| Suppress Quit in drain | desktop.c:49 | SDL QUIT / TIMEOUT instead of CANCELLED |
| Prefer missing map while pending | launcher.c:119 | test_pending_without_map |

- Docker socket access exited 126 before the pinned MIPS/QEMU gate ran. Ubuntu CI, Q14 physical
  launch/return, stock arguments and G08 save compatibility remain open.

### Q24 — fix round 2 (2026-12-08, `q24-play-details`, REVIEW)

- Both SDL loops free drop-file, drop-text and extended editing payloads. The trace queues
  controller B during Play and Back or Quit immediately after an EXITED poll. Final-drain Quit
  preserves and persists the success before exiting. [Desktop Play contract](contracts/PLAY.md)
- A failed monotonic clock read saturates the clock for that Play request. The trace covers a
  transient failure at start or first poll, TIMEOUT, and a subsequent successful request.
  Q10 restores IDLE before finish. Q21 may delegate reaping after its 250 ms cleanup budget.
- Before their fixes, release counts disagreed and a failed clock read returned less than
  UINT64_MAX. Scratch mutants produced RED for already-correct behavior with nonheader LIMIT,
  replayed Back after EXITED, replayed controller B, and CANCELLED on final-drain Quit. A probe
  observed 5 s before the fixture change and 120 s after it.
- Host check and ASan/UBSan each exited 0 with 1,068 Play checks, 13 PFEM parity vectors,
  72 status/result pairs, 8/8 state/events, 20/20 disabled routes and four direct Q21 cases.
  Each SDL trace passed 13 sessions (six successes, two cancellations, four timeouts, one
  invalid map). Both suites passed 63 launcher hashes, 9,022 Q10 checks and 106 Q21 scenarios.
  Host check passed 246 Python tests, six frame compilations and the portable launcher link
  with read-only PFC1 access.
  Desktop and GCC 15 syntax (five C files) exited 0. Production nm found zero test symbols.
- One instrumented host run measured 10/10/10/0 ms (millisecond resolution) from the first
  Q10 step through IDLE for exit zero, exit one, signal and missing executable. Full SDL
  sessions took 51.78–252.54 ms. The two waiting-child sessions took 132.83 and 64.74 ms.
  Assertions use scripted Q10 time. Q21 retains its real one-second startup handshake.
- All 11 application mutants failed runtime assertions. The short-alarm fixture mutant also
  failed the scratch alarm probe. Scratch builds left only the intended worktree edits.

| Mutant | Source line | Killed by |
|---|---|---|
| Omit normal-loop release | desktop.c:108 | SDL run / release count |
| Omit foreground release | desktop.c:44 | SDL DISCARD / release count |
| Ignore drop file | desktop.c:28 | SDL run / release count |
| Ignore drop text | desktop.c:28 | SDL run / release count |
| Ignore extended editing text | desktop.c:33 | SDL run / release count |
| Return LIMIT for unfinished nonheader | desktop_play.c:25 | test_maps |
| Skip terminal drain after EXITED | desktop_play.c:156 | SDL EXIT_BACK / action=back |
| Leave controller button down queued | desktop.c:43 | SDL DISCARD / action=back |
| Replace EXITED on final Quit | desktop_play.c:157 | SDL EXIT_QUIT / play result |
| Ignore clock read error | desktop_play.c:69 | trace_clock / saturated sample |
| Resume clock after startup failure | desktop_play.c:83 | SDL CLOCK_START / play result |
| Restore five-second child alarm | fake_emulator.c:41 | scratch alarm probe |

- Pinned MIPS/QEMU did not run. Docker exited 126 on socket access. Ubuntu CI, Q14 physical
  launch/return, stock arguments and G08 save compatibility remain open.

### Q24 — fix round 1 (2026-12-08, `q24-play-details`, REVIEW)

- SDL consumes launcher input through foreground cleanup. Quit and Escape cancel Q10 and exit
  after the single Play trace. A normal return resumes Details. Production uses a monotonic
  clock and polls before its first delay. [Desktop Play contract](contracts/PLAY.md#sdl-desktop)
- RED reproduced EXITED on Quit, a delay before the first poll, and LIMIT for a future PFEM.
  GCC 15 reported frames of 12,000 bytes for main, 5,584 for Play and 4,272 for regular_input.
  Both desktop sources now pass six frame compilations at -O0/-O2/-Os. The mipsel frame loop
  includes desktop_play.c. desktop.c needs host SDL2. The test callers tests/play_test.c and
  tests/desktop_play_trace.c are outside the SDK/app frame gate.
- Host check and ASan/UBSan exited 0 with 1,063 Play checks each, 12 PFEM file-status parity
  vectors, 72 status/result pairs, 8/8 state/events, 20/20 disabled routes and four direct Q21
  smoke cases. Both runs passed 63 launcher hashes, 9,022 runtime checks and 106 process cases.
  Host check ran 246 Python tests. The portable launcher linked with its read-only PFC1 reader.
  Portable host mode passed 634 Play checks. Two scratch path lengths gave the same host count.
- Each gate ran eight dummy-driver sessions (three successes, two cancellations, two timeouts
  and one disabled map). First Q10 polls sampled 21,599,999, 21,600,000 and 21,600,001 ms.
  Host check also passed with SDL2 detection forced off and printed the skip. Desktop build and
  GCC 15 syntax on all ten Q24 C sources exited 0. Production nm found zero test symbols.
- Direct smoke now covers exit zero, exit one, signal and missing executable. Q21 retains its
  production one-second startup handshake. The 3 s smoke deadline and aggregate 120 s fixture
  budget were removed. The smoke-count regression took 3.60 s before and 1.01 s after on this host.
- All eight reviewer/maintainer mutants survived the previous assertions. All eight now fail
  runtime checks, as do three additional SDL mutants. Each was compiled and run in scratch.

| Mutant | Source line | Killed by |
|---|---|---|
| Accept a directory | desktop_play.c:90 | test_input_types |
| Accept a missing file | desktop_play.c:90 | test_input_types |
| Hide a mapped core | launcher.c:1460 | test_core_row |
| Trap stale non-A navigation | launcher.c:790 | test_stale_navigation |
| Retain completion reason | launcher.c:156 | test_reason_lifetime |
| Report BUSY at preflight | desktop_play.c:116 | test_input_types |
| Retain reason on Details re-entry | launcher.c:635 | test_reason_lifetime |
| Adopt a different store revision | launcher.c:164 | test_replaced_store |
| Replay input from the terminal poll | desktop_play.c:140 | desktop_play_trace/run |
| Move the deadline one ms earlier | desktop_play.c:122 | desktop_play_trace/run |
| Move the deadline one ms later | desktop_play.c:122 | desktop_play_trace/run |

- Pinned MIPS/QEMU did not run. Docker exited 126 on socket access. Ubuntu CI, Q14 physical
  launch/return, stock arguments and G08 save compatibility remain open.
### Q24 — Play from Details (2026-12-08, `q24-play-details`, REVIEW)

- A captures the record, system and Q07 ID. Desktop builds an explicit PFEM request, checks
  the host paths, runs Q21/Q10 with all resources and persists a successful history edit.
  The launcher renders eligibility and the last result for its game. [Play](contracts/PLAY.md)
- Baseline passed 63 launcher frames. RED included missing `pf_play.h`, the old Play footer,
  rejection of all three emulator options together and a detached-catalog SIGSEGV on finish.
  The completion path now reuses the saved-list refresh that handles catalog detachment.
- `make check` and ASan/UBSan exited 0 with 6,162 Play checks each, including 262 process
  cases, all 72 status/result pairs, 20/20 route/disabled cases and 8/8 state/event pairs.
  The 8 pairs cover idle and pending crossed with A, success, failure and cancellation.
  Tests verified exit codes 0 through 255, signal, missing and non-executable files, bad cwd,
  timeout, cancel, ROM bytes and nanosecond mtime. The 63 frame hashes passed, with eight
  updated Details hashes. Q10 passed 9,022 assertions and Q21 passed 106 process scenarios.
  Host check ran 246 Python tests. The portable launcher linked with only PFC1 file reads.
- Desktop, GCC 15 syntax on all ten changed C files and nine host stack-frame checks exited 0.
  Five SDL dummy runs traced two persisted successes, two timeouts and one invalid map.
  The deadline was exercised at 21,599,999, 21,600,000 and 21,600,001 ms. Native and 2x
  desktop renderings were inspected. The widest missing-system reason fits the row and footer.
- All 27 compiled mutations below failed runtime assertions. The desktop no longer repeats
  the system lookup after a successful PFEM build. The builder already established the entry.
  The mutation runs used scratch copies. The worktree contained only slice files afterward.
- The pinned Docker command exited 126 on socket access before cross-build. The Play target
  cross-builds the suite and fake emulator and runs portable cases under QEMU. The same
  portable mode passed 454 checks on the host. MIPS execution, physical handoff (Q14), stock
  command lines and save compatibility (G08) remain open. G05/G06/G07 remain open.

| Mutant | Source line | Killed by |
|---|---|---|
| Drop prior request cleanup | play.c:11 | `test_plan` |
| Keep plan on NULL envp | play.c:13 | `test_plan` |
| Run argv[1] | play.c:19 | `test_plan` |
| Accept non-OK clean exit | play.c:33 | `test_outcomes` |
| Lose Q10 cancellation | play.c:30 | `test_outcomes` |
| Allow repeat A | launcher.c:119 | `snapshot` |
| Accept an unbound record | launcher.c:116 | `snapshot` |
| Ignore missing ID | launcher.c:129 | `snapshot` |
| Ignore missing map reason | launcher.c:123 | `snapshot` |
| Omit missing system | launcher.c:126 | `snapshot` |
| Drop rejection latch | launcher.c:139 | `test_routes` |
| Capture record zero | launcher.c:143 | `test_other_system` |
| Capture system zero | launcher.c:144 | `test_other_system` |
| Finish on current ID | launcher.c:161 | `test_saved_finish` |
| Finish again while idle | launcher.c:152 | `test_capture` |
| Lose dirty history | launcher.c:163 | `test_machine` |
| Dirty on rejected history | launcher.c:162 | `test_completion_guards` |
| Drop revision guard | launcher.c:164 | `test_completion_guards` |
| Leave Recent stale | launcher.c:168 | `test_saved_finish` |
| Show outcome on another ID | launcher.c:1493 | `snapshot` |
| Disable ROM containment | desktop_play.c:66 | `test_desktop_rejections` |
| Disable executable containment | desktop_play.c:66 | `test_desktop_rejections` |
| Disable core containment | desktop_play.c:67 | `test_desktop_rejections` |
| Truncate oversize PFEM | desktop_play.c:26 | `test_maps` |
| Leak an extra env entry | desktop_play.c:82 | `test_capture` |
| Deadline - 1 ms | desktop_play.c:92 | `desktop_play_trace/run` |
| Deadline + 1 ms | desktop_play.c:92 | `desktop_play_trace/run` |

### Wave 1 merged (2026-12-08, `main` `e988a8d`, DONE)

- Six host-only slices merged with merge commits after independent review rounds, the
  maintainer's mutant replay, local gates and all 16 required CI rows: Q23 #29 `f32ef39`,
  Q20 #30 `0d3d039`, Q22 #32 `a7451c4`, Q15a #33 `442ec87`, Q25 #31 `c04c037`,
  Q21 #34 `e988a8d`.
- Pinned-image `make test-sdk-mipsel` exited 0 on each merge head (Q25 `ac151cb`,
  Q21 `9ca28af`). Under QEMU the Q21 process suite skips by design (`ENOEXEC` probe), so Q21
  is host-tested on macOS and Ubuntu only, not QEMU-tested.
- Q21 round 4 fixed a macOS CI failure (Darwin `EPERM` from a group that is already exiting,
  `cleanup_errno=1`): the forgiveness window is bounded by the real-time phase budget. The
  maintainer ran 30 × 3 concurrent process suites before the merge; CI passed on both runners.
- Q25 round 4 made the ELF checker refuse any locale other than `LC_ALL=C` after macOS CI
  accepted byte `0x80` under `en_US.UTF-8`. The ELF suite passes in both locales.
- Still open: Q15 parent (A03/A05/A06), Q25 gate 1 stock inspection and physical gates 3–5,
  D01/D04, every physical validation. Q24 is READY (Q20, Q21, Q22 merged).

### Q21 — Fourth process adapter review (2026-12-08, `q21-process-adapter`, REVIEW)

- At `9c0b167`, 500 instrumented Darwin fast cancels produced zero failures. All 59 group
  EPERMs came from cleanup's SIGKILL. In 57 cases waitid first returned no status, then saw
  the exit on poll two. The other two saw it on poll one. The reported CI failure is consistent
  with this race. Its log lacks per-signal and waitid traces to establish the exact timing.
- The old SIGKILL path had a 50 ms host cap. Only SIGTERM also consulted the injected clock.
  Deterministic delayed-exit tests failed on both old paths. Darwin now checks the pinned leader
  against the original host deadline for that phase. Tests cover exit at 50 and 250 ms, a live
  TERM denial at the grace limit, and deferred reap for an exit visible at 251 ms.
- Host check and ASan/UBSan exited 0 with 106 process scenarios, 63 frame hashes and 11/11
  Q10 state/event pairs (9,022 assertions). Check passed 221 Python cases and the portable
  launcher link. Desktop and GCC 15 syntax for both changed C files exited 0.
- All 500 runs of the complete process suite passed with six concurrent runners (53,000
  scenarios, exit 0). Tests killed all four compiled mutants covering unconditional forgiveness,
  unconditional denial, removal of the monotonic bound, and a 50 ms KILL observation limit.
- Ubuntu CI and pinned MIPS/QEMU verification remain open. Local Docker socket access failed
  (126). Q20, Q24 and physical handoff remain open.

### Q21 — Third process adapter review (2026-12-08, `q21-process-adapter`, REVIEW)

- The child frees stdin before the descriptor sweep. The forced-fallback test fills fds 0–4
  and lowers the child's soft limit to 5 at fork. Ubuntu CI exercises procfs directly.
  The Darwin fault build opens a directory at the same point to exercise EMFILE ordering.
  Linux reads each getdents64 record length with memcpy and the fd name through bytes.
- macOS check and ASan/UBSan exited 0 with 102 process scenarios each, 46 frame hashes and
  11/11 reachable Q10 state/event pairs (9,022 assertions). Check passed 157 Python cases
  and the portable launcher link. GCC 15 syntax and the desktop build exited 0.
- Three of four replayed mutants failed assertions for the original fd-3 writer, the highest
  Darwin slot and a child chdir error with zero errno. The fourth passed all 102 scenarios.
  Its temporary /dev/null flag was cleared on fd 0 or lost at dup2 before exec. The adapter
  now opens stdin with its final flags and omits the redundant fcntl.
- This revision awaits Ubuntu CI and the pinned MIPS gate. Local Docker socket access failed
  (126). QEMU skipped the process suite at `84a874c` as recorded below. Q20, Q24 and physical
  handoff remain open.

### Q21 — Second process adapter review (2026-12-08, `q21-process-adapter`, REVIEW)

- The child closes descriptors using its inherited table after fork. The production fixture
  checks fd 512 opened by a prepare handler. The Linux fault build forces the procfs fallback.
  The parent checks its live report reader in the fault tests. Fast cancel accepts either reap
  outcome and observes ECHILD for the owned PID. Failed operations with zero errno report EIO.
- The 61 and 88 macOS scenario counts below are historical. The review of `b7c7350` recorded
  94 macOS and 93 Ubuntu process scenarios per suite, 157 Python cases in `make check`, and
  a MIPS cross-build with the QEMU process suite skipped on nested-exec ENOEXEC.
- This revision passed 98 macOS process scenarios in both `make check` and ASan/UBSan (exit 0).
  Host check passed 157 Python cases and the portable launcher link. Both gates passed 46 frame
  hashes and all 11/11 reachable Q10 pairs (9,022 assertions). GCC 15 syntax checks exited 0.
- Assertions killed all 17 compiled scratch mutations, including the missing reader CLOEXEC,
  the pre-fork table sample, the synchronous-only cancellation check and both zero-errno variants.
- At `84a874c`, CI run 48021759376 passed 98 process scenarios per host suite on macOS and Ubuntu.
  CI cross-built the adapter for MIPS. QEMU skipped the process suite on nested-exec ENOEXEC.
  The maintainer recorded check=0, san=0, desktop=0, gcc15=0, mips=0 with the pinned MIPS image.
  Q20, Q24 and physical handoff remain open.

### Q21 — Historical review fixes (2026-12-08, `q21-process-adapter`, REVIEW)

- Exec inherits descriptors 0 through 2 and requires an absolute argv[0]. The parent confirms
  the new image before reporting running. Launch diagnostics retain status, stage and errno.
  Fork blocks signals until the child installs default dispositions. Short pipe operations,
  pre-exec death and host clock failures have explicit outcomes in the process contract.
- Signal retries share the 50 ms TERM and 250 ms cleanup budgets. The fixture acknowledges
  group TERM. Injected time tests the budget edges. Only an exec syscall ENOEXEC skips QEMU.
- On macOS, `make check`, parallel check and ASan/UBSan each passed 88 process scenarios,
  46 frame hashes and 11/11 reachable Q10 state/event pairs (9,022 assertions). Each host check
  passed 157 Python cases. GCC 15 syntax, desktop build and portable launcher link exited 0.
- Twenty consecutive runs passed (1,760 scenarios). A concurrent run with parallel check passed
  88 more. The sandbox denied the nice adjustment, so reduced-priority coverage remains open.
- All 19 compiled scratch mutations failed assertions, including all nine reviewer mutations.
  Removing the child's pipe-reader close failed the closed-stdout check at the exec boundary.
  Discarding a read error failed the handshake test. Frozen frame hashes were preserved.
- Docker socket access was denied (126). Linux CI, MIPS/QEMU, physical restoration and emulator
  handoff remain open for this revision. No change to G07/W04 completion status.

### Q21 — Historical adapter baseline (2026-12-08, `q21-process-adapter`, REVIEW)

- Q10 can run an explicitly selected host executable with bounded argv/envp, cwd and a child
  group. A close-on-exec pipe reports setup and exec errors. Group cancellation uses the Q10
  clock. A reserved waiter collects the owned PID if synchronous cleanup reaches its deadline.
  See [PROCESS.md](contracts/PROCESS.md).
- Test-first RED included a rejected first launch, a residual child on a failed spawn and a
  Darwin group-exit race (EPERM with a SIGTERM wait status). The fork/exec adapter passes 61
  synthetic scenarios on macOS, including failed exec after validation, interrupted waits,
  exact environment and argument transport, deferred reaping and both group signals.
- `make check` and ASan/UBSan exited 0. Both ran the 61 process scenarios, the Q10 suite
  (9,022 assertions, 19 scenarios, 300 seeded sequences, 11/11 reachable state/event pairs)
  and 46 launcher frame hashes. Host check also passed 157 Python cases across its subtargets.
  The portable launcher link and GCC 15 syntax checks passed.
- Mutation run on source copies used 33 compiled variants. Assertions killed 32. Removing the
  explicit SIGCHLD-ignore check survived on Darwin, which also sets SA_NOCLDWAIT on SIG_IGN.
  The distinct ignore policy remains checked for other hosts.
- Docker socket access was denied (exit 126). MIPS build, frame sizes and nested exec in QEMU
  await the parent gate. Emulator mapping (Q20), Play (Q24), W05/Q14 and physical handoff remain
  open. Host evidence only.

### Q25 — PF-000 review round 4 (2026-12-08, `q25-pf000-core`, REVIEW)

- At `efc489a` the maintainer reported the round-3 rerun in the pinned image:
  `q25 r4 check=0 san=0 desk=0 gcc15=0 mips=0 long=0 status=0 head=efc489a`.
  Gate 1 stock file-list/export inspection remains open. Physical gates 3–5 await approval
  and device evidence. D01/D04 remain open.
- LLVM version reports now pass at GLIBC_2.2 and identify the import and need at GLIBC_2.19.
  Trailing spaces in either record are rejected. The checker requires `LC_ALL=C` and a raw
  string dump by default. A host dry run checks both cross-recipe arguments.
- The mock ran all 8 pre-init callback subsets through load and frame zero. Host, ASan/UBSan
  and macOS dlopen passed 236 frames and polls, 20 frozen vectors, two logs, 16/16 lifecycle
  pairs and four callback lifetime checks. The host and sanitizer suites passed 46 launcher
  hashes and 60 catalog cases each.
- Local check, sanitizer, desktop and GCC 15 syntax (direct and dlopen) exited 0. Both parent
  locales (`C`, `en_US.UTF-8`) passed all 23 ELF tests. Both recipe tests and full Python
  discovery (188 tests) passed. Zero added lines exceed 100 characters against `0e28adc`.
- All nine scratch mutants failed runtime assertions: both callback subset rejections, both
  cross-recipe omissions, ignoring a version heading, truncating either version name, making
  the default dump optional and accepting UTF-8. Docker exited 126 at the socket on this
  revision. Its pinned QEMU run remains open.

### Q25 — PF-000 review round 3 (2026-12-08, `q25-pf000-core`, REVIEW)

- Findings 10/12. Both multiline tests initially returned 0 instead of 1. The checker now
  rejects the dependency continuation on line 24 and the export continuation on line 57.
  The cross-build also checks the raw dynamic strings. GNU and LLVM positive reports pass.
- The supplied dependency capture contains `extra]`. The supplied export object's newline
  occurs only in the static symbol strings. Its dynamic export is plain `retro_run`.
  The synthetic export fixture inserts the intended continuation into the dynamic symbol table.
- Findings 13/14. The mock loads with video already registered, accepts both input callbacks
  after load and presents frame zero. Clearing only flags2 in the negative report makes it pass.
  Omitting delayed init, rejecting mixed registration and ignoring flags2 each failed a runtime
  assertion (3/3 review mutants killed).
- Local `make check`, ASan/UBSan, desktop build, GCC 15 syntax (direct and dlopen), macOS
  dlopen, Clang/LLD o32 build and ABI layout check exited 0. PF-000 passed 230 frames and polls,
  20 frozen vectors, two logs, 16/16 lifecycle pairs and four callback lifetime checks.
  All 18 ELF tests, the QEMU recipe test and full Python discovery (182 tests) passed.
  Host and sanitizer checks passed 46 launcher hashes and 60 catalog cases. The added-line check
  against `0e28adc` found zero lines over 100 characters.
- The maintainer reported `check=0 san=0 desktop=0 gcc15=0 mips=0` at `9125dbc`. For this
  round Docker exited 126 at the socket before QEMU started. The round-4 entry records the
  subsequent pinned rerun at `efc489a`. Gate 1 stock file-list/export inspection, physical
  gates 3–5 and parents D01/D04 remain open.

### Q25 — PF-000 review round 2 (2026-12-08, `q25-pf000-core`, REVIEW)

- The mock initializes before loading with delayed frame callbacks. Host and ASan/UBSan each
  passed 229 frames, 229 polls, 20 frozen vectors, two logs, 16/16 load-state/event pairs
  and four callback lifetime checks.
- The ELF checker matches complete dependencies and export names. Three synthetic o32 readelf
  captures cover a spaced SONAME, a spaced export and DSP. Changing only the ISA-extension word
  or only the ASE word rejects the object. All 12 ELF tests and the QEMU recipe test passed.
- Local `make check`, `make test-sanitize`, `make desktop` and GCC 15 syntax (direct and dlopen)
  exited 0. Host and sanitizer suites passed 46 launcher hashes and 60 catalog cases. Full
  Python discovery passed 176 tests. Six scratch mutants failed runtime assertions, including
  both review survivors, both name-fragment regressions and each ABI-word omission on its own.
- At `82d2215`, the maintainer reported `check=0 san=0 desktop=0 gcc15=0 mips=0`, including
  `make test-sdk-mipsel` in the pinned `pocketforge-mips:dev` image. The round-2 Docker command
  exited 126 at the socket before starting QEMU. Gate 1 stock file-list/export inspection,
  physical gates 3–5 and parent tasks D01/D04 remain open.

### Q25 — PF-000 review round 1 (2026-12-08, `q25-pf000-core`, REVIEW)

- Format negotiation runs at load. Frame callbacks can arrive after load and be cleared and
  restored between frames. The counter and polling pause together. The RGB565 buffer is flat.
- The frontend pins joypad and memory IDs, member types and query order. The ELF gate checks
  table counts, DT_NULL, numbered symbols, version file/name counts and numeric GLIBC <= 2.2.
  The GNU readelf fixture is a byte-for-byte capture of the existing MIPS build (3,868 bytes).
  QEMU honors `QEMU_LD_PREFIX` and explicit caller `-L`.
- Host PF-000 returned 229 frames and polls, 20 frozen vectors and two logs. It exercised
  16/16 lifecycle pairs and four deinit lifetime cases. Nine ELF tests and one QEMU recipe
  test passed. Host dlopen and GCC 15 syntax (direct and dlopen) passed. Independent LLVM
  o32 layout and ELF checks passed with 25 exports, zero dependencies and zero version needs.
- `make check`, `make test-sanitize` and `make desktop` exited 0. The host and sanitizer
  gates preserved 46 launcher hashes and 60 catalog cases. Full Python discovery passed
  173 tests. The added-line check against `0e28adc` found zero lines over 100 characters.
- All five review survivors failed their new tests for input order, memory size, game-data
  constness, export type and export binding.
- The earlier maintainer run at `5639b0e` produced the output below.
  `pocketforge-mips:dev`, `make test-sdk-mipsel` exit 0. The maintainer reported:
  ```text
  PF-000 ABI: ELF32 LE ET_DYN EM_MIPS o32 PIC MIPS32r1 hard-float double FP32
  qemu-mipsel -L /usr/mipsel-linux-gnu build/pf000-test-mipsel ... ./build/pf000_libretro.so
  PF-000: 224 frames, 224 polls, 20 frozen vectors, 2 logs
  ```
- The maintainer subsequently passed the pinned gate at `82d2215`. Gate 1 stock
  `filelist.xml` and exact NES exports, physical gates 3–5 and parents D01/D04 remain open.

### Q25 — PF-000 diagnostic core (2026-12-08, `q25-pf000-core`, REVIEW)

- No-content Libretro v1 core, 320 × 240 RGB565 counter and joypad pattern, independent fixture
  renderer, mock frontend, o32 layout assertions, ELF gate and QEMU dlopen target.
- Host `make check` and ASan/UBSan passed. PF-000 reported 224 frames and polls, 20 frozen
  vectors, two logs, 16/16 lifecycle pairs and four callback lifetime checks. Three ELF checker
  tests passed. Existing launcher 46 hashes and catalog 60 corpus cases passed.
- GCC 15 syntax checks passed for both C files, including the dlopen path. Native dlopen passed.
  Independent LLVM MIPS build passed layout and ELF checks with 25 exports, zero dependencies
  and zero symbol-version needs. This sandbox attempt exited 126 at the Docker socket.
  The subsequent maintainer run at this revision is recorded in the review entry above.
- Mutation tests killed 22/22 (15 compiled core mutants, seven ELF checker mutants).
- Gate 1 stock file list and exact NES exports remain open. Gates 3–5 require separate
  approval and physical evidence. D01/D04 remain open. See [PF-000](contracts/PF000.md).

### Q15a — Review fixes, round 3 (2026-12-08, q15a-app-registry, REVIEW)

- At the reviewed round-2 tip `02d061c`, the maintainer reported a pinned-image pass with
  `check=0 san=0 desktop=0 gcc15=0 mips=0`.
- Both Python writers reject strided input before creating a temporary file. They set mode 0600
  before writing. Under umask 0777, `apps-list` read the index published by `apps-index`.
- Round-3 host check, ASan/UBSan, desktop build and GCC 15 syntax on all three slice C files
  exited 0. Full Python discovery passed 208 tests, including 34 registry and 26 storage tests.
  All 46 launcher frame hashes matched. Unsanitized reader parity agreed on 4,000 mutations
  (26 accepted). The separate C sanitizer run passed 12,082 registry assertions.
- All three reviewer mutants failed assertions in the 60-test registry and storage suite. Each
  published over a real hard link after losing an earlier unknown identity, discarding a known
  marker on read-open failure, or treating marker metadata denial as absence.
- Round-3 QEMU awaits the parent run (local Docker socket denied, exit 126). Physical validation,
  review, launcher integration, package lifecycle and reference apps remain open. Local checkpoints
  use a handoff bundle because the sandbox denied the worktree index lock.

### Q15a — Review fixes, round 2 (2026-12-08, q15a-app-registry, REVIEW)

- A forced short write to a typed buffer now returns `io` on a failed retry and preserves the
  old output. Discovery identifies manifests and markers through search-only app directories.
  If metadata lookup fails, publication rejects multiply linked destinations before creating
  a temporary file and again before replacement. The reviewer's mode-0111 manifest alias
  returned exit 2 (`OUTPUT_INVALID`); both names still referred to the original manifest.
- Host `make check`, `make test-sanitize`, desktop and GCC 15 syntax all exited 0.
  Full Python discovery passed 202 tests, including 30 registry and 24 storage tests.
  The launcher matched 46 frame hashes. Python parity used an unsanitized shared library
  for 4,000 mutations (26 accepted). The separate C sanitizer run passed 12,082 registry assertions.
- The 62-test deterministic suite killed all five scratch mutants, including the review's FIFO
  replacement and mode-0644 survivors. The other three removed byte slicing, search-only app
  access, or the fallback for unknown identities.
- The maintainer reported a pinned-image pass at `02d061c` with
  `check=0 san=0 desktop=0 gcc15=0 mips=0`. The round-2 local Docker attempt exited 126.
  Physical validation, review, launcher integration, package lifecycle and reference apps remain
  open. Local commits used the handoff bundle because the sandbox denied the worktree index lock.

### Q15a — Review fixes, round 1 (2026-12-08, q15a-app-registry, REVIEW)

- Output traversal checks each directory and symlink hop against protected identities, preserves
  `..`, and pins the destination parent. Search-only traversal and the read-access fallback
  have separate tests. Both publication contracts describe the caller's coordination duties.
- Reader parity checks every mask bit, exact numeric statuses and both fields of a reused view.
  Tests pin directory markers, raw basename bytes, invalid reason 18 in both row positions and
  both public Q06 future-version vectors. All 27 Q06 fixture verdicts/codes match `0e28adc`.
- Pinned writes report Q07 statuses. Tests cover eight syscall stages with four errno values
  each, a non-directory descriptor, exclusive-create failure and secondary unlink errors.
  All seven legacy atomic-write tests passed.
- Host `make check`, ASan/UBSan and GCC 15 syntax exited 0. Registry tests passed 28 Python
  tests and 12,082 C assertions. Both readers agreed on 4,000 mutations (26 accepted).
  Full Python discovery passed 197 tests and all 46 launcher frame hashes matched.
- All 16 scratch source mutants failed assertions, including the six review survivors.
  Mipsel QEMU remains open (Docker socket denied, exit 126). No physical validation.
  Checkpoints use the local handoff bundle because the worktree index lock was denied.
  Independent review, launcher integration, package lifecycle and reference apps remain open.

### Q15a — Compiled app registry (2026-12-08, q15a-app-registry, REVIEW)

- Q06 manifest discovery under an explicit Q07 package root, deterministic PFA1, atomic
  publication, six entry states and a C11 buffer reader.
  See [APP_REGISTRY](contracts/APP_REGISTRY.md).
- Host `make check` and ASan/UBSan exited 0. Registry coverage includes 20 Python tests,
  12,082 C assertions, all 6 states and 4,000 seeded mutations (26 accepted by both readers).
  All 46 launcher frame hashes passed. Full Python discovery passed 183 tests.
- GCC 15 syntax passed for all three changed C files. Host GCC frame checks passed at
  -O0/-O2/-Os. Mipsel execution and frame checks await Docker access (socket denied, exit 126).
- Regression tests cover alias checks on both sides of temporary-file creation,
  symlink retargeting, malformed rows in both positions and future envelopes before v1 checks.
- Mutation run: 26/26 source changes killed by assertions and the registry gate. An initial
  targeted run missed the privileged mode-000 case and a singleton marked duplicate. Both
  focused tests now kill their mutants. Scratch copies remained outside the source tree.
- Open: QEMU, review and physical validation. A03 launcher integration, A05 packages and
  A06 reference apps remain pending. The sandbox denied the worktree Git index lock.
  Local checkpoint commits are available in the handoff bundle.

### Q22 review round 2 (2026-12-08, `q22-favorites-lists`, REVIEW)

- With Atari focused, attaching or detaching the store during a catalog gap used to fail
  the Atari Games assertion (two failures). Both now retain Atari when the catalog returns.
  The no-catalog Mode screen still consumes A.
- Mid-navigation snapshot attachment (`ADGA`) showed Recent, hash `26006dc9`. Both snapshot
  runners now notify the launcher. Early attachment (`GADA`) and `ADGA` produce identical
  Atari Games PPM bytes, hash `a148dcaf`. Reviewed at 640×480 and 1280×960.
- Replacing Recent moves the selected Pixelrun to row 0 and opens its exact ID in Details.
  With exactly seven entries, L1 from row 2 retains row 2 in both Favorites and Recent.
  The reviewer's two surviving behavioral mutants failed those assertions in scratch.
- Host `make check`, ASan/UBSan, desktop build, GCC 15 syntax (four C files) and Python
  discovery (164 tests) exited 0. Portable linkage passed. The launcher passed 12,000
  actions with zero mismatches, 63/63 launcher and 27/27 saved-list state/event pairs,
  and 63 frozen frames. The 62 previous vectors, hashes and PPMs match `ade96f9`.
  GCC 15 passed the 4 KiB frame gate at -O0/-O2/-Os for both launcher sources and the
  saved-list test.
- Of nine reviewer mutations replayed, eight failed runtime checks. The equivalent
  `catalog-refresh-ignores-saved-id` survived because catalog-only refresh keeps store
  order. Three additional mutations restoring the catalog guard or omitting either
  snapshot notification failed their respective regressions.
- MIPS/QEMU not run (no docker). Docker socket denied access, exit 126. Physical
  validation, independent review and G05 remain open.

### Q22 review fixes (2026-12-08, `q22-favorites-lists`, REVIEW)

- Platforms retains Atari across attach and detach. Search and available saved-list links
  retain focus. A removed link falls back to Arcade. Replacing both store and scratch retains
  the saved Q07 ID even when it moves to another row. The focused ID shares launcher storage
  with the Details ID because the screens are mutually exclusive.
- Before the fixes, the replacement probes failed six assertions. The confirmation frame
  expected `4ca8f9d2` and got `adea5462`. A standalone seed header compile exposed undeclared
  `strlen`, then an unused helper with the declaration supplied. The header now compiles alone.
- Host `make check`, ASan/UBSan, desktop build, GCC 15 syntax (six C files) and Python
  discovery (163 tests) exited 0. Portable link passed. Launcher passed 12,000 actions with
  zero mismatches, 63/63 launcher and 27/27 saved-list state/event pairs, and 62 frame hashes.
  All 46 base hash lines match byte-for-byte. Of 62 PPMs compared with `3bc5208`, only
  `favorites_confirm` changed. Its pixels match the independently drawn CANCEL label.
  Reviewed at 640×480 and 1280×960. Unavailable list counts and the Recent seed are documented.
- GCC 15 reported 5,280 bytes of saved-list test stack usage at -O2 before moving two buffers
  to static storage. Maximum usage now measures 3,168/3,088/3,088 bytes at -O0/-O2/-Os.
- Six compiled scratch mutants failed runtime assertions or the frozen frame. The first three
  below reproduce the boundary behaviors described in the review. Paths are under `sdk/src/`.

| Mutant | File and line | Killed by |
|---|---|---|
| Exactly seven, R1 jumps to last | launcher.c:702 | test_page_edge_removal |
| Empty Details return keeps old row | launcher.c:598 | test_empty_after_details |
| Remove last page, focus jumps to start | launcher_saved.c:30 | test_page_edge_removal |
| Keep old Platforms row | launcher.c:655 | test_platform_replacement |
| Keep old favorite row | launcher.c:661 | test_favorite_replacement |
| Confirmation footer says BACK | launcher.c:1330 | favorites_confirm |

- MIPS/QEMU not run (no docker). Docker socket access was denied, exit 126. Physical
  validation and G05 remain open. The parent handles Q23 integration and independent review.

### Q22 — Favorites and Recent (2026-12-08, `q22-favorites-lists`, REVIEW)

- Platforms has two opt-in saved lists. An index resolves exact Q07 identities and preserves
  missing entries. Details restores the saved parent. A second A confirms missing-favorite
  removal after revalidation. The restart test opens the persisted favorite in Details.
  See [Launcher saved lists](contracts/LAUNCHER_LISTS.md).
- RED on baseline behavior: 66 list assertions failed. Desktop restart failed two checks before
  wiring. A later refresh probe caught two more failures (detach focus and stale confirmation).
- Host `make check`, ASan/UBSan, desktop build and GCC 15 syntax (six C files) exited 0.
  Launcher: 12,000 actions, 0 mismatches, 63/63 previous pairs plus 27/27 saved-list pairs
  (Favorites, Recent, removal confirmation × nine inputs). 62 frozen frames: all 46 old hashes
  preserved and 16 new synthetic frames reviewed as PNGs. Portable link passed.
- Native host timings on 10,437 synthetic records spanning 14 platforms. Clang -O2,
  warm catalog, full lists (1,000/100), one unmatched ID in each. Three runs, 30 input/draw
  cycles per list per run. Mean timings across each run, in ms:

| List | Entry (input only) | A + draw | B + draw | DOWN + draw |
|---|---:|---:|---:|---:|
| Favorites | 17.36–19.48 | 0.329–0.398 | 17.90–18.63 | 0.171–0.183 |
| Recent | 17.28–19.60 | 0.354–0.376 | 17.36–19.53 | 0.166–0.169 |

- 25/25 compiled mutants killed by assertions or frames. The first run exposed a surviving
  unsorted history lookup; a three-game newest-first traversal now kills it.
  Locations below use `sdk/src/` for the two C files and `apps/graphics-demo/` for the header.

| Mutant | File:line | Killed by |
|---|---|---|
| Ignore sorted history lookup | launcher_saved.c:71 | `test_history_order` |
| use current root as main | launcher_saved.c:63 | `test_recent` |
| skip last store row | launcher_saved.c:68 | `test_recent` |
| last duplicate wins | launcher_saved.c:74 | `test_saved_duplicate_and_title` |
| ignore read failure | launcher_saved.c:60 | `test_refresh_guards` |
| reject capacity | launcher_saved.c:12 | `test_bounds` |
| forget preferred ID | launcher_saved.c:102 | `test_favorites` |
| lose neighbor on removal | launcher_saved.c:98 | `test_favorites` |
| allow stale root at A | launcher.c:72 | `test_refresh_guards` |
| forget saved parent | launcher.c:555 | `test_favorites` |
| restore first row | launcher.c:592 | `test_favorites` |
| skip notification refresh | launcher.c:651 | `test_favorites` |
| ignore confirmed identity | launcher.c:668 | `test_refresh_guards` |
| remove rediscovered game | launcher.c:669 | `test_refresh_guards` |
| remove without persistence | launcher.c:671 | `test_favorites` |
| accept Y in confirmation | launcher.c:747 | `test_confirm_events` |
| treat Recent as Favorites | launcher.c:807 | `test_recent` |
| page one row | launcher.c:693 | `test_list_events` |
| omit missing subtitle | launcher.c:1299 | `favorites_missing` |
| show full ID in missing row | launcher.c:1298 | `favorites_missing` |
| wrong disabled reason | launcher.c:1305 | `recent_missing` |
| lose save feedback | launcher.c:1272 | `favorites_save_error` |
| dispatch stale confirmation | launcher.c:742 | `test_refresh_guards` |
| lose platform on detach | launcher.c:586 | `test_refresh_guards` |
| omit desktop scratch | gaming_store.h:107 | `test_options_reach_launcher` |

- MIPS/QEMU not run (no docker): daemon socket denied, exit 126. The frame-size gate now
  covers both launcher sources. Host evidence only; G05, Q23 revision tracking, Q24 Play
  and physical validation remain open.

### Q23 — Review round 3 (2026-12-08, `q23-gaming-revision`, REVIEW)

- Both Python copy paths start with plays of A and B. Replaying A through the copy must
  preserve the source history order, counts, sequence numbers and revision. The C/Python parity
  test checks history order, counts and revision after each successful play in A, B, A.
- All three reviewer mutants failed the new assertions. The copy mutant changed the source's
  first entry from B (one play) to A (two plays). Both promotion mutants kept the old revision
  on the third play. For each mutant the combined make command exited 2 and unittest exited 1.
- Host check, ASan/UBSan, desktop and GCC 15 syntax each exited 0. The store passed 7,042 C
  assertions and 35 Python tests, including 45 parity vectors, 500 valid stores and 500 byte
  mutations. The launcher passed 46 frozen hashes, 63/63 state/event pairs and 12,000 actions.
- The maintainer verified round 2 at `ec62087`: check=0, san=0, desktop=0, gcc15=0, mips=0
  (`make test-sdk-mipsel` in the pinned image). CI's merge replay passed the portable link
  and QEMU SDK tests. [MIPS CI job][q23-r2-mips]
- Round 3 used the local Git bundle after the linked index lock was denied. Docker socket
  access was denied locally (exit 126). Physical validation and G05/W03 remain open.

[q23-r2-mips]: https://github.com/albidev/pocketforge/actions/runs/48018257642/job/147312573404

### Q23 — Review round 2 (2026-12-08, `q23-gaming-revision`, REVIEW)

- Python stores copy the three history fields into plain entries. The path-only constructor
  raised TypeError and the post-init hook changed a count from 2 to 3 before the fix.
- Four revision mutants passed both suites before the new assertions. On replay, the copy
  reused its source token, two C loads of tied slots both returned revision 6, and a repeat
  play kept its old token in C or Python. All four failed runtime assertions in both suites.
- Host check, ASan/UBSan, desktop and GCC 15 syntax each exited 0. The store passed 7,042 C
  assertions and 35 Python tests. The launcher passed 46 frozen hashes, 63/63 state/event pairs
  and 12,000 actions. The portable launcher link passed.
- At `d6a97e1` the maintainer's check, sanitizer, desktop, GCC 15 and pinned-image MIPS/QEMU
  gates all exited 0. CI's pinned MIPS job passed on the merge replay, including the portable
  link without libatomic. [CI job][q23-mips]
- Round 2 used the local Git bundle because the linked index lock was denied. The maintainer
  subsequently passed the pinned-image gate at `ec62087`, as recorded in the round 3 entry.
  Physical validation and G05/W03 remain open.

[q23-mips]: https://github.com/albidev/pocketforge/actions/runs/47946618159/job/147073656940

### Q23 — Review round 1 (2026-12-08, `q23-gaming-revision`, REVIEW)

- Python stores copy input lists and mutable history entries. Four ownership subcases failed
  before the fix, including `dataclasses.replace` and separate lists holding the same entry.
  Two independent loads also passed the isolation check. PFGS 1 bytes are unchanged.
- The seeded C test exercises UINT64_MAX, zero and one through store operations. C and Python
  check fresh tokens after dual-valid loads and eviction, and stable tokens on rejected adds
  and sequence overflow. All seven review mutants passed the prior tests in scratch copies.
  Replaying each with the new tests killed 7/7 at runtime.
- Details documents configured-store and supported-ID precedence. An outside play while viewing
  a CR or LF ID preserves the row and footer reason and leaves A inert. Checking the revision
  before the ID failed six assertions across those two IDs.
- Host `make check` and ASan/UBSan passed with 7,037 C store assertions, 46 frozen launcher
  hashes, 63/63 launcher state/event pairs and 12,000 actions. The Python store suite passed
  34 tests, including 45 parity vectors, 500 valid stores and 500 byte mutations. The portable
  launcher link, desktop build and GCC 15 syntax checks passed.
- Round 1 used the local bundle because the linked index lock was denied. Docker socket access
  was denied locally. The round 2 entry records the maintainer and CI reruns at `d6a97e1`.

### Q23 — Gaming-state revision (2026-12-08, `q23-gaming-revision`, REVIEW)

- C and Python assign a 64-bit in-memory revision on resets, loads that replace state, and
  favorite/history edits. PFGS 1 bytes are unchanged. See `docs/contracts/GAMING_STATE.md`.
- Details remembers the revision on entry and after its own toggle. The add/remove regression
  failed three checks on the base, including a stale A press that dirtied the store.
  Replacement and direct edits still use `pf_launcher_gaming_changed()`.
- Host `make check` and ASan/UBSan passed. Gaming state had 7,025 C assertions and 30 Python
  tests. C/Python parity covered 45 vectors, 500 valid stores and 500 byte mutations. A seeded
  host probe also matched at UINT64_MAX, zero and one. The launcher passed 46 frozen hashes,
  63/63 state/event pairs and 12,000 actions. The portable link, desktop build and GCC 15
  syntax checks passed. The disabled row and footer were reviewed at 640x480 and 2x.
- All 24 source mutants failed runtime assertions. One initially survived the C suite by
  advancing the revision on CORRUPT. Adding revision checks to the shared load vectors caught it.
- The linked Git index lock and Docker socket were denied in the initial sandbox run.
  See round 2 for subsequent MIPS/QEMU evidence. Physical validation and G05/W03 remain open.

### Q20 — Review round 3 (2026-12-08, branch `q20-emulator-map`, REVIEW)

- Both parsers return CORRUPT for invalid UTF-8 after `{rom}` in a duplicate NES row.
  With the same vector, `row-local-utf8` (C) and `utf8-after-rows` (Python) each returned
  DUPLICATE (7). The shared test expected CORRUPT (1).
- The standalone C tests reuse a populated GB/NES map for an unsupported version and a valid
  two-argument GB plan for a relative emulator root. The full cleanup checks caught a retained
  entry count in `stale-future-map` and a populated plan in `stale-invalid-plan`.
  All four reviewer mutants failed runtime assertions.
- Host `make check` and ASan/UBSan each passed 957 emulator C checks and 46 launcher frame
  hashes. The 11 emulator Python tests, full discovery (174 tests), portable link, host frame
  gate, GCC 15 syntax check and desktop build passed.
- At `bb606d4`, the maintainer passed `make test-sdk-mipsel` under QEMU in the pinned image
  and reported `check=0 san=0 desktop=0 gcc15=0 mips=0`. The round-3 Docker invocation
  exited 126 before QEMU started because the sandbox denied daemon socket access.
- Stock launch arguments and physical handoff and return remain unverified. Q21, Q24 and
  G07/W04 remain open.
- The worktree index lock was denied. The local review commits are in
  `build/q20-fix3/q20-emulator-map.bundle` on top of `bb606d4`.

### Q20 — Review round 2 (2026-12-08, branch `q20-emulator-map`, REVIEW)

- Both parsers return CORRUPT for a trailing header space and a NUL in a duplicate row.
  The standalone C suite checks a populated GB/NES map after a corrupt header and a successful
  GB plan after NO_ADAPTER. Early and late failures share the same full-output assertions.
- All four review mutants passed the suite at `75e2629`. With the new tests, the trailing
  space and delayed NUL mutants returned 0 and 7 where 1 was required. The C mutants left
  a nonzero entry count and nonzero argv storage. All four failed runtime assertions on replay.
- Host `make check` and ASan/UBSan each passed 677 emulator C checks and 46 launcher frame
  hashes. The 11 emulator Python tests, full discovery (174 tests), portable link, host frame
  gate, GCC 15 syntax check and desktop build passed.
- At `75e2629` the maintainer passed `make test-sdk-mipsel` in the pinned image and reported
  `check=0 san=0 desktop=0 gcc15=0 mips=0`. The round-2 Docker invocation exited 126 at the
  daemon socket. The maintainer subsequently passed the pinned-image gate at `bb606d4`.
- Physical launch and return, Q21, Q24 and G07/W04 remain open.
- The worktree index lock was denied. The local review commits are in
  `build/q20-fix2/q20-emulator-map.bundle` on top of `75e2629`.

### Q20 — Review round 1 (2026-12-08, branch `q20-emulator-map`, REVIEW)

- The new frame gate caught a 5,536-byte frame in `test_bounds` before the scratch buffer
  moved to static storage. Host and mipsel targets compile the parser and standalone C tests
  at `-O0`, `-O2` and `-Os` with a 4,096-byte frame limit.
- C and Python share three error-precedence vectors. Standalone C checks every map field after
  a late row error, every argv slot and storage byte after overflow, and an invalid core path
  with both required placeholders. Parity covers case and UTF-8 spelling and both root arguments.
  CLI subprocess tests check the exit code and JSON for a directory and an invalid UTF-8 token.
- All 13 review mutants and one extra storage-only cleanup mutant failed runtime assertions.
  All nine previous survivors reproduced on the base suite. Skipping core validation now fails
  the standalone C suite as well as the existing parity coverage.
- Host `make check` and ASan/UBSan passed with 402 emulator C checks and 46 frozen launcher
  frame hashes each. The portable link, 11 emulator Python tests, full discovery (174 tests),
  GCC 15 syntax check and desktop build passed.
- Docker socket access was denied (exit 126). Mipsel execution and its frame gate remain open.
  The worktree index lock was denied. The round's commits use the bundle fallback under
  `build/q20-fix1/` against `cbe00ee`. Physical launch and return, Q21, Q24 and G07/W04 remain open.

### Q20 — Emulator launch map (2026-12-08, branch `q20-emulator-map`, REVIEW)

- PFEM v1 maps PFC1 keys to relative executable/core paths and whole argument fields.
  The pure C builder and Python mirror expand explicit roots into argv and cwd.
  `pf emulator-check` validates the map and lists configured systems in PFC1 order.
- Host gates passed. `make check` included 123 emulator C checks, seven emulator Python tests,
  46 launcher frame hashes and the portable link. ASan/UBSan repeated all 123 C checks.
  GCC 15 syntax checks and the SDL desktop build passed.
- Mutation result: 25/25 killed by runtime assertions. One survived the initial 24/25 run.
  A split CR followed by another digit now tests preservation of malformed future headers.
- Docker socket access was denied (exit 126). The mipsel/QEMU and target frame gates remain open.
  The shared Git index lock was also denied. Local commits are in `build/q20-emulator-map.bundle`
  against `0e28adc` for parent integration. Physical launch, Q21, Q24 and G07/W04 remain open.

### Q09b — Game details and favorite toggle (2026-12-07, PR #26 merged `8f7c1d9`, status DONE)

- Details screen (`PF_SCREEN_DETAILS`, appended; `opened==6`): A on a game row opens it,
  B returns to the same Games row and parent (global results stay reachable).
- Rows: PLATFORM, FILE basename, LANGUAGE/REGION `UNKNOWN` + `NO DEVICE METADATA` (rank is not
  evidence), CORE `NOT CONFIGURED`. Values right-aligned at x=604 with ellipsis.
- FAVORITE toggles through the Q09a store with the Q07 game ID (`rom_root_id`, default `main`);
  disabled reasons: `FAVORITES NOT CONFIGURED`, `ID NOT SUPPORTED`, `FAVORITES FULL`,
  `FAVORITES UNAVAILABLE`. PLAY is always disabled: `NO EMULATOR ADAPTER YET`.
- Save failures stay visible as `FAVORITES NOT SAVED (<STATUS>)`. The portable core never
  touches files; `apps/graphics-demo/gaming_store.h` saves only after a dirty mutation.
- Desktop: opt-in `--gaming-root DIR` and `--rom-root-id ID`; no default path, no discovery.
- An over-long game ID is unreachable through the catalog alone: `PF_CATALOG_MAX_STRING` 1023
  plus a 32-byte root gives exactly `PF_GS_MAX_GAME_ID` (1067). The test covers 1067 (OK) and
  a 33-byte root (rejected, row disabled).
- Implementation by delegated worker (gpt-6-luna) stopped at its iteration cap, uncommitted;
  finished and verified by the lead. Lead fixes, each test-first (RED on the worker tree):
  - favorite action error was sticky across entries (RED: `launcher_test.c:2374`, `:2376`);
    reset on entry;
  - `normalize` returned stale details to Games after the Games clamp, leaving no row
    selected (RED: `launcher_test.c:2403`); details block moved before the clamp;
  - `test_details_title_fits` was defined but never called (build broke under `-Werror`) and
    sampled the wrong rows; now registered and measured at `PF_LIST_TITLE_Y`.
  Added coverage (not TDD, behaviour already present): desktop read-only root -> `READ_ONLY`,
  no save when not dirty (both slots unchanged by inode and size).
- Frames: 6 rows added (`details_gaming_off`, `details_favorite_off`, `details_favorite_on`,
  `details_save_error`, `details_long_title`, `details_non_ascii`). After review round 1, 30
  of the 40 base rows are byte-identical; 10 Games rows differ only in the footer
  (`A DETAILS`). PNGs regenerated from the binary and hash-matched, reviewed visually.
- Mutation: 23/23 killed by a failing CHECK/frame line (focus bounds, B parent, PLAY inert,
  polarity, dirty flag, full guard, status reset, save line, normalize order, app save).
- Gates: `make check`, `make test-sanitize`, mipsel QEMU, `make desktop`, GCC 15 syntax-only.
  (Corrected in round 4: the `-Wframe-larger-than=4096` run used `-fsyntax-only`, which never
  computes frames; the real gate is now in `test-sdk-mipsel`.) Host and QEMU tested only; no
  physical keys or device validation.
- Open (G05/G06 not complete): favorites and recent list views, star markers in lists, device
  metadata reader, emulator adapter and Play (G07), history recording after a real launch.
- Review round 1 (Codex `gpt-6.2-sol`, high, on `1a979ee`): REQUEST_CHANGES, 3 major + 5 minor.
  Fixed test-first (RED on `1a979ee`, `~/.hermes` scratch `r1-red.txt`):
  - major: CR/LF Q07 IDs started enabled with the wrong reason (RED `:2597`, `:2599`,
    `:2602`); major: a disabled FAVORITE row still mutated the store after the caller repaired
    it (RED `:2488`). One `details_favorite_eval` now drives focus, row, footer and input.
  - minor: stale Details on an empty catalog reported Games but drew Platforms (RED `:2625`,
    `:2629`); the Details check now runs first in `normalize`, then the Games checks.
  - minor: no `_` glyph, so `READ_ONLY` drew a box (RED `ui_test.c:63`); glyph added.
  - minor: the Games footer still read `PLAY NEEDS AN EMULATOR ADAPTER` while A opens Details
    (RED `:2647`); footer is now `A DETAILS`. 11 Games/save-error frame rows and one frozen
    differential head hash re-frozen; the other 35 rows are byte-identical.
  - minor: tests now assert exact reasons, the filtered-match ID, removal at capacity and a
    save error surviving a clean action (the last two had no code defect).
  - minor: UI_DESIGN/PROJECT_STATE no longer say Details does not exist.
  - Not changed, for owner decision: the reviewer's major asks A on a global result to open
    Details directly. Q08d (UI_DESIGN, merged) and the Q09b brief both specify the Games hop,
    so this is a navigation change, not a slice defect. Owner decided on 2026-12-07 for the
    direct route; implemented in review round 4.
  Mutation round 1: 20 killed by a FAIL line, 1 by `-Werror`, 1 equivalent (dead
  `!s->catalog` check, removed). Fixture: `details-ids.pfc` (156 bytes, synthetic CR/LF paths).
- Review round 2 (same reviewer, on `82e9b6f`): REQUEST_CHANGES, 1 major + 2 minor + 1 nit.
  Fixed test-first (RED on `82e9b6f`, scratch `r2-red.txt`):
  - major: a Details state whose platform was changed under a stale match table toggled the
    other platform's game (RED `:2704`, `:2710`). `details_record` now accepts only a record
    of the current platform; normalize, drawing and input all use it.
  - minor: `favorite_count` above 1000 read `FAVORITES FULL`; it is an invalid store, so it
    now reads `FAVORITES UNAVAILABLE` (RED `:2792`, `:2795`).
  - minor: three surviving reviewer mutants now killed by new tests: first record on every
    bufferless row (`:2742`), invalid focus clamped to FAVORITE (`:2766`), two saves per
    dirty action (`desktop_gaming_test.c:45`, generation must be 1).
  - nit: header `opened` list documents 6; frame totals above corrected. The shared `_`
    glyph also changes list titles containing `_` (they drew a box before); among frozen
    frames only `details_save_error` changed for it (reviewer pixel diff: the 10 Games
    rows differ in the footer only).
  Mutation round 2 (new and round-1 set re-run on the new code): 25 killed by a FAIL line,
  2 by `-Werror`; two redundant guards removed as equivalent (record-range check implied
  by the system check on contiguous groups, and a NULL-catalog check already done by
  `pf_catalog_get`).
- Review round 3 (same reviewer, on `dc5508d`): REQUEST_CHANGES, 2 major + 2 minor, plus
  5 surviving reviewer mutants. Fixed test-first (RED on `dc5508d`, scratch `r3-red.txt`):
  - major: removing or shrinking the match buffer during a filtered Details visit toggled
    the unfiltered first game (RED `:2839-2841`). Details now binds the record index and an
    FNV-1a hash of its path on entry; A, drawing and normalize act only while the focused
    row maps to that record and path. The only undetected case is another game at the same
    index with the same 32-bit path hash.
  - major: an over-capacity store repaired by the caller during the visit enabled FAVORITE
    (RED `:2869-2877`). Entry latches `INVALID` for a count above 1000, as does A on a
    store that turned invalid mid-visit; re-entry clears it.
  - minor: stale Details recovery (RED `:2905`, `:2909`). The first action on a stale
    Details only falls back, rebuilds the rows of the current platform and is consumed;
    a refreshed catalog is indexed before the Details check, so B lands in Games on row 1;
    Games opens Details only on a readable row of its platform and otherwise shows
    `A DETAILS` disabled with `UNREADABLE ENTRY`.
  - minor: the portable launcher linked the persistence code (`fsync`, `mkstemp`, `lstat`,
    `realpath`). Split into `storage_id.c` + `gaming_state_core.c` (pure C11, linked by
    the launcher) and `storage.c` + `gaming_state.c` (filesystem, linked by apps).
    `make test-launcher-portable` (in `check`) links the launcher without them;
    `test-sdk-mipsel` links the same set for MIPS. (Corrected in round 4: the symbol check
    rejects write-side file calls; the catalog reader's read-only stdio is allowed.)
  - surviving mutants: latched error masked at exact capacity and RIGHT toggling FAVORITE
    are killed by `test_details_latched_error_at_capacity`; the three desktop ROM-root
    mutants by `pf_desktop_parse_args`/`pf_desktop_open_gaming` (moved from `desktop.c`
    into `gaming_store.h`) and `desktop_gaming_test.c`.
  Mutation round 3 (round 1-3 sets re-run on the final code, `r3-mutants.txt`): 35 killed
  by a FAIL line, 3 only by `-Werror`, 1 by ASan `heap-buffer-overflow` and two FAIL lines
  (the `game_index` bound); 18 earlier mutants target code since rewritten. One survivor
  kept on purpose:
  ignoring the record index is equivalent while path hashes differ; it remains to make a
  hash collision also need the same index. Removed as equivalent: the `indexed` guards on
  the binding and the Details fallback, opened 6 in the Games bounce check, and the
  `match_count` bound in `details_record`.
- Review round 4 (same reviewer, on `8437c60`): REQUEST_CHANGES, 3 major + 4 minor, plus
  4 surviving reviewer mutants. Fixed test-first (RED on `8437c60`: 24 launcher and 7
  desktop failures, scratch `r4-red.txt`):
  - major: the path hash collides (`costarring.zip` and `liquid.zip` are both `d8b4e1b0`)
    and ignores the ROM root. Details now stores the entry's full Q07 ID and compares it
    exactly; the path hash is gone.
  - major: a refresh that took the row out of the filter left A active on the old slot.
    Details no longer depends on the parent list at all: it validates only its own record
    and ID, and B rebuilds the parent list before choosing a row.
  - major: a FAVORITE shown FULL or UNAVAILABLE became actionable after a repair. Entry
    snapshots the store's count and the game's membership; any change made elsewhere keeps
    `FAVORITES UNAVAILABLE` until re-entry (Details' own toggle updates the snapshot).
  - minor: B from an invalid Details focused the tools row. Back focuses the bound game's
    row, else the first readable row, else the tools row.
  - minor: the Games footer offered `A DETAILS` on a row A refused. Lists, footers and A
    share one check (title and path read); same for Global Results.
  - minor: `--gaming-root --rom-root-id` took the next option as a directory. Options take
    `--name VALUE` or `--name=VALUE`; a missing, empty or `-`-prefixed separate value exits 2.
  - minor: two claimed desktop kills lacked coverage; `test_options_reach_launcher` checks
    the saved `game:v1:xtra:` ID, and the no-root save runs in a clean directory.
  - owner decision (2026-12-07): A on a global result opens Details; B returns to Global
    Results with the saved query, filter and result. Frames re-frozen:
    `global_result_opened_details` 43b9731f (was `global_result_opened_game`),
    `global_result_back_to_results` 57ee1da0 and `global_results_later_page` 34a1678b
    (footer `A DETAILS` only), `details_after_aruq_result_up` 80a1a7e9 (was
    `games_after_aruq_tools_focused`). The other 42 rows are unchanged.
  - stack (found by the maintainer): the 1 KiB title/path/ID buffers pushed MIPS32 `-O2`
    frames to 4632 bytes (`pf_launcher_draw`) and 4224 (`restore_parent`). Readability now
    reads both strings into one buffer; maximum 3608 (`-O2`). `test-sdk-mipsel` compiles
    launcher.c at `-O0`, `-O2` and `-Os` with `-Wframe-larger-than=4096 -Werror` (an injected
    4200-byte local fails it with a 5240-byte frame).
  Mutation round 4 (`r4-mutants.txt`): 46 mutants of the new code, all killed by a FAIL line
  (two `-Werror`-only kills were rerun as compiling variants, both killed by a FAIL). Removed as
  redundant: the row bounds in `row_game`, whose callers pass normalized rows.
- Review round 5 (same reviewer, on `8d2fb55`): REQUEST_CHANGES, 2 major + 4 minor, plus
  3 surviving reviewer mutants (one equivalent). Fixed test-first (RED on `8d2fb55`: 19
  launcher failures, scratch `r5-red.txt`); the reviewer's probes replayed on the fix:
  - major: FAVORITE became actionable after it was shown disabled: a store attached after
    entry (NULL snapshot equal to an empty store), and a store changed and then restored to
    the entry count and membership. Entry now records the store pointer and whether it
    passed Q09a validation; another store keeps FAVORITE unavailable. A restored store is
    indistinguishable without a revision, so callers report outside changes with the new
    `pf_launcher_gaming_changed()`, which latches `FAVORITES UNAVAILABLE` until re-entry.
    Residual, by contract: the reviewer's probe that corrupts and restores the store between
    frames without that call still toggles on A (the store is identical to entry, and the
    `const` draw cannot record what it showed); the only caller, the desktop app, changes
    the store only through launcher input. A store revision counter would close it (Q09a).
  - major: after a catalog refresh B focused the bound record's old row (another game).
    B finds the bound identity in the rebuilt list, else the first readable row (so a ROM
    root swap, which changes every ID, now lands on row 1, where round 4 kept the old row).
  - minor: a store invalid on entry (`next_seq=0`) started on an enabled FAVORITE. Entry
    runs the Q09a validator (`pf_gs_validate_state`, shared via the internal header).
  - minor: unrepresentable IDs (invalid ROM root) compared equal as `""` across games.
    Without a Q07 ID the identity key is `-:<system>:<path>`, which no Q07 ID can equal;
    `details_id_ok` keeps FAVORITE off for it.
  - minor: a stale Details with the catalog detached dispatched its first action to Home
    or Mode. The stale check now runs right after the first normalize, before dispatch.
  - minor: the portable gate allowed write-mode `fopen` anywhere. Only `catalog.o` may
    import read-only stdio, its `fopen` must use `"rb"` (source check), every other object
    imports no file call, and an `nm` failure fails the gate (each negative probe run).
  - surviving mutants: title loss during Details and the title check on Global A are now
    killed by `test_details_unreadable_title_row`; the save-call ROM-root fallback is
    equivalent (the outer guard requires a gaming root), as the reviewer noted.
  Mutation round 5 (`r5-mutants.txt`): 57 mutants (the round 4 set re-run, adapted where the
  lines were rewritten, plus 16 new), all killed by a FAIL line; two `-Werror`-only kills
  also have compiling variants killed by a FAIL. Removed as equivalent: the `opened==6` guard
  in `pf_launcher_gaming_changed` (entering Details clears the status) and the ID check
  before reading entry membership (eligibility stops at `ID NOT SUPPORTED` first).
  MIPS GCC frames after the fix: `pf_launcher_draw` 3664 B at `-O2`, `restore_parent` 3248.
- Review round 6 (same reviewer, on `deedba9`): REQUEST_CHANGES, 1 major + 4 minor + 1
  suspected; the reviewer accepted the notification contract above for this slice. Fixed
  test-first (RED on `deedba9`: 13 launcher failures, scratch `r6-red.txt`; the gate probes
  below); the reviewer's `new_probes.c` replayed on the fix:
  - major: B from Games used the caller's current platform and filter, so a platform
    changed during Details returned to another list (next A opened `gba.zip`). Entry now
    saves the Games platform, query and language filter; B restores them first.
  - minor: with two rows sharing an ID (PFC1 allows duplicate paths) B focused the first
    one, and scanning every row made B from the last of 10,437 results 2.3x slower. Entry
    saves the row; B keeps it while it still holds the bound record and key, then scans.
    Reviewer's bench, 3 runs each: base 15.6-15.8 ms, `deedba9` 36.5-37.3, fix 15.7-16.6.
  - minor: the fallback key `-:<system>:<path>` ignored the ROM root, so `bad:root` to
    `other:root` kept Details open. It is now `-:<system>:<root length>:<root>:<path>`
    (unambiguous; cut only for a root over about 35 bytes beside a path near 1023 bytes).
  - minor: `fopen (path,"wb")` (space or tab before the parenthesis) passed the source
    check. `catalog.c` must now hold the token `fopen` exactly once, as `fopen(path,"rb")`;
    negative probes (space, tab + `"r+b"`, a second `fopen`, a split call, `"wb"`, launcher
    `fopen`, catalog `fputc`, core `fopen`, failing `nm`) each fail the gate.
  - minor: the round-5 claim above that `test_details_unreadable_title_row` kills "ignore
    title loss during Details" was wrong: its fixture also changed the path, so the ID
    check alone closed Details. The test now changes only record 1's title; the mutant
    fails it (`T01`).
  - suspected: a replaced store freed during Details left a dangling entry pointer.
    `pf_launcher_gaming_changed()` now clears it (and no longer latches a status, which
    became redundant), and the header requires the call before freeing.
  Mutation round 6 (`r6-mutants.txt`): 66 mutants (round 5 set re-run, six re-derived on
  rewritten lines, plus 12 new), all killed by a FAIL line except the two `-Werror`-only
  kills, whose compiling variants are killed by a FAIL. Removed as equivalent:
  `global_scope=0` in the Games restore (both routes already set it) and the status latch
  in the notification. Kept, equivalent: saving the Games platform from `s->platform`
  rather than the game's system (Games rows always match). MIPS GCC frames: `pf_launcher_draw`
  3720 B at `-O2`, `restore_parent` 3256.

### Q09a — Favorites and history store (2026-12-07, PR #25 merged `18945be`, status DONE)
- Added `docs/contracts/GAMING_STATE.md`, fixed-capacity C SDK state, stdlib Python mirror,
  generated synthetic vectors, and host/sanitizer/QEMU test wiring. Q09a excludes launcher
  UI, details, catalog migration UX, metadata sidecars, and launching.
- C state is approximately 1.18 MB and documented as static/heap-only. No automatic local in
  `gaming_state.c` exceeds 4 KiB. Save revalidates the bounded serialized slots without
  materializing a state object; single writer per gaming root is assumed. Both-corrupt stores
  refuse save without rewriting; reset/recovery is a future explicit action.
- C coverage: 3,093 assertions across named C test functions, including 34 shared status
  vectors; favorite/history/ID N/N+1 limits; sequence and generation overflow; slot target
  alternation and fallback; syscall-seam failures; read-only root; both-corrupt/future-schema
  byte+mtime preservation; argument invariance; unmatched-ID retention; whole-run synthetic
  ROM-byte preservation. Corpus generated by `generate.py`; the over-size file is built at runtime.
- Python/ctypes: 10 Python tests; C/Python status parity on all 34 vectors, 500 seeded valid
  states with identical save bytes, and 500 seeded single-byte mutations with identical
  statuses. Output: `gaming-state parity: vectors=34, valid_states=500, mutations=500`.
- Gates: `make check PYTHON=<project venv>` passed; final Python tail `Ran 28 tests in
  0.522s` / `OK`. `make test-sanitize` passed (gaming-state C: 3,093 assertions; final
  `transport-test: 0 failures, 2588 assertions, 29 scenarios`). Pinned MIPS QEMU passed
  (gaming-state C: 3,093 assertions; final `transport-test: 0 failures, 2588 assertions,
  29 scenarios`). GCC 15 syntax-only checks on both C files and header self-containment passed.
- Mutation suite ran from isolated `q09a-*` scratch CWDs with isolated Python bytecode caches;
  worktree status was checked clean after each. **28/28 killed**:

All 28 mutants were killed (mutant, site: killing test):
- Skip CRC validation, `gaming_state.py:207`: `test_shared_case_statuses_python`
- Skip C CRC validation, `gaming_state.c:206`: `test_shared_cases`
- Accept duplicate favorite, `gaming_state.py:141`: `test_shared_case_statuses_python`
- Accept duplicate favorite in C, `gaming_state.c:224`: `test_shared_cases`
- Record failed play, `gaming_state.py:87`: `test_roundtrip_success_and_non_success`
- Record cancelled play, `gaming_state.py:87`: `test_roundtrip_success_and_non_success`
- Record failed play in C, `gaming_state.c:450`: `test_restart_outcomes_and_rom`
- Record cancelled play in C, `gaming_state.c:450`: `test_restart_outcomes_and_rom`
- Overwrite selected slot, `gaming_state.py:122`:
  `test_save_avoids_selected_slot_even_if_generation_parity_is_unusual`
- Overwrite selected C slot, `gaming_state.c:599`: `test_generations_and_corruption`
- Drop unmatched report, `gaming_state.py:106`: `test_eviction_and_missing_ids_retained`
- Discard unmatched Python IDs, `gaming_state.py:103`: `test_eviction_and_missing_ids_retained`
- Favorite bound +1, `gaming_state.py:77`: `test_favorite_capacity_is_exact`
- Favorite bound +1 in C, `gaming_state.c:426`: `test_favorite_and_id_bounds`
- History bound +1, `gaming_state.py:99`: `test_eviction_and_missing_ids_retained`
- History bound +1 in C, `gaming_state.c:461`: `test_history_eviction_and_overflow`
- Accept CR, `gaming_state.py:180`: `test_shared_case_statuses_python`
- Accept CR in C, `gaming_state.c:150`: `test_shared_cases`
- Accept schema 2, `gaming_state.py:190`: `test_shared_case_statuses_python`
- Accept schema 2 in C, `gaming_state.c:178`: `test_shared_cases`
- Ignore sequence overflow, `gaming_state.py:89`: `test_overflow_is_nonmutating`
- Ignore sequence overflow in C, `gaming_state.c:453`: `test_history_eviction_and_overflow`
- Evict newest history item, `gaming_state.py:100`: `test_eviction_and_missing_ids_retained`
- Evict newest history item in C, `gaming_state.c:462`: `test_history_eviction_and_overflow`
- Accept leading-zero generation, `gaming_state.py:196`: `test_shared_case_statuses_python`
- Ignore unknown Python tag, `gaming_state.py:224`: `test_shared_case_statuses_python`
- Ignore C unmatched counts, `gaming_state.c:508`: `test_unmatched_and_argument_validation`
- Discard unmatched C IDs, `gaming_state.c:503`: `test_unmatched_and_argument_validation`

- Independent review round 1 (Codex gpt-6.1-sol on `7380b04`, PR #25): both runs were cut
  off by the provider's content filter before a verdict; findings were recovered from the
  reviewer's own probes and re-run by the maintainer. Verified findings and fixes:
  (1) Python saved over an unreadable slot next to a valid one (C refused) → an unreadable
  slot is now FALLBACK on load and blocks save with READ_ONLY/IO in both; (2) C read past
  the buffer on a file holding only `"\n"` (UBSan `gaming_state.c:154`) → files under two
  bytes are CORRUPT before any scan; (3) game IDs with CR/LF are valid Q07 IDs but break the
  line format (C accepted LF and CR, Python CR), so a save could not be reloaded → rejected
  as INVALID by set/record/save; (4) a saturated `play_count` reset to 1 in C → saturates
  in both; (5) C refused to save a file of exactly 1,179,264 bytes → save buffer holds the
  bound plus the terminator; (6) schema classification diverged (`PFGS 4294967296`, 5,000
  digits, future header on a non-UTF-8 or over-size file) and long digit runs raised
  `ValueError` in Python → the first line is classified first, any canonical decimal > 1
  at any width is UNSUPPORTED, numeric fields are capped at 10 digits; (7) `last_seq` 0 and
  `next_seq` 0 were accepted, and Python saved `1.0`/`True` counters or `enabled=1` →
  rejected; (8) five reviewer mutants survived (C09, C12, P09, P10, P12).
- Evidence: the new tests fail on `7380b04` (C crashes on `only_lf`; without it 1,396
  failures; Python 27 failures + 2 errors). On the fix the reviewer's probes report slot
  matrix 49/49 C=Python, differential 7,101 inputs with 0 status disagreements, `one-lf`
  CORRUPT under ASan/UBSan. 27/27 maintainer-run mutants killed, including the five
  survivors, each with a named killing test. C: 6,733 assertions, 45 shared vectors;
  Python: 20 tests; `gaming-state parity: vectors=45, valid_states=500, mutations=500`.
- Independent review round 2 (Codex gpt-6.1-sol on `68f9c68`, verdict delivered): round-1
  fixes confirmed except the NUL wording. Findings and fixes: (1) a future header whose
  digits run past the bounded read window was CORRUPT and overwritten → judged on the
  digits read, UNSUPPORTED in both; (2) mutations trusted caller-owned state (Python
  appended to `favorites=[1]`, C re-sorted unsorted favorites or bumped a zero count) →
  `set_favorite`/`record_play`/`save` validate the whole state first and change nothing on
  INVALID; (3) a missing gaming root loaded as EMPTY and C cleared the caller's state →
  missing or non-directory root is IO (READ_ONLY on permission) per STORAGE.md section 5,
  state untouched; (4) Python `save` copied the written generation back, C did not → save
  takes the state read-only in both; (5) the unreadable-slot test covered only slot B, and
  no C test read-failed beside a valid peer (C16, C17, P16 survived) → both orientations,
  plus an internal read seam (`sdk/src/gaming_state_hooks.h`, not public SDK) for an EIO
  beside a valid slot; (6) the contract called NUL IDs valid Q07 identities → corrected.
- Evidence: the new tests fail on `e056aac` (C 35 failures; Python 10 failures + 2
  errors). Reviewer probes on the fix: slot matrix 64/64, differential 6,616 inputs with 0
  disagreements, long-header future file preserved in both. 40 mutants (the reviewer's 33,
  C16/C17/P16, 7 new on these fixes): 35 killed; 5 equivalent survivors, each masked by an
  earlier check (C02 header check, P04/P08 state validator, P14 bounded read, N1 ENOTDIR).
  C: 6,830 assertions; Python: 25 tests.
- Independent review round 3 (Codex gpt-6.1-sol on `25f11c7`): the run was cut off by the
  provider's content filter before a verdict; findings were recovered from the reviewer's
  probes and re-run by the maintainer. Its probes confirmed the round-2 fixes (slot matrix
  100 pairs x 2 languages, missing/file/unreadable root, differential 5,638 inputs, API
  contract all PASS) and found: (1) C `valid_id` scanned caller-owned ID arrays with
  string calls, so an array without a NUL read past the state (ASan heap-buffer-overflow
  from `pf_gs_set_favorite`) → the scan is bounded to `PF_GS_MAX_GAME_ID + 1` bytes first
  and such IDs are INVALID; (2) a permission error from `read()` was IO in C but READ_ONLY
  in Python → C applies the STORAGE.md errno table at the read stage too.
- Evidence: the new tests fail on `25f11c7` (C 1 failure, ASan abort in `valid_id`). On the
  fix the reviewer's probes pass, including `EACCES read: C FALLBACK READ_ONLY Python
  FALLBACK READ_ONLY` and the unterminated-ID program (`status=INVALID`, sanitizer clean).
  42 mutants: 36 killed, 1 non-compiling (rewritten and killed), 5 equivalent as before.
  C: 6,845 assertions; Python: 25 tests.
- Independent review round 4: Codex gpt-6.2-sol (logic-only brief) was again cut off by the
  provider's content filter before a verdict. A second reviewer (gpt-6-luna via the agent's
  delegation lane, full scope including sanitizers) returned REQUEST_CHANGES: (1) major:
  `pf_gs_is_favorite` and `pf_gs_count_unmatched` walked caller counts above the fixed
  capacities (UBSan index 1000 out of bounds) → `is_favorite` treats such a count as "not
  a favorite" with bounded compares, `favorite_at`/`history_at` also check capacity, and
  `count_unmatched` validates the whole state (INVALID before any callback, in both
  languages); (2) minor: the root `stat` stage mapped EROFS to IO → C uses one
  `errno_status()` helper for stat, open and read, Python uses `_READ_ONLY_ERRNOS` for the
  root too; (3) minor: queue lines added by this PR exceeded 100 characters → the two
  table rows are shortened, the mutation table is a wrapped list, and a stray empty Q08c
  heading from the main merge is removed. Its survivor (duplicate caller favorites
  accepted) now has a test.
- Evidence: the new tests fail on `8b9cc5c` (C count_unmatched checks; Python 9 failures +
  1 error), the reviewer's UBSan probe aborts on `8b9cc5c` and passes on the fix; 10 new
  mutants on the changed lines, 10 killed. C: 6,884 assertions; Python: 26 tests.
- Independent review round 5 (gpt-6-luna, reasoning max, on `15aff4e`, every public
  function audited against malformed heap state): REQUEST_CHANGES. (1) major: the
  `count_unmatched` callback could grow the counts after validation and push the scan
  past the arrays (UBSan index 1000) → C scans the counts validated on entry, Python
  scans a snapshot (it looped forever before); (2) minor: Python `is_favorite` was true
  on a favorites list above capacity where C is false → same cap in Python; (3) minor:
  `favorite_at`/`history_at` returned rows of an over-capacity list → NULL for every
  index, contract reworded. Tests were written first: RED on `15aff4e` with C 6 failures
  plus the UBSan abort and Python 1 failure plus 1 hang. 10 mutants on the fix, 10 killed
  (one survivor at exactly capacity + 1 led to an extra test). C: 6,900 assertions;
  Python: 28 tests.
- Open: Q07 itself accepts IDs with CR/LF (store-side rejection only). Q09b details/UI and
  G05/G06 parent acceptance remain open. No physical validation.

### Q08d — Right-aligned counts and summaries (2026-12-07, q08d-right-align, PR #24, DONE)
- Owner request after trying Q08c: the Platforms total ROM count and `ALL PLATFORMS` align
  right. Platforms now draws `PLATFORMS` (scale 3) left and the total count at x=604/y=88,
  matching Games and Global Results. All three tools-row summaries (`ALL PLATFORMS`,
  `ALL TITLES`, query/filter text) end at x=604, capped at 21 cells; no behaviour change.
- Frames: Home/Mode hashes unchanged (3266a369, 6325e52b, f988f4af, 75b6191f); affected
  Platforms/Games/Global Results frame re-frozen for the moved text; Search frames unchanged.
  Base-differential head hashes updated: `AAUABDBBA` 0x7db8e8f0->0x5a221578,
  `AAUABDBBAA` 0x0e255184->0x9216b5b4. PNGs reviewed at 640x480. Host-only.
- Independent review (Codex gpt-6.1-sol, high): APPROVE, two doc nits fixed (heading length,
  Q08c table status). Reviewer: state/input source byte-identical, 150,000 differential
  actions 0 mismatches, 6,274 summary probes, 18 frames changed only in the intended regions.

### Q08c — Global search, Y shortcut and paging (2026-12-06, q08c-global-search, PR #23, DONE)
- Design: Platforms adds the first `SEARCH ALL GAMES` row but opens focused on the
  first real platform. A/Y opens a catalog-wide Q08a keyboard. DONE/B opens ordered
  global results with platform subtitles; result A enters its unfiltered platform
  Games list at the correct page. B returns to the same global result/query/filter;
  B from results clears global search and returns to Platforms focused on its tool row.
  Y uses global scope on Platforms/results and platform scope on Games; Home, Mode,
  and either keyboard ignore it. Play remains disabled.
- State/input: old action values remain unchanged; appended `PF_SEARCH`,
  `PF_PAGE_PREV`, `PF_PAGE_NEXT`. New `opened` 4/5 levels require global scope and a
  catalog; invalid combinations normalize to existing fallbacks. Global matching uses
  caller-owned catalog-sized indices, catalog order, ASCII substring matching, and
  the language filter; undersized/missing buffers disable A with a reason.
- Paging/UI: LEFT/RIGHT remain; L1/R1 page on Platforms, Games, Global Results,
  clamp at edges, and keep row slot where possible. Right-edge track/thumb use theme
  tokens at x=608/606; 592x38 rows stay unchanged. Row titles end by x=598 (47 cells
  from x=34), leaving an 8-pixel gap before the thumb. Hints are
  `L1 R1 PAGE  Y SEARCH  B BACK`; page count remains visible.
- Tests: independent record-ID reference checks across golden, browser, and
  search-many catalogs (21 query/filter sets); global result first/page-boundary/last
  navigation, preserve/clear back stack, Y contexts, page clamps, missing/small
  buffer, 31/32/33 query lengths, and indicator first/middle/last positions. Six
  screens receive valid/invalid normalization probes. 12,000 random action steps
  include the appended actions; required state/event matrix is 54/54 pairs.
- Frames: 40 hashes pass. Home `3266a369`, connected-focus `6325e52b`, Applications
  `f988f4af`, and no-catalog Mode `75b6191f` are unchanged. Intentional changes:
  `platforms_empty_catalog` 1f65d423->2197f6b4; `platforms_golden`
  f7b824d7->7db8e8f0; `platforms_golden_page2` 18107741->f7558b29;
  `platforms_browser_empty_platform` 1b497c21->a773f136 (tool row, page slots,
  page indicator and hints). Games: `games_golden_gba` ff22bfcb->a3dc4a30;
  `games_browser_arcade_page3` a9fd02d4->77d64ec3;
  `games_browser_gba_long_title` c125b957->7967c0a0;
  `games_browser_gba_last_page` 3368edff->90b59330;
  `games_browser_ps1_single` 79fdf860->bcddfa0b;
  `games_tools_focused` 44c5c50e->c2ee3495;
  `games_filtered_query` a78da8c8->819392f3;
  `games_filtered_later_page` 7845a660->412b8e30;
  `games_no_matches` 0f300cbd->a096ae52 (L1/R1/Y hints, indicator, and clean
  single no-match message). Q08a keyboard frames changed only for the updated
  Y no-op footer hint: `search_empty` dc1c0f54->b892e8c7;
  `search_query` 58fecebc->39e533cf;
  `search_query_full_disabled` 43193114->726c1c17;
  `search_action_key` 6e72f1ac->dc2c74ef;
  `search_space_full_disabled` cb51063c->c3ca6e3f;
  `search_language_hidden` 7402a100->9ef0bc4b. New frame hashes:
  `platforms_tools_focused` 15835c7c; `global_search_empty` 93c11607;
  `platforms_tools_capacity_disabled` 26816d37; `platforms_tool_row_after_page_prev`
  4c880448; `global_search_after_aruqa` 67cafb47;
  `games_after_aruq_tools_focused` cefa6a77;
  `global_search_query_golden` de86a70f; `global_search_query_browser` 61a509df;
  `global_results_page1` 52412695; `global_results_later_page` 560d583b;
  `global_no_matches` 9e7c24ea; `global_result_opened_game` 6661e823;
  `global_result_back_to_results` 696786e0; `games_after_r1` 30afad4b;
  `games_after_l1` 6661e823; `y_from_platforms` 93c11607;
  `y_from_games` b892e8c7. Native-size PNGs are scratch-only under `q08c-png/`.
- Mutation check: 16/16 original scratch-copy single-point mutants were killed:
  `global_catalog_order_scope`/`global_capacity` -> `global_search_empty`;
  `global_casefold` -> `global_search_query_golden`;
  `language_rank_filter` -> `test_global_matching`;
  `result_local_offset` -> `global_result_opened_game`;
  `global_done_focus`/`global_return_query` -> `test_global_navigation`;
  `global_missing_guard` -> `test_global_buffer_and_shortcuts`;
  `platform_y_scope`/`initial_platform_focus` -> `y_from_platforms`/
  `test_platform_navigation`; `game_y_noop` -> `y_from_games`;
  `page_prev_wrap` -> `test_platform_navigation`; `page_next_wrap` ->
  `test_filtered_paging`; `indicator_one_page`/`indicator_thumb_position` ->
  `games_golden_gba`/`platforms_golden_page2`; `no_match_page_overprint` ->
  `global_no_matches`. No survivors or NOANCHOR mutants.
- Independent review round 1 (Codex gpt-6.1-sol on `f8795a2`, REQUEST_CHANGES):
  (1) Platforms checked its platform-sized buffer instead of catalog capacity;
  catalog-sized checks now disable the tool row and A safely; Y mirrors A and is a
  no-op while the buffer is short (`test_global_capacity_platform_row`).
  (2) Platform search from a global-result Games list overwrote the saved global
  query/filter; global query/filter now have separate fields and normalize safely,
  while Games searches independently (`test_global_query_survives_platform_search`,
  `test_new_global_fields_normalization`). (3) Paging to Platforms index 0 kept a
  stale platform; all navigation now canonicalizes the tool row to platform 0
  (`test_platform_page_prev_tool_row`). (4) LEFT/RIGHT shared the new shoulder
  paging behavior; Platforms LEFT/RIGHT now retain the base `pf_list_move` semantics,
  with 12,000 seeded reference-model actions plus `test_platform_left_right_compatibility`.
  The added tests fail on the reviewed source: `test_global_capacity_platform_row`
  lines 1163/1165; query preservation lines 1195/1204/1205; tools-row canonicalization
  lines 1227/1229; base LEFT regression lines 302/395. Fixed-tree output:
  `launcher-base-navigation: 12000 actions, 0 mismatches`;
  `launcher-test: 0 failure(s), 40 frame hash(es)`; `state_event_pairs=54/54`
  and `sequence_steps=12000`.
- The reviewer's five survivors are now caught in scratch copies of the fixed tree:
  `indicator_no_minimum` and `indicator_narrow_minimum` by
  `test_global_subtitle_and_indicator_minimum` (12-pixel thumb assertion);
  `global_subtitle_arcade` by the same test's subtitle pixel check;
  `search_r1_types_key` and `search_y_clears_query` by
  `test_global_search_shortcut_noops_keep_query`. Reintroduced mutations were tested
  separately; none were applied to the worktree.
- Maintainer verification of round 1: the reviewer probe, `ADL`/`ARUQA` snapshots and
  all five mutants were re-run independently (RED on `f8795a2`, GREEN/KILLED after).
  It also found that the tools row of a Games list opened from a global result
  launched global search while labelled as platform search; it now opens platform
  search like Y, and B returns to the saved global results
  (`test_global_query_survives_platform_search`, second leg). Y on Games is a no-op
  when the platform buffer is short, matching A.
- Independent review round 2 (Codex gpt-6.1-sol on `22ad2a1`, REQUEST_CHANGES with minors
  only): all round-1 findings and the maintainer fix verified FIXED. (1) Result Games
  skipped clamping focus to the filtered count; (2) normalization kept `global_scope` on
  Games opened from a result. Focus now clamps to the visible count and global scope is
  cleared outside levels 4/5 (`test_result_games_normalization`, RED on `22ad2a1`). The
  reviewer's normalization matrix (55,296 cases per catalog) went from 864 scope and 576
  focus violations to 0. The surviving mutant `results_y_no_reload` removes a reload that
  is redundant on reachable paths. The desktop key-switch nit is kept to match the
  existing one-line `case ...:action=...;break;` style of that switch.
- Frame updates for review round 1: `global_result_opened_game`
  e9423f13->6661e823 (the unfiltered platform Games screen now matches the ordinary
  first-game rendering); added `platforms_tools_capacity_disabled` 26816d37,
  `platforms_tool_row_after_page_prev` 4c880448 and `global_search_after_aruqa`
  67cafb47; added `games_after_aruq_tools_focused` cefa6a77 after ARUQ opens
  global search and a result's Games tools row is focused. Untouched Home/Mode hashes
  remain 3266a369, 6325e52b, f988f4af and 75b6191f. PNGs remain scratch-only under
  `scratch/q08c-png-r1/`.
- Checks run: `make check PYTHON=.venv/bin/python`, `make test-sanitize`, pinned
  `test-sdk-mipsel`, `make desktop`, GCC 15 syntax-only, public-header self-containment,
  and Python unittest discovery passed. Exact final output is summarized in the
  handoff; hardware validation was not run.
- Open: HC1600 physical button codes are UNVERIFIED; no physical validation or
  emulator adapter. Details/Play remain Q09+; G04 remains open.

### Q08a — Search and language filter (2026-12-06, PR #21, status DONE)
- Design: Games gains a reachable tools row and a D-pad ASCII substring-search screen with a language visibility toggle. Matching composes with the filter, retains catalog order and unknown-rank titles, and never modifies catalog data. Home, Platforms, and Mode frames are unchanged for equivalent logical states; identical action scripts can end in different selections because Search adds a back-stack level (see `AAUABDBBA` and `AAUABBDB`).
- Implementation: portable launcher search screen/state; `PF_LAUNCHER_QUERY_MAX` sets the 32-character ASCII query limit, used by normalization, editing and disabled-action text. SPACE availability and disabled reasons share the insertion predicate. Caller-provided record-index match storage has safe unfiltered fallback when absent/undersized; desktop and snapshot adapters allocate catalog-sized storage and fall back to NULL. Games focus is list index 1 on entry; B to Platforms clears query, filter and keyboard focus. Active filtered lists on later pages show an UP-to-tools hint.
- Tests/fixtures: synthetic `search-many.pfc` (144 records in one platform, four ranks, mixed case, spaces, punctuation, non-ASCII and 1023-byte title), deterministically emitted by `tests/fixtures/launcher/search_generate.py` (`--check` wired into host launcher/sanitizer tests). Independent reference compares ordered record IDs for 782 query/filter cases across golden and synthetic catalogs, including supported 1–3-byte substrings and seeded query candidates. Keyboard navigation covers 45 focus positions × remembered columns × four D-pad directions (1,800 cases), plus A/B at every position. Tests include 31/32/33 boundaries via `PF_LAUNCHER_QUERY_MAX`, shared SPACE edit/footer predicate, filter paging, buffer fallback, unreadable entries, base normalization hashes, stale unindexed Games fallback, and four base-vs-Q08a back-stack sequences.
- Robustness: valid and invalid states on all five screens receive every action from fresh copies with draws before/after; 2,000 seeded field-fuzz iterations also apply every action from fresh copies and draw before/after. Output reports valid/invalid/random draw coverage by screen and fails if a screen is unvisited.
- Frames: 23 total. The 8 existing Home/Platforms/Mode hashes remain unchanged and the 5 Games changes from Q08a are retained. Round 1 changes `search_action_key` c7922624→6e72f1ac for the corrected SPACE reason, and adds `search_space_full_disabled` (cb51063c) plus `games_filtered_later_page` (7845a660). PNG review remains in scratch only.
- Review round 1: the 31-character finding was a prompt typo; `PF_LAUNCHER_QUERY_MAX` and docs pin 32. Invalid screen combinations preserve be26ea1 Mode/Platforms fallbacks (NULL-catalog hash 75b6191f); the stale unindexed Games+UP reproducer is restored to opened=1/platform=0/game=1, rejecting 7d4c7a9's inconsistent opened=2/platform=1/game=0 state. This is the chosen behavior fix and has a regression test. Four frozen differential sequences document the Search back-stack exception; frames are byte-identical for equivalent logical states. SPACE footer reasons share the insertion predicate; filtered later pages give a route to Search and Filter.
- Checks run: `make check PYTHON=.venv/bin/python`, `make test-sanitize`, the pinned MIPS QEMU target, `make desktop`, header self-containment and full Python discovery passed (107 Python tests). Launcher output: 0 failures/23 frames; search coverage 782 query/filter cases, 1,890 keyboard/action cases, 2,000 random iterations; valid/invalid/random draw counts are nonzero for Home, Mode, Platforms, Games and Search. The MIPS image lacks python3, so fixture freshness is host-checked and the committed fixture is consumed in QEMU.
- Mutations (maintainer-verified on the round-1 commit): 18/18 single-point defects killed, each by a named test or frame: the reviewer's 10 re-anchored (incl. former survivors `drop_null_catalog_normalization` and `retain_nonascii_query_bytes`) plus 8 for round-1 fixes (Mode fallback, opened>=4 stays invalid, SPACE predicate/reason/key limit, post-index normalization, later-page filter hint on/off).
- Not done/open: region/clone filters (Q08b metadata now available); diacritic folding; physical keyboard typing; GUI-driven SDL e2e for this new screen; physical device validation. G04 remains open.

### Q08b — Metadata provider contract (2026-12-06, PR #20, status DONE)
- Contract/implementation: new [METADATA.md](contracts/METADATA.md) and stdlib host `pocketforge.metadata`; local strict-JSON providers, required provenance, exact keys, declared/filename evidence, deterministic sidecar output with full provenance registry and `pf metadata check|build`. No network, scraping, bundled metadata, ROM reads, or deletion.
- Fixtures/tests: synthetic `tests/fixtures/metadata/` and `tests/test_metadata.py` (28 tests); strict JSON/schema and limits; full provenance and checksum retention; exact/case-sensitive arcade/file-key matching; filename-path evidence; subset conflicts; parent warnings; complete catalog inclusion; deterministic output; filesystem identity and parent-retarget protection; atomic-write interruption cleanup; surrogate-safe CLI JSON; empty raw-path rejection.
- Independent reviews: round 1's six findings are fixed. Round 2's output-parent race now uses a checked canonical directory fd, verifies `fstat` identity, writes/replaces/fsyncs only via `dir_fd`, rechecks destination identity immediately before replace, and fails closed without dirfd support. The race regression was RED on 736007d (catalog overwritten) and GREEN after the fix (`OUTPUT_INVALID`, catalog byte-identical); `test_parent_symlink_retarget_between_check_and_write_is_json_error` injects the swap. `test_interrupted_sidecar_write_preserves_old_target_and_cleans_temp` and `test_temp_symlink_is_never_followed` cover cleanup and no-follow behavior.
- Checks run: `make check` with project Python 3.11 passed (launcher 13 frame hashes, catalog 60 corpus cases, storage 245 assertions, runtime 9,022 assertions / 300 sequences, all host Python targets including 28 metadata tests); full unittest discovery passed (135 tests); fixture generator `--check` passed. `PYTHONHASHSEED=0` and `random` sidecars were byte-identical (SHA-256 `59571992d2f9b545f08ad769c03e779e68e2c7ce17a83aefa4c2a711c25968a4`). Reviewer probes passed, including JSON race result with `catalog_untouched: true`. Mutation suite: 48/48 killed (27 prior + 18 round-2 reviewer mutations + 3 dirfd/temp-symlink regressions); survivor recheck found none.
- Not done/open: compiled device representation, converters from real licensed DATs, G04 region/clone filters on device, hostile concurrent replacement of an input file itself, physical validation. G03 remains pending; host software only. C code was untouched; sanitizer and mipsel gates are not required for this slice and were not run.

### Q16 — Mock transport and trust contracts (2026-12-06, PR #19 merged as `3ab666e`, status DONE)
- Contract/implementation: new [TRANSPORT.md](contracts/TRANSPORT.md), [pf_transport.h](../sdk/include/pf_transport.h), and `sdk/src/transport.c`. The portable C coordinator has bounded borrowed requests, injected adapter/clock/credential-existence callbacks, timeout, bounded deterministic retries, terminal trust/auth/offline outcomes, app+capability grants, explicit expiring pairing, inbound-enable policy, redaction helper, and exactly-once close attempts. It has no sockets, DNS, HTTP/TLS library, heap allocation, live credentials, or device-specific code.
- Tests: `tests/transport_test.c` uses only synthetic callback scripts, including trust/auth failure, disconnect/retry, cancellation, timeout, offline, credential result domains, callback enum/int outliers, size bounds, pairing, redaction and seeded sequences. The test binary accepts a fixture directory argument and prints no synthetic secret.
- Checks run: `make check PYTHON=.venv/bin/python` passed (launcher 0 failures/13 hashes; catalog 0 failures/60 corpus; storage 0/245 assertions; runtime 0/9,022 assertions; transport 0/2,243 assertions; all Python check targets passed). `make test-sanitize HOST_CC=clang` passed with ASan/UBSan (transport 0/2,243; launcher 13 hashes). `docker run --rm -v "$PWD:/work" -w /work pocketforge-mips:dev make test-sdk-mipsel` passed under QEMU mipsel (transport 0/2,243; launcher 13 hashes). `PYTHONPATH=src .venv/bin/python -m unittest discover -s tests` passed (107 tests).
- Test evidence: 12 scenarios / 2,243 assertions; 300 seeded sequences reached all five states; state/event matrix reports 8/8 required reachable pairs, 1,452 transitions, 234 cancels and 85 retries. The deterministic retry path verifies all three configured backoffs and retries exhausted; cancellation is exercised in retry wait. All callback declared return cases and out-of-range values are table-tested; re-entrant calls from credential, open, submit, poll, cancel, close and clock callbacks reject all public operations and preserve coordinator fields individually. Bounds are exercised at N and N+1, including the 8-entry grant table. The synthetic secret is not printed; redaction covers assembled split fragments and truncated output.
- Coverage: GCC/gcov reports transport.c lines 98.61% (144 lines), branch execution 99.29% (282 branches; 74.11% taken at least once). `llvm-profdata` is unavailable; gcov provided coverage.
- Mutation check: 12 scratch-copy single-point defects, 12/12 killed: missing submit/poll/cancel re-entry guard; trust failure routed as disconnect; cancel returns success; skip deadline; pairing auto-accept; omit capability grant check; body-bound off-by-one; double close; redaction no-op; ignore offline indication. No survivors/equivalent mutants.
- Independent review round 1 (Codex REQUEST_CHANGES, all verified): fixes: (1) `open` time now counts against the saturated deadline; a post-open check times out/closes before submit; (2) grants and credential availability are revalidated before every submit, with revoked/missing authorization terminating as `AUTH_FAILED` + `ERR_DENIED` (or `ERR_ADAPTER` on close failure); (3–4) redaction snapshots aliased secrets, masks only each match span with `*`, and documents left-to-right non-overlapping count semantics; (5) terminal generic-failure/retries-exhausted paths propagate close errors while preserving primary results. New C tests cover post-open expiry, grant/credential revocation, deadline saturation, valid N+1 and embedded NUL, null/oversized response bodies, retry byte-for-byte requests, exact app/capability prefix collisions, all terminal close outcomes, and redaction alias/short/end/adjacent/overlap/empty/unterminated cases. The reviewer's pre-fix probes were reproduced: `open-crosses-deadline now=10 deadline=5 submits=1`, `revoked-in-retry grant=0 submits=2`, `aliased-secret replacements=1 residual-secret=1`, short redaction produced `[REDACTE`, and `failed+close-failed status=0`; after fixes the same probes report no late/revoked submission, two alias matches with no residual secret, in-span masking, and `ERR_ADAPTER` on failed close. Tests: 21 scenarios / 2,339 assertions; state/event 8/8, 1,452 transitions, 234 cancels, 85 retries. Reviewer mutation check: 12/12 original defects and 5/5 fix regressions killed (17 total, no survivors). `make check`, ASan/UBSan, pinned mipsel QEMU, 107 Python tests and public-header self-containment passed; all 13 launcher frame hashes unchanged.
- Contract change: retry authorization revocation now has the explicit terminal outcome `AUTH_FAILED`, returns `ERR_DENIED` unless cleanup close fails; redaction secret length is bounded by `PF_TRANSPORT_CREDENTIAL_MAX` and replacement is fixed-width `*` masking.
- Review round 2 (Codex REQUEST_CHANGES, all four findings verified): timeout starts from a clock sample before any callback, including initial credential lookup; clock is sampled after lookup, open, and every per-submit authorization callback before submit, so expired work closes without submission. Disconnect backoff is based on a clock sample after the poll callback. Tests: `scenario_credential_lookup_deadline`, `scenario_authorization_callback_deadlines`, `scenario_backoff_after_poll`, `scenario_deadline_overflow`, `scenario_pairing` saturation, `scenario_adversarial_bounds` response 1024/1025, and `scenario_redaction_edges` max/max+1; `scenario_policy` also asserts duplicate grants remain deduplicated. `pf_transport_poll` docs now include `ERR_DENIED` on retry authorization revocation. RED probes on `6e1e043`: initial/retry check expiry submitted at equality (`submits=1` / `2`), lookup timeout produced `deadline=15`, backoff waited only 245 ms. GREEN probes: initial/retry both `state=4 result=3`, `submits=0` / `1`; lookup timeout `deadline=5 opens=0 submits=0`; backoff `now=5 retry_at=255 actual_wait=250`; supplementary ASan/UBSan checks passed 20,064 assertions. Current transport suite: 24 scenarios / 2,498 assertions, state/event 8/8. All 18 round-2 reviewer mutations, 17 round-1/fix mutants, and four timing regressions were killed (39/39; no survivors). Full host, sanitizer, mipsel/QEMU and Python gates pass; 13 launcher frame hashes unchanged.
- Review round 3 (Codex REQUEST_CHANGES, all four findings verified): credential-store denials now win over deadline equality at initial lookup, initial pre-submit recheck and retry recheck; opened requests close exactly once, and close failure returns `ERR_ADAPTER` while retaining `AUTH_FAILED`. Active requests with a handle but no lookup callback are rejected before coordinator mutation; byte snapshots cover null/malformed requests, invalid flags, bounds, headers and missing-store cases. N+1 service/method/path/handle/header data are fully non-NUL, and malformed header entries 1–8 are tested. Added retry trust/auth, explicit pairing rejection and active explicit-close failure coverage. RED probes on `6083783`: `denied-and-expired-retry status=0 state=4 result=3`; `missing-store-terminal-reuse status=1 state=4 result=0`. GREEN: initial and retry denial return `status=4 state=4 result=6`; missing-store rejection preserves terminal `result=1`; supplemental ASan/UBSan probes report 89 assertions clean. Tests: 29 scenarios / 2,588 assertions; state/event 8/8. The reviewer mutation set (19), prior round-1/2 set (39), and four round-3 regressions were all killed (62 total, no survivors). Full verification and all 13 launcher hashes unchanged.

### Q13 — Host-only deploy transaction (2026-12-06, PR #16 merged `15ad760`, status DONE)
- Contract/implementation: new [DEPLOY.md](contracts/DEPLOY.md), stdlib `src/pocketforge/deploy.py`, and `pf deploy plan|apply|verify|recover|rollback`. Target is an explicitly selected marked plain host directory only; marker ID and source manifest ID must match. Markerless, stock/original/device kinds, mismatches, symlinks, special files, mount roots and `/Volumes` paths are refused. No device discovery or raw media writes.
- Transaction design: immutable versioned generations; payload SHA-256 + size validation before target mutation and again after staging; journaled `staging` → `verified` → `committed` protocol; Q07 `safe_join`/`atomic_write`; single atomically switched active-generation record; prior generation retained for rollback. `plan` performs zero writes; `apply` requires explicit `--confirm`. Saves/unowned files remain untouched.
- Fixtures/tests: `tests/fixtures/deploy/generate.py` deterministically emits 2 synthetic payloads, source manifest and host target marker. Eight deploy tests cover refusal cases, full-tree dry-run snapshot, pre/post-stage checksum mismatches, retained backup + byte-identical rollback, interrupted rollback recovery, CLI confirmation, actual journal/activation state and ordering, and injected interruption at all 16 apply seam events followed by recovery; each recovery ends old or whole new, and synthetic save bytes stay identical. Existing storage syscall-seam tests assert write → file fsync → rename → directory fsync.
- Checks run: `make check PYTHON=.venv/bin/python` passed (launcher 0 failures/13 hashes; catalog 0 failures/60 corpus + 21 Python tests; storage 0 failures/245 assertions + 16 Python tests; e2e-oracle 6 tests; UI tokens 5 tests; manifest 12 tests; deploy 8 tests). `PYTHONPATH=src .venv/bin/python -m unittest discover -s tests` passed (74 tests). Deploy fixtures `generate.py --check` passed.
- Independent review (Codex gpt-6.1-sol, PR #16): the run was cut off by the provider's content filter before a verdict, but its reproduced probes were recovered from the event log. Findings addressed: (1) blocker — a pre-existing `.pocketforge/generations` symlink let `apply` write outside the target; every state directory is now `lstat`-checked and new generations are created exclusively; (2) duplicate-key markers (`stock` + `host-directory`) and `format_version` `true`/`1.0` were accepted; all deploy JSON is now strict; (3) a payload named `manifest.json`/`MANIFEST.JSON` collided with the internal generation manifest (plan OK, apply failed with a raw `StorageError`); payloads now live under `files/`, reserved names are case-insensitive, case-colliding and file-vs-directory paths are refused; (4) source equal to/inside/containing the target was accepted; (5) `verify` passed generations with extra files; verification is now exact; (6) recovery could report success on inconsistent state; it now cross-checks the activation record, verifies the backup before switching and fails closed with `STATE_INVALID`; (7) six of eight reviewer mutations survived (SHA, size, unknown kind, reserved names, plan touching modes, active verify). Additions: `plan_id` binding with `PLAN_STALE`/`PLAN_REQUIRED`, `RECOVERY_REQUIRED` instead of overwriting an unrecovered journal, `IO_ERROR` mapping, `/media`, `/mnt`, `/run/media` refused like `/Volumes`. The reviewer's own 348 SIGKILL points (inside write/fsync/rename/mkdir/unlink, also during recover/rollback) all recovered to whole old or whole new state and plan wrote nothing on every path; those properties held before the fix.
- After the fix: 22 deploy tests (fault matrices over every apply and rollback seam; full-tree snapshots including modes/mtimes). Mutation check from scratch with isolated `PYTHONPYCACHEPREFIX`: 21 of 22 reintroduced defects fail the tests; the survivor (non-exclusive `files/` creation inside a just-exclusively-created generation) is equivalent.
- Independent review round 2 (Codex gpt-6.1-sol on `5b0147b`, REQUEST_CHANGES, all verified): the reviewer's 2,704 stop points plus 92 partial writes, interrupted and repeated recovery, 19 containment layouts and 8 plan snapshots found no write outside the target, no mixed version and no plan write. Findings fixed: (1) apply wrote `\u`-escaped records above the 1 MiB read limit (2,048 Unicode names → 1.17 MB journal, `APPLIED` then `STATE_INVALID`); records are UTF-8 now and `plan` refuses manifests whose records would not fit; (2) directory spellings (`Apps/a` + `apps/b`) and NFC/NFD aliases passed plan and failed after writing; names must be NFC and are compared per component after casefold + NFC; (3) a journal missing `previous` crashed the CLI with `KeyError`, a `format_version: 2` journal was overwritten by apply, missing `files` was accepted; one complete journal validator now serves apply and recover; (4) recovery returned `ROLLED_BACK`/`ALREADY_COMMITTED` on a damaged selected generation; it now verifies the generation that ends up active before any success; (5) extra files/symlinks beside `manifest.json` passed verify; the generation root is now exact; (6) 5 of 9 reviewer mutations survived (bool versions in activation/generation records, JSON byte limit, file-count limit, marker label).
- After round 2: 28 deploy tests; the new tests fail on `5b0147b` (15 failures, 1 error). Mutation check in a scratch copy: all 22 round-2 mutants are caught (the reviewer's five survivors, each new guard, the generation-manifest reread, and NFC folding, which matters for pairs such as `ΐ` vs `Ϊ́`: both NFC, equal only after casefold + NFC).
- Independent review round 3 (Codex gpt-6.1-sol on `2fb8082`, REQUEST_CHANGES, all verified): round-2 fixes held (no escape over 21 containment layouts, 13 plan snapshots unchanged, no mixed version or changed save over 4,952 file-operation faults and 60 partial writes, 80 strict-JSON probes). Findings: (1) protected mount roots compared lexically, so a case alias (`/volumes`) of `/Volumes` was accepted → also compared by file-system identity of the target and each ancestor; (2) source/target overlap compared by spelling, so `target`/`TARGET` and NFC/NFD aliases passed → identity along both ancestor chains; (3) `os.walk` ignored unreadable directories, so an unlisted file under a mode-000 directory still gave `VERIFIED`/`ALREADY_COMMITTED` → listing errors fail verification; (4) unsafe names in a journal or generation manifest reported `MANIFEST_INVALID` → `STATE_INVALID`; (5) 7 of the reviewer's 12 mutations survived (empty source map, `removed` always empty, CLI rollback as plain recover, negative size, `NaN`/`Infinity`, symlinked source, journal `previous == next`) → a test for each, including an end-to-end CLI rollback; (6) CLI argument errors printed argparse text → JSON `USAGE_INVALID`.
- After round 3: 36 deploy tests (102 Python tests); the new tests fail on `2fb8082` (11 failures, 3 errors). The case and NFC/NFD alias tests skip only on file systems that distinguish the spellings (they run on APFS and in the macOS CI job). Mutation check in a scratch copy: the reviewer's 7 survivors plus 9 mutants of the new guards are all caught (16/16; one initially survived, a missing first protected root ending the search, and now has a test).
- Independent review round 4 (Codex gpt-6.1-sol on `8ef62df`, REQUEST_CHANGES, all verified): round-3 fixes held (identity-based protected roots and overlap, exact verify, recovery integrity, CLI rollback); 4,257 abrupt-exit and partial-write cases with zero mixed versions or changed unrelated files; 30 layouts with unchanged plan snapshots and outside trees; external hardlinks unchanged. Findings: (1) `NFC(casefold(x))` misses canonical caseless aliases (U+1FB7 vs U+1FBC U+0342 are both NFC and one name on APFS; plan passed, apply wrote state then failed verification) → `NFD(casefold(NFD(x)))`, tested for file, directory and file-vs-directory pairs; (2) `expanduser()` ran outside the error handlers, so an unknown `~user` was a traceback with exit 1 → `TARGET_INVALID`/`SOURCE_INVALID`, CLI-tested; (3) 6 of 12 reviewer mutations survived (target-ID check in generation manifest, journal and source manifest; extra activation-record keys; generation payload-size check; source regular-file check) → a test for each.
- After round 4: 38 deploy tests (104 Python tests); the new tests fail on `8ef62df` (3 failures, 2 errors). Mutation check: the reviewer's 6 survivors and the old fold, 7/7 caught (one first survived because the test left a broken generation manifest in place, masking the activation-record check; the test now isolates each record).
- Independent review round 5 (Codex gpt-6.1-sol on `6b8fe0c`, REQUEST_CHANGES): prior fixes held (270 schema rejection probes, 30 layouts without escape or plan mutation, 10,462 abrupt exits and 45 partial writes all ending whole old/new with unrelated files unchanged). Findings: (1) major — CLI `type=Path` turned `--target ""`/`--source ""` into `.`, so an empty shell variable selected the marked current directory and `apply` succeeded → raw strings reach the validators (`TARGET_INVALID`/`SOURCE_INVALID`), CLI-tested from inside a marked directory with a valid plan ID; (2) 3 meaningful mutations survived (activation-record generation-ID check, `NOTHING_TO_RECOVER` on a fresh target, `original` as protected kind) → tests for invalid activation IDs, fresh-target recovery and every protected kind in two spellings; (3) DEPLOY.md overstated the symlink rule → it now distinguishes traversed state paths (`STATE_INVALID`), entries inside a verified generation (`VERIFY_FAILED`) and untraversed retained entries.
- After round 5: 41 deploy tests (107 Python tests); the empty-path test fails on `6b8fe0c`. Mutation check: the 3 survivors and both `type=Path` reintroductions, 5/5 caught.
- Mutation checks: from scratch CWD with isolated `PYTHONPYCACHEPREFIX`, five deploy defects were individually caught: skip marker-ID guard; omit previous-generation backup pointer; activate before staged verification; omit initial durable journal write; point rollback at the new generation. A sixth mutation omitted file fsync; the existing storage syscall-order test failed its `WFRD` expectation. First mutation attempt used system Python 3.11 lacking `os.path.realpath(strict=...)` and failed for that environment reason; reran with project Python and confirmed the intended marker test fails. Worktree sources were restored after each mutant; final checks passed.
- Not done/open: host software only. No physical SD, original media, NOR, firmware, or hardware writes/validation; HC1600 mount mapping stays a hypothesis. D05/W07 parents remain pending; concurrency, external transaction log, cleanup/retention, manifest trust/signatures, physical power-loss durability and bound dry-run approval are explicitly undecided in DEPLOY.md.

### Q10 — Fake runtime coordinator and leases (2026-12-06, PR #17 merged `f7d799c`, status DONE)
- Contract: [RUNTIME.md](contracts/RUNTIME.md) defines lifecycle states/transitions, adapter and injected-clock rules, display/input/audio leases, capability mapping, timeout/crash/cancel/release-failure outcomes, launcher restoration semantics, and explicit undecided real-process/device behavior.
- Implementation: public `sdk/include/pf_runtime.h` and portable C11 `sdk/src/runtime.c`. One active foreground owner; deterministic synchronous `prepare/start/poll/cancel/cleanup` adapter; partial resource acquisition rolls back; leases release once in reverse order, cleanup and restoration are attempted on every terminal path. Zero timeout disables the deadline; the caller-provided clock is the only time source.
- Tests/build: `tests/runtime_test.c` uses deterministic callback scripts plus 300 seeded sequences. The random generator chooses continuing polls and terminal outcomes, explores resource masks, and relaunches terminal coordinators; runtime output reports observed lifecycle transition/events. `make test-runtime` is included in `make check`, `make test-sanitize` (ASan/UBSan), and `make test-sdk-mipsel`; fixture argument is accepted and no cwd-dependent fixture path is compiled in.
- Checks actually run: `make check PYTHON=.venv/bin/python` passed (launcher 0 failures / 13 frame hashes; catalog 0 / 60 cases; storage 0 / 245 assertions; runtime 0 / 8,256 assertions, 18 scenarios, 300 seeded sequences; Python catalog 21, storage/parity 16, e2e-oracle 6, UI tokens 5, manifest 12 tests). `make test-sanitize` passed (runtime 8,256 assertions; launcher 13 hashes; catalog 60 cases; storage 245 assertions; UI 0 failures). `docker run --rm -v "$PWD:/work" -w /work pocketforge-mips:dev make test-sdk-mipsel` passed under `qemu-mipsel` (runtime 8,256 assertions / 18 scenarios / 300 sequences; launcher 13 hashes; catalog 60 cases; storage 245 assertions; UI 0 failures). All 13 launcher frame hashes remained unchanged.
- Mutation check: five original defects all made `make test-runtime` fail: skip crash release, allow a second launch, disable timeout, release twice, skip launcher restore. Each mutant was applied, compiled, and run in its own scratch copy; the worktree was never mutated by the checks.
- Independent review (Codex REQUEST_CHANGES): findings 1–5 addressed. Lifecycle assertions now enforce foreground owner/restoration, exact masks and acquisition/reverse-release order; deterministic coverage includes 8 resource masks, each acquisition-failure position, cleanup/release failures, invalid callback statuses, null adapter/callbacks, zero/nonzero/saturated deadlines, pre-start cancellation, re-entrant calls, and reuse. Randomized runs report 1,200 terminal/start transitions, 608 continuing polls and 300 relaunches; 11/11 reachable lifecycle state/event pairs observed. LLVM coverage: runtime.c 97.17% branches, 100% lines. The three untaken outcomes are the `launcher_restored` secondary busy check after a non-idle state (the first guard short-circuits), `step()` receiving an invalid/non-running internal state (transient states run synchronously), and cleanup already marked complete; the public lifecycle cannot generate these conditions. The 16 review mutations plus five original mutants and the re-entrancy-guard mutant were killed (22/22); no equivalent/surviving mutants.
- Independent review round 2 (Codex gpt-6.1-sol on `d127928`, REQUEST_CHANGES): no lifecycle failure found in the coordinator; coverage claims (114/114 lines, 103/106 branch outcomes, 11/11 pairs) reproduced. Findings: (1) re-entry was tested only from `acquire`, so disabling the guard around status callbacks, `cancel`, the clock or `release` went unnoticed; re-entry is now exercised from all eight points (prepare, acquire, start, clock, poll, cancel, release, cleanup) with all three operations returning `ERR_REENTRANT`, a field-wise unchanged runtime, and correct counts; (2) return domains were only partly tested (acquire/release only returned 0/1, prepare/start never returned other declared statuses, poll never `OK`/`FAILED`, the "unknown cleanup" case returned the known `FAILED`); table-driven tests now cover every non-OK status and 99 for prepare/start/cleanup, `OK`/`FAILED`/99 for poll, and 1, 2, -1, `INT_MIN`, `INT_MAX` as success for acquire/release; (3) `identity` was a mandatory no-op parameter; removed from `pf_runtime_launch` (pre-1.0, no ABI promise). The reviewer's 12 surviving mutations: 11 non-equivalent now killed, M10 (saturation `<`→`<=`) is equivalent. After round 2: 19 scenarios, 9,022 assertions.
- Evidence: portable implementation is host-tested, ASan/UBSan-tested, and QEMU-tested for mipsel. Not physically validated; QEMU does not establish a real device process model or hardware restoration.
- Not done/open: no OS process spawning, signals/forced termination, suspend/resume, concrete resource backend, storage grants, launcher UI/input/display/audio restoration, connected-work scheduler, or physical validation. W04/A04 parent acceptance gates remain open; the caller of this fake coordinator must perform actual frontend restore.

### Q06 — App manifest and capabilities (2026-12-06, PR #15, status DONE)
- Contract: new [APP_MANIFEST.md](contracts/APP_MANIFEST.md) defines UTF-8 JSON v1, reverse-DNS safe app IDs (single path segment), SemVer, safe relative entrypoint/assets, `pocketforge.c11` ABI compatibility, runtime baseline `0.1.0`, capability vocabulary/required-vs-optional semantics, limits, stable error codes, exact-version negotiation and explicit undecided areas. Host Python validates source JSON; portable C does not parse it, and the compiled device form remains undecided.
- Implementation: stdlib-only `src/pocketforge/manifest.py`; `pf manifest-check PATH` always prints the JSON result (also for `FILE_READ`), with exit 0 accepted (optional unknown-capability warning allowed), 1 invalid input and 2 file I/O failure. Unknown fields and duplicate JSON keys reject; no shell or writes.
- Fixtures/tests: `tests/fixtures/manifest/generate.py` deterministically emits 28 files with `--check`; valid minimal/full plus 25 synthetic cases (24 rejected with exact codes, one unknown optional capability accepted with warning). Coverage includes absolute, parent, dot, empty, backslash, NUL and overlong paths/strings, bad IDs/versions, unknown required/optional capability, incompatible ABI/runtime, future format, wrong type, duplicate keys, invalid UTF-8, lone surrogate escapes, reserved device-name IDs, >16 screenshots, 5,000-digit integers and >65,536-byte input. In-memory tests pin every byte/count bound at N and N+1 (multibyte), surrogates in every string field, schema-order error selection over member permutations, integer classification under two `sys.set_int_max_str_digits` settings, and CLI JSON for missing/directory/unreadable files. `test_manifest.py` is included in unittest discovery; `make test-manifest` is wired into `make check`.
- Docs/state: CLI documentation and code map/project-state bullet updated. Q06 was merged in PR #15 (`113b0dd`); W01/A01 parent gates remain unchecked.
- Checks run: `make check PYTHON=.venv/bin/python` passed (launcher 0 failures/13 frame hashes; catalog 0 failures/60 corpus; catalog Python 21 tests; e2e oracle 6 tests; manifest 12 tests). `PYTHONPATH=src .venv/bin/python -m unittest discover -s tests` passed (45 tests); fixture generator reports fresh (28 files). Independent review (Codex gpt-6.1-sol): REQUEST_CHANGES, 7 findings addressed (surrogate crash, undocumented limits, reserved names, CLI JSON on I/O errors, member-order first error, screenshot code, process-dependent integers) plus overlong paths aligned to `PATH_UNSAFE`; 11 of 12 reintroduced defects fail the tests (the survivor is an equivalent mutant behind the global scalar check).
- Not done/open: no registry, installer, runtime, device/C JSON parser, compiled manifest representation, signature/trust or filesystem-resolution implementation; capability grants and asset existence are deferred. No physical/device validation; A01 and W01 remain open pending review and downstream ABI/runtime decisions.

### Q07 — storage roots and identity (2026-12-06, PR #14, status DONE)
- Contract: `docs/contracts/STORAGE.md` defines configurable-root-relative ROM/catalog/app/settings/gaming/log/cache/staging/package/firmware roots and permissions; HC1600 mapping stays a hypothesis pending Q12, with findings references. Game identity is `game:v1:<rom-root-id>:<PFC1-system-id>:<relative-ROM-path>` (ROM root ID `[a-z0-9][a-z0-9._-]{0,31}`, system range derived from the catalog); rename/move changes identity, duplicate bytes remain distinct, case/normalization variants are distinct IDs. Atomic persistence is join-checked target → short same-directory temp (`.pf-tmp-XXXXXX`, mode 0600) → file `fsync` → rename → directory `fsync`; readers validate only the committed target and ignore temp names. One errno policy (`EROFS`/`EACCES`/`EPERM` → read-only) shared by C and Python.
- Primitives: portable POSIX C SDK `pf_storage_join`, `pf_storage_game_id`, root-relative `pf_storage_atomic_write` (built with 64-bit `off_t`); stdlib-only Python mirror raising `StorageError(status)`. Shared identity and hex path vectors; join rejects symlinks, non-directory intermediates, special final entries, and empty roots. A private syscall seam asserts write → fsync → rename → directory fsync and injects failures at every stage; `tests/test_storage_parity.py` compares C (ctypes) and Python on vectors, ~1,000 seeded paths, roots, IDs, and atomic writes. Synthetic save-preservation tests verify ROM and unowned save bytes stay unchanged.
- Checks run: `make check PYTHON=.venv/bin/python` (pass: C storage 0 failures/245 assertions; Python storage 16 tests incl. parity; catalog 60 C cases + 21 Python tests; launcher 13 frame hashes; e2e-oracle 6 tests); `make test-sanitize` (pass, storage 245 assertions); `docker run --rm -v "$PWD:/work" -w /work pocketforge-mips:dev make test-sdk-mipsel` (pass under `qemu-mipsel`: storage 0 failures/245 assertions, catalog 60 cases, launcher 13 frame hashes). Independent review (Codex gpt-6.1-sol): REQUEST_CHANGES, 9 findings addressed; 9/9 reintroduced defects fail the new tests; without 64-bit `off_t` the >4 GiB join fails on mipsel.
- Not done: favorites/history behavior (Q09), deployment/staging transactions (Q13), physical device writes or validation. Parent W03 remains open.
- Open: Q12 must confirm live mounts and writable storage mapping. Structured store schemas/migration formats, stale-temp cleanup, concurrent-writer policy, stronger directory-descriptor race resistance, and physical media-removal/power-loss durability remain undecided.

### Q05 — Shared text, widgets and theme (2026-12-06, PR #13 merged `3e5f68d`, status DONE)
- New public SDK headers: `pf_theme.h` (UI_DESIGN tokens, mode accents, reference layout constants), `pf_text.h` + `text.c` (5x7 font, UTF-8 decoder, fallback box, fit with ellipsis, right alignment), `pf_input.h` (`pf_action` moved from `pf_launcher.h`, `pf_action_name`), `pf_widgets.h` + `widgets.c` (rounded rect, brand header, footer with disabled-A reason and accent, list rows, paging hint, `pf_list_move` paging/clamping).
- `launcher.c` now composes the shared SDK (307 → 187 lines); launcher-specific content (mode cards, icons, platform names, state machine) stays. `pf_launcher.h` API unchanged (`PF_LAUNCHER_PAGE_ROWS` aliases `PF_LIST_PAGE_ROWS`, `pf_launcher_action_name` wraps `pf_action_name`).
- Tests: `tests/ui_test.c` replaces `launcher_text_test.c` (public API only: UTF-8 incl. new overlong boundary cases E0 9F BF / F0 8F BF BF and minimal forms, glyph coverage, fit, right alignment at scales 1–3, clipping, row geometry, 18 paging cases, footer/header/hint placement, accents); runs in `check`, `test-sanitize` and now also `test-sdk-mipsel`. `tests/test_ui_tokens.py` (`make test-ui-tokens`, in `check`): `PF_COLOR_*` equal the UI_DESIGN.md table; no color literals in themed sources.
- No-visual-change gate: the 13 frame hashes are unchanged. Stronger check: `launcher-snap` built from `main` and from this branch rendered 3,494 states (1,800 seeded random walks over no/empty/golden/browser/private catalogs plus every platform and every game page of each catalog, including all 1,497 pages of the maintainer's private catalog, local only) with 0 hash mismatches across 1,607 distinct frames.
- Mutation check: header pill cap, empty-catalog label, footer reason position and row radius are detected; the UTF-8 minimum-length mutation survived the previous tests and is now caught by the boundary cases; the page-forward `>`/`>=` mutation is equivalent (same index). A color literal reintroduced in `launcher.c` fails `test-ui-tokens`.
- Checks run: `make check` (launcher 0/13, ui 0, catalog 0/60, Python 21 + 6 + 2), `make test-sanitize` clean, `make desktop` -Werror, `make test-sdk-mipsel` in the pinned image (launcher 0/13 same hashes, ui 0, catalog 0/60), `toolchain-verify`/`toolchain-repro` OK, desktop e2e 8 scenarios / 159 keys 0 failures (private catalog 14 platforms opened).
- Independent review (Codex `gpt-6.1-sol`, high): REQUEST_CHANGES, 4 verified findings, all fixed with tests that fail on the reviewed code: (1) `pf_text_draw_fit` drew a 3-dot ellipsis past limits 0–2 → dots bounded by the limit, nothing for 0; (2) signed overflow before clipping at extreme positions/radius (UBSan: `text.c:66 2147483647 + 1`, `widgets.c:19 50000 * 50000`) → 64-bit coordinates, off-surface cells/rows skipped, scale 1–16, radius clamped (the reviewed `pf_round_rect` also spun for minutes on a 100000-row rectangle); (3) `PAGE n OF m` wrapped to `OF 0` for `UINT32_MAX` rows → overflow-free ceiling; (4) token test accepted `0x101713u + 1u` and missed `0X..`, decimal, 8-digit and shifted spellings → exact definition match, compiled-value comparison, comment/string-aware lint with its own mutation cases. Reviewer independently compared 5,726 states (400,000 actions, invalid caller states): no launcher regression. After the fixes: 13 hashes unchanged, old/new `launcher-snap` over the same 3,494 states 0 mismatches; check, sanitize, desktop and mipsel green (ui-test 0, Python token tests 5).
- Not done (rest of W02): focus/back-stack API, loading/error/confirmation widgets, real screens for Applications/Developer/Connected, physical input mapping.
- Not run: physical device.

### Q11 — Toolchain pin and QEMU verification (2026-12-06, PR #12 merged `fa14b19`, status DONE)
- `toolchain/Dockerfile`: base image pinned to the multi-arch index digest of `debian:bookworm-slim`; apt sources set to `snapshot.debian.org` at `20261201T000000Z`; every toolchain package installed at an explicit version.
- `toolchain/versions.lock` + `toolchain/verify.sh` + `make toolchain-verify`: the live identity (Debian 12.15, GCC 12.2.0-14cross5, binutils 2.40, glibc 2.36 reported by a static target binary under QEMU, QEMU 7.2.22, CPU 74Kf available) must equal the lock.
- `toolchain/repro.sh` + `make toolchain-repro`: two clean builds of the five cross artifacts must be byte-identical; prints a sha256 manifest. It found a real non-determinism: GNU as embedded the random temporary object name as the `STT_FILE` symbol of `probe.S`; fixed with `.file "probe.S"` (no code change).
- Makefile exports `QEMU_CPU=74Kf` (closest QEMU model to the device's reported 74Kc). The 74Kc/FPU question is recorded in TOOLCHAIN.md for Q12.
- CI `mipsel-qemu` runs `toolchain-verify` and `toolchain-repro` in addition to the existing probes and tests.
- Docs: new [TOOLCHAIN.md](TOOLCHAIN.md) (pin, update procedure, QEMU evidence scope, glibc 2.36 versus stock GLIBC_2.19 limit for Q20 shared objects); NATIVE.md and CI.md updated.
- Checks run (local arm64, pinned image built from the snapshot): `make toolchain-verify` OK (13 entries); `make test-native test-probe test-sdk-mipsel` pass under QEMU 74Kf; `make toolchain-repro` OK after the probe fix (failed before it, as intended); a tampered lock exits 1 with a diff.
- Cross-host: the CI `mipsel-qemu` job (ubuntu amd64) passed `toolchain-verify` (13 entries) and produced a `toolchain-repro` manifest identical to the local arm64 one for all five artifacts (e.g. `hello-mipsel` e8c28ecb…, `launcher-test-mipsel` 9f951121…).
- Open: D02 physical ABI probe needs the device (Q12).

### Q03 — Platform browser regression (2026-12-06, PR #11 merged `dbeeabf`, status DONE)
- Launcher core: state is normalized before input and drawing (out-of-range `opened`, `platform`, `game_index` cannot index past tables or a platform range; `selected > 3` is ignored). New `pf_screen` / `pf_launcher_screen()` plus stable screen and action names. `PF_LAUNCHER_PAGE_ROWS` (7) is shared by input, drawing and tests.
- UI fixes per UI_DESIGN.md (layout unchanged, no new artwork): empty catalog shows 14 rows at 0 and an `EMPTY CATALOG` hint, not a message over the rows. A is disabled with a reason on empty platforms (`NO GAMES ON THIS PLATFORM`), in the game list (`PLAY NEEDS AN EMULATOR ADAPTER`, Play stays disabled until an adapter exists) and on mode screens. Page indicator `PAGE n OF m`. `1 ROM` singular. Game list header count right-aligned. Unreadable records render as `UNREADABLE ENTRY` instead of being skipped.
- Text: UTF-8 decoding, punctuation glyphs (`.,-':!?()&/+`), a visible box glyph for characters the 5×7 font cannot draw, and truncation with `...` inside the row (47 cells at scale 2).
- SDK: `pf_surface_hash()` (FNV-1a 32 over pixels, stride-independent) for frame goldens.
- Fixtures: synthetic `browser.pfc` (54 games: 15, 23, 7, 8 and 1 per platform, nine empty platforms, long, CJK and punctuated titles), generated by `generate.py`. `tests/fixtures/launcher/frames.txt`: 13 frozen frame hashes; regenerate only for a reviewed visual change (`build/launcher-test --print-frames tests/fixtures`).
- Tests: `tests/launcher_test.c` rewritten (home grid, counts against an independent catalog walk, platform and game navigation with page edges at 7/8/15/23/1 items, back stack, bounds and normalization, count alignment column, ellipsis, glyph fallback, empty catalog, unreadable entries, frame hashes). Tools: `build/launcher-snap` (renders a state to PPM, e2e oracle).
- E2E: `tests/e2e/launcher_cua.py` / `make test-launcher-e2e` drives the real SDL desktop app through cua-driver (macOS, background key delivery) and compares every frame the app reports (`PF_DESKTOP_TRACE`) with the portable-core oracle. Local only, not in CI.
- Checks run: `make check` (launcher-test 0 failures, 13 frame hashes; catalog-test 0 failures, 60 cases; Python OK), `make test-sanitize` clean, `make test-sdk-mipsel` in the toolchain image: launcher-test passes under qemu-mipsel with the same 13 frame hashes. Home frames are byte-identical to `main`; other screens differ only by the fixes above (reviewed visually). Launcher mutation check: 4 of 5 mutations detected by the C test (clamp, plural, ellipsis, glyph fallback); the A-on-empty-platform guard mutation is masked by normalization (no observable change). E2E: 6 synthetic scenarios, 75 keys, every frame equal to the oracle; a mutated oracle (always "ROMS") fails it. With `--catalog` on the private catalog: 7 scenarios, 160 keys (85 on the private catalog, every platform's first and second page), 0 failures.
- G01 evidence (maintainer's private catalog, local only, not committed): `pf catalog-info` accepts 10,437 records; recompiling the private `games.json` reproduces `games.pfc` byte for byte; the C validating reader opens it in 7.3–9.1 ms (macOS host, -O2); launcher per-platform counts equal the Python counts for all 14 systems; all 1,497 game pages drawn under ASan + UBSan without findings; longest string 90 bytes (limit 1023). 266 titles are truncated in the list.
- Independent review (Codex gpt-6.1-sol, read-only worktree, APPROVE_WITH_NITS, 4 findings, all fixed): (1) the private-catalog e2e walk assumed A always opens games, so empty platforms derailed it and only one platform was really browsed; now the walk is built from per-platform counts and coverage is asserted (every non-empty platform opened, page 2 shown when it exists). (2) The e2e startup frame, sequence numbers and trailing trace lines were not checked; now they are, with GUI-free false-pass tests (`tests/test_e2e_trace.py`, in `make check`). (3) The UTF-8 decoder accepted overlong forms, surrogates and code points above U+10FFFF (reachable only if a catalog changes after validation), so an overlong space rendered invisibly; now these decode to U+FFFD and draw the fallback box (`tests/launcher_text_test.c`, 8 cases, fails 8× on the previous decoder). (4) PFC1.md font text was stale; updated.
- After the review: `make check` and `make test-sanitize` clean; `make test-sdk-mipsel` same 13 hashes; e2e 8 scenarios / 159 keys, 0 failures, including the synthetic all-platform walk (5 platforms opened, 3 with page 2) and the private catalog (14 opened, 13 with page 2; ps1 has one page).
- Residual: the A-on-empty-platform guard mutation survives because normalization already forbids that state; kept as defence in depth, not counted as covered.
- Not run: physical device; real catalog on device; keyboard or gamepad on device.
- Open: G02 parent stays open until physically validated at 640×480 on device.

### Q04 — CI C and cross gates (2026-12-06, PR #9 merged `4c1084d`, status DONE)
- CI: new jobs `c-host` (Ubuntu gcc + macOS clang: `make check`, `make test-sanitize`), `desktop-build` (SDL2 `-Werror` compile) and `mipsel-qemu` (`make test-native test-probe test-sdk-mipsel`). The existing `test` job and its check names are unchanged.
- Makefile: `check`, `test-sanitize` (ASan + UBSan) and `test-sdk-mipsel` (graphics, launcher and catalog tests under qemu-mipsel).
- Docs: [CI.md](CI.md) lists required checks and evidence levels. The runbook points to it.
- Checks run locally: `make check` and `make test-sanitize` (macOS clang 17) are clean. In the toolchain Docker image, `make test-native test-probe test-sdk-mipsel` passes. The GitHub Actions result is recorded on the PR.
- Open: making the jobs required in branch protection is a maintainer action. Toolchain pinning is Q11.

### Q02 — PFC1 validation (2026-12-06, PR #8 merged `2c9e269`, status DONE)
- C reader: `pf_catalog_open_status` validates in one streaming pass with no heap (header, layout, ranges, contiguous sorted (system, rank) groups, canonical string offsets, ≤1023-byte non-empty strings, strict UTF-8, safe paths, full pool coverage). It returns a stable `pf_catalog_status`. `pf_catalog_open` is a wrapper. Per-access checks are kept as defense in depth.
- Python: `read_catalog` strict host validator (also enforces title casefold order and unique paths), `catalog_summary`, `pf catalog-info`. Compiler rejects strings over 1023 bytes.
- Contract: PFC1.md adds canonical layout, string limit, a status table and the invariants the reader tolerates by design (title order, duplicate paths). Wire format and magic are unchanged.
- Fixtures: shared malformed corpus of 60 cases plus `cases.txt`, generated by `generate.py`. All 10 Q01 XFAIL gaps are now enforced cases with an exact C status.
- Desktop: an invalid catalog prints the status name on stderr. No visual or UI change.
- Checks run: `make test-catalog PYTHON=.venv/bin/python` passes (C: 0 failures, 60 corpus cases; Python: 21 tests). Full Python suite and `make test-graphics test-launcher desktop` pass. The catalog test was cross-built for mipsel and passes under `qemu-mipsel` (0 failures, 60 cases). Compatibility: a 10,437-record synthetic catalog compiled with the pre-Q01 compiler (c92d12f) is byte-identical to the current output and validates. C open takes about 11 ms on the macOS host, 94 ms for 100k records.
- Not run: the real private 10,437-entry catalog (not on this host; maintainer can run `pf catalog-info`). Device timing. CI C job (Q04).

### Q01 — PFC1 freeze (2026-12-06, PR #7 merged `687cdf0`, status DONE)
- Contract: [PFC1.md](contracts/PFC1.md) now normative; wire format unchanged (no new magic). System IDs frozen as an explicit table in Python (`SYSTEM_IDS`) and C (`pf_system_id`, `pf_catalog_system_key`); launcher arrays sized by `PF_CATALOG_SYSTEM_COUNT`.
- Compiler: explicit size limit (`MAX_CATALOG_BYTES`), rejects empty display titles (new input rejection, no format change).
- Reader: NULL-argument guards only; no behavior change for valid or invalid files.
- Fixtures: `tests/fixtures/catalog/{golden.json,golden.pfc,empty.pfc,generate.py}` — synthetic, all 14 systems, all ranks, multilingual.
- Tests: `tests/test_catalog.py` (15), `tests/catalog_test.c` (golden + 22 enforced mutations + 10 strict XFAIL reader gaps), `make test-catalog`.
- Checks run: `make test-catalog PYTHON=.venv/bin/python` (Python 3.11.x, Apple clang 17) pass; full `python -m unittest discover -s tests` 23 pass; `make test-graphics test-launcher desktop` pass; catalog test cross-built with `mipsel-linux-gnu-gcc` (toolchain image) and run under `qemu-mipsel`: 0 failures, 10 XFAIL. Mutation check: weakening rank/length checks makes the C test fail. Not run: physical device (not required), CI (no C job yet → Q04).
- Existing failures separated: reader accepts non-contiguous/unsorted groups, mid-string offsets, empty title, invalid UTF-8, unsafe and duplicate paths (XFAIL list in `catalog_test.c`). Title casefold order is tolerated by design.
- Next: Q02 makes the XFAIL cases reject at open (or reclassifies duplicate-path detection with rationale), then promotes them to enforced expectations.

## Additional native discovery slices
| Slice | Parent | Status | Depends on | Deliverable |
|---|---|---|---|---|
| Q20 | D02/W05 | READY (host only) | coordinate Q11 | PF-000 Libretro diagnostic core, ABI audit, mock frontend lifecycle tests, QEMU where feasible |
| Q21 | D01/W05 | BLOCKED | Q20,Q13 + explicit approval | Reversible replacement-SD core load, display/input/log/return and gaming regression |
| Q22 | C01/D01 | BLOCKED | Q12 or Q21 + approval | Physical USB keyboard enumeration, key events, hotplug and power stability |

See [findings and acceptance gates](HC1600_FIRMWARE_FINDINGS.md). These slices do not supersede existing tasks or authorize physical writes.
