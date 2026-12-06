"""Read-only hardware intelligence for extracted H.OS trees and raw images."""
import hashlib
import shutil
import struct
import sys
import platform
from pathlib import Path

BOOT = ("cubegm/vmlinux.uImage", "cubegm/avp.uImage", "cubegm/dtb.bin",
        "cubegm/rkgame", "cubegm/driver.so", "cubegm/AcXtrnal", "rootfs/usr/bin/cubevol")

def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()

def safe(root, name):
    path = (root / name).resolve()
    if not path.is_relative_to(root):
        raise ValueError("Path escapes firmware root")
    return path

def inspect(path):
    path = path.resolve(strict=True)
    if path.is_dir():
        return {"kind": "directory", "boot_files": {n: safe(path,n).is_file() for n in BOOT}}
    with path.open("rb") as stream:
        sector = stream.read(512)
    if len(sector) != 512:
        raise ValueError("Image too short")
    encoding = "plain"
    if sector[510:] != b"\x55\xaa":
        key = bytes.fromhex("efbeadde")
        sector = bytes(b ^ key[i % 4] for i,b in enumerate(sector))
        encoding = "xor-deadbeef"
    if sector[510:] != b"\x55\xaa":
        raise ValueError("Unrecognized MBR")
    partitions = []
    size = path.stat().st_size
    for i in range(4):
        entry = sector[446+i*16:462+i*16]
        start, count = struct.unpack_from("<II", entry, 8)
        if entry[4] and count:
            partitions.append({"type": entry[4], "start_lba": start, "sectors": count,
                               "within_image": (start+count)*512 <= size})
    return {"kind":"raw-image","bytes":size,"mbr_encoding":encoding,"partitions":partitions}

def fingerprint(path):
    root = path.resolve(strict=True)
    if not root.is_dir():
        return {"image": inspect(root), "hardware": None,
                "note": "Extract or mount read-only for hardware fingerprinting"}
    dtb = safe(root, "cubegm/dtb.bin")
    data = dtb.read_bytes() if dtb.is_file() else b""
    valid = len(data)>=40 and data[:4]==bytes.fromhex("d00dfeed") and 40<=int.from_bytes(data[4:8],"big")<=len(data)
    return {"dtb_sha256":digest(dtb) if valid else None,
            "board_hint":"hc1600a@dbE3100v20" if valid and b"hc1600a@dbE3100v20\x00" in data else None,
            "cpu_hint":"MIPS 74Kc" if valid and b"MIPS 74Kc\x00" in data else None,
            "physical_validation":False,
            "note":"String hints only; not a full device-tree parser"}

def compare(left, right):
    left,right = left.resolve(strict=True),right.resolve(strict=True)
    if not left.is_dir() or not right.is_dir():
        raise ValueError("Compare requires extracted firmware directories")
    result = []
    for name in BOOT:
        a,b = safe(left,name),safe(right,name)
        x,y = (digest(p) if p.is_file() else None for p in (a,b))
        result.append({"path":name,"left":x,"right":y,
                       "status":"MISSING" if x is None or y is None else "UNCHANGED" if x==y else "MODIFIED"})
    return result

def doctor():
    return {"python":sys.version.split()[0],"platform":platform.platform(),
            "tools":{n:shutil.which(n) for n in ("git","cmake","dtc","adb","f3write","f3read","mipsel-linux-gnu-gcc")},
            "note":"Tool presence only; no ABI or device validation"}
