# B10 R6 offline review of init and Quit

Reviewed on 2026-12-19. Leave the experimental SanDisk on R6. No change
to init, services, firmware, the observer or the relay.

**Decision.** The factory scripts describe system startup and shutdown.
They do not supply a launch and release pair for each game. A direct R5
launch from boot could delay the stock menu or miss the session entirely.
There is no evidence that the stock Quit action runs rcK.

## Which files match

The [R5 inventory](../b10r5/startup.py) supplied the three SHA-256 values
in [factory.h](factory.h). The [R6 screen](README.md#physical-observation-on-2026-12-19)
matched all three under the root of PID 1 at content load. Those files were
on FAT while the root directory was on RAMFS. Mount IDs were unavailable.
The snapshot identifies neither the volume nor the files available when
init started. It cannot show that a script ran.

A separate comparison hashed the unmodified public files at the
[Buildroot 2021.05 revision](https://github.com/buildroot/buildroot/commit/69f79f2a2ee1417e19c1ead2c9226e11753c06cb).
The comparison covers individual files only. The firmware revision remains separate.

| Public file | SHA-256 against the factory reference |
| --- | --- |
| [inittab](https://github.com/buildroot/buildroot/blob/69f79f2a2ee1417e19c1ead2c9226e11753c06cb/package/busybox/inittab) | Different. Public digest starts with `9bc597c9`, factory with `23fe38a9`. |
| [rcS](https://github.com/buildroot/buildroot/blob/69f79f2a2ee1417e19c1ead2c9226e11753c06cb/package/initscripts/init.d/rcS#L7-L26) | Match, 408 bytes, `dc1615df` |
| [rcK](https://github.com/buildroot/buildroot/blob/69f79f2a2ee1417e19c1ead2c9226e11753c06cb/package/initscripts/init.d/rcK#L7-L26) | Match, 423 bytes, `29f26aa1` |

## Factory inittab

[Earlier factory inspection](../../../../docs/HC1600_FIRMWARE_FINDINGS.md)
records an rcS startup and a respawn entry for cubevol. The verified R5
inventory also contains shutdown and rcK tokens. The inventory stores
a set per file. It cannot prove they are on the same line, identify
wrappers or put rcK before an unmount. Treat shutdown to rcK as a
hypothesis until a per-entry check of the factory copy. The different
public inittab cannot fill in missing rows.

The [BusyBox init implementation](https://sources.debian.org/src/busybox/1:1.37.0-6/init/init.c/)
is a reference for the action semantics. With inittab support and normal
startup, init waits for sysinit actions before entering the respawn loop.
A respawn entry can be started again after it exits. Shutdown entries
belong to an orderly system shutdown. Neither the running init build
options nor the actual boot sequence were captured. Preserve cubevol.

## What rcS and rcK would do

| Step | rcS | rcK |
| --- | --- | --- |
| Select, line 7 | Shell expands `/etc/init.d/S??*` | Uses `ls -r` with that same S pattern |
| Filter, line 10 | Skip paths failing the regular-file test | Same test |
| Name ends in `.sh`, lines 13–20 | Set argument 1 to `start` and source in a subshell | Same with `stop` |
| Other names, lines 21–24 | Invoke the path with `start` | Invoke the path with `stop` |

For ordinary service filenames, rcK visits the names in reverse listing
order. It does not search for K-prefixed scripts or remember which starts
succeeded. The two question marks match any two characters. Neither script
parses a numeric priority. Shell expansion and listing order can depend
on locale. The unquoted expansions also assume simple names. The file test
does not establish that a service is executable or handles its argument.
Both dispatchers wait for each invocation to return. A service can itself
start asynchronous work. Neither dispatcher verifies readiness or enforces
a per-service timeout.

R5 found seven S entries with two digits, five mentioning start, three
mentioning stop, three mentioning both and one mentioning mdev. This
leaves two with neither literal. That does not establish that only three
implement stop. The inventory used a narrower pattern than the scripts.
No rc.local file was found. A mention of mdev cannot establish that the
XIAO has enumerated or that its USB interface is free.

## Consequences for the OTG trace

- **Too early.** The [relay](../b10r5/relay.c) claims USB and requires a
  quiet endpoint, development mode, NET readiness and a PF5 handshake
  before binding its local socket. A foreground start in rcS could hold
  up later startup work while waiting for an event that needs the menu.
  Even an asynchronous launch can expire during navigation. Each event
  poll has a 20 s limit, including the first. The [Mac receiver](../b10r5/bridge.py)
  also limits reads to 28 s within a 75 s budget.
- **Too late.** The [core](../b10r5/trace.c) sends INIT_ENTER once without
  waiting or replay. If the socket is absent the first event can be lost.
  A later packet cannot substitute for sequence 1. Respawning a one-shot
  reader would risk repeated USB claims and would not recover that event.
- **Wrong stop boundary.** R5 normally finishes after both unload and
  deinit end markers, in either order. The stock menu can consume the
  key combination. Missing callbacks or a timeout cannot identify which
  component stalled. Menu Quit is not evidence of system shutdown. USB
  cleanup must work even when rcK never runs.

## Offline failure checks

On a Linux host the sandbox denied creation of the named Unix datagram
socket (EPERM). The full local R5 target stopped at the saturation test.
A separate temporary harness used the unmodified R5 pump, a datagram
socket pair in place of socket creation and bind, and the fixture USB
responses from [test_relay.c](../b10r5/test_relay.c). It used real poll
timeouts. No vendor script ran.

| Synthetic input | Forwarded | Outcome |
| --- | ---: | --- |
| No first packet | 0 | Incomplete after 20.020 s |
| Sequence begins at 2 | 0 | Rejected immediately |
| Events 1 through 10, missing DEINIT_END | 10 | Incomplete after 20.021 s |

Every case issued one close and one release against the mock. A fresh
pair then accepted all 11 events in each case. This does not test rebinding
the actual socket name or physical USB ownership. The existing split QEMU
fixture covers idle cleanup and rebind. CI #1067 and Native Launcher #194
passed on the unchanged code at e119062.

## Remaining question

Verify the factory inittab action and target on each relevant line,
including the order of shutdown operations. Keep the report limited to
known service names and line numbers. Keep the core independent of the relay.
Actual startup execution, USB ownership and the R1/R3 freeze remain open.
No boot changes, physical replay or card operations follow from this review.
