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

The maintainer rechecked the local decoded image read-only. Registry and
factory fingerprints passed (3/3). The image was detached. The per-line
report split inittab into four fields, compared the trimmed process field
to three fixed paths and returned only action names, exact matches and
selected tokens. Its simple comment filter was not a shell parser.

| Lines | Action | Evidence from the factory copy |
| --- | --- | --- |
| 17–21 | sysinit | mount, mount, mkdir, mount, swapon tokens in that order. Targets and flags were suppressed. |
| 22–25 | sysinit | Four rows without a recognized token. Their commands are unknown. |
| 26 | sysinit | hostname token |
| 28 | sysinit | Exact process field `/etc/init.d/rcS` |
| 37 | shutdown | Exact process field `/etc/init.d/rcK` |
| 38–39 | shutdown | swapoff then umount tokens |
| 40 | respawn | cubevol token. The process field did **not** match the bare path `/usr/bin/cubevol`. |

Line 40 might include options, redirection, a different path or a wrapper.
The check does not distinguish these cases. There is no basis for claiming
that init directly supervises the cubevol binary itself. The row number
does not put respawn after shutdown in time. Actions run in different phases.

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

The same read reported seven matching entries. All seven lack a `.sh`
suffix, so each regular file takes the direct command branch at line 23.
The table groups the two S02 entries because the scan hid suffixes.

| Prefix | Count | Literal tags | Implication |
| --- | ---: | --- | --- |
| S01 | 1 | START, STOP | First prefix at startup, last at shutdown |
| S02 | 2 | START, STOP on each | Order within the pair depends on the full names |
| S10 | 1 | MDEV | A reference alone cannot establish USB readiness |
| S21 | 1 | START | Stop handling unknown |
| S23 | 1 | START | Stop handling unknown |
| S41 | 1 | None | Both behaviors unknown |

For these names, the expected prefix order at startup is
`S01 → S02 × 2 → S10 → S21 → S23 → S41`. On orderly shutdown the
expected order is `S41 → S23 → S21 → S10 → S02 × 2 → S01`, before
the entries mentioning swapoff and umount. This assumes ordinary filename
handling and the same directory contents at each phase. File modes,
successful starts and behavior with a stop argument were not observed.
All seven can receive stop even though only three contain the literal.
The earlier static inventory found no rc.local.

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

For a further offline review, classify the line 40 command form and
the argument handling of the seven existing services, especially whether
any work is unconditional on stop. Check how the S10 entry relates to
device discovery without treating discovery as exclusive ownership.
Keep the core independent of the relay.
Actual startup execution, USB ownership and the R1/R3 freeze remain open.
No boot changes, physical replay or card operations follow from this review.

### Reproduce the service inventory

On the lab Mac run `python3 -B services.py` here with no arguments.
The command uses the R5 read-only image mount, verifies the registry and
three startup hashes, and requires the seven known prefixes. Output includes
short service filenames, SHA-256, public Buildroot 2021.05 script matches,
line numbers with fixed tags, and aggregate mdev.conf token counts.
The respawn summary suppresses unknown arguments. No commands are run
from the image. Keep the report private until reviewed.

Only the reference comparison tests complete file equality. Shell tokens
can occur in strings, comments and branches that never run. S10 lines
label simple whole-line scans and hotplug assignments separately. Other
lines and unrecognized shell constructs require further interpretation.
The host tests use synthetic files only.
