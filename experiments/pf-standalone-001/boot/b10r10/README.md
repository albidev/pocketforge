# B10 R10 independent relay lifecycle and memory checks

**Offline only.** An external lab driver launches two separate programs.
The frontend loads the R5 callback core. The relay links the R8 collector
and a synthetic worker with all USB ioctls replaced. There is no physical
discovery, boot script, deployment command or change to the stock system.
Keep R6 installed and R1/R3 blocked.

## Launch and stop contract

1. Start one relay before the frontend. Wait for R10 ARMED, emitted after
   binding a private fixture address. A second bind must return BUSY.
2. Keep just the listener until a peek verifies a two-byte INIT_ENTER
   with sequence 1. No worker for idle, malformed or late first packets.
   Peeking preserves the marker for both validators.
3. The collector forks a single worker outside the frontend. Only the
   collector receives the frontend's datagrams. The worker has no copy
   of the listening descriptor. No replies go to the producer.
4. Either teardown order ends the trace. Verify the retained prefix,
   acknowledgements, mock close and release and child exit. A missing
   report remains unconfirmed. Stop and reap only the relay's private
   worker on timeout. Close the listener. A new process must be able to
   bind after normal completion, idle expiry or a stalled send.

The test windows are accelerated. Idle expires at 3 s. Collection has
a 1.2 s inter-event limit and 4.5 s total. The worker has 1.5 s and 5 s
respectively. The collector allows 1.8 s after collection for a report.
A simulated 5 s sleep in the first send exercises the timeout. Reaping
uses bounded polling. There is no watchdog for a kernel task stuck in
uninterruptible sleep, abrupt supervisor death or loss of power.

## Verification

- Linux `make test` uses inherited datagram pairs. The R5 producer and
  frontend run outside the relay. The fixture checks idle, invalid first
  messages, partial input, normal and reverse order, and a stalled worker.
- `make test-qemu` runs in the pinned toolchain. The dynamically linked
  MIPS processes use the isolated R5 fixture address with no socket
  wrappers. Tests check duplicate exclusion, both exit orders, idle
  expiry, a missed worker report and subsequent rebind. R9 invokes both
  targets in Native Launcher CI. The toolchain sysroot is a control.
- On the lab Mac with local Docker Desktop, run `python3 -B stock.py`
  without arguments. The toolchain is resolved before mounting the
  private decoded image read-only. The R5 checks verify both registries
  and stage only the two fingerprinted libraries. After detach, the
  private test uses no networking, a read-only repository, a read-only
  library mount and temporary build storage. No vendor services run.
  Only the final stock PASS confirms that specific local loader check.

Both MIPS paths use the same explicit libc and loader selection, versioned
imports, hard-float o32 flags, 25 core exports and eager QEMU binding.
The additional relay checks require process and socket imports and reject
live ioctl, exec and network connect imports. The artifact includes a mock
adapter. A future real transport needs its own ABI and ownership checks.

## Resource evidence

The host samples proportional set size (PSS) from smaps_rollup in the
armed state and with a worker during a partial trace. Two ordinary local
runs measured 167–169 KiB and 239–254 KiB respectively, excluding the
frontend. These are point samples on Linux. Sanitizers alter the figures.

For each MIPS ELF, file_bytes is disk size. load_bytes sums PT_LOAD
memory sizes including zero_bytes. pages4k counts distinct 4 KiB pages
spanned by the segments, including partial pages. These are image
measurements. They exclude stacks, allocated heap, shared libraries,
socket buffers and page tables. Fork may share pages. Do not equate
the sum with RSS, use QEMU host RSS as target memory, or infer available
headroom from B09 MemTotal.

## Stock loader result on 2026-12-19

At [719db03](https://github.com/albidev/pocketforge/commit/719db033369aae760a06d1ee552a5796ed5b7106)
the maintainer ran `python3 -B stock.py` on the lab Mac. Both registry
checks and the libc and loader fingerprints passed. The private image
was detached before execution. MIPS QEMU loaded the fixtures with eager
binding and the factory libraries. The core exported 25 entry points.

| Stock-linked fixture | Versioned imports | File bytes | PT_LOAD bytes | Zero bytes | 4 KiB pages |
| --- | ---: | ---: | ---: | ---: | ---: |
| r5.so | 10 | 18172 | 1855792 | 1846484 | 454 |
| frontend | 4 | 6552 | 3328 | 28 | 2 |
| relay | 32 | 23588 | 18624 | 244 | 6 |

SHA-256 of the three locally built test artifacts

```text
65d3c9fd03de2169c9d2caa36785c26f663d6482690c1a63c1cedb7e35b58012  r5.so
be3d63187b62a37b3cd6c90df6423d03b16a69dbc05f79051f675f8e98eba7a2  frontend
3320d3894a4f437ed15958db44da1fcbb09acb400a69a11e8b24ace1551e54f1  relay
```

Compared with [Native Launcher #205](https://github.com/albidev/pocketforge/actions/runs/50506890990),
the core digest matched. Each executable differed in digest and was
32 bytes smaller on disk and in summed PT_LOAD sizes. Page counts and
import counts matched. These are separate builds.

- Duplicate bind returned BUSY and idle expiry started no worker.
- Normal and reverse teardown each retained and acknowledged 11 events
  with one simulated close, one release and a reaped worker.
- A stalled send retained and queued 11 events. The worker was reaped
  with delivery unconfirmed. The subsequent reverse run rebound cleanly.

The final stock offline check passed. The launcher was external, USB
was simulated and no physical card was accessed.

## Decision before hardware

The external test driver is the only proven launch authority in this
experiment. No evidence ties rcS or rcK to a single game's boundaries.
Do not start a relay from the observed core, change cubevol or S41,
or rely on shutdown to recover a missing callback. The listener must
exist before the initial event and must expire without blocking boot.
A supported independent launch route, target memory headroom, real USB
ownership and recovery remain open. No physical Quit diagnosis follows
from this test.
