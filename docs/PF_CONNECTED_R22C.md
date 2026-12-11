# R2.2c — foreground local status refresh

## R2.2c1: pure scheduling policy, simulated completion only

Default interval 5 seconds after entry or completion, stale threshold 15 seconds (proposed). Only Wi-Fi status, Tailnet status and Wi-Fi details views are represented. One outstanding ticket, manual refresh coalesces while busy, no queued catch-up, no retry after failure, no work when inactive, not awake, board absent or worker unavailable. On disconnect/resume on the same view require manual refresh to re-arm. Invalidation clears the displayed sample and discards late results; an outstanding operation retains ownership until completion. No changes to the existing manual-only core or ESP32 firmware.

The model receives a synthetic monotonic time and explicit lifecycle/capability flags. It performs no I/O, creates no threads, has no device commands and is not linked into the production or experimental core. Test normal scheduling, timing, manual requests, single flight, stale samples, failure, navigation, unplug/reconnect, suspend/resume, worker absence, late completions and clock rollback in host and MIPS/QEMU CI.

## Runtime activation gate

The current core performs synchronous USB work inside retro_run. Its stock audit explicitly requires libc.so.6 as the only dynamic dependency; existing desktop gateway worker uses pthread and includes configuration/service functions outside this slice. Do not reuse it wholesale or weaken the ABI gate. Physical standby issue #79 remains unresolved; absence of retro_run calls does not by itself establish display or system suspend. Before activating any periodic local status reads, establish a compatible bounded lifecycle-aware status-only worker, verify safe unload/reset/cleanup and foreground/awake detection against actual frontend, and verify stock ABI. If any gate is unknown keep manual refresh. No autonomous network or remote commands, configuration, pairing, LED actions, persistent credentials or peer access.

R2.2c1 merged in PR #83 (`c1589471`); CI 6/6 PASS, policy tests passed on host and MIPS/QEMU. The current runtime remains manual. No SD deployment required for this slice. Hardware regressions from R2.2b and full power/gaming/soak gates remain open.


## R2.2c2: standalone status worker candidate

A dedicated, typed status-only worker candidate is tested with a synthetic source. One slot from submit through result consumption; no queued retry. The owner thread does not hold a lock across the source operation. Cancellation invalidates data and preserves the slot until a terminal result is available; queued work can be cancelled before starting, running work is not forcibly interrupted. Results contain a view, ticket and bounded typed local sample; contradictory flags and malformed detail values fail closed, and summary results clear detail fields. The policy rejects late results after leaving a view. Destruction joins the worker before freeing its context or unloading code; completion latency depends on the source returning. The tests do not establish a universal shutdown deadline. The source is synthetic only in this slice; no USB/network code, new commands or actual polling is linked to the core.

Host and MIPS/QEMU test targets include real threads with a controlled synthetic completion gate, invalid result checks, single-flight/cancel tests, integration with the prior polling policy and twelve join/reinitialize cycles. PR #84 merged as `5c3e6b9f`, CI 6/6 PASS, host/MIPS worker tests PASS. The libc-only core link and audit are unchanged. Before considering physical integration, inspect stock libc/libpthread symbol availability read-only, verify a bounded status-only source and actual frontend suspend/awake/lifecycle, and keep #79 open. If incompatible, preserve manual refresh rather than bypass the dependency gate. No deployment for this slice.


## R2.2c3a: isolated stock pthread ABI probe

Maintainer read-only inventory reports three stock libpthread locations. The cubegm library exports all ten required pthread functions: create GLIBC_2.2; join and four mutex functions GLIBC_2.0; four condition functions GLIBC_2.3.2. The cubegm libc exports mutex and condition functions but not create/join in the supplied inventory. All three cubegm libraries are ELF32 little-endian MIPS32r2, o32, hard float (32-bit CPU, any FPU); libc and pthread flags 0x70001005, loader 0x70001007. Observed dependencies: libc -> ld.so.1; pthread -> libc.so.6 and ld.so.1; loader has no NEEDED in supplied output. Hashes of the three exact files are pinned in the local-only probe script. This is static inventory evidence, not runtime compatibility.

