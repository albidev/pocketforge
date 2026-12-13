# Gaming Runtime acceptance — Q30

Scope: the Q30 Gaming Runtime foundation ([contract](contracts/GAMING_RUNTIME.md)).
Use this list for each Q30 change and before any physical Q14 session. Every
item names how it is verified. **Host** and **QEMU** items run in CI. **Physical**
items require an approved HC1600/R36S session on a replacement SD with logs. They
are open, and passing host or QEMU checks must not be reported as physical
acceptance.

## Host (automated)

- [x] Registry bounds, N and N+1: 32 records, 32-byte ID, 8 extensions, 15-byte extension,
      priority 255, resource mask (`gaming_runtime_test`)
- [x] PFEM import is all-or-nothing on duplicate or full registry
- [x] Discovery: static ABI/stock/resource checks skip probes; every probe result maps to one
      state; probes cannot reenter
- [x] Stock emulators stay `UNVERIFIED_STOCK` without an independent load test
- [x] Selection is independent of insertion order; explicit IDs never fall back; unavailable
      candidates are reported as blockers
- [x] Save path encoding: case, `%`, leading and trailing dots, non-ASCII bytes, component
      255/256, whole path, buffer N/N-1, root 1023/1024
- [x] `PF_SAVE_DIR` string exactly at the 1023-byte Q21 bound and one byte past it
- [x] Save root is never created; a symlinked root resolves to its target; symlinks at every
      level below it are refused; read-only parents report `READ_ONLY` (`gaming_host_test`)
- [x] Save backend rejects component 256 as `LIMIT`, never truncates; accepts the longest
      `pf_save_path` suffix; invalid grammar and path limits agree in prepare and assess
- [x] `pf_game_prepare` checks Q21 argv/cwd/`PF_SAVE_DIR` string and vector bounds before ROM
      probing or save callbacks; 1023 bytes fit and 1024 returns `PLAN` without creation

- [x] Existing save keeps inode, size, mtime and bytes across repeated prepare
- [x] Assessment never creates; symlink targets are not counted; entry bound 4096/4097 and depth
      bound 8 set `truncated`
- [x] Session validation order, Q07 ID mismatch, emulator/plan/ROM/save failures start nothing
- [x] Lifecycle outcomes: exit 0, nonzero exit, crash, start failure, prepare failure, lease
      failure, cleanup and release failure, timeout, cancel while ready and running, repeated
      launch, reentry from adapter and host callbacks
- [x] Real child process (Q21 adapter + synthetic emulator): save written under `PF_SAVE_DIR`,
      kept and extended on relaunch; failure, crash, missing executable after discovery, cancel
      and timeout leave it intact
- [x] Truncating emulator is flagged `save_shrunk`, never repaired
- [x] Portable units import no file or process call; frames ≤ 4096 bytes at `-O0/-O2/-Os`
- [x] ASan/UBSan (`test-gaming-runtime-san`)
- [x] Q24 regression: `test-play` passes 1,090 host checks including process cases; the QEMU
      `--portable` subset passes 646 checks with no host process cases
- [x] Desktop trace pins pre-launch discovery rejection (`ARGUMENT/NONE`) for a 0644 and missing
      executable, keeps actual failed-game outcomes as `FAILED`, preserves gaming history and
      existing Details frame hashes (on the Q31a branch Details Play is disabled first, so A
      launches nothing; see GAMING_RUNTIME.md Q31)
- [x] Desktop slice: SDL dummy Gaming → Platforms → Games → Details → Play → emulator →
      Details with `--save-root`, twice, plus a refused save root

- [x] PFEM/PFER exact coverage, copied metadata, shared C/Python parser vectors
- [x] PFER stock records remain `UNVERIFIED_STOCK` until load verification
- [x] PFER desktop option fails closed when unreadable or invalid

## QEMU (automated, `qemu-mipsel -cpu 74Kf`)

- [x] Portable registry, save path and session suite (`test-gaming-runtime-mipsel`)
- [x] POSIX save backend (`gaming-host-test --save-only`)
- [x] mipsel frame-size gate
- [ ] Process lifecycle: not run. qemu-user does not translate a nested `execve` of a target
      binary without binfmt; this is the same limit as Q21.

## Physical (open: Q14, requires approval, replacement SD only)

- [ ] Inventory of stock save and state locations, read-only, with `pf_save_assess` output and
      file listing logs
- [ ] Independent-process load test of one stock emulator or core; until then every stock record
      stays `UNVERIFIED_STOCK`
- [ ] Device `pf_game_host`: framebuffer and input released to the emulator and restored
      afterwards (standalone runtime integration)
- [ ] Launch and return on representative systems (NES, SNES, GB/GBC, GBA, Mega Drive, arcade)
      with timing logs
- [ ] Existing stock save loads in the launched emulator, survives play, and is byte-identical
      when untouched
- [ ] Crash and forced-exit return to the launcher on device, with leases restored
- [ ] Gaming regression baseline (G09): boot, launch, frame pacing, audio, input latency, memory
      and exit against stock
- [ ] Rollback exercised after the session; original SD and internal NOR untouched (no writes
      performed)
