"""Static service review of the private factory image. Never evaluate shell text."""
import hashlib
import re
import shlex
import subprocess

from stock import offline, startup, verify_refs


PREFIXES = ["S01", "S02", "S02", "S10", "S21", "S23", "S41"]
# Public Buildroot 2021.05 package/busybox files. Compare full bytes only.
REFERENCE = {
    "ad6ad88add71db7483665acf11e3942f3acb62e96e74545a532cd906a9427dd0": "S01syslogd",
    "e2f967bf785912d605e5dd8055e1c2c668e8523a88df1c39109df00eb9564285": "S02klogd",
    "a989161398e750ba7416e3345e1bc3011b84ecb51a89273ab4737b5be434311e": "S02sysctl",
    "9d879cc7ab62d50ede300975e33dbd468e7173eadd89592af903c50a52d27581": "S10mdev",
}
WORDS = set("""
case esac if then else elif fi for while do done exit return exec source
start stop restart reload start-stop-daemon klogd syslogd sysctl modprobe
insmod rmmod depmod mdev hotplug mount umount mkdir ln chmod mknod
echo printf sleep kill killall pidof grep find xargs busybox sh ash
cubevol cubegm rkgame icubemp usb usbfs usbdevfs ttyACM ttyUSB
udev udevd udevadm watchdog dbus network ifconfig udhcpc firmware
env sysfs proc devtmpfs tmpfs devpts modules modalias bluetooth wlan0
hwclock date loadkmap ntpd random urandom hostname touch rm cp mv
telnetd dropbear adbd gadget configfs udc getty fb0 alsactl amixer
mountpoint rcS rcK local run-parts test export
""".split())
MARKS = {
    "ARG": r"\$(?:[1-9@*#]|\{[1-9@*#])",
    "HOTPLUG_PATH": r"/proc/sys/kernel/hotplug\b|kernel\.hotplug\b",
    "SCAN": r"\bmdev\s+-s\b",
    "DAEMON": r"\bmdev\s+-[a-z]*d",
    "MDEV_PATH": r"/sbin/mdev\b",
    "SYSFS": r"/sys/",
    "DEV_USB": r"/dev/(?:bus/usb|ttyACM|ttyUSB)",
    "SD": r"/mnt/sdcard\b",
    "SOURCE": r"^\.\s+",
    "BACKGROUND": r"(?<![>&])&\s*$",
    "WRITE": r">",
    "DEFAULT": r"^\*\s*\)",
}
SAFE = set("""
cubevol /usr/bin/cubevol /bin/cubevol /sbin/cubevol /usr/sbin/cubevol
/bin/sh sh /bin/ash ash /bin/busybox busybox /usr/bin/env env exec -c -l
/dev/null /dev/console /dev/tty1 /dev/ttyS0 0 1 2 & > >> >& < | ; &&
""".split())


def read_text(path):
    if path.is_symlink() or not path.is_file() or path.stat().st_size > startup.LIMIT:
        raise SystemExit("STOP invalid service file or size")
    data = path.read_bytes()
    if b"\0" in data:
        raise SystemExit("STOP unexpected binary service")
    return data


def respawn(data):
    rows = []
    for n, line in enumerate(data.decode("ascii", "replace").splitlines(), 1):
        fields = line.strip().split(":", 3)
        if line.lstrip().startswith("#") or len(fields) != 4 or fields[2] != "respawn":
            continue
        original = fields[3].strip()
        command = original.partition("#")[0].strip()
        if not re.search(r"\bcubevol\b", command):
            continue
        lexer = shlex.shlex(command, posix=True, punctuation_chars=True)
        lexer.whitespace_split = True
        try:
            tokens = [t if t in SAFE else "OTHER" for t in lexer]
        except ValueError:
            tokens = ["UNPARSED"]
        raw = "BARE" if command == "/usr/bin/cubevol" else "OTHER_FORM"
        if re.fullmatch(r"/usr/bin/cubevol\s*>\s*/dev/console\s+2>&1", original):
            raw = "CONSOLE_STDOUT_STDERR"
        # Compare with BusyBox 1.33.0 init.c. This is a reference build only.
        special = set("""~`!$^&*()=|\\{}[];"'<>?""")
        meta = "SHELL_CHARS" if special.intersection(command) else "PLAIN"
        suffix = " TRUNCATED" if len(tokens) > 32 else ""
        rows.append(f"L{n} respawn {raw} {meta} " + " ".join(tokens[:32]) + suffix)
    return rows or ["NO CUBEVOL ROW"]


