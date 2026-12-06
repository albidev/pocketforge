# HC1600 firmware discovery — 2026-12-06

Scope: maintainer's stock XB-6-labelled SD, static inspection only. VERIFIED means observed in supplied local command output, not physical runtime validation. INFERRED means plausible interpretation. No proprietary binaries or dumps are included.

## Target and ABI
- VERIFIED: DTB model Hichip hc16xx, compatible Hichip,1600, board hc1600a@dbE3100v20, CPU MIPS 74Kc. Stock module directory 4.4.186-release. Buildroot 2021.05-rc2-65-g51882090d2 reported.
- BusyBox ELF32 MIPS32r2 LE, dynamic interpreter /lib/ld.so.1. Original NES core ELF32 ET_DYN, O32, PIC, MIPS32 (not r2), hard float double precision, 32-bit FP registers. Conservative core flags: -march=mips32 -mabi=32 -EL -mhard-float -mfp32 -fPIC -shared -Os.
- NES core DT_NEEDED libm.so.6; version needs GLIBC_2.0 and GLIBC_2.2. Stock cubegm libc strings reach GLIBC_2.19; verify actual version definitions and imported symbols before linking. Do not assume modern cross-toolchain libc compatibility.
- Existing project QEMU hello-world evidence remains distinct from physical execution.

## USB and input
- VERIFIED: DTB controllers at 0x18844000 and 0x18850000, hichip,hc16xx-musb, dr_mode=host, status=okay. Physical port mapping unknown.
- modules.builtin includes hcmusb, musb_hdrc, usbcore, EHCI/OHCI/XHCI, hid, hid-generic, usbhid, input-core, evdev, joydev, usb-storage. Gadget modules libcomposite, MTP/PTP and vendor iap/ium found; gadget mode not demonstrated.
- Direct Mac USB connection produced no IOUSB tree difference; earlier dock enumeration was unrelated/ambiguous. Host mode can explain this; does not disprove keyboard support.
- mdev.conf references Realtek USB IDs 0bda:f179, c811, b733, f72b, 8731; 007a:8890 and a69c:8d8* also referenced. Corresponding probe scripts and drivers not found in SD search. Wi-Fi/Bluetooth/Ethernet remain unverified; do not recommend hardware purchases based on these references.
- Physical USB keyboard, mouse, power budget, hotplug and input events remain open.

## Memory and boot
- VERIFIED: primary cubegm/dtb.bin and Bubbles.scr are valid but different DTBs. Memory lengths 0x0af91e50 (~175.6 MiB) and 0x02f91e50 (~47.6 MiB); framebuffer, bootmem, sysmem, mmz0/mmz1 addresses shift by exactly 128 MiB. INFERRED 256/128 MiB physical profiles; actual RAM and selected profile unknown.
- SPI NOR declared partitions: boot 0x00000+0x61000, dtb 0x61000+0x9000, eromfs 0x6a000+0x6000, persistentmem 0x70000+0x10000. Total declared span 512 KiB, not measured chip capacity. Never write NOR.
- DTB stdout-path serial0:115200n8, alias /soc/hc_uart@18818600; bootargs root=/dev/ram0 rootfstype=ramfs rw init=/linuxrc console=tty1. Serial getty commented in SD inittab. UART access and pinout unverified.
- SD rootfs contains Buildroot THIS_IS_NOT_YOUR_ROOT_FILESYSTEM marker; do not assume it is live root. inittab runs rcS and respawns cubevol. Bootloader/loader location and actual boot sequence not observed.
- BusyBox shell, vi, lsusb, ip, ifconfig, mdev, dmesg and other utilities present; SSH server, Python, evtest not identified.

## Manifest and containers
- VERIFIED: cubegm/AcXtrnal bytewise XOR 0x5A decodes 18 path/checksum records. All 18 match zlib.crc32(file_bytes) XOR 0xffffffff. This is integrity metadata, not proof of absent authentication.
- Six files match 16-byte header with LE32 payload length at offset 12: rkgame, vmlinux.uImage, avp.uImage, driver.so, advapi32.dll, ApplicationFrame.dll. First 12 bytes unknown; payload entropy near 8 bits/byte. Encryption/compression algorithm unknown; nonce/ChaCha20/AES-CTR are speculative, not findings.
- Alternative kernel/AVP pairing with secondary DTB is inferred from filenames and sizes only. pagefile.sys identified as Linux swap. Container length test is heuristic, not sufficient for identification.
- Loader string search yielded no relevant filename references in accessible binaries. No crypto algorithm identified. FOTA library references CRC32 and upgrade operations; do not invoke.

