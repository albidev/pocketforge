"""Check both local outputs before reusing the read-only stock ABI audit."""
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "b09"))
import preflight


def check_pair(build):
    files = ("libemu_pocketforge.so", "pfb10.elf")
    expected = "".join(f"{preflight.digest(build / name)}  build/{name}\n" for name in files)
    if (build / "SHA256SUMS").read_text() != expected:
        raise SystemExit("STOP inconsistent B10 build pair")
    print(expected, end="")


if __name__ == "__main__":
    check_pair(HERE / "build")
    preflight.main(HERE, "B10")
