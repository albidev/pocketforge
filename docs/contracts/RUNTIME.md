# Runtime coordinator — Q10 contract

Status: Q10 review draft. This host-testable contract coordinates one foreground
activity. It does not spawn or control a real OS process and does not make a
manifest an authorization grant.

## Lifecycle and state machine

The normal lifecycle is **launcher → prepare → acquire resources → start/run →
release resources → restore launcher**. Gaming, native apps, and bounded
connected work are intended to use this same coordinator; scheduling connected
work is not implemented here.

| State | Meaning |
|---|---|
| `IDLE` | Launcher owns foreground; there is no coordinator lease. |
| `PREPARING` | One launch has reserved the sole foreground slot; adapter preparation is running. |
| `ACQUIRING` | Requested resource leases are acquired in display/input/audio order. |
| `STARTING` | Adapter start is called after all requested leases succeeded. |
| `RUNNING` | Adapter is polled on explicit `step()` calls; no thread is created. |
| `RELEASING` | Held leases are released once each in reverse acquisition order; adapter cleanup follows. |
| `RESTORING` | Coordinator relinquishes foreground ownership and marks launcher restored. |

`launch()` is accepted only from `IDLE`; a second launch is rejected as busy.
`launch(runtime, resources)` takes no app identity: which app runs is the
adapter's concern (its context), and the coordinator neither stores nor forwards
an identity. The app registry slice may add one when it has a defined role.
The caller must serialize access; this coordinator is not thread-safe. One
foreground owner flag covers the full active lifecycle.
`step()` runs prepare/acquire/start synchronously on the first call, then polls
on later calls. Adapter callbacks must therefore be bounded. Re-entry into
`launch()`, `step()`, or `cancel()` from any adapter or clock callback returns
`ERR_REENTRANT` without changing coordinator state. Callers must not edit public
coordinator fields directly.

This API is pre-1.0: enum values are explicit and must not be reused, but no ABI
compatibility promise is made for exposed struct or vtable layouts. A future
ABI-stable release may version or opaque-wrap these layouts.

The runtime has no UI callback: “launcher restored” means all adapter cleanup
and lease-release attempts have finished, `foreground_owner` is false,
`launcher_restored` is true, the result is available, and state has returned to
`IDLE`. A concrete frontend must observe this result and redraw/re-enable its
launcher. The intermediate `RESTORING` state is maintained in the coordinator
but is not an asynchronous wait state.

## Adapter and clock

`pf_runtime_adapter` is an injected deterministic seam: `prepare`, `start`,
`poll`, `cancel`, `cleanup`, plus resource `acquire`/`release`. No host process,
thread, fork/exec, SDL, or wall-clock dependency exists in the SDK core. All
adapter callbacks are synchronous. `acquire` returns true only after ownership
has actually transferred; false means that resource was not acquired. The
caller supplies a monotonic millisecond clock. A timeout of zero disables the
runtime deadline. Deadline is checked before each poll; timeout calls cancel,
then follows the ordinary cleanup/release/restore path. An adapter that keeps
returning `RUNNING` is bounded when a nonzero deadline is set.
The deadline is computed with saturating addition: if `started_ms + timeout_ms`
would overflow, it is `UINT64_MAX` and expires when the clock reaches that value.

| Callback | Accepted return | Other / unknown return | Ownership/result guarantee |
|---|---|---|---|
| `prepare` | `ADAPTER_OK` | Any other or unknown status: `ERR_ADAPTER` | Foreground ownership is held during the callback; cleanup is attempted after preparation was entered. |
| `acquire` | Any nonzero means acquired; zero means not acquired | Not applicable (integer convention) | Only successful acquisitions are recorded and later released once in reverse order. |
| `start` | `ADAPTER_OK` | Any other or unknown status: `ERR_ADAPTER` | A failed start releases all acquired leases and runs cleanup; `cancel` is not called because start did not succeed. |
| `poll` | `RUNNING`, `EXITED`, `EXIT_NONZERO`, `CRASHED` | `OK`, `FAILED`, or unknown status: terminal `FAILED` / `ERR_ADAPTER` | Leases remain held for `RUNNING`; every terminal outcome follows release, cleanup and restore. |
| `cancel` | `void` | Not applicable | Called only after successful start (or on timeout); it is a request, and terminal cleanup still runs. |
| `release` | Any nonzero means success; zero means failure | Not applicable (integer convention) | Every held lease is attempted once; failure is reported but does not stop remaining releases or cleanup. |
| `cleanup` | `ADAPTER_OK` | Any other or unknown status is cleanup failure | Attempted once if prepare was entered; all remaining cleanup/restoration work still completes. |