def s10_shape(data):
    # Recognize only simple whole lines. No reconstruction of unknown commands.
    labels = []
    for line in data.decode("ascii", "replace").splitlines():
        s = line.strip()
        if not s or s.startswith("#"):
            continue
        if re.fullmatch(r"(?:/sbin/)?mdev\s+-s", s):
            labels.append("SCAN")
        elif re.fullmatch(r"""echo\s+(['"]?)/sbin/mdev\1\s*>\s*/proc/sys/kernel/hotplug""", s):
            labels.append("SET_HOTPLUG")
        else:
            labels.append("OTHER")
    if len(labels) > 32:
        labels = labels[:16] + ["TRUNCATED"] + labels[-16:]
    return " ".join(labels)


def service_shape(name, data):
    lines = [s.strip() for s in data.decode("ascii", "replace").splitlines()
             if s.strip() and not s.lstrip().startswith("#")]
    flags = [f"lines={len(lines)}", f"shebang={data.startswith(b'#!')}",
             f"dollar={any('$' in s for s in lines)}"]
    if name == "S41hcdaemon" and len(lines) == 1 and re.fullmatch(
            r"(?:/(?:usr/)?s?bin/)?hcdaemon\s*&", lines[0]):
        flags.append("SINGLE_HCDAEMON_BACKGROUND")
    if name in ("S21dsc", "S23kmod"):
        known = ("dsc.ko", "hcmusb.ko", "dw_mmc-pltfm-hc.ko",
                 "persistent-memory-fs.ko", "checkadc.ko", "keyadc.ko",
                 "new_bl_h18l232b.ko")
        refs = set(re.findall(r"/([a-zA-Z0-9_.-]{1,48}\.ko)\b", "\n".join(lines)))
        flags.extend(m for m in known if m in refs)
        if refs.difference(known):
            flags.append("OTHER_MODULE")
        if any(re.fullmatch(r"\*\)\s*(?::\s*)?(?:;;)?", s) for s in lines):
            flags.append("EMPTY_DEFAULT_LINE")
    return " ".join(flags)


def indicators(data):
    # Literal positions only. Quoted data and inline comments can also match.
    found = {}
    for n, line in enumerate(data.decode("ascii", "replace").splitlines(), 1):
        s = line.strip()
        if not s or s.startswith("#"):
            continue
        tags = WORDS.intersection(re.findall(r"[a-zA-Z0-9_-]+", s))
        tags.update(k for k, pattern in MARKS.items() if re.search(pattern, s))
        if tags:
            found[n] = ",".join(sorted(tags))
    return " ".join(f"{i}={v}" for i, v in list(found.items())[:40]) + (
        " TRUNCATED" if len(found) > 40 else "")


def inspect_services(etc):
    init = etc / "init.d"
    files = sorted(init.glob("S??*"))
    if [p.name[:3] for p in files] != PREFIXES or any(p.name.endswith(".sh") for p in files):
        raise SystemExit("STOP service set differs from R6 inventory")
    rows = respawn(read_text(etc / "inittab"))
    for i, path in enumerate(files, 1):
        data = read_text(path)
        digest = hashlib.sha256(data).hexdigest()
        label = path.name if re.fullmatch(r"S[0-9]{2}[a-zA-Z0-9_.-]{1,32}", path.name) else path.name[:3]
        rows.append(f"{i} {label} {digest} BR={REFERENCE.get(digest, 'NO_MATCH')}")
        rows.append(service_shape(path.name, data))
        rows.append(indicators(data) or "NO TAGS")
        if path.name.startswith("S10"):
            rows.append("S10 lines " + s10_shape(data))
    conf = etc / "mdev.conf"
    if conf.exists() or conf.is_symlink():
        lines = [s.strip().lower() for s in read_text(conf).splitlines()
                 if s.strip() and not s.strip().startswith(b"#")]
        stats = {tag: sum(tag in s for s in lines)
                 for tag in (b"303a", b"1001", b"ttyacm", b"ttyusb", b"usb", b"modalias")}
        rows.append("mdev.conf " + " ".join(f"{k.decode()}={v}" for k, v in stats.items()))
    else:
        rows.append("mdev.conf MISSING")
    return rows


def main():
    with offline.mounted_image(offline.local_image()) as root:
        verify_refs(startup.inventory(root))
        rows = inspect_services(root / "rootfs/etc")
    print(*rows, sep="\n")
    print("[PASS] 7 services / static indicators only / no scripts executed")


if __name__ == "__main__":
    try:
        main()
    except (OSError, subprocess.SubprocessError, KeyboardInterrupt):
        raise SystemExit("STOP private service inventory incomplete")
