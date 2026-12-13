"""Generate deterministic shared PFER parser vectors."""
import argparse
import base64
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

BASE = b"PFER 1\n"
ROW = b"gb\tx\thost\tconfigured\t0\tdisplay\t0\t*\n"


def row(**changes):
    fields = [b"gb", b"x", b"host", b"configured", b"0", b"display", b"0", b"*"]
    indexes = {"system": 0, "id": 1, "abi": 2, "source": 3, "verified": 4,
               "resources": 5, "priority": 6, "extensions": 7}
    for key, value in changes.items():
        fields[indexes[key]] = value if isinstance(value, bytes) else value.encode()
    return b"\t".join(fields) + b"\n"


vectors = [("OK", BASE + ROW), ("CORRUPT", b""), ("UNSUPPORTED", b"PFER 2\n"),
           ("CORRUPT", b"PFER 01\n"), ("CORRUPT", BASE + ROW[:-1]),
           ("CORRUPT", BASE + row(resources=b"")), ("CORRUPT", BASE + row(abi=b"mips")),
           ("CORRUPT", BASE + row(source=b"other")),
           ("CORRUPT", BASE + row(verified=b"1")),
           ("CORRUPT", BASE + row(priority=b"007")),
           ("OK", BASE + row(priority=b"0")),
           ("OK", BASE + row(priority=b"255")),
           ("LIMIT", BASE + row(priority=b"256")),
           ("CORRUPT", BASE + row(extensions=b"zip,zip")),
           ("UNKNOWN_SYSTEM", BASE + row(system=b"unknown")),
           ("DUPLICATE", b"@DUPLICATE"),
           ("CORRUPT", (BASE + ROW).replace(bytes([10]), bytes([13, 10]))),
           ("CORRUPT", BASE + ROW.replace(b"gb", b"gb" + bytes([2]), 1)),
           ("CORRUPT", BASE + ROW.replace(b"gb", b"gb" + bytes([13]), 1)),
           ("CORRUPT", BASE + ROW.replace(b"gb", b"gb" + bytes([0]), 1)),
           ("CORRUPT", BASE + ROW.replace(b"gb", bytes([255]), 1))]
for abi in (b"host", b"mipsel-o32-hf", b"unknown"):
    vectors.append(("OK", BASE + row(abi=abi)))
for source, verified in ((b"configured", b"0"), (b"stock", b"0"), (b"stock", b"1")):
    vectors.append(("OK", BASE + row(source=source, verified=verified)))
for resources in (b"display", b"input", b"audio", b"audio,display,input"):
    vectors.append(("OK", BASE + row(resources=resources)))
vectors.append(("OK", BASE + row(extensions=b"nes")))
for n in (0, 1, 32, 33):
    status = "CORRUPT" if n == 0 else "LIMIT" if n == 33 else "OK"
    marker = b"@ID32" if n == 32 else b"@ID33" if n == 33 else BASE + row(id=b"a" * n)
    vectors.append((status, marker))
for n in (8, 9):
    ext = b",".join(bytes([ord("a") + i]) for i in range(n))
    vectors.append(("OK" if n == 8 else "LIMIT", BASE + row(extensions=ext)))
for n in (0, 15, 16):
    ext = b"a" * n if n else b""
    status = "CORRUPT" if n == 0 else "LIMIT" if n == 16 else "OK"
    vectors.append((status, BASE + row(extensions=ext)))
# Symbolic payloads keep the fixture line bounded; readers expand the named bytes.
full_size = b"@SIZE4096"
vectors.append(("CORRUPT", full_size))
vectors.append(("LIMIT", b"@SIZE4097"))
# Construct distinct legal rows to test 14 accepted rows and row 15 LIMIT.
vectors.append(("OK", b"@ROWS14"))
vectors.append(("LIMIT", b"@ROWS15"))


def output_bytes():
    lines = []
    for status, data in vectors:
        payload = data.decode("ascii") if data.startswith(b"@") else (
            base64.b64encode(data).decode() or "-"
        )
        lines.append(status + chr(9) + payload + chr(10))
    return "".join(lines).encode("ascii")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    out = ROOT / "tests/fixtures/emulator/pfer_vectors.txt"
    generated = output_bytes()
    if args.check:
        if not out.exists() or out.read_bytes() != generated:
            raise SystemExit("PFER vectors are stale; run generate_pfer_vectors.py")
    else:
        out.write_bytes(generated)
