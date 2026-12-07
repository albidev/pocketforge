"""Generate the synthetic PFEM v1 example used by host and QEMU tests."""
import argparse
from pathlib import Path

FIXTURE = Path(__file__).with_name("example.pfem")
ROWS = [
    ["nes", "bin/test frontend", "cores/test.so", "--core", "{core}", "{rom}", "{rom}",
     " '$()`*;雪\" ", "pre{rom}"],
    ["gb", "bin/standalone", "", "{rom}"],
]


def example():
    return ("PFEM 1\n" + "".join("\t".join(row) + "\n" for row in ROWS)).encode()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true")
    if parser.parse_args().check:
        raise SystemExit(FIXTURE.read_bytes() != example())
    FIXTURE.write_bytes(example())
