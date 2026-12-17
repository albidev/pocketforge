# PF-BOOT B10 R1 — child ELF without UART

**STOP — stock Quit freezes after X. Do not repeat this trial.**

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

## Physical acceptance failed on 2026-12-17

At f0852ae the maintainer verified the fresh B09 live fingerprints, partition
capture and exact local restore. The planned FAT32 change covered 41 sectors
in six ranges, replacing only the B09 core and adding the helper plus metadata.

The SanDisk B10 R1 photo shows ELF PASS, stock PID 578, child PID 605,
expected and observed exit 61, ERRNO dash. The PID calculation agrees with
the photographed result. The maintainer reported that after X, SELECT +
START opened the stock menu and selecting Quit left it frozen on Quit. The
console was subsequently powered off or restarted. Clean return, the stock
game round trip and relaunch remain unverified.

ELF PASS requires a successful wait on that child and clears pending before
rendering. The synthetic lifecycle test checks the menu key combination,
unload, deinit and reload without a second wait. This cannot establish
whether the proprietary menu reached those callbacks. Cause remains open.
The observation establishes execution under stock only. Do not infer a
general boot capability or attribute the freeze to fork without evidence.

## Read-only triage

Keep both backups and the private plan. Do not repeat X, reapply R1 or
force a restore. The updated trial command refuses apply. Previous
checkouts may still allow it. With the console fully off, use only the
experimental SanDisk in the reader. Ignore any request to initialize it.
Confirm the current whole device identifier. From this directory use

    python3 -B check_card.py diskN b10-plan.NAME BACKUP_SHA256 TRIAL_SHA256

Use the original reviewed hashes as independent inputs. This reconstructs
the trial on a private APFS clone and reads the card through input-only dd.
It compares the full FAT32 partition and reports differing sectors inside
and outside the plan. No card mount or device writes. This is a byte
comparison, not a filesystem health check or diagnosis of the stall.

* B10 EXACT permits review of a separately authorized guarded B09 restore.
* B09 EXACT needs no B09 restore.
* CHANGED or any error means stop and preserve the current card. Even
  legitimate stock saves or history may change the partition. Do not
  override the checks or assume corruption.

The recovery command remains available only with explicit approval and
live checks. Keep original SD, Connected Bliksem and NOR untouched.
