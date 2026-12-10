"""Synthetic fixture only; no hardware or real catalog access."""
from pathlib import Path
from pocketforge.catalog import compile_catalog

root = Path("build/fixtures")
for name in ("empty", "match", "unrelated", "partial", "node-only", "other-driver", "unbound", "malformed-class", "driver-only", "module-only", "usbfs-missing-node", "usbfs-invalid-address", "usbfs-bad-descriptor", "usbfs-ambiguous", "usbfs-partial", "usbfs-symlink"):
    for sub in ("usb", "dev", "drivers", "modules"):
        (root / name / sub).mkdir(parents=True, exist_ok=True)

def device(case, vid, pid=None):
    p = root / case / "usb/1-1"
    p.mkdir(exist_ok=True)
    (p / "idVendor").write_text(vid + "\n")
    if pid is not None:
        (p / "idProduct").write_text(pid + "\n")

device("match", "303a", "1001")
device("unrelated", "1234", "abcd")
device("partial", "303a")
device("other-driver", "303a", "1001")
device("unbound", "303a", "1001")
device("malformed-class", "303a", "1001")
for case, driver in (("match", "cdc_acm"), ("other-driver", "other")):
    p = root / case / "usb/1-1:1.0"
    p.mkdir(exist_ok=True)
    link = p / "driver"
    if not link.is_symlink():
        link.symlink_to("../../drivers/" + driver)
for case, cls, sub in (("match", "02", "02"), ("other-driver", "ff", "00"),
                       ("unbound", "02", "02"), ("malformed-class", "zz", "02")):
    p = root / case / "usb/1-1:1.0"
    p.mkdir(exist_ok=True)
    (p / "bInterfaceClass").write_text(cls + "\n")
    (p / "bInterfaceSubClass").write_text(sub + "\n")
for case in ("match", "driver-only", "unbound"):
    (root / case / "drivers/cdc_acm").mkdir(exist_ok=True)
for case in ("match", "module-only"):
    (root / case / "modules/cdc_acm").mkdir(exist_ok=True)
for case in ("match", "node-only"):
    (root / case / "dev/ttyACM0").touch()

# Synthetic paths, not character devices. No USB access or ioctl.
for case in ("match", "usbfs-missing-node", "usbfs-invalid-address", "usbfs-bad-descriptor", "usbfs-ambiguous", "usbfs-partial", "usbfs-symlink"):
    device(case, "303a", "1001")
    p = root / case / "usb/1-1"
    (p / "busnum").write_text("1\n" if case != "usbfs-invalid-address" else "0\n")
    (p / "devnum").write_text("7\n")
    descriptor = bytes.fromhex("12010002000000403a300110000101020301")
    (p / "descriptors").write_bytes(descriptor if case != "usbfs-bad-descriptor" else b"bad")
    bus = root / case / "dev/bus/usb/001"
    bus.mkdir(parents=True, exist_ok=True)
    if case == "usbfs-symlink":
        (bus / "ordinary").touch()
        link = bus / "007"
        if not link.is_symlink():
            link.symlink_to("ordinary")
    elif case != "usbfs-missing-node":
        (bus / "007").touch()
    if case in ("usbfs-ambiguous", "usbfs-partial"):
        q = root / case / "usb/1-2"
        q.mkdir(exist_ok=True)
        (q / "idVendor").write_text("303a\n")
        if case == "usbfs-ambiguous":
            (q / "idProduct").write_text("1001\n")

# LED metadata fixtures are ordinary files only; no kernel USB operations.
for case in ("led-cdc", "led-vendor", "led-truncated"):
    for sub in ("usb", "dev"):
        (root / case / sub).mkdir(parents=True, exist_ok=True)
    device(case, "303a", "1001")
    p = root / case / "usb/1-1"
    (p / "busnum").write_text("1\n")
    (p / "devnum").write_text("7\n")
    (p / "bConfigurationValue").write_text("1\n")
    header = bytes.fromhex("12010002000000403a300110000101020301")
    # Minimal synthetic configuration: one interface with two bulk endpoints.
    config = bytes.fromhex("09022000010100803209040100020a0000000705020240000007058202400000")
    if case == "led-vendor":
        config = config[:14] + bytes([0xff]) + config[15:]
    if case == "led-truncated":
        config = config[:-1]
    (p / "descriptors").write_bytes(header + config)
    bus = root / case / "dev/bus/usb/001"
    bus.mkdir(parents=True, exist_ok=True)
    (bus / "007").touch()

games = [
    {"system":"arcade","title":"Example Alpha","path":"MAME/alpha.zip"},
    {"system":"arcade","title":"Example Beta","path":"MAME/beta.zip"},
    {"system":"nes","title":"Example NES","path":"FC/sample.nes"},
]
Path("build/fixture.pfc").write_bytes(compile_catalog(games))
