# R2.2c — foreground local status refresh

## R2.2c1: pure scheduling policy, simulated completion only

Default interval 5 seconds after entry or completion, stale threshold 15 seconds (proposed). Only Wi-Fi status, Tailnet status and Wi-Fi details views are represented. One outstanding ticket, manual refresh coalesces while busy, no queued catch-up, no retry after failure, no work when inactive, not awake, board absent or worker unavailable. On disconnect/resume on the same view require manual refresh to re-arm. Invalidation clears the displayed sample and discards late results; an outstanding operation retains ownership until completion. No changes to the existing manual-only core or ESP32 firmware.

The model receives a synthetic monotonic time and explicit lifecycle/capability flags. It performs no I/O, creates no threads, has no device commands and is not linked into the production or experimental core. Test normal scheduling, timing, manual requests, single flight, stale samples, failure, navigation, unplug/reconnect, suspend/resume, worker absence, late completions and clock rollback in host and MIPS/QEMU CI.

## Runtime activation gate

The current core performs synchronous USB work inside retro_run. Its stock audit explicitly requires libc.so.6 as the only dynamic dependency; existing desktop gateway worker uses pthread and includes configuration/service functions outside this slice. Do not reuse it wholesale or weaken the ABI gate. Physical standby issue #79 remains unresolved; absence of retro_run calls does not by itself establish display or system suspend. Before activating any periodic local status reads, establish a compatible bounded lifecycle-aware status-only worker, verify safe unload/reset/cleanup and foreground/awake detection against actual frontend, and verify stock ABI. If any gate is unknown keep manual refresh. No autonomous network or remote commands, configuration, pairing, LED actions, persistent credentials or peer access.

R2.2c1 changes tests and docs only, not the current runtime. CI pending. No SD deployment required for this slice. Hardware regressions from R2.2b and full power/gaming/soak gates remain open.
