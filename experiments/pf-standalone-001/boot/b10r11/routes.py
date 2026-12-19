"""Read-only factory launch inventory. Fixed paths and output vocabulary only."""
from collections import Counter
import hashlib
from itertools import islice
from pathlib import Path
import re
import subprocess
import sys
import xml.etree.ElementTree as ET
from xml.parsers.expat import errors

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "b10r6"))
import hcdaemon as r6

SCRIPTS = ("icube.sh", "icube_start.sh", "icubemp_start.sh", "rkgame.sh", "autorun.sh")
PEERS = ("rootfs/usr/bin/hcdaemon", "rootfs/usr/bin/cubevol", "rootfs/usr/lib/driver.so",
         "rootfs/usr/bin/hcprojector", "rootfs/usr/bin/icube", "rootfs/usr/bin/rkgame",
         "cubegm/icube", "cubegm/rkgame", "cubegm/driver.so")
XML = ("setting.xml", "cores/config.xml", "cores/filelist.xml")
FIELDS = frozenset("autorun autostart exec executable launch command script startup prelaunch "
                   "postlaunch onstart onexit shutdown stop exit".split())
MAX_XML = 2 * 1024 * 1024
MAX_ENTRIES = 512


def counts(values):
    return " ".join(f"{key}={value}" for key, value in sorted(values.items())) or "-"


def fragment(data):
    # Expat already accepted the declaration and a complete first element.
    # Only the UTF-8 sibling form is supported. Preserve comments and PIs.
    body = data.removeprefix(b"\xef\xbb\xbf")
    decl = re.match(rb"<\?xml\s[^?]*\?>", body)
    if decl:
        enc = re.search(rb"""encoding\s*=\s*['"]([^'"]+)['"]""", decl[0])
        if enc and enc[1].lower() not in (b"utf-8", b"utf8"):
            return None
        body = body[decl.end():]
    try:
        tree = ET.fromstring(b"<inventory>" + body + b"</inventory>")
    except ET.ParseError:
        return None
    if len(tree) < 2 or (tree.text or "").strip() or any((e.tail or "").strip() for e in tree):
        return None
    return tree


def registry(data):
    # Reject DTDs, entity definitions and alternate-width encodings before parsing.
    if len(data) > MAX_XML:
        return "TOO_LARGE"
    if b"\x00" in data or re.search(rb"<!\s*(DOCTYPE|ENTITY)", data, re.I):
        return "UNSUPPORTED"
    kind = "PARSED"
    try:
        tree = ET.fromstring(data)
    except ET.ParseError as exc:
        if exc.code != errors.codes[errors.XML_ERROR_JUNK_AFTER_DOC_ELEMENT]:
            return "UNPARSED"
        tree = fragment(data)
        if tree is None:
            return "UNPARSED"
        kind = "FRAGMENT"
    except (ValueError, LookupError):
        return "UNPARSED"
    hits = Counter()
    for element in tree.iter():
        tag = element.tag.rsplit("}", 1)[-1].lower()
        if tag in FIELDS:
            hits["TAG_" + tag.upper()] += 1
        for key in element.attrib:
            field = key.rsplit("}", 1)[-1].lower()
            if field in FIELDS:
                hits["ATTR_" + field.upper()] += 1
        if tag == "autorun":
            for key in ("file", "driver"):
                value = element.get(key)
                state = "ABSENT" if value is None else "SET" if value.strip() else "EMPTY"
                hits[key.upper() + "_" + state] += 1
        if tag == "file" and "core" in element.attrib:
            hits["FILE_CORE"] += 1
    return kind + " " + counts(hits)


