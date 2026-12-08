# Q21 host POSIX process adapter

The desktop adapter runs one foreground program through the Q10 coordinator. Link
`sdk/src/process_posix.c` and `sdk/src/runtime.c` with pthreads. Call
`pf_process_runtime_init` with a fresh or idle runtime and process, a request, and the same
monotonic millisecond clock that will drive launch deadlines. Then use the ordinary Q10
launch, step and cancel functions. Display, input and audio acquire/release always succeed as
host no-ops. The frontend observes the Q10 restoration result.

## Request and ownership

- Supply non-null runtime, process and request pointers. The initializer copies the request
  fields. The caller owns the paths, pointer arrays, and string bytes until restoration.
  Between launches the caller may replace `process.request`. Other process fields are read-only.
- Supply an absolute path to a regular executable file and an existing working directory.
  Symlinks follow normal host path resolution. A relative cwd resolves from the host working
  directory. Preparation checks file type and execute access. The child uses the paths at start,
  so a change after validation can still produce a setup or exec error.
- Supply separate, non-null, NULL-terminated `argv` and `envp` vectors. Each allows at most
  64 entries. Each entry allows at most 1,023 bytes before its terminating NUL. The caller
  must provide readable storage through the terminator or the first byte/entry over the limit.
  `argv[0]` must be absolute and may differ from the executable path. Later arguments may be
  empty. The adapter passes the bytes and order directly to `execve`.
- The minimal environment is caller-selected. Use `{NULL}` for an empty environment. Otherwise
  each element needs a nonempty name followed by `=` and a possibly empty value. The adapter
  adds zero entries. OS argument and environment limits also apply.
- Use this adapter for trusted host children. Keep children and descendants in their assigned
  group with signalable credentials. The caller serializes launches and other fork/exec activity
  during setup. It must leave the owned PID waitable and reserve all waits on it for the adapter.
  Preparation rejects ignored SIGCHLD and SA_NOCLDWAIT. Other children belong to their callers.

## Start and polling

The launching thread blocks all blockable signals across fork and restores its previous mask.
The child resets every catchable disposition to SIG_DFL, creates its own process group, clears
its mask, enters the requested cwd and opens `/dev/null` on stdin. No ignored disposition is
preserved.
Stdout and stderr retain their caller settings. Exec inherits only descriptors 0 through 2.
The sweep uses the child's table after fork, including descriptors created by at-fork handlers
and descriptors above a lowered soft limit. The child frees inherited stdin before the sweep.
Linux tries `close_range` first. Its fallback can use the free stdin slot for `/proc/self/fd`
even when the remaining low slots are occupied. Darwin uses its inherited table size. Failure to
obtain a fallback bound fails setup before exec. Both Linux procfs handles open close-on-exec.
The adapter performs no PATH search, quoting, expansion, shell
fallback or emulator-map lookup.

Both ends of the private report pipe have `FD_CLOEXEC` before fork.
The pipe carries one fixed-size stage and errno record. The child completes short writes.
The parent accumulates short reads against the original deadline. Partial EOF reports EIO and
a read error retains its errno. Its writer closes on successful exec. The parent
waits up to 1,000 ms on its monotonic clock for an error or EOF. A reported error goes through
Q10's **start failure** path, including release and cleanup. An executable returning 127 goes
through the ordinary **nonzero exit** path. Validation failure precedes fork.

The adapter owns only the direct child's PID. Poll observes a waitable exit with
`waitid(WNOHANG | WNOWAIT)`. Keeping the leader waitable reserves its PID while cleanup signals
any remaining group members. The final `waitpid(pid, ..., WNOHANG)` consumes the status.
An interrupted observation or reap can continue on a later step.

| Event | Adapter callback result | Q10 result / status |
|---|---|---|
| Invalid request | prepare FAILED | FAILED / ERR_ADAPTER |
| Setup or exec error | start FAILED | FAILED / ERR_ADAPTER |
| Live child | poll RUNNING | NONE / OK |
| Exit 0 | poll EXITED | EXITED / OK |
| Exit 1 through 255 | poll EXIT_NONZERO | FAILED / OK |
| Signal death | poll CRASHED | CRASHED / ERR_ADAPTER |
| Explicit cancel | cancel, then cleanup | CANCELLED / ERR_CANCELLED |
| Deadline reached | cancel, then cleanup | TIMEOUT / ERR_TIMEOUT |
| Reap or observation failure | poll FAILED | FAILED / ERR_ADAPTER |
| Cleanup failure after exit 0 | cleanup FAILED | RELEASE_FAILED / ERR_RESOURCE |

Preparation resets diagnostics. Inspect `launch_status`, `error_stage` and `exec_errno` for the
specific launch outcome. A failed operation that leaves errno zero reports EIO.
The status and stage names below omit the PF_PROCESS_ prefix.
Q10 reports ERR_ADAPTER for each failure.

