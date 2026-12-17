# Host Play from Details (Q24)

## Request and completion

A zero-initialized launcher starts with Play disabled. The caller can attach a parsed
`const pf_emulator_map *emulators`. Keep the map and its backing bytes alive while attached.
Games, Global Results, Favorites and Recent all open the same Details screen.
The portable launcher's only permitted file reader is the read-only PFC1 catalog backend.
Play uses it to check the bound record and path. The desktop owns emulator map loading, host
file checks, process execution and gaming-state persistence. [Catalog contract](PFC1.md)

A focused Play row uses the following checks, in order. The row and footer show the same reason.

| Condition | Display |
|---|---|
| The record no longer matches the Details binding | GAME ENTRY CHANGED |
| A request is pending | LAUNCH IN PROGRESS |
| No map is attached | NO EMULATOR MAP |
| The bound system has no PFEM entry | NO EMULATOR FOR followed by the platform name |
| Details has no Q07 ID | NO STABLE GAME ID |
| All checks pass | Enabled PLAY |

### Registry reasons (Q31)

When the caller also attaches a discovered Q30 registry as `emulator_registry`, the rows after
`NO EMULATOR MAP` become the following. The registry is borrowed. The caller keeps it current,
and the launcher only reads it while drawing and on A.

| Condition | Display |
|---|---|
| No registry record serves the bound system | NO EMULATOR FOR followed by the platform name |
| Details has no Q07 ID | NO STABLE GAME ID |
| No record for the system accepts the ROM extension | FORMAT NOT SUPPORTED |
| Format matches exist but none is available | Reason for the preferred blocked record (below) |
| Selection fails for another reason | EMULATOR CHECK FAILED |
| An available format-compatible record exists | Enabled PLAY |

| Preferred blocked record state | Display |
|---|---|
| UNPROBED | EMULATOR NOT CHECKED |
| ABI_UNKNOWN | EMULATOR ABI UNKNOWN |
| ABI_MISMATCH | EMULATOR ABI MISMATCH |
| UNVERIFIED_STOCK | STOCK EMULATOR NOT VERIFIED |
| RESOURCES_UNAVAILABLE | DEVICE RESOURCE UNAVAILABLE |
| MISSING_EXECUTABLE | EMULATOR NOT INSTALLED |
| EXECUTABLE_NOT_REGULAR | EMULATOR FILE INVALID |
| EXECUTABLE_NOT_PERMITTED | EMULATOR NOT EXECUTABLE |
| MISSING_CORE | CORE NOT INSTALLED |
| CORE_NOT_REGULAR | CORE FILE INVALID |
| PROBE_ERROR or any other state | EMULATOR CHECK FAILED |