def script(data):
    if len(data) > r6.startup.LIMIT or b"\0" in data:
        return "NOT_INSPECTED"
    tags = []
    lines = 0
    for i, raw in enumerate(data.splitlines(), 1):
        s = raw.strip()
        if not s or s.startswith(b"#"):
            continue
        lines += 1
        if lines > 32:
            continue
        indicators = []
        # Recognize simple complete lines only. Never expand shell syntax.
        command = re.fullmatch(rb"(?:exec[ \t]+)?(?:/mnt/sdcard/cubegm/|\./)?(icube|rkgame)(?:[ \t]*(&))?", s)
        if command:
            indicators.append(command[1].decode().upper() + ("_BG" if command[2] else "_FG"))
        elif re.fullmatch(rb"(?:/sbin/)?init[ \t]+-q", s):
            indicators.append("INIT_RELOAD")
        else:
            for word in (b"icube", b"rkgame", b"hcprojector", b"cubevol", b"kill", b"killall",
                         b"reboot", b"shutdown", b"wait", b"exit", b"LD_LIBRARY_PATH"):
                if re.search(rb"(?<![\w.-])" + word + rb"(?![\w.-])", s):
                    indicators.append(word.decode().upper() + "_REF")
        tags.append(f"{i}=" + (",".join(indicators) or "OTHER"))
    if lines > 32:
        tags.append("TRUNCATED")
    return f"lines={lines} " + " ".join(tags)


def peer(data):
    if not data.startswith(b"\x7fELF"):
        return "NON_ELF_SKIPPED"
    refs = []
    for name in (*SCRIPTS, "icube", "rkgame", "setting.xml"):
        if name.encode() not in data:
            continue
        path = b"/mnt/sdcard/cubegm/" + name.encode()
        if path + b"\0" in data:
            refs.append(name + "=PATH_SUFFIX")
        elif path + b" " in data:
            refs.append(name + "=PATH_SPACE")
        elif re.search(rb"(?<![\w.-])" + re.escape(name.encode()) + rb"(?![\w.-])", data):
            refs.append(name + "=TOKEN")
    return "ELF_LITERALS " + (" ".join(refs) or "-")


def mdev(data):
    if len(data) > r6.startup.LIMIT or b"\0" in data:
        return "NOT_INSPECTED"
    hits = Counter()
    for raw in data.splitlines():
        s = raw.split(b"#", 1)[0].strip().lower()
        if not s:
            continue
        hits["ROWS"] += 1
        for term in (b"303a", b"1001", b"ttyacm", b"ttyusb", b"usb", b"cubegm", b"icube"):
            if term in s:
                hits[term.decode().upper()] += 1
        if b"303a" in s and b"1001" in s:
            hits["BOTH_IDS"] += 1
    return counts(hits)


def inventory(root):
    for rel in ("cubegm", "cubegm/cores", "rootfs", "rootfs/etc", "rootfs/etc/init.d"):
        path = root / rel
        if path.is_symlink() or not path.is_dir():
            raise SystemExit("STOP invalid factory directory")
    r6.verify_refs(r6.startup.inventory(root))
    for rel, expected in (("rootfs/etc/init.d/S41hcdaemon", r6.S41),
                          ("rootfs/usr/bin/hcdaemon", r6.OBSERVED)):
        blob = r6.read_optional(root, rel)
        if not isinstance(blob, bytes) or hashlib.sha256(blob).hexdigest() != expected:
            raise SystemExit("STOP S41 or hcdaemon fingerprint mismatch")
    rows = ["R11 REGISTRY + STARTUP + S41 + HCDAEMON MATCH"]
    names = list(islice((root/"cubegm").iterdir(), MAX_ENTRIES+1))
    if len(names) > MAX_ENTRIES:
        raise SystemExit("STOP cubegm directory limit")
    other = sum(p.name.lower().endswith(".sh") and p.name.lower() not in SCRIPTS for p in names)
    rows.append(f"CUBEGM OTHER_SH_NAMES={other}")
    for fn, items in ((script, ["cubegm/"+n for n in SCRIPTS]), (peer, PEERS),
                      (registry, ["cubegm/"+n for n in XML]), (mdev, ["rootfs/etc/mdev.conf"])):
        for name in items:
            data = r6.read_optional(root, name)
            rows.append(name + " " + (data if isinstance(data, str) else fn(data)))
    rows.append("LIVE START UNKNOWN / EXCLUSIVE USB UNKNOWN / NO DEPLOY")
    return rows


def main():
    with r6.offline.mounted_image(r6.offline.local_image()) as root:
        rows = inventory(root)
    print(*rows, sep="\n")
    print("[PASS] R11 STATIC INVENTORY / NO SERVICE EXECUTION OR PHYSICAL CARD ACCESS")


if __name__ == "__main__":
    try:
        main()
    except (OSError, subprocess.SubprocessError, KeyboardInterrupt):
        raise SystemExit("STOP private R11 inventory incomplete")
