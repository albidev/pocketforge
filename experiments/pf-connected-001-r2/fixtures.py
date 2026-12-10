"""Synthetic fixture only; no hardware or real catalog access."""
from pathlib import Path
from pocketforge.catalog import compile_catalog

root = Path("build/fixtures")
for name in ("empty", "match", "unrelated", "partial", "node-only", "other-driver", "unbound", "malformed-class", "driver-only", "module-only"):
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

games = [
    {"system":"arcade","title":"Example Alpha","path":"MAME/alpha.zip"},
    {"system":"arcade","title":"Example Beta","path":"MAME/beta.zip"},
    {"system":"nes","title":"Example NES","path":"FC/sample.nes"},
]
Path("build/fixture.pfc").write_bytes(compile_catalog(games))