The preferred blocked record is the format-compatible one with the lowest priority, then the
smallest ID ([selection](GAMING_RUNTIME.md#selection)). Without a registry the Q24 table above
applies unchanged. The desktop refreshes the registry after every input while Details is open
and no launch is pending, so the reason follows files added or removed in the emulator root.
Discovery that cannot run (no `--emulator-root`, a relative root) detaches the registry.

With an attached map, a focused Play row can explain a stale record while the catalog is present.
A latches the reason in `play_reason` and leaves the request alone. Another navigation action
recovers the parent. Other stale Details visits use the existing automatic fallback.
On entry, a successful request or completion, the launcher clears the latched reason.
Drawing checks the current conditions. A gaming store is optional for launching.

A on enabled Play sets `play_requested` and captures `play_record`, `play_system` and an owned
copy of the complete Q07 ID in `play_id`. The catalog-relative path starts at
`play_id + play_path_offset`. These output fields belong to the launcher. The app consumes
the request once and calls `pf_launcher_play_finished(state, status, result)` after restoration,
including when preparation or launch was rejected. The app serializes input, execution and
completion. The flag stays set across navigation and catalog replacement until completion.
An idle finish, including a duplicate finish, has no effect.

| Runtime status | Runtime result | Gaming outcome |
|---|---|---|
| OK | EXITED (exit zero) | SUCCESS |
| ERR_CANCELLED or OK | CANCELLED | CANCELLED |
| Any remaining pair, including unknown values | Any | FAILED |

Q10 reports an ordinary nonzero process exit as OK/FAILED. A release failure after a zero exit
is ERR_RESOURCE/RELEASE_FAILED. Timeout, crash, NONE and rejected launch all map to FAILED.
Q10's synchronous cancel returns ERR_CANCELLED/CANCELLED. [Runtime contract](RUNTIME.md)

Finish records the outcome on the currently attached store using the captured ID. Only a
successful history edit sets `gaming_dirty`. Failed edits and unsuccessful plays preserve any
earlier dirty flag. Q09a owns recordability, count saturation, sequence overflow and eviction.
A successful edit refreshes an open saved list and preserves the existing Details revision guard.
The most recent completed outcome is visible only on Details matching its captured ID.
It describes execution even when history storage is unavailable. The app owns persistence.
[Gaming state](GAMING_STATE.md) · [Storage identity](STORAGE.md)

## Portable plan

`pf_play_build` accepts a parsed map, PFC1 system, byte spans for the emulator root, ROM root
and catalog-relative path, a caller-supplied envp vector, and a caller-owned `pf_play_plan`.
Keep inputs disjoint from the output. The output contains both a PFEM plan and a process request
pointing into it. Keep the output at a stable address through restoration. Supply a non-null,
NULL-terminated envp and retain the vector and its strings through restoration.
Allocate the plan statically or on the heap in a stack-constrained caller.

A null output or null envp returns PF_EMULATOR_INVALID. Other builder errors propagate from
PFEM. Failure clears both outputs when storage was supplied. Success sets executable and argv[0]
to the same absolute path, cwd to the emulator root and argv to the complete expanded vector.
Q20's path, argument and storage limits apply. Q21 validates process vector and string limits
at launch. Execution uses explicit argv and envp with no shell or PATH lookup.
`pf_play_outcome` implements the table above. [PFEM](EMULATOR.md) · [POSIX adapter](PROCESS.md)

## SDL desktop

Supply all three options together, or omit all three. A partial set exits with usage status 2.

```sh
build/graphics-desktop games.pfc --emulators example.pfem \
  --emulator-root "$emu_dir" --rom-root "$rom_dir" --gaming-root "$state_dir"
```

Select absolute emulator and ROM directories. Select a separate writable gaming directory to
persist history. The ROM root ID defaults to `main` and can be set with `--rom-root-id`.
Both host map readers open the path without waiting for a FIFO writer and check the open
descriptor. A non-regular file reports IO. The desktop dispatches the PFEM envelope before
applying the 4,096-byte v1 limit.
An oversized v1 file reports LIMIT, a valid future version reports UNSUPPORTED and a malformed
envelope reports CORRUPT. The loader reads an initial 4,097 bytes at most. If a future version
number continues beyond that prefix, it scans its remaining digits and line ending with bounded
storage. Read failure reports IO. The app logs the status and disables Play on a load failure.

At use time the desktop checks the ROM, executable and optional core under their selected roots
with Q07 and requires regular files. Keep the trusted host trees stable from preflight through
exec. The ROM is an input path. The adapter does not open it for writing. The child receives
exactly `LANG=C`. Q21 checks the executable and cwd and executes the PFEM vector directly.

The SDL thread owns the foreground run and Q10 acquires all three host no-op resource leases.
While Q10 is RUNNING, the desktop consumes launcher input. SDL_QUIT, Escape or an
SDL_WINDOWEVENT_CLOSE for the launcher window requests synchronous Q10 cancellation. The main
loop also exits on these events. A close event for another window is ignored.
Q10 returns ERR_CANCELLED/CANCELLED and reaches IDLE before the launcher finishes Play.
The successful-play history stays unchanged. Q21
allows 250 ms for synchronous reaping during cleanup. If the PID is still outstanding, Q21
may transfer it to its detached waiter. Q10 restoration therefore permits reaping to continue.

After the terminal poll and cleanup, the desktop drains pending input before finishing Play.
This drain continues past exit events until the queue is empty, releasing owned payloads.
An exit event first seen here preserves the committed Q10 result. After EXITED, the launcher
records success and the desktop saves dirty history to the selected gaming root before exiting.
A normal return from Play resumes Details. On desktop shutdown, the app also releases payloads
queued behind the event that ended the normal input loop.
The desktop and its trace compile drop-file handling with SDL 2.0.4 headers. Drop-text handling
requires SDL 2.0.5 headers and extended editing text requires SDL 2.0.22 headers.

Production uses a monotonic millisecond clock. The desktop polls immediately after startup, then
delays 10 ms between continuing polls. The six-hour timeout (21,600,000 ms from start) includes
the instant the deadline is reached. Q10 accepts a millisecond sample with no clock error channel.
A failed monotonic clock read supplies UINT64_MAX. Play holds that value through cleanup, even
if the first read failed at startup, so the next deadline check returns ERR_TIMEOUT/TIMEOUT.
Each new Play request samples the clock afresh. Q21 has a separate startup handshake deadline.
`PF_DESKTOP_TRACE` includes one `action=play status=<name> result=<name>` line per request.
A build or input-file rejection before Q10 launch traces ARGUMENT/NONE.

The desktop loop is single-threaded and permits one active run. Its map, launcher, preflight
path and Play plan use static storage. The clock callback returns monotonic milliseconds and the
delay callback waits between polls. The optional event callback consumes pending input, returns
zero to continue or nonzero to request exit, and latches exit in the desktop loop. The app supplies
both timing callbacks and keeps their context valid through synchronous cleanup.

## Evidence and open decisions

`make test-play` uses temporary synthetic catalogs, PFEM files, ROMs and an argv-recording
emulator. Four direct Q21 smoke cases cover exit zero, exit one, signal and a missing executable.
These cases run with the Q10 timeout disabled. The fixture driver imposes no aggregate time limit.
The waiting child arms a 120 s alarm to bound its lifetime if the harness dies. This gives
a stalled host two minutes of scheduling margin. The tests drive Q10 time deterministically
and check outcomes and stored counts without an elapsed-time assertion. Real process startup
still depends on the production Q21 one-second handshake.
The dummy-driver trace injects a Q10 clock and delay through the desktop loop. The clock callback
returns the start sample and then the first poll sample at deadline minus one, exactly the
deadline or deadline plus one millisecond. Q21 keeps its real startup handshake.
The Quit, Escape and launcher-close cases queue the exit event at startup. The next clock
sample injects owned payloads during cancellation and advances to the deadline. A missed exit
times out the waiting child. The trace checks payload release before Play completion and compares
every session's trace through EOF, including a nonzero child exit and rejected map paths.
`make check` and `make test-sanitize` run the trace when pkg-config finds SDL2 and print a skip
otherwise. The desktop CI job requires SDL2 and runs both traces.

`make test-sdk-mipsel` cross-builds the Play suite and fake emulator. It runs the suite's
portable mode on the golden fixtures under QEMU, covering plans, outcomes, routes and completion.
The Q24 QEMU target omits child execution. Q21 separately probes nested exec and skips its
process suite on ENOEXEC. The queue records which gates actually ran for this revision.

Device roots and maps, the real command line, save compatibility and handling, recovery after
a launcher crash, cubevol coordination and physical resource restoration remain open. Stock
config.xml does not establish a working TreeFrogUI or PicoArch invocation. G06/G07, G08 and
physical launch and return (Q14) remain open. [HC1600 findings](../HC1600_FIRMWARE_FINDINGS.md)
