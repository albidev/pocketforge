"""Mac only. Private R5 stock-loader check against the local decoded image."""
from contextlib import contextmanager
from pathlib import Path
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[3]
sys.path.insert(0, str(HERE.parent / "b09"))
import preflight

LIBS = {
    "libc.so.6": "e0323ea4296c12076078e08c4994f149d494b7cac4197ae40298149c964d5053",
    "ld.so.1": "6b9679ae7ae869da0ac4be2e3361b4d68238612f55d57faf3e2fb85fb1ce31bb",
}


def check_registry(root):
    cores = root / "cubegm/cores"
    if (preflight.digest(cores / "config.xml") != preflight.CONFIG or
            preflight.digest(cores / "filelist.xml") != preflight.LIST):
        raise SystemExit("STOP unexpected factory registry")


def stage(root, directory):
    check_registry(root)
    for name, digest in LIBS.items():
        source = root / "cubegm/lib" / name
        if preflight.digest(source) != digest:
            raise SystemExit("STOP unexpected stock " + name)
        dest = directory / name
        with dest.open("xb") as f:
            f.write(source.read_bytes())
        if preflight.digest(dest) != digest:
            raise SystemExit("STOP private copy changed")
        dest.chmod(0o500)
    print("[PASS] factory registry, libc and loader hashes", flush=True)


@contextmanager
def mounted_image(image):
    # The mountpoint must never be inside a recursive cleanup operation.
    point = Path(tempfile.mkdtemp(prefix="pf-r5-mount-"))
    try:
        subprocess.run(["hdiutil", "attach", "-readonly", "-nobrowse", "-mountpoint",
                        str(point), "-imagekey", "diskimage-class=CRawDiskImage",
                        str(image)], check=True)
        try:
            yield point
        finally:
            subprocess.run(["hdiutil", "detach", str(point)], check=True)
    finally:
        if point.exists() and not point.is_mount():
            point.rmdir()


def inspect_image(image, directory):
    with mounted_image(image) as root:
        stage(root, directory)


def local_image():
    if sys.platform != "darwin" or len(sys.argv) != 1:
        raise SystemExit("STOP use macOS without arguments")
    image = preflight.LAB / "decoded.img"
    if not image.is_file() or image.is_symlink():
        raise SystemExit("STOP expected regular local decoded.img")
    return image


def main():
    image = local_image()
    subprocess.run(["docker", "info"], check=True, stdout=subprocess.DEVNULL)
    # Build only the pinned public toolchain before making private inputs available.
    tool = subprocess.check_output(["docker", "build", "--quiet", str(REPO/"toolchain")],
                                   text=True).strip().splitlines()[-1]
    if not tool.startswith("sha256:"):
        raise SystemExit("STOP no local toolchain image ID")
    with tempfile.TemporaryDirectory(prefix="pf-r5-stock-", dir=preflight.LAB/"staging") as temp:
        private = Path(temp)
        inspect_image(image, private)
        print("Starting isolated QEMU checks. The idle test takes 20 seconds.", flush=True)
        subprocess.run(["docker", "run", "--rm", "--network", "none", "--cap-drop", "ALL",
                        "--security-opt", "no-new-privileges", "--read-only",
                        "--tmpfs", "/tmp:rw,size=128m", "--tmpfs", "/out:rw,exec,size=64m",
                        "-v", f"{REPO}:/work:ro", "-v", f"{private}:/stock:ro",
                        "-w", "/work/" + str(HERE.relative_to(REPO)),
                        tool, "sh", "split.sh", "stock"], check=True)
    print("[PASS] R5 STOCK LOADER / OFFLINE ONLY / NO CARD OR USB ACCESS")


if __name__ == "__main__":
    try:
        main()
    except (OSError, subprocess.SubprocessError, KeyboardInterrupt):
        sys.exit("STOP stock preflight incomplete / check preceding output")
