# PF-LAUNCHER-001 R1 — read-only Gaming browse

Derived from hardware-tested R0 package, preserving its native input adapter,
Libretro ABI and upstream SDK revision e93c23b3604520a60b532ffd5f6c9e108b0661ee.
No SDK renderer edits (the historical DESKTOP badge remains). The host compiler
and scanner are extracted with the exact upstream SDK. Local ROM inventory is
compiled privately with the upstream PFC1 compiler; PocketForge's synthetic
NES content is excluded. No game names or ROM files bundled. Counts reflect
supported file extensions found by the upstream scanner, not H.OS index counts.

The core opens a separate pocketforge.pfc in read-only mode via the SDK catalog
reader, using the content path's SD root if it matches /FC/PocketForge.nes, or
/mnt/sdcard otherwise. Catalogs of more than 16384 entries are refused; search
uses static scratch. A missing or invalid catalog leaves the original unavailable
Gaming screen. Reset keeps the catalog, unload closes it. No emulator map,
registry, favorites/persistence or process adapter. Play remains disabled.

Host commands: prepare.py extracts upstream SDK and Python modules; make test
builds synthetic fixture and runs original and new frame parity tests; make
test-qemu runs MIPS tests (fixture generated on host first). Build audit and
verified candidate SHA are required. catalog_build.py --sd /Volumes/PFGAMING
creates private catalog under build. deploy.py dry-run checks R0 hash and
unchanged stock registry/catalog/ROM, confirms libc imports and ISA; --apply
adds only catalog sidecar and replaces core after backup. --rollback restores
verified R0 and removes only matching sidecar. Stop on any failure; partial
transaction is not safe to boot. Never write original card or NOR. Boot
stability remains unproven. No release or source PR implied.

Author environment: source changes and helper syntax checked, R0 control and
IPC tests rerun. Actual SDK integrated build, catalog fixture tests, QEMU and
hardware must be run on maintainer's Mac. No proprietary assets included.