## Native graphics and lifecycle
- cubevol ELF with debug_info, not stripped. Symbols indicate battery, power, watchdog, brightness, audio, USB joystick, framebuffer and SysV IPC. Preserve it; do not terminate or replace.
- LVGL imports observed; exact version and runtime availability unknown. SDL1.2/SDL2, DirectFB, FreeType, ncurses and HiChip graphics components found on SD, not runtime-tested.
- rootfs/usr/lib/driver.so is plain ELF; cubegm/driver.so is packaged. Equivalence unverified. Exported video/audio/fbdev/hcge/IPC/lifecycle APIs require signature and behavior validation.
- IPC path references /tmp/cubegame_status, /tmp/process_msg, /tmp/cube_process_msg, /tmp/joy_key; do not assume protocol.
- driver.so .rodata at 0x113d0 contains /mnt/sdcard/cubegm/icubemp_start.sh &; script absent on SD. GOT canonical gp 0x2b350; system entry 0x234ac, set_multios_app 0x23418, fbdev_deinit 0x234f8, sound_driver_deinit 0x23434, exit 0x2349c. Static disassembly suggests exit may precede shell call; reachability unproven. Do not invoke lifecycle APIs: persistentmem and reboot -f references indicate potential persistent side effects.
- icube imports gpsp_* callbacks resembling Libretro; signatures unverified.

## Libretro route
- VERIFIED: original cores export retro_* API; config.xml maps core names/files and supported extensions. 28 .so files listed; prior symbol dump confirmed common API across inspected cores, not necessarily every file. filelist.xml exists, contents pending. Config accepts arbitrary new cores/extensions only as hypothesis.
- NES core exports check_encrypty; purpose unknown. Do not assume it is required or bypass checks.
- Proposed P0 alternative to existing TreeFrogUI/PicoArch route: minimal diagnostic Libretro core, portable C, no proprietary HAL calls, no SDL/LVGL dependency. Preserve desktop and standalone native adapters. Existing upstream route remains valid pending physical tests.

## PF-000 execution gates
1. Host READY: inspect filelist.xml and exact NES exports; reuse existing Docker toolchain/Q11; build a minimal core with standard Libretro API and verified ABI, inspect ELF dependencies and version requirements. Use synthetic/homebrew content only.
2. Host READY: test callbacks, frame rendering, input polling, unload/deinit and bounded diagnostic output with a mock frontend; QEMU test where feasible. No claims of physical support.
3. BLOCKED on explicit approval and verified replacement SD: stage reversible test using existing NES integration, preserve original files and hashes, dry-run and rollback. Never modify original SD, manifest or NOR. If loader rejects core, record failure; do not bypass authentication.
4. BLOCKED on physical execution: visible PF-000 frame, controller input, clean return to original launcher, stock gaming/save regression, bounded log in dedicated SD directory. Collect CPU/memory/cmdline/mounts/input/USB/framebuffer evidence read-only. No raw device writes or remote shell.
5. BLOCKED on physical USB test: keyboard enumeration and key events, hotplug, power stability. Only then design keyboard attachment or select connectivity hardware.

This document is a discovery baseline, not a deployment authorization. Keep Q12 and physical gates open. Record exact commands, results and evidence levels for future updates.

## Registry discovery (2026-12-06)
Maintainer supplied both stock registries. They are XML fragments with multiple top-level elements. filelist.xml maps relative content paths to core filenames; config.xml registers core names, filenames and extensions. Additive FC/PocketForge.nes mapping to libemu_pocketforge.so is the preferred experiment; arbitrary core loading, FC override precedence and scanner acceptance remain unverified. Host preview preserves original registry bytes and appends entries, generates an original minimal NROM fixture, rejects duplicate mappings, and never activates files. No commercial filenames or ROMs committed.
