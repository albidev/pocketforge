# B10 R8 collection during stalled USB calls

Offline Linux experiment. Only synthetic callback datagrams and the R5
mock adapter are linked. The console, stock services, SD and ESP32 are
outside this test. Keep R6 installed. No deployable core or boot changes.

## Question and control

Can the relay retain the end of a launch when USB stops responding?
In the R7 virtual-clock control, all 11 markers are ready at time zero.
The first begin call takes 21 seconds. The 20-second gap expires before
the second read, leaving one marker consumed and none forwarded. This
models a timing failure. It does not explain the R1/R3 Quit freeze.

## Isolation

The test driver starts a collector. The collector starts one private
worker before reading any events. No process creation runs in a core.
Both stages use the R7 state machine and validate the event sequence.

- The collector retains up to 11 two-byte markers in RAM. The first
  failed nonblocking datagram send to the worker stops forwarding for
  the session. Local validation and retention continue. No replay.
- The worker closes its copy of the input socket before processing any
  commands. It alone talks to the simulated USB adapter. It reports
  acknowledged sends, bytes, OPEN/CLOSE and claim/release counts.
- The driver receives the local snapshot before the collector waits
  for a worker report. Retained, queued and acknowledged are separate.
  Success requires a complete trace, all markers queued and acknowledged,
  successful worker cleanup and normal child exit.
- A missing report leaves delivery and USB cleanup unconfirmed even if
  all markers were queued. The collector targets only its private test
  child on timeout and checks waitpid with bounded polling. Reaping the
  child cannot establish remote delivery or release of real hardware.

## Reproduce

Run `make test` on Linux or `make test-qemu` in the pinned MIPS toolchain.
Both also run under the R7 targets. There are 12 cases in each suite.

| Injected condition | Required evidence |
| --- | --- |
| OPEN or first SEND accepted, acknowledgement withheld | The driver waits for the stall before emitting events 2–11. All 11 must be retained before the worker can resume. |
| CLOSE acknowledgement or interface release blocked | The completed local trace remains available before cleanup finishes. |
| Resume each of the four stalls | Exact reverse teardown sequence, one copy of each frame and balanced cleanup. |
| Never resume each stall | Normal order retained, report unconfirmed, synthetic worker reaped. |
| Worker exits after receiving marker 1 | Only one queued, 11 retained, no replacement or retransmission. |
| Invalid final sequence or missing teardown | No complete result. Check the validated prefix and worker cleanup. |
| Fresh session without MENU_KEY | Ten markers with reverse teardown and no carry-over. |

The tests use explicit barriers, not guessed sleeps, to order the stall
and snapshot. The accelerated collector gap is 1 s, the worker gap 1.5 s
and each total budget 4–5 s. Report waits after collection are 350 ms
for missing replies and 2.5 s otherwise. These timings are test choices.
A timeout on a missing report does not distinguish a stuck process from
a dead one. The harness has an outer timeout for failed assertions or IPC.

## Remaining limits

The snapshot goes to a test driver over a private socket. It is volatile.
There is no second physical path for reading it after a power cycle.
The input still has best-effort delivery and no session identity. A kernel
driver stuck in uninterruptible sleep may outlive a kill request. The
tests only block a userspace mock. No actual startup, exclusive interface
ownership, stock ABI, memory headroom or physical Quit result is implied.
[R9](../b10r9/README.md) connects the R5 frontend and receiver. It also
separates the worker report from the event queue so an early disconnect
cannot discard a failure report through a later queue send.
