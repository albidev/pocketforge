# In-process app frames (v0)

The SDK owns the event loop. An app supplies a `pf_app` with four synchronous callbacks.
The backend binds the table, opaque state and writable `pf_surface` in a `pf_app_runner`.
All three stay valid for the session. A stateless app may use a null state pointer if every
callback accepts it. The caller supplies a valid runner, all four functions and a valid surface
with accessible storage for every visible pixel. The app owns the contents of its state.
The backend owns the surface and its pixels. The SDK allocates nothing.

Initialize the phase to `PF_APP_NEW`. Serialize calls to `pf_app_frame` and leave the binding
and phase intact during the session. Pass a null action to start. For subsequent calls, pass a
pointer to one `pf_action` in the range from zero through `PF_ACTION_COUNT - 1`. The SDK borrows
that pointer for the call. A new session starts with a fresh runner.

| Phase at entry | Null action | Known action | Unknown action |
|---|---|---|---|
| NEW | Call init | INVALID | INVALID |
| RUNNING | INVALID | Call handle with the action | INVALID |
| DISPATCHING | BUSY | BUSY | BUSY |
| STOPPED | EXITED | EXITED | EXITED |

After init or handle, call `exit_requested` exactly once. A nonzero result sets STOPPED and
returns `PF_APP_FRAME_EXITED` immediately. Zero calls draw once with the bound surface, sets RUNNING
and returns `PF_APP_FRAME_DRAWN`. The first draw therefore occurs after init and before any action.
Only DRAWN supplies a frame for presentation. Each accepted action, including an app-level
no-op, follows the same sequence. There is no implicit timer or idle tick.

DISPATCHING covers all four callbacks. A nested call on the same runner returns `PF_APP_FRAME_BUSY`.
BUSY, `PF_APP_FRAME_INVALID` and calls after STOPPED invoke zero callbacks and preserve session state.

## Running a session

Call `pf_app_run` with a NEW runner, a backend with both functions bound, and its context.
Keep these bindings valid until return. The SDK starts the app with `pf_app_frame`, calls
`present(context, surface)` once per DRAWN frame, then asks `next_action(context, action)`
for input. A backend returning `PF_APP_INPUT_ACTION` must write one action to that pointer
before returning. `PF_APP_FRAME_EXITED` ends the loop before presentation or polling.
Both backend callbacks run in DISPATCHING. The backend may repaint a cached image
during an expose or resize without advancing the app.

| Condition | Run result (PF_APP_RUN_ prefix) |
|---|---|
| App exits during init or after an action | EXITED |
| Input exhausted or backend quits (INPUT_END) | INPUT_END |
| INPUT_ERROR or an unrecognized input status | INPUT_ERROR |
| Nonzero present result | PRESENT_ERROR |
| INPUT_ACTION supplies an unknown action | INVALID |

All five outcomes leave the runner STOPPED. On entry, a STOPPED runner returns `PF_APP_RUN_EXITED`,
a DISPATCHING runner returns `PF_APP_RUN_BUSY`, and a RUNNING runner returns `PF_APP_RUN_INVALID`.
These early returns preserve the bindings and phase and invoke zero callbacks.
Bind a fresh NEW session to restart. The SDK loop has no input limit.
The script bound below belongs to the sample.

## Scripted sample

The headless executable takes exactly one literal argument of 1 through 32 bytes. Tokens are
case-sensitive ASCII, with no separators. The runner validates the whole argument before init,
including tokens after B. An unknown token, wrong argument count, empty string or overrun writes
a diagnostic to stderr, emits zero frames and exits 2.

| Token | Logical action | Scoreboard effect |
|---|---|---|
| U / D | UP / DOWN | Select previous / next player, clamped |
| L / R | LEFT / RIGHT | Page to first / last player |
| A | ACCEPT | Add one to the selected score, saturating at UINT32_MAX |
| B | BACK | Request exit |
| Y | SEARCH | Keep the current selection and scores |
| < / > | PAGE_PREV / PAGE_NEXT | Select first / last player |

Init selects player one and zeros all three scores. On each drawn frame, write the
`pf_surface_hash` as eight lowercase hexadecimal digits and a newline to stdout, starting with
the initial frame. End after the script or the first exit request. B contributes zero frames.
Normal completion exits 0. A detected processing or stdio error exits 1.
If the final `fflush(stdout)` returns an error, the runner exits 1 with empty stderr.
On POSIX with SIGPIPE unblocked and its default disposition, writing to a pipe with
no readers terminates the runner by SIGPIPE with empty stderr.

## Evidence and open decisions

The host tests exercise all 12 table cells and re-entry from each callback. The SDL and headless
backends link the same app source. The pinned QEMU gate compares the same fixture byte for byte.
At `acbb4da` the [pinned CI job][q27-mips] verified all 13 toolchain lock entries and ran the
static mipsel `headless` and `sample-test` under `qemu-mipsel`. The SDK-owned loop matched
the shared 16-frame fixture and passed 12/12 phase/events, nine actions and six exit scenarios.
Host tests use SDL dummy video. This v0 interface leaves process launch, capability grants,
resource leases, suspend/resume, hardware input and framebuffer ownership to later integration.
Physical execution and restoration require separate evidence. See [RUNTIME.md](RUNTIME.md).

[q27-mips]: https://github.com/albidev/pocketforge/actions/runs/48065347856/job/147473845595
