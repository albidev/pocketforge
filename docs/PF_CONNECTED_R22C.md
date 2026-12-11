# R2.2c — foreground local status refresh

## R2.2c1: pure scheduling policy, simulated completion only

Default interval 5 seconds after entry or completion, stale threshold 15 seconds (proposed). Only Wi-Fi status, Tailnet status and Wi-Fi details views are represented. One outstanding ticket, manual refresh coalesces while busy, no queued catch-up, no retry after failure, no work when inactive, not awake, board absent or worker unavailable. On disconnect/resume on the same view require manual refresh to re-arm. Invalidation clears the displayed sample and discards late results; an outstanding operation retains ownership until completion. No changes to the existing manual-only core or ESP32 firmware.

The model receives a synthetic monotonic time and explicit lifecycle/capability flags. It performs no I/O, creates no threads, has no device commands and is not linked into the production or experimental core. Test normal scheduling, timing, manual requests, single flight, stale samples, failure, navigation, unplug/reconnect, suspend/resume, worker absence, late completions and clock rollback in host and MIPS/QEMU CI.

## Runtime activation gate

The current core performs synchronous USB work inside retro_run. Its stock audit explicitly requires libc.so.6 as the only dynamic dependency; existing desktop gateway worker uses pthread and includes configuration/service functions outside this slice. Do not reuse it wholesale or weaken the ABI gate. Physical standby issue #79 remains unresolved; absence of retro_run calls does not by itself establish display or system suspend. Before activating any periodic local status reads, establish a compatible bounded lifecycle-aware status-only worker, verify safe unload/reset/cleanup and foreground/awake detection against actual frontend, and verify stock ABI. If any gate is unknown keep manual refresh. No autonomous network or remote commands, configuration, pairing, LED actions, persistent credentials or peer access.

R2.2c1 merged in PR #83 (`c1589471`); CI 6/6 PASS, policy tests passed on host and MIPS/QEMU. The current runtime remains manual. No SD deployment required for this slice. Hardware regressions from R2.2b and full power/gaming/soak gates remain open.


## R2.2c2: standalone status worker candidate

A dedicated, typed status-only worker candidate is tested with a synthetic source. One slot from submit through result consumption; no queued retry. The owner thread does not hold a lock across the source operation. Cancellation invalidates data and preserves the slot until a terminal result is available; queued work can be cancelled before starting, running work is not forcibly interrupted. Results contain a view, ticket and bounded typed local sample; contradictory flags and malformed detail values fail closed, and summary results clear detail fields. The policy rejects late results after leaving a view. Destruction joins the worker before freeing its context or unloading code; completion latency depends on the source returning. The tests do not establish a universal shutdown deadline. The source is synthetic only in this slice; no USB/network code, new commands or actual polling is linked to the core.

Host and MIPS/QEMU test targets include real threads with a controlled synthetic completion gate, invalid result checks, single-flight/cancel tests, integration with the prior polling policy and twelve join/reinitialize cycles. CI pending. The libc-only core link and audit are unchanged. Before considering physical integration, inspect stock libc/libpthread symbol availability read-only, verify a bounded status-only source and actual frontend suspend/awake/lifecycle, and keep #79 open. If incompatible, preserve manual refresh rather than bypass the dependency gate. No deployment for this slice.