A missing adapter or required callback is rejected at launch with `ERR_ARGUMENT`;
no callback is invoked. Re-entrant coordinator operations return `ERR_REENTRANT`.

## Leases and capabilities

The initial resource set is display, input, and audio. Each requested resource
is acquired at most once; partial acquisition failure releases only the
successfully acquired leases. All held leases are attempted once on every
terminal path: normal exit, nonzero exit, preparation/start failure, crash,
timeout, cancellation, and later cleanup/release failure. Releases happen in
reverse order. The lease is considered relinquished after its one release
attempt, even if the callback reports failure; the failure is surfaced and no
second release is attempted. Remaining resources and cleanup are still
attempted, and launcher restoration is unconditional. No cleanup or lease
callback is repeated by a later call.

Capability vocabulary from `APP_MANIFEST.md` can map to leases where meaningful:
`display`, `input`, and `audio` map directly; `storage.app_data` and
`storage.readonly` should be separately authorized by a future launch policy.
`power.battery`, `power.backlight`, `usb.host`, and `network.client` are not
foreground-exclusive leases in this slice. Listing them does not grant them.

## Outcomes and recovery

| Event | Result | `step`/`cancel` status | Recovery |
|---|---|---|---|
| Zero exit | `EXITED` | `OK` | Release, cleanup, restore |
| Nonzero exit | `FAILED` | `OK` | Release, cleanup, restore |
| Prepare/start failure | `FAILED` | `ERR_ADAPTER` | Release acquired leases, cleanup, restore |
| Resource acquire failure | `FAILED` | `ERR_RESOURCE` | Release successful earlier acquisitions, cleanup, restore |
| Crash / invalid adapter poll status | `CRASHED` / `FAILED` | `ERR_ADAPTER` | Release, cleanup, restore |
| Deadline reached | `TIMEOUT` | `ERR_TIMEOUT` | Cancel, release, cleanup, restore |
| Explicit cancel | `CANCELLED` | `ERR_CANCELLED` | Cancel if start succeeded, release, cleanup, restore |
| Release or cleanup reports failure after zero exit | `RELEASE_FAILED` | `ERR_RESOURCE` | Attempt all remaining releases/cleanup and restore |

For a primary failure (e.g. crash or timeout), the primary result/status is
retained even if release or cleanup also reports failure; restoration and
exactly-once attempt semantics still apply. The adapter's `cancel` is a request,
not proof that an external process has stopped; a future real adapter must
provide its own bounded termination/recovery guarantees.

## Explicitly undecided / out of scope

This contract does not choose real process spawning, executable/argv transport,
PID ownership, signals, suspend/resume policy, process groups, forced kill,
watchdogs, child reaping, app capability grants, storage path resolution,
resource backend mechanics, launcher rendering/input restoration details,
connected-work scheduling, event-loop integration, or physical device behavior.
No conclusions about the HC1600 process model follow from this host state
machine. These require later adapter and hardware evidence; do not infer them
from QEMU or fake-adapter tests.

The host POSIX adapter is specified in [PROCESS.md](PROCESS.md).

## Implementation and evidence boundary

`pf_runtime.h`/`runtime.c` are a C11 state machine with an injected clock and
adapter. `tests/runtime_test.c` uses scripted fake outcomes for zero/nonzero
exit, prepare/start failure, partial acquisition failure, crash, timeout,
cancellation, release failure, and second-launch rejection, plus deterministic
seeded event sequences. Host and QEMU runs establish portable logic only, not a
physical lifecycle. Parent roadmap gates W04 and A04 remain open until their
full adapter, frontend, and physical acceptance criteria are met.
