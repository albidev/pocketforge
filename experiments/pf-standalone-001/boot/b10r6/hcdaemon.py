"""Private, read-only S41 inventory. No target execution or raw string output."""
import hashlib
from pathlib import Path
import re
import struct
import subprocess

from services import offline, read_text, startup, verify_refs


S41 = "6ff64c2292fe03749954546e055def82c54e7063989011928fccc5135676813a"
OBSERVED = "742d4b7b33c761808d331962f11e69a12eb2e57002047076a241e7d022070e41"
LIMIT = 16 * 1024 * 1024
BINS = ("usr/bin", "usr/sbin", "bin", "sbin")
PEERS = ("rootfs/usr/bin/cubevol", "rootfs/usr/bin/rkgame",
         "rootfs/usr/lib/driver.so", "cubegm/rkgame", "cubegm/driver.so")
# All output strings come from fixed vocabulary. No arbitrary paths or values.
IMPORTS = set("""
flock lockf lockf64 fcntl fcntl64 open open64 openat creat mkdir unlink access
fopen fopen64 read write ftruncate fsync writev fprintf printf perror select poll ioctl fstat stat stat64 readlink
getpid getppid setsid daemon fork vfork clone execv execve execvp execl execlp
posix_spawn posix_spawnp system popen pclose wait waitpid waitid kill raise
signal sigaction sigwait alarm sleep usleep nanosleep pause exit _exit
pthread_create pthread_join pthread_mutex_lock pthread_cond_wait
semget semop semctl sem_open shmget shmat shmdt shm_open ftok mmap
msgget msgsnd msgrcv mq_open pipe pipe2 mkfifo socket socketpair bind
listen accept connect send sendto recv recvfrom recvmsg inotify_init
inotify_add_watch epoll_wait prctl dlopen dlsym syslog openlog
mount umount umount2 reboot sync opendir readdir readdir64
__libc_start_main __gmon_start__ __errno_location __stack_chk_fail __cxa_finalize
_ITM_deregisterTMCloneTable _ITM_registerTMCloneTable __register_frame_info
__deregister_frame_info __libc_csu_init __libc_csu_fini __assert_fail abort
close fclose fflush fgets fseek ftell fputs fgetc fscanf fgetpos fread fwrite
stdin stdout stderr puts putchar sprintf snprintf sscanf __isoc99_sscanf __isoc99_fscanf
strtok strtok_r strcmp strncmp strcasecmp strncpy strcpy strlen strstr strcat
strerror strdup strchr strrchr strtol strtoul strtoull atoi atol memchr memcmp
memcpy memmove memset malloc realloc free calloc time gettimeofday clock_gettime
__xstat __xstat64 __fxstat __fxstat64 chmod getuid geteuid sysconf
mmap64 munmap msync lseek lseek64 pread64 pwrite64 readv getpagesize
sigemptyset getpgrp setpgid getpgid syscall getdtablesize
shmctl sem_init sem_wait sem_trywait sem_post creat64 mkstemp
""".split())
LIBS = set("libc.so.6 libpthread.so.0 libm.so.6 libdl.so.2 librt.so.1 libgcc_s.so.1 libstdc++.so.6 driver.so libhcfota.so".split())
MARKERS = {
    "PEERS": "hcdaemon cubevol rkgame cubegm driver.so icubemp retro_ pocketforge",
    "INSTANCE": ".pid pidfile pidof .lock lockfile /var/run/ /run/ /proc/ /cmdline /status",
    "DEVICES": "/dev/watchdog /dev/input /dev/fb /dev/bus/usb /dev/tty /dev/console /sys/ /dev/mem /dev/zero /dev/null /dev/usb /dev/adc /dev/av /dev/kmsg",
    "MESSAGES": "already singleton running duplicate exclusive mutex listen lock failed",
    "IPC": "/tmp/joy_key /dev/shm /tmp/ /var/tmp/ socket uevent netlink /var/log/ /dev/log",
    "STORAGE": "/mnt/sdcard /dev/mmc /dev/sd /dev/mtd /dev/persistentmem /proc/mounts",
    "LIFECYCLE": "watchdog poweroff reboot shutdown suspend standby hotplug usb mount firmware upgrade hcfota",
    "PROCESS": "/bin/sh killall start-stop-daemon /etc/init.d/ /usr/bin/ /usr/sbin/ /sbin/ /etc/",
}
TERMS = "daemon singleton already_running pidfile watchdog monitor hotplug usb mount upgrade fota power reboot standby suspend key input display battery audio network wifi uevent joystick event msg ipc thread task server client player game cubevol rkgame screen gpio mmc load init upgrade recovery hotkey media video otg hdmi insert remove storage".split()


