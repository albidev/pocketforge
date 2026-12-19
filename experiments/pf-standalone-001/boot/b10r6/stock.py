"""Private lab Mac preflight. No physical target or installation arguments."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "b10r5"))
import offline
import startup


def verify_refs(rows):
    expected = re.findall(r'"([0-9a-f]{64})"', (HERE / "factory.h").read_text())
    if len(expected) != 3 or len(rows) < 3:
        raise SystemExit("STOP invalid reference table")
    for i, name in enumerate(("inittab", "rcS", "rcK")):
        if rows[i].split()[:2] != [name, expected[i]]:
            raise SystemExit("STOP reference mismatch for " + name)
    print("[PASS] factory startup fingerprints 3/3", flush=True)


def main():
    image = offline.local_image()
    subprocess.run(["docker", "info"], check=True, stdout=subprocess.DEVNULL)
    tool = subprocess.check_output(["docker", "build", "--quiet", str(offline.REPO/"toolchain")],
                                   text=True).strip().splitlines()[-1]
    if not re.fullmatch(r"sha256:[0-9a-f]{64}", tool):
        raise SystemExit("STOP expected local toolchain ID")
    with tempfile.TemporaryDirectory(prefix="pf-r6-stock-", dir=offline.preflight.LAB/"staging") as temp:
        with offline.mounted_image(image) as root:
            verify_refs(startup.inventory(root))
            offline.stage(root, Path(temp))
        subprocess.run(["docker", "run", "--rm", "--network", "none", "--cap-drop", "ALL",
                        "--security-opt", "no-new-privileges", "--read-only",
                        "--tmpfs", "/tmp:rw,size=128m", "--tmpfs", "/out:rw,exec,size=64m",
                        "-v", f"{offline.REPO}:/work:ro", "-v", f"{temp}:/stock:ro",
                        "-w", "/work/" + str(HERE.relative_to(offline.REPO)),
                        tool, "sh", "check.sh", "stock"], check=True)
    print("[PASS] B10 R6 STOCK OFFLINE ONLY / NO CARD OR USB ACCESS")


if __name__ == "__main__":
    try:
        main()
    except (OSError, subprocess.SubprocessError, KeyboardInterrupt):
        sys.exit("STOP R6 stock check incomplete")