The isolated diagnostic exercises 32 create/wait/signal/join/destroy cycles with guard words around thread, mutex and condition storage. Standard host and MIPS/QEMU tests use the current toolchain libc and do not prove compatibility with vendor libraries. The separate local target uses the compiler's CRT/header objects with explicit stock link inputs and audits all versioned imports against the pinned libraries before execution with the stock loader under a 30-second QEMU deadline. This combination is experimental; link failure, missing symbol, timeout, guard violation or loader fault is a blocker. Do not copy or upload vendor libraries. No hardware writes or new core dependencies. 

After CI passes, from the reviewed checkout run the pinned toolchain with the cubegm/lib directory mounted read-only at /stock and make test-stock-threads. The runtime result is pending. Passing the probe is not a guarantee of worker integration, actual frontend lifecycle or power behavior. Keep the existing core ABI gate and manual refresh unchanged. #79 remains open.


### Stock-loader acceptance — 2026-12-11

PR #85 merged as `83b3386a`; CI 6/6 PASS, host and standard MIPS/QEMU diagnostic 32/32 each. Maintainer supplied complete local stock-loader diagnostic output from that merge checkout. All three pinned library hashes match; exact dependency audit and 17 versioned imports PASS, including ten required pthread imports. Probe SHA-256 `2d967e18c1828c17c3caf6c06a03c69a56064c6694f9b74273988ffaf7372270`. Under QEMU with the explicit vendor loader: pthread_t=4, mutex=24, cond=48; 32/32 create, wait, signal, join, destroy and guard cycles PASS. Terminal marker STOCK THREAD PROBE COMPLETE observed. This establishes compatibility for this isolated executable and tested library set under QEMU, not for the actual Libretro shared object or stock frontend process. No proprietary libraries added, no physical deployment. The libc-only core gate is unchanged.

### Next gate: foreground and power baseline (#79)

Before live periodic reads, compare idle behavior on the current approved experimental SD, without modifying power settings: stock menu, stock game without save changes, PocketForge home, and PocketForge status screen after one manual refresh. Use the same battery/charging condition and idle settings; first disconnect the board, then repeat the relevant PocketForge case with the board connected while no requests are made. Record elapsed time to dim, blank, suspend or power off separately, whether wake returns to the same screen, and unexpected input or audio. Do not force a shutdown or exhaust the battery; stop on unexpected power-off or instability. Use the configured idle timeout plus a small observation margin; if unknown use a bounded five-minute initial observation per case and report no transition observed, not a standby failure. No physical polling enabled. Actual frontend awake signal, shared-object loading and bounded cleanup remain separate open gates.


## R2.2c3b: shared-object lifecycle diagnostic

