# PF-BOOT B10 R1 — child ELF without UART

B09 R1 passed on the experimental SanDisk under the stock frontend. The
absence of a listed `noexec` option leaves actual ELF execution untested.
B10 asks whether the running frontend can start a separate Linux process
and collect its result. Stock retains display, input and process ownership.
Independent boot, display handoff and memory ownership remain open.

## Offline checks

From this directory on Linux run `make test`. A native fixture exercises
real fork, exec and wait, permission denial, wrong files, input, unloading
and unrelated children. Synthetic wait statuses cover failure and late exits.
In the pinned repository toolchain run `make test-qemu`. QEMU runs the MIPS
helper three times with the shell checking each PID and exit status. It also
runs the core tests with simulated wait results. Nested exec from the MIPS
core is outside this check.

From a fresh checkout on the lab Mac with Docker running, Homebrew LLVM
and the existing local `~/Projects/r36s-lab/decoded.img`, run
`bash offline.sh` here. Docker builds the MIPS pair with only the checkout
and build directory mounted. The host checks both hashes and audits the
core against stock libc on a temporary read-only image mount. Compare
**both** hashes with the B10 section of the Native Launcher log for this
commit. Stop on any difference. No card or administrator access is needed.

## Probe contract

* Load into READY. Release X and the menu keys, then press physical X
  (FC Libretro A, ID 8) once. A held key at load, simultaneous menu
  shortcut, reset or continued presses cannot start another child.
* Require default SIGCHLD with no automatic reaping. Compare the entire
  fixed `/mnt/sdcard/cubegm/cores/pfb10.elf` to the embedded build bytes.
  Use the checked descriptor via Linux procfs with execve, fixed arguments
  and an empty environment. Kernel execute permissions still apply. The
  medium must remain stable and trusted throughout the test.
* The static helper uses only getpid and exit. It returns
  `32 + (pid & 63)`. Parent failure codes 201–203 are outside that range.
  Poll only the returned PID with WNOHANG. ELF PASS requires a different
  PID from the frontend and a matching normal exit before 120 pending polls.
  The six-bit check is a diagnostic, not authentication.
* Record the entire result screen on failure. ERRNO covers open, fork or
  wait errors. EXEC DENIED, BAD ELF and EXEC FAILED describe child-side
  errors. A busy SIGCHLD handler or lost wait status prevents a verdict
  about launch support. Never change stock handlers or mount options.
* WAIT TOO LONG remains a failure even after a matching late exit. Leave
  the page open for reaping. Unload attempts up to 100 further polls
  spaced by 1 ms. There is no background thread or forced termination.
  A child still pending after unload could require frontend cleanup.
  Synchronous file reads and fork can stall. Poll limits give no wall
  clock guarantee. The stock kernel and frontend remain untested here.

## B10 R1 offline result and local rehearsal

At `b18819e` the six CI jobs passed. Native Launcher #163 observed
PID/exit 701/93, 703/95 and 705/33 under QEMU. The maintainer reported
the Mac stock audit passed with 16 versioned imports, 25 exports and both
CI hashes on 2026-12-17. This covers the offline candidate only.

Power off the console before removing the experimental SanDisk. Disconnect
other external media. Keep the B09 backup. On the Mac use the same verified
build directory after fast-forwarding this branch. Check the current whole
disk with `diskutil list external physical`. From this directory run
`python3 -B rehearse.py diskN` with that explicit identifier. Use a normal
user with mtools, APFS clone support and at least 17 GB free. The local
factory reference is `~/Projects/r36s-lab/original.img`. Only dd input
reads run with elevated privileges. No card mount, apply or restore mode.

The rehearsal checks the pinned pair, USB geometry, MBR, boot sector and
live B09 hashes. It takes a fresh FAT32 partition backup, rechecks it,
modifies only a private clone, compares all sectors, saves a local patch
and restores the clone to the full backup hash. Keep the private plan,
backup and report off GitHub. Stop on any mismatch. Share only the plan
basename, hashes, sector counts and outcome. A later write requires a fresh
comparison of the live partition against this backup. Any intervening boot
may invalidate the report.

## Controlled trial — physical acceptance pending

At f0852ae the maintainer reported the fresh B09 live fingerprints, full
partition capture and exact local restore passed on the experimental SanDisk.
The reviewed change covers 41 sectors in six ranges (20,992 bytes), replacing
the B09 core and adding its paired helper plus FAT metadata. The catalog,
synthetic NES and stock files remain protected. Keep both backups and the
private report. No physical B10 result has been reported.

Run from this directory as a regular macOS user with the original checkout
and plan. Supply the two complete hashes independently from the reviewed
rehearsal output, in order. With no mode this checks only local data.

    python3 -B trial.py diskN b10-plan.NAME BACKUP_SHA256 TRIAL_SHA256

The B10 entry point shares the B09 transaction engine with a separate
file scope and confirmation. It checks the reviewed digests, sector count,
range count and pinned artifacts. It reconstructs the trial on an independent
clone, validates the permitted FAT changes and compares the full images.
Never invoke the B09 entry point for this plan.

For an explicitly approved write, append `--apply`. Keep the experimental
SanDisk connected as the sole external physical disk. The privileged helper
opens the raw disk and drops privileges before running repository code. The
tool checks the device, MBR, full live partition hash and selected sectors
before prompting. Check the disk, plan and file list. Only typing the exact
action, B10 label and disk identifier authorizes a write. Keep the card
connected until the journal, sector readback, file verification and automatic
eject complete. A power loss or partial write can corrupt FAT32.

For a separately authorized rollback, use the same command with `--restore`
instead. This restores B09 and removes only the new helper with the associated
metadata changes. It permits interrupted transactions only when all affected
sectors match known old or trial bytes and everything else still matches the
backup. Stock boot or saves may invalidate this condition. On refusal or
write failure, stop, keep the backup and journal and do not boot or force
a restore. Never target original SD, Connected Bliksem or NOR.

After successful apply and eject, open PocketForge from FC. Require READY
with no automatic launch. Release the keys, press physical X once, photograph
the result with both PIDs and exit values. Check that X cannot retrigger.
Use SELECT + START and Quit, test a stock game round trip and reopen to
READY. Stop on any error or hang. This tests a stock-launched child only.
