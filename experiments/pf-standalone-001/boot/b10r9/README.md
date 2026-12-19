# B10 R9 offline callback delivery

**Synthetic only.** No installer, card access, network listener, USB
discovery or stock service. Keep R6 installed and R1/R3 blocked.

## What this checks

The R5 test frontend drives two frames of the original R5-instrumented
core. Its best-effort callback producer feeds the R8 collector over a
private Unix datagram pair. The R7 session loop and R5 simulated USB
adapter run in a separate worker. The R5 receiver function
`bridge.capture` runs unchanged on the Linux host and supplies the PF5
banner over a local stream. The worker converts the actual four input
bytes to the USB RECV response. It emits each frame as the simulated
gateway accepts SEND, before the worker gets the acknowledgement.

Three observations must remain independent.

1. The collector validates the local callback sequence in memory.
2. The worker can report success or failure, or leave no report.
3. The receiver can validate a complete ordered stream ending in EOF,
   or reject incomplete data. It cannot certify USB cleanup or the
   return of the stock menu.

The host passes the stream to the receiver in fragments of at most two
bytes. Test-only linker wrappers use the R7 datagram pair, filter the
menu shortcut when requested, and pause the frontend **between** frames.
Normally the worker has sent six markers before the second frame. In
the SEND stall cases it has accepted only the first marker. The frontend
then completes and exits before the worker can resume. No instrumentation
or waits were added to the core. The synthetic frame barrier is outside
the callback path and does not measure real-time performance.

## Evidence required

| Case | Local markers | Worker report | Receiver |
| --- | ---: | --- | --- |
| Both exit orders with menu key | 11 | Complete | Accept 99 bytes |
| Both exit orders without menu key | 10 | Complete | Accept 90 bytes |
| First SEND resumes after frontend exit | 11 | Complete | Accept 99 bytes once |
| First SEND never resumes | 11 | Unknown | Reject 9 bytes |
| CLOSE stalls or final report is lost | 11 | Unknown | Accept 99 bytes |
| Last frame cut after five bytes | 11 | Complete | Reject 95 bytes |
| Incorrect PF5 banner | 11 | Failed | Reject empty stream |
| Fresh normal session | 11 | Complete | Accept 99 bytes |

The incorrect banner exposed a failure in the R8 test collector. A send
after worker disconnect could lose the pending failure report on the
same socket. A dedicated report pair now carries the result independently.
The regression closes the worker queue before frame two. No callback
is retransmitted. A missing report still leaves worker cleanup unknown.

Run `make test` on Linux. Run `make test-qemu` inside the pinned toolchain.
Both targets also run through the R8 make targets. The 11 cases include
a final clean repeat. MIPS QEMU uses the same C processes with a fixed
banner on stdin. The shell checks every byte against the case table and
compares with the host capture when available, as in Native Launcher CI.
The Python parser runs on the host only. All synthetic streams stay in
the ignored build directory.

## Before any hardware trial

The lab starts the collector and worker outside the core. No verified
H.OS mechanism starts and stops them yet. The local snapshot is volatile,
the real USB interface may have another owner and a stuck kernel call
may survive a deadline. Resource headroom, stock loader compatibility
and a recovery path remain unverified. R9 cannot diagnose the physical
Quit freeze or establish a safe SD deployment. Next assess those limits
offline before selecting a launch mechanism or preparing any media.
