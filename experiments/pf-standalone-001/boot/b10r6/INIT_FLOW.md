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
| 40 | respawn | `/usr/bin/cubevol` with stdout directed to `/dev/console` and stderr duplicated to stdout. |

The focused check matched the entire trimmed process field, including
the order of redirections. It found no explicit wrapper, additional
argument or background operator. This accounts for the earlier mismatch
against a bare path. The destination alone does not identify a physical
UART or provide a log to the OTG relay. With the [BusyBox 1.33.0 reference
parser](https://github.com/mirror/busybox/blob/1_33_0/init/init.c#L442-L475)
shell metacharacters select a shell command prefixed with exec. This
does not establish the live PID tree. Line 40 belongs to a different
phase from the preceding shutdown rows.

The [BusyBox init implementation](https://github.com/mirror/busybox/blob/1_33_0/init/init.c#L593-L614)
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

## Seven factory services

The maintainer ran [services.py](services.py) at e37eb65 on the private
decoded image and followed up with fixed checks for line 40, the final
S10 lines, the two module lists and the S41 command form. Both reads
passed the three startup fingerprints and detached the image. No vendor
script ran. R6 did not hash these seven files on the live console.

All seven names take the direct command branch. The table follows
ordinary C-locale startup order. Shutdown would visit them bottom to top.
SHA-256 prefixes identify the observed files. The first three matched
public Buildroot 2021.05 by full digest. Findings for the other four
come from static line indicators and the focused checks.

| Entry | SHA-256 prefix | Startup evidence | With a stop argument |
| --- | --- | --- | --- |
| [S01syslogd](https://github.com/buildroot/buildroot/blob/69f79f2a2ee1417e19c1ead2c9226e11753c06cb/package/busybox/S01syslogd) | ad6ad88add71 | Starts the system logger | Requests termination by PID file |
| [S02klogd](https://github.com/buildroot/buildroot/blob/69f79f2a2ee1417e19c1ead2c9226e11753c06cb/package/busybox/S02klogd) | e2f967bf7859 | Starts the kernel logger | Requests termination by PID file |
| [S02sysctl](https://github.com/buildroot/buildroot/blob/69f79f2a2ee1417e19c1ead2c9226e11753c06cb/package/busybox/S02sysctl#L84-L94) | a989161398e7 | Applies sysctl configuration | Explicit no-op. No restoration of previous settings |
| S10mdev | ea2eb843f8b0 | Device filesystem setup, hotplug registration, scan | No visible argument dispatch. Setup may run again |
| S21dsc | f59c898eceb3 | Start branch with one insmod line referencing dsc.ko | Empty default line, no explicit unload observed |
| S23kmod | 1d8d5f42a419 | Start branch with six insmod lines | Empty default line, no explicit unload observed |
| S41hcdaemon | 6ff64c2292fe | Single active line launching hcdaemon in the background | Same launch attempt if interpreted. No stop handler |

S21 and S23 contain argument and case indicators. Their exit lines were
not classified as plain success. A zero exit or successful module load
cannot be inferred. Distinct S23 references in order were `hcmusb.ko`,
`dw_mmc-pltfm-hc.ko`, `persistent-memory-fs.ko`, `checkadc.ko`,
`keyadc.ko` and `new_bl_h18l232b.ko`. Repeated filename occurrences
do not count as separate loads. The [earlier module inventory](../../../../docs/HC1600_FIRMWARE_FINDINGS.md)
also lists hcmusb in modules.builtin. Neither observation establishes
which copy, if any, initializes the controller or when the XIAO is ready.

### Behavior when invoked with stop

- S41 has no shebang and one active line. The sole command matched
  hcdaemon plus a background operator without arguments. The script
  ignores stop. [BusyBox ash](https://github.com/mirror/busybox/blob/1_33_0/shell/ash.c#L8128-L8155)
  can interpret an executable text file after ENOEXEC. Permissions,
  mount options and the actual shell matter. A second launch attempt is possible.
  The number of running instances remains unknown. The daemon might
  reject duplicates or already have exited.
- S10 contains 17 active lines and no dollar sign. It differs from
  [Buildroot S10mdev](https://github.com/buildroot/buildroot/blob/69f79f2a2ee1417e19c1ead2c9226e11753c06cb/package/busybox/S10mdev). Lines 3–15 mention tmpfs,
  devtmpfs, mknod and devpts with conditional branches. Line 19 matches
  a hotplug helper assignment to /sbin/mdev. Line 23 mentions a sysfs
  mount. The final line, 25, matches an mdev scan. The focused check
  covered the tail omitted by the original 16-line summary. No
  start/stop dispatch was visible. Conditions and mount state can
  still change the outcome between invocations.

### What S10 can establish

The [Buildroot reference](https://github.com/buildroot/buildroot/blob/69f79f2a2ee1417e19c1ead2c9226e11753c06cb/package/busybox/busybox.mk)
selects BusyBox 1.33.0. That provides a comparison point, not a version
measurement on this device. In [mdev](https://github.com/mirror/busybox/blob/1_33_0/util-linux/mdev.c#L90-L137)
an initial sysfs scan is distinct from registering a helper for subsequent
hotplug events. Neither proves which driver owns the XIAO interface. A
generic rule can match without mentioning a given USB ID. Substring
counts in mdev.conf do not establish which rules would apply. The image
had zero matching lines for 303a, 1001 and ttyACM, one for ttyUSB, nine
for usb and ten for modalias. These case-insensitive counts can overlap
and exclude blank lines and whole-line comments.

[The R5 discovery code](../../../pf-connected-001-r2/usb_discovery.c#L463-L545)
requires a complete inventory and a single 303a:1001 candidate under
`/sys/bus/usb/devices`. It validates the interface and the corresponding
`/dev/bus/usb` device and checks descriptors. A ttyACM node is not a
prerequisite. The [relay](../b10r5/relay.c#L168-L175) still has to claim
the interface, complete the protocol and release it. Static boot files
cannot confirm any of those events.

### Preserve the supervisor and input path

[REA-046 and REA-047](../../../../docs/HC1600_HARDWARE_LAB.md#rea-046--native-cubevol-input-producer-static-analysis)
identify panel input, USB joystick event handling and an eight-byte
shared memory input path in cubevol. The joystick reader does not establish
a claim on the XIAO serial interface. Restarting or replacing cubevol
could disrupt input and alter the stock environment under observation. Keep the
core independent of the relay. There is still no evidence that a boot
script follows a single game's launch and Quit, or that it caused the
intermittent R1/R3 hang. No SD change or new physical run is required.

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
The updated reporter retains the end of long S10 summaries, checks
the exact redirection and background forms and lists known module
basenames. Six synthetic service tests passed locally. The maintainer's
two reads predate these reporting refinements.

## Offline S41 target review

The maintainer ran [hcdaemon.py](hcdaemon.py) at 8ca2782 on the Mac
against the read-only decoded image on 2026-12-19. The startup hashes
passed 3/3, the S41 digest matched and the image was detached. The
target was read as data only. No script, loader or daemon ran from it.

| Question | Factory observation |
| --- | --- |
| What does S41 select? | A bare hcdaemon command resolved through PATH, with a background operator. |
| Which file was present? | Only `rootfs/usr/bin/hcdaemon` among the five candidates. The other three bin/sbin paths and `cubegm/hcdaemon` were missing. |
| How can we identify it? | 6,532 bytes. SHA-256 `742d4b7b33c761808d331962f11e69a12eb2e57002047076a241e7d022070e41`. |
| What kind of file? | ELF32 little-endian MIPS executable. Dynamic section and dynamic symbols present. No full symbol table reported. The only DT_NEEDED entry was libc.so.6. |
| Which peer names appeared? | No literal cubevol, rkgame, cubegm or driver.so in the candidate. No literal hcdaemon in the factory rootfs copies of cubevol or driver.so. |

The observed location makes the file a plausible target.
The live PATH, file identity, permissions and successful launch remain
unverified. The R6 photo covered three init files only. The copy of
rkgame under rootfs/usr/bin was missing. The two cubegm files for
rkgame and driver.so were skipped as non-ELF. Do not treat skipped
files as negative matches or as equivalent to rootfs binaries.

### What the candidate suggests

The maintainer's follow-up with the verified reporter from 1a8d160
matched the same full digest. The expanded vocabulary recognized 17
distinct names among 19 named undefined entries in the dynamic symbol
table. Two entries remain unclassified.

| Evidence | Interpretation and limits |
| --- | --- |
| NUL-delimited `/dev/mem` plus open64, mmap64 and munmap | Consistent with a low-level hardware task. The report cannot pair an open with a mapping or establish permissions, reads or writes to that device. Never launch it as a test. |
| access, close, fclose, fgets, fopen64, memset, perror, read, sleep, strcmp, usleep and write | File access, comparison and delays are possible. No observed loop, file target or timing. |
| `__gmon_start__` and `__libc_start_main` | Runtime-related names. No evidence of daemon policy. |
| Raw `/proc/` substring, no selected proc suffix | The path is unidentified. No evidence for a specific PID check or CPU monitor. |
| Only OTHER_PREFIX in the lock check | The bytes immediately before the matches include an alphanumeric prefix. No standalone lock token. The check did not identify a clock, block or unlock fragment. |

There were no selected flock, lockf, fcntl, bind, semget or pidfile
indicators. Absence of these names does not rule out a file check,
an unlisted import, direct system calls or another guard. No selected
process launch, USB, watchdog or named joystick IPC indicators were
reported. Generic names and byte fragments can occur in unrelated
data. String absence cannot exclude indirect communication.

**Decision.** Preserve S41 and its candidate. The script can attempt
another launch on orderly shutdown if interpreted. The binary's response
to a second launch is unknown. A background command does not establish a
long-lived process, an active second instance or a per-game lifecycle.
The observed material gives no basis to assign the R1/R3 Quit hang to
this component or to use it for the OTG relay.

### Reproduce the S41 binary review

Run `python3 -B hcdaemon.py` in this directory on the lab Mac with no
arguments. It reuses the read-only decoded image mount and registry and
startup checks, then requires the exact S41 hash and single background
command form. Candidate lookup covers the four standard bin and sbin
directories in the factory rootfs plus cubegm. An absolute path match
is relative to this tree. Bare commands still depend on the live PATH.

The report includes byte counts, SHA-256, selected ELF32 little-endian
MIPS symbol and library names, and fixed substring indicators. It checks
known peer files for the daemon name only in ELF candidates. No arbitrary
strings, debug data or target code are exported or executed. Each file
is limited to 16 MiB. Section parsing is bounded and can be unavailable.
Imports and strings show possible capabilities, never observed calls,
exclusive access, or a working single-instance guard.
