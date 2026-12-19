# B10 R12 — process ancestry and USB interface snapshot

**Offline candidate only.** Keep R6 installed. Do not retry R1/R3.
This directory contains no installer, relay, startup edit or card tool.
R1 showed a frontend PID and its child. R6 read files below PID 1's
root. Neither sample recorded the frontend's parent. R11 found no
independent per-game trigger in the factory inventory.

## One screen, one sample

The content-mode core samples once in retro_load_game, after checking
the video callback and content argument. It ignores the content path.
Frames, reset and teardown never repeat the sample. The stock menu
retains input. The core does not spawn a process, handle signals,
create a thread, contact a gateway or open a USB character device.
There is no logger or persistent storage. The UI shows only numeric
IDs, fixed labels and status fields.

- **PROCESS CHAIN** reads the frontend and up to three successive
  parents. PID and PPID are decimal. The observer reads only numeric
  proc directories on procfs. It extracts fields 1, 2, 4 and 22 of
  [proc_pid_stat](https://man7.org/linux/man-pages/man5/proc_pid_stat.5.html).
  Names outside the small allowlist display as OTHER. Start times stay
  off screen. A second pass checks each PID, PPID, displayed label and
  start tick in reverse order. A cycle or failed recheck clears the
  chain. TO PID 1, PARTIAL, LIMIT, UNSTABLE and UNKNOWN distinguish how
  the walk ended. A parent at sampling time may be an adopter. A comm
  label cannot authenticate a binary or establish who initiated boot.
- **USB 303A:1001** counts matching numeric device entries in sysfs.
  ONE MATCH refers to the VID/PID pair, which other boards can share.
  Only one match permits reading interface attributes. IF and CLS are
  hexadecimal interface number and class. Rows are ordered by number.
  CDC ACM, USBFS and OTHER classify the driver link. NO LINK means the
  link was absent when read. UNKNOWN denotes missing evidence. No
  result proves exclusive access or justifies a claim, detach or reset.
- Up to four interfaces fit the display. The scan limits bus and device
  directories to 64 and 128 read attempts respectively. Failed reads,
  excess entries, inconsistent interface counts or a changed device
  number suppress the interface list. Multiple matching devices also
  suppress it. No arbitrary selection or dynamic path argument.
  Process and USB failures are independent. The snapshot is sequential,
  not atomic. Read sizes and iterations are bounded. A stalled kernel
  operation has no independent wall-clock watchdog here.

## Offline verification

1. On Linux run `make test`. The real shared object is linked and loaded
   without content. The separate test executable uses relative synthetic
   trees. The preview in build/preview.rgb565 contains invented data.
2. Run `make test-qemu` inside the repository's pinned MIPS toolchain.
   Native Launcher invokes both targets through R9. The shared R5 ABI
   checker verifies 25 exports, provider versions and dependencies.
   A separate allowlist restricts R12 imports. The production library
   is loaded with eager symbol resolution and receives no content.
3. On the owner Mac with local Docker Desktop run `python3 -B verify.py`
   without arguments. The R10 helper builds the public toolchain first.
   It attaches the local decoded image read-only, checks the registry
   and copies just the verified loader and libc to a private temporary
   directory. The image is detached before running synthetic fixtures
   with the stock libraries in an isolated container. No card, USB
   board, sudo or service launch required. Share the ABI summary, digest
   and test results only.

Host checks cover the missing parent, PID reuse comparison, cycles,
names with embedded parentheses, partial ancestry, duplicate devices,
missing driver link, unreadable metadata, directory limits, numeric
sorting, 32 load cycles, both pixel formats and both teardown orders.
The synthetic process tree and USB descriptors are examples only.

A successful stock-loader run still leaves live ancestry, firmware
behavior, unambiguous USB ownership and physical Quit behavior open.
Any physical trial requires a separately reviewed plan, explicit
selection and approval of the replacement card, dry run and rollback.
