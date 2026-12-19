"""R12 stock loader verification on the lab Mac. No device arguments."""
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "b10r10"))
import stock

if __name__ == "__main__":
    try:
        stock.run_check(HERE, "R12")
    except (OSError, subprocess.SubprocessError, KeyboardInterrupt):
        sys.exit("STOP R12 stock check incomplete")
