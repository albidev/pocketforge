from pathlib import Path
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
           ("OK", BASE + row(priority=b"255")),
           ("LIMIT", BASE + row(priority=b"256")),
           ("CORRUPT", BASE + row(extensions=b"zip,zip")),
           ("UNKNOWN_SYSTEM", BASE + row(system=b"unknown")),
           ("DUPLICATE", BASE + ROW + ROW),
           ("CORRUPT", (BASE + ROW).replace(b"\n", b"\r\n")),
           ("CORRUPT", BASE + ROW.replace(b"gb", b"gb\x02", 1)),
           ("CORRUPT", BASE + ROW.replace(b"gb", b"gb\r", 1)),
           ("CORRUPT", BASE + ROW.replace(b"gb", b"gb\x00", 1)),
           ("CORRUPT", BASE + ROW.replace(b"gb", b"\xff", 1)),
           ("LIMIT", BASE + b"\n" * 4090)]
for abi in (b"host", b"mipsel-o32-hf", b"unknown"):
    vectors.append(("OK", BASE + row(abi=abi)))
for source, verified in ((b"configured", b"0"), (b"stock", b"0"), (b"stock", b"1")):
    vectors.append(("OK", BASE + row(source=source, verified=verified)))
for resources in (b"display", b"input", b"audio", b"audio,display,input"):
    vectors.append(("OK", BASE + row(resources=resources)))
vectors.append(("OK", BASE + row(extensions=b"nes")))
for n in (32, 33):
    vectors.append(("OK" if n == 32 else "LIMIT", BASE + row(id=b"a" * n)))
for n in (8, 9):
    ext = b",".join(bytes([ord("a") + i]) for i in range(n))
    vectors.append(("OK" if n == 8 else "LIMIT", BASE + row(extensions=ext)))
for n in (15, 16):
    vectors.append(("OK" if n == 15 else "LIMIT", BASE + row(extensions=b"a" * n)))
# Exact whole-file size N/N+1; a valid single-row file is padded in a resource field.
valid = BASE + ROW
vectors.append(("CORRUPT", valid + b" " * (4096 - len(valid))))
vectors.append(("LIMIT", valid + b" " * (4097 - len(valid))))
# 15 rows exceed the PFC1 system maximum; duplicate system is the first row error.
vectors.append(("LIMIT", BASE + ROW * 15))
import base64
selected = [(status, data) for status, data in vectors if len(data) <= 64]
out = Path(__file__).parents[1] / "fixtures" / "emulator" / "pfer_vectors.txt"
out.parent.mkdir(parents=True, exist_ok=True)
out.write_text("".join(f"{status}\t{base64.b64encode(data).decode() or '-'}\n"
                       for status, data in selected), encoding="ascii")