Test-only Libretro-shaped shared object implements seven lifecycle/video callbacks, one fixed synthetic detail sample, the merged worker and scheduling policy. No actual core integration, USB, network, real frontend hooks, persistent state or deployment. The simulated clock/awake flags are not physical evidence. Host and standard MIPS tests exercise 16 repeated dlopen/load/reset/unload/deinit/dlclose cycles, frame delivery and reset before result consumption. A local-only stock diagnostic links a separate shared object and harness against the three pinned vendor libraries, audits exact dependencies/versioned symbols, then runs with the stock loader under a 30-second deadline. It tests shared-object relocation and lifecycle in QEMU; it does not test stock dlopen/dlclose, because the stock harness is directly linked, nor the actual vendor frontend. CI and local stock run pending. Existing core and libc-only gate unchanged. Actual foreground/awake evidence (#79), bounded source cleanup and full frontend integration remain open. No new firmware or SD writes.


### Shared-object stock-loader acceptance — 2026-12-11

PR #87 merged as `79dddc01`; CI 6/6 PASS, host and standard MIPS/QEMU dynamic lifecycle tests 16/16 each. Maintainer supplied complete local stock-loader diagnostic output from that merge checkout. Three pinned stock library hashes match; shared diagnostic imports 12/12 and executable imports 11/11 PASS. Shared diagnostic SHA-256 `3e44cddb139973a3800e5b00b84e13bdc8f26a16b3878ac1e8f58a3d5d7398f2`; harness SHA-256 `02cf4a37f9c95eef051b9dad1f321545ba6e4df05f8027129de724a5d2e3d788`. Stock-linked QEMU lifecycle 16/16 PASS and terminal marker STOCK SHARED WORKER PROBE COMPLETE observed. The stock diagnostic is linked at startup and uses synthetic data; stock dynamic unload, the actual frontend lifecycle, real bounded I/O cleanup and the awake/standby baseline remain unverified. No change to installed core, firmware, or libc-only core dependency gate.

Next actionable hardware observation is the controlled idle comparison described under #79 above. Keep the current manual-refresh baseline and do not activate live polling based on synthetic lifecycle results alone.


## R2.2c3c UI foundation

Optional status presentation state in the shared Connected renderer for the three local status views. MANUAL (zero) preserves current layout and behavior. WAITING, REFRESHING, LIVE, STALE and PAUSED are distinct labels. Only a valid LIVE sample younger than 15 seconds displays telemetry; otherwise cached fields are masked, including USB candidate. Age is displayed in seconds; LIVE shows the proposed five-second cadence. Navigation and explicit manual refresh clear the optional presentation state. This is a presentation-only contract with synthetic fixtures, not a live scheduler binding. No runtime source sets these flags today; existing manual core remains unchanged in behavior. Host/MIPS tests compare rendered frames across stale/paused/waiting/refreshing, live age change and navigation reset. PR #89 merged as `29f845f3`; CI 15/15 PASS, host/MIPS freshness checks PASS; actual visual evidence and frontend/standby #79 gates remain open. No new firmware, deployment or ABI dependency.


## R2.2c4a: manual synthetic frontend diagnostic

Separate full 25-export Libretro diagnostic, 640x480, stock input adapter and fallback, RGB565/0RGB1555, silent audio callbacks. The screen says SYNTHETIC ONLY - NO USB OR NETWORK. A submits one fixed in-memory synthetic sample to the worker; no periodic operation, real network sample, device command, USB access or data persistence. B joins/stops the worker; reset, unload and deinit join and clear session. A held key does not repeat. Counts are diagnostic completions, not connectivity. SELECT+START remains a stock menu chord, not intercepted by the diagnostic. This is not a gaming core and is not included in the normal build.

Host and MIPS/QEMU tests exercise eight dynamic load/unload cycles with manual A, B, reset and both pixel formats; stock candidate target uses pinned read-only vendor files, strict three-library dependency/import audit and exact 25 exports. CI and stock build pending. No deployment until candidate hash/ABI reviewed and owner explicitly approves experimental SD backup and reversible replacement. Do not write original SD or NOR. Run the #79 comparison on the current R2.2b before changing the experimental card. Real frontend loading, real I/O cleanup and verified awake state remain open; no activation of live polling in this PR.


### R2.2c4a physical acceptance — 2026-12-11

PR #90 merged as `e975c048`; CI 6/6 PASS, host/MIPS diagnostic lifecycle 8/8 each. Maintainer supplied complete stock build output: three pinned library hashes match; 20/20 versioned imports, exact dependencies and 25-export audit PASS. Diagnostic SHA-256 `d483a07421efc1bfda10f9d77303d7009fa138781f5f6f59f2cdd0171beb8586`.

Maintainer reports all eight physical checklist items PASS: diagnostic startup in stock frontend, A synthetic PASS, ten consecutive successful tests, B returns IDLE, A restarts worker, SELECT+START returns stock menu, reopening without freeze, and another successful A test. This is physical acceptance of the manually invoked synthetic diagnostic only, not the live status adapter, periodic reads, real I/O cleanup, exact frontend dlclose behavior or complete gaming regression. Deployment readback transcript and rollback path not supplied. Restore verified R2.2b before further trials; rollback readback and normal launcher regression pending. No new firmware changes.

PF-POWER-001 #79 maintainer comparison: stock menu without ESP32 standby OK; stock game without ESP32, PocketForge Home without ESP32, PocketForge Wi-Fi Details with ESP32 after manual refresh all reported no standby observed. Recorded in issue comment 7619742683. Timing, power state, wake details and suspend versus display blanking not supplied. This suggests menu versus emulation-session policy, not established causality. Keep #79 open, no power modifications or periodic device reads on this evidence alone.


## R2.2c4b: integrated foreground presentation controller

PR #91 merged as `4c1c536a`, CI 6/6 PASS. Maintainer subsequently reported RESTORE COMPLETE; full rollback transcript and normal launcher regression remain pending.

The new controller joins the existing scheduler, worker mailbox and shared renderer presentation contract. It requires an explicit activation gate, foreground view, awake flag, board presence and worker availability supplied by an owner-thread adapter. Gate false submits no work and leaves the existing manual UI untouched. Invalidated requests are cancelled, late completions cannot cross views, and an outstanding slot must finish before reuse. Typed samples are projected only on the matching local status screen; no inferred USB inventory. Expired, paused, pending and failed states do not expose cached data. A failed operation requires explicit manual rearm. Synthetic host/MIPS tests cover gate denial, manual fallback, cadence, age, expiry, view changes while busy, failure, gate withdrawal, unavailable worker, standby/disconnect and resume.

This is an integrated controller candidate, not linked to the distributed core and not a live adapter. The test source is synthetic. No new USB or network code, automatic board reads, firmware or deployment. The existing fixed USB transfer timeouts do not establish an end-to-end bound on discovery, claim, release or driver cleanup. Before a live adapter can be activated, prove the actual lifecycle/awake signal (#79) and bounded local status source teardown; no concurrent manual fallback while the worker owns its slot. Restore and normal launcher regression remain maintainer-side gates. PR #92 merged as `15390f97`, CI 6/6 PASS, host/MIPS integrated synthetic controller tests PASS.


## R2.2c4c: manual local status timing diagnostic

A separately named experimental build of the normal launcher adds a small header annotation to the three existing manual status pages. The existing A-triggered status function is unchanged; measure its complete return-to-caller duration (discovery, existing fixed local status read and cleanup) and show the reported close state. No new transport, device commands, automatic requests, threads, retries, or configuration. No LED timing or background sampling. Normal build excludes the diagnostic macro and retains its previous ABI gate.

The annotation uses gettimeofday only as an observational wall-clock measurement; negative/reversed/invalid timestamps become TIME UNKNOWN, readings over 60 seconds are marked as such, forward clock adjustments may distort the measurement. It is not a monotonic deadline or guarantee that a blocked operation can terminate. CLOSE OK means the existing close result was successful; it is not proof of interface release alone. Valid status results additionally require the existing release/close checks. No new addresses or payloads are logged or stored. Navigation between status pages, reset and unload clear the annotation.

Host/MIPS arithmetic and bounded rendering tests plus separate MIPS cross build with the same import ceiling and stat gates. Actual stock libc audit remains required, including the new clock import, before any experimental deployment. CI pending.

Physical acceptance proposal: first verify restored R2.2b launcher navigation, stock return, local status and stock game launch. With reviewed timing candidate and explicit backup/approval on experimental SD only, collect ten manually triggered samples per status screen while connected, three disconnected attempts, three reconnect samples and stock return/reopen. Record result category, observed min/max duration and CLOSE state; stop on freeze, unexpected power transition, cleanup unknown or read exceeding the proposed 2-second observation threshold. Do not retry automatically. A finite sample cannot establish a hard teardown deadline. #79 and verified awake detection remain open. No firmware, power management or production dependency changes.


### R2.2c4c scoped physical acceptance — 2026-12-11

PR #93 merged as `95a439d`, CI 6/6 PASS. Maintainer supplied Mac cross-build, checksum and real stock ABI audit: 44 versioned imports, including gettimeofday@GLIBC_2.0, exact 25 exports. Candidate SHA-256 `94e1a8c86eb4044ea23ba3ec197780af1abf7bd170e9d9e7388e3fe4e6262464`. Dry-run and maintainer-reported physical checklist 9/9 PASS; Wi-Fi Details displayed READ 50 MS / CLOSE OK. Individual timing samples and extrema were not supplied; no hard I/O or teardown deadline established. Restore transcript verifies candidate before rollback and R2.2b SHA-256 `61708d655fb6eecfbbf4068e889a40d6b363ccc9c288d317cfec6924fbf7af9d` afterward, unchanged catalog, final readback and successful ejection. Full normal-launcher gaming regression and verified awake/standby lifecycle (#79) remain open.

## R2.2c5a: isolated local status source candidate

Add a typed worker callback using the existing fixed local status functions: summary for Wi-Fi/Tailnet, details for Wi-Fi Details. Reject unknown views without I/O; accept only valid reports with verified inventory, candidate, live descriptor and successful close. Existing PF_NET_VALID additionally requires interface release success. Clear output on failure and strip detail fields from summary samples; the worker continues to validate typed sample consistency. Host and MIPS/QEMU routing and negative tests substitute the two existing read functions with deterministic stubs; no actual device access. Candidate is not linked to the distributed core or diagnostic binaries, does not submit work, and changes no transport, firmware, network, power or scheduling policy. CI pending. Actual source/worker composition, bounded teardown, exclusive access, ABI audit and verified lifecycle remain required before any live deployment; automatic polling stays disabled.


### R2.2c5a acceptance

PR #94 merged as `9e2154b`; all six CI jobs PASS, including Native Launcher host/MIPS stub source tests. No physical deployment or runtime linkage.

## R2.2c5b: source/worker/controller composition

Test-only executable links the actual local status source callback, worker, polling policy and presentation controller. Both existing local USB read functions are replaced by deterministic gated stubs. Test explicit gate denial, single flight under repeated A, successful details and summary projection, cross-view cancellation of an in-flight result, cleanup failure, inconsistent state, prepared/no sample, invalid detail field, no automatic retry on failure, gate withdrawal and join. Host and MIPS/QEMU targets added; CI pending. No device I/O, distributed core linkage, new commands, firmware, network or power changes. This does not establish a hard teardown deadline for the actual USB functions. Keep the current manual baseline and #79 open; actual stock-linked composition and foreground/awake verification remain separate gates.


### R2.2c5b acceptance

PR #95 merged as `bbc430a`, CI 6/6 PASS, including Native Launcher host/MIPS composition tests. No physical deployment or live I/O.

## R2.2c5c: isolated stock-linked composition

Reuse the composed test executable from R2.2c5b, including the deterministic local USB stubs. The new local-only `make test-stock-status-composition` target links it directly against the three pinned, read-only stock libraries using the previously exercised toolchain/CRT approach. Verify all three library hashes, exact dynamic dependencies, versioned imports against the pinned libraries, and the ten required pthread imports. Record executable SHA-256 and run under the explicit stock loader with a 30-second QEMU timeout; no fallback to modern sysroot libraries. CI checks shell syntax and reruns the ordinary host/MIPS tests; the vendor-linked execution is a separate maintainer-side gate. No real USB, network, device access or deployment. This is an executable compatibility check, not a shared-object or actual frontend lifecycle test, nor evidence of bounded real I/O teardown. No production ABI gate changes. Keep manual refresh and #79 open.

Run only after review, using the pinned local toolchain container with `/stock` mounted read-only. Link, import audit, runtime assertion, timeout or guard failure must block subsequent physical integration. Do not copy vendor libraries into the repository.


### R2.2c5c stock runtime acceptance — 2026-12-11

PR #96 merged as `76b2689`, CI 6/6 PASS. Maintainer supplied complete local stock composition transcript: three pinned library hashes match; exact dependency audit, 17/17 versioned imports including ten pthread imports PASS; executable SHA-256 `9e64aa993d4cf14c9a1fd7849cd12fe4ef87e187b2bf4eb3ff8c0e6f772e0904`. Explicit stock-loader QEMU composition PASS with stub USB functions; terminal acceptance markers observed. No SD writes or firmware changes. This is executable compatibility only, not stock frontend or real I/O teardown acceptance.

## R2.2c5d: separate manual asynchronous status frontend candidate

A separately named full 25-export Libretro diagnostic reuses the previously tested synthetic frontend structure, worker and typed local source. Only A triggers one fixed local Wi-Fi summary status operation; no periodic scheduler, detail page, generic payloads, LED action, network or configuration. Display valid report (STATUS PASS is not a claim of online connectivity), associated/IP/Tailnet flags and completion count. Clear old telemetry on a new read, cancellation, reset or unload. While busy, additional A is ignored; B invalidates the outstanding result and displays DRAINING until the operation returns, then joins the idle worker and returns IDLE. No concurrent manual path or retry. B does not forcibly interrupt a syscall. Reset/unload/deinit join before freeing context; these can wait for an in-flight call and no hard bound has been proved. The stock exit chord remains frontend-owned: do not use it until the read or cancel has completed.

Host/MIPS mock-frontend lifecycle tests link deterministic USB stubs only (8 cycles, both pixel formats, manual read, cancellation and reset/unload paths). CI checks the local stock build script syntax. The local-only build target `make build-stock-frontend-status` links the actual existing fixed status implementation against the pinned stock libraries, verifies exact dependencies, versioned imports and 25 exports, and emits a separately named candidate. CI pending. No changes to the normal launcher or its libc-only ABI gate. No hardware writes or deployment authorization in this PR. Before any trial review actual ABI/hash, stable R2.2b baseline and rollback, and obtain explicit maintainer approval; keep #79 and the real bounded-teardown gate open. Any physical trial must remain manually triggered, exit only after completion, stop on unexpected power transition, unknown cleanup/failure or unresponsive drain, and never treat finite observations as a hard bound. Actual in-flight frontend unload and automatic polling are not approved.


### R2.2c5d physical acceptance — 2026-12-11

PR #97 merged as `4addff6`, CI 6/6 PASS. Maintainer supplied stock build and checksum transcript: three pinned library hashes match; exact dependency audit, 43 versioned imports including ten pthread imports, 25 Libretro exports PASS. Candidate SHA-256 `e10f2bb1905bef06ac661f4d95f3a2c8ba8d0c00923b9759392ed94853f40f21`. Physical diagnostic showed Wi-Fi/IP/Tailnet UP; maintainer confirmed 7/7 checks PASS (ten consecutive reads, no automatic counter increments, B returns IDLE, disconnected explicit A fails, reconnected explicit A succeeds, stock exit/reopen without freeze, in-flight cancellation). Restore transcript verifies candidate hash before rollback and R2.2b `61708d655fb6eecfbbf4068e889a40d6b363ccc9c288d317cfec6924fbf7af9d` afterward, unchanged catalog, final readback and successful ejection. Scoped manual probe only; hard real teardown bound, verified awake/standby lifecycle (#79), in-flight frontend unload and normal-launcher gaming regression remain open.

## R2.2c6a: manual asynchronous launcher candidate

A separately named experimental full launcher variant (`PF_R2_MANUAL_ASYNC`) integrates the existing local source and worker for A-triggered reads on Wi-Fi Status, Wi-Fi Details and Tailscale Status. No periodic controller or scheduler is linked to this variant. The normal launcher and its libc-only ABI gate remain unchanged; shared renderer adds explicit manual READING, DRAINING and READ FAILED states without using automatic-refresh labels. A clears prior data and submits one read. While pending the current view remains visible, navigation and other requests are suppressed, and B invalidates the result without joining the running worker. Completion of a cancelled read returns to the manual empty view; another B navigates back normally. Valid completion projects only the typed report; USB inventory is not inferred. Failure clears telemetry and requires another explicit A. Existing USB diagnostics remain synchronous and are not reachable while the worker owns a request. No new transport, device commands, network, configuration, firmware or persistence.

Host/MIPS mock-frontend tests use a gated synthetic source to verify all three status views, no automatic reads, repeated A coalescing, navigation suppression, B cancellation/drain, error and invalid typed sample handling, normal navigation and reset/reload. Local-only `make build-stock-launcher-async-status` builds the separately named `libpf_launcher_async_status.so` against the pinned stock libraries, verifies hashes, exact dependencies, versioned imports and 25 exports. CI and actual stock build pending. No deployment approval. Before a physical trial verify normal R2.2b navigation and stock game, candidate ABI/hash and rollback and obtain explicit maintainer approval. Exit stock only after reads/drain finish; reset/unload/deinit join and may wait for a real operation to return. Hard teardown bound and #79 remain open; no in-flight frontend unload trial or automatic polling approval.
