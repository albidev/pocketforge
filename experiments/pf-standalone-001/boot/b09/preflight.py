"""macOS only. Inspect a read-only mount of the local decoded image, never a card."""
import hashlib
from pathlib import Path
import runpy
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
LAB = Path.home() / "Projects/r36s-lab"
CONFIG = "70c62ef663fb807467e41a39c567234bfa762c43e3d4aa5e2841766da8de0890"
LIST = "d2f08f8a10e70d63d5aa5d90969e92315f060985628b9df0a04867ae5e466ff3"


def digest(path):
    if not path.is_file() or path.is_symlink() or path.stat().st_size > 16 * 1024**2:
        raise SystemExit("STOP invalid or missing " + path.name)
    return hashlib.sha256(path.read_bytes()).hexdigest()


def inspect(root, candidate, audit, label="B09"):
    cores = root / "cubegm/cores"
    if digest(cores / "config.xml") != CONFIG or digest(cores / "filelist.xml") != LIST:
        raise SystemExit("STOP expected factory registry hashes")
    if (cores / candidate.name).exists() or (root / "FC/PocketForge.nes").exists():
        raise SystemExit("STOP unexpected existing PocketForge files")
    print("[PASS] factory config and filelist.xml")
    print("FC CSV SHA256", digest(root / "FC/filelist.csv"))
    stock = root / "cubegm/lib/libc.so.6"
    print("LIBC SHA256", digest(stock))
    print(label, "SHA256", digest(candidate))
    audit(candidate, stock)


def main(here=None, label="B09"):
    here = HERE if here is None else here
    if sys.platform != "darwin" or len(sys.argv) != 1:
        raise SystemExit("STOP macOS only, no arguments or device paths")
    image = LAB / "decoded.img"
    if not image.is_file() or image.is_symlink():
        raise SystemExit("STOP expected regular local decoded.img")
    candidate = here / "build/libemu_pocketforge.so"
    if digest(candidate) != (here / "build/SHA256SUMS").read_text().split()[0]:
        raise SystemExit("STOP candidate digest mismatch")
    audit = runpy.run_path(str(here.parents[2] / "pf-launcher-001-r1/deploy.py"))["audit"]
    # A unique mount point avoids stale /Volumes names. Never force detach.
    tmp = tempfile.mkdtemp(prefix=f"pf-{label.lower()}-")
    try:
        root = Path(tmp) / "factory"
        root.mkdir()
        subprocess.run(["hdiutil", "attach", "-readonly", "-nobrowse", "-mountpoint",
                        str(root), "-imagekey", "diskimage-class=CRawDiskImage",
                        str(image)], check=True)
        try:
            inspect(root, candidate, audit, label)
        finally:
            subprocess.run(["hdiutil", "detach", str(root)], check=True)
    finally:
        if root.exists() and not root.is_mount():
            root.rmdir()
        if not root.exists():
            Path(tmp).rmdir()
    print(f"[PASS] {label} OFFLINE ABI ONLY / NO CARD ACCESS")


if __name__ == "__main__":
    main()