def read_optional(root, rel):
    path = root
    for part in Path(rel).parts:  # fixed in this module
        path = path / part
        if path.is_symlink():
            return "LINK"
        if not path.exists():
            return "MISSING"
    if not path.is_file() or path.stat().st_size > LIMIT:
        return "SKIPPED"
    with path.open("rb") as stream:
        data = stream.read(LIMIT + 1)
    return data if len(data) <= LIMIT else "SKIPPED"


def joined(values):
    return " ".join(sorted(values)) or "-"


def elf32(data):
    """Bounded little-endian MIPS section reader. No loader, shell or disassembly."""
    if len(data) < 52 or data[:7] != b"\x7fELF\x01\x01\x01":
        return ["FORMAT UNKNOWN"]
    kind, machine = struct.unpack_from("<HH", data, 16)
    if machine != 8 or kind not in (2, 3):
        return ["FORMAT OTHER ELF"]
    off, = struct.unpack_from("<I", data, 32)
    step, count = struct.unpack_from("<HH", data, 46)
    rows = ["FORMAT ELF32 LE MIPS " + ("EXEC" if kind == 2 else "DYN")]
    if not off or not 1 <= count <= 512 or step != 40 or off + step * count > len(data):
        return rows + ["SECTIONS UNAVAILABLE"]
    headers = [struct.unpack_from("<10I", data, off + i * step) for i in range(count)]
    imports, funcs, libs = set(), set(), set()
    seen = set()
    undefined = unknown_libs = total = 0
    for _, typ, _, _, start, size, link, _, _, stride in headers:
        if typ not in (2, 6, 11):  # SYMTAB, DYNAMIC, DYNSYM
            continue
        if (stride != (8 if typ == 6 else 16) or size % stride or
                start + size > len(data) or link >= count or headers[link][1] != 3):
            return rows + ["SECTIONS INVALID"]
        total += size // stride
        base, length = headers[link][4:6]
        if total > 65536 or base + length > len(data):
            return rows + ["SECTIONS INVALID"]
        seen.add({2: "SYMTAB", 6: "DYNAMIC", 11: "DYNSYM"}[typ])
        for pos in range(start, start + size, stride):
            if typ == 6:
                tag, index = struct.unpack_from("<II", data, pos)
                if tag == 0:
                    break
                if tag != 1:  # DT_NEEDED
                    continue
            else:
                index, _, _, info, _, section = struct.unpack_from("<IIIBBH", data, pos)
                if not index:
                    continue
            if index >= length:
                return rows + ["SECTIONS INVALID"]
            at = base + index
            end = data.find(b"\0", at, min(base + length, at + 512))
            if end < 0:
                return rows + ["SECTIONS INCOMPLETE"]
            name = data[at:end].decode("ascii", "replace")
            if typ == 6:
                if name in LIBS:
                    libs.add(name)
                else:
                    unknown_libs += 1
            elif typ == 11 and section == 0:
                undefined += 1
                if name in IMPORTS:
                    imports.add(name)
            elif section and info & 15 == 2:
                lower = name.lower()
                funcs.update(word for word in TERMS if word in lower)
    return rows + ["TABLES " + joined(seen), f"NEEDED {joined(libs)} OTHER={unknown_libs}",
                   f"DYNSYM UNDEFINED={undefined} SELECTED {joined(imports)}",
                   "DEFINED FUNCTION SUBSTRINGS " + joined(funcs)]