| Launch status | Stage | errno |
|---|---|---|
| INVALID_REQUEST | NONE | 0 (invalid request syntax or wait policy) |
| MISSING_EXECUTABLE | CHECK_EXEC or EXEC | ENOENT |
| PERMISSION_DENIED | CHECK_EXEC or EXEC | EACCES or EPERM |
| DIRECTORY_EXECUTABLE | CHECK_EXEC or EXEC | EISDIR on type check, OS errno on exec |
| BAD_CWD | CHECK_CWD or CHDIR | ENOENT, ENOTDIR, EACCES or OS errno |
| BAD_FORMAT | EXEC | ENOEXEC |
| LAUNCH_ERROR | SETUP, CHECK_EXEC or EXEC | other setup, lookup or exec errno |
| LAUNCH_ERROR | HANDSHAKE | OS errno, EIO for truncation, ETIMEDOUT or ECHILD for death |
| OK | NONE | 0 |

On EOF the parent confirms exec using the owned PID's kernel flags (Darwin P_EXEC, Linux
procfs PF_FORKNOEXEC). It requires access to this observation, including for a waitable zombie.
An unavailable observation fails the handshake. Other host kernels require an observation
backend before launch can succeed.

An exec permission error is classified as DIRECTORY_EXECUTABLE if a subsequent lookup finds
a directory. The diagnostic retains the original execve errno. Path observations describe the
instant of lookup.

`wait_status` holds the direct child's raw wait status or -1 while unavailable.
`cleanup_errno` records a signal, observation, reap or cleanup deadline error. Q10 preserves
a primary failure or cancellation if cleanup also fails.

## Group termination and reaping

Cancel sends SIGTERM to the group. The adapter waits until 50 ms have elapsed on the injected
clock, with a 50 ms host monotonic cap for a stalled clock. Cleanup then sends SIGKILL to the
group, including surviving descendants of a leader that already exited. Normal terminal poll
also sends SIGKILL to remaining group members before releasing the leader's PID. The adapter
never signals a reused group ID. A start timeout can precede group creation, so cleanup also
signals the still-owned child directly. On Darwin an empty, exiting group can report EPERM.
With trusted descendants that remain signalable, EPERM plus an observed leader exit is benign.
Without that group-wide assumption the leader status alone cannot establish descendant exit.
For a Darwin group signal that returns EPERM, retry the non-reaping observation against the
current phase's host monotonic deadline. A fast Q10 clock can end the ordinary TERM grace wait,
but cannot shorten the observation window. TERM has up to 50 ms from the start of cancellation.
KILL has the remainder of the 250 ms cleanup budget, shared with reaping. A terminal poll
already observed the leader exit. An unconfirmed denial records EPERM, subject to the cleanup
timeout and clock diagnostics below.

The 50 ms TERM budget begins before the signal attempt. The 250 ms cleanup budget begins
before escalation and covers EPERM observation and reaping. Cancellation budgets total 300 ms.
A kernel can delay exit even after SIGKILL.
Before fork the adapter reserves a detached waiter for this case. If the synchronous budget
expires, cleanup reports ETIMEDOUT and transfers that exact PID to the waiter. The waiter
retries interrupted waits and reaps when the kernel makes the child waitable. It retains no
caller-owned storage. On ordinary paths cleanup returns with the direct child already reaped.
A host clock error aborts the affected wait with its errno (EIO if the host left errno 0)
in the handshake or cleanup diagnostic. Cleanup still signals the child and attempts to reap,
using the reserved waiter
when synchronous reaping is unavailable. These budgets limit waiting by the adapter. Host
scheduling determines actual return latency.
The OS or the descendants' parents reap descendant statuses.

## Evidence and open gates

`make test-process` drives synthetic host executables through Q10. It checks exact bytes,
resource restoration, post-validation file changes, exec errors, exit signals, unrelated
children and ECHILD. A grandchild records receipt of SIGTERM and holds a file lock until death.
The test signal hook waits for the grandchild's TERM acknowledgement before allowing KILL.
Virtual wall time and injected Q10 samples exercise grace edges and cancellation budgets.
Darwin fault tests advance Q10 time by a full grace interval per sample. They check an exit at
each phase deadline, a live TERM denial, and deferred reap one millisecond past the KILL budget.
A second adapter build injects EINTR during exec and wait to exercise deferred reaping.
Fast-cancel tests retain the owned PID and observe ECHILD after synchronous or deferred reap.
The suite watchdog bounds this observation. The Linux fault build forces the procfs fallback.
`make test-sdk-mipsel` cross-builds the adapter with the frame limit and probes nested exec.
The supervising probe reserves skip status 77 for a child-reported execve ENOEXEC. An executed
fixture returning 77 fails the gate with status 1.

Q21 provides host evidence. Emulator mapping belongs to Q20 and Play integration to Q24.
W05 and Q14 still require device evidence for the process model, resource ownership, save
compatibility and physical return to the launcher. Q21 invokes no stock lifecycle API and
leaves cubevol under stock ownership.