def indicators(data):
    """Split ambiguous substrings without exposing arbitrary device or log text."""
    groups = {
        "PROC": "cpuinfo meminfo interrupts iomem mounts cmdline stat uptime loadavg modules device-tree sys self pid fd version",
        "TOPICS": "cpu ddr dram sdram pll clock frequency freq dvfs voltage temperature thermal fan idle utilization usage load "
                  "gpu display lcd panel backlight hdmi video audio codec vdec avp i2c gpio pinmux irqs irq adc pwm "
                  "reset sleep wake watchdog kernel memory cache debug timer tick register status error pidfile pidof flock",
    }
    data = data.lower()
    rows = []
    for label, terms in groups.items():
        prefix = b"/proc/" if label == "PROC" else b""
        rows.append(label + " " + joined(t for t in terms.split() if prefix + t.encode() in data))
    kinds = set()
    for m in re.finditer(b"lock", data):
        i = m.start()
        left = data[max(0, i-2):i]
        if left.endswith(b"c"):
            kinds.add("CLOCK")
        elif left.endswith(b"b"):
            kinds.add("BLOCK")
        elif left == b"un":
            kinds.add("UNLOCK")
        elif re.fullmatch(rb"[a-z0-9]", left[-1:]):
            kinds.add("OTHER_PREFIX")
        elif re.fullmatch(rb"[a-z0-9]", data[i+4:i+5]):
            kinds.add("SUFFIX")
        else:
            kinds.add("TOKEN")
    rows.append("LOCK CONTEXT " + joined(kinds))
    rows.append("NUL STRINGS " + joined(t for t in ("/dev/mem", "/proc/cpuinfo", "/proc/stat")
                                        if b"\0" + t.encode() + b"\0" in data))
    return rows


def describe(data):
    digest = hashlib.sha256(data).hexdigest()
    rows = [f"BYTES {len(data)} SHA256 {digest}"]
    rows += elf32(data) if data.startswith(b"\x7fELF") else [
        "FORMAT SHEBANG" if data.startswith(b"#!") else "FORMAT OTHER"]
    lower = data.lower()
    for group, terms in MARKERS.items():
        rows.append(group + " " + joined(t for t in terms.split() if t.encode() in lower))
    if digest == OBSERVED:
        rows.append("MATCH OBSERVED S41 CANDIDATE")
        rows.extend(indicators(data))
    return rows


def inventory(root):
    verify_refs(startup.inventory(root))
    data = read_text(root / "rootfs/etc/init.d/S41hcdaemon")
    if hashlib.sha256(data).hexdigest() != S41:
        raise SystemExit("STOP S41 hash mismatch")
    active = [s.strip() for s in data.splitlines() if s.strip() and not s.lstrip().startswith(b"#")]
    if len(active) != 1:
        raise SystemExit("STOP S41 line count")
    cmd = re.fullmatch(rb"\s*((?:/(?:usr/)?s?bin/)?hcdaemon)\s*&\s*", active[0])
    if not cmd:
        raise SystemExit("STOP S41 command form")
    target = cmd[1].decode("ascii")
    rows = ["S41 MATCH " + (target if target.startswith("/") else "PATH LOOKUP")]
    for rel in ["rootfs/" + d + "/hcdaemon" for d in BINS] + ["cubegm/hcdaemon"]:
        data = read_optional(root, rel)
        if isinstance(data, str):
            rows.append(f"{rel} {data}")
        else:
            rows.append(rel + (" EXACT PATH" if rel == "rootfs" + target else " CANDIDATE"))
            rows.extend(describe(data))
    for rel in PEERS:
        data = read_optional(root, rel)
        if isinstance(data, str):
            status = data
        elif not data.startswith(b"\x7fELF"):
            status = "NON-ELF SKIPPED"
        else:
            status = "NAME HIT" if b"hcdaemon" in data.lower() else "NO LITERAL"
        rows.append(f"PEER {rel} {status}")
    return rows


def main():
    with offline.mounted_image(offline.local_image()) as root:
        rows = inventory(root)
    print(*rows, sep="\n")
    print("[PASS] offline S41 inventory / runtime and single instance unknown")


if __name__ == "__main__":
    try:
        main()
    except (OSError, subprocess.SubprocessError, KeyboardInterrupt):
        raise SystemExit("STOP private S41 inventory incomplete")
