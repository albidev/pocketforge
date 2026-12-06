import argparse
import json
import re
import sys
import zlib
from pathlib import Path, PurePosixPath

def verify(root):
    root = root.resolve(strict=True)
    manifest = root / "cubegm/AcXtrnal"
    if not manifest.resolve().is_relative_to(root):
        raise ValueError("Manifest escapes root")
    raw = bytes(b ^ 0x5A for b in manifest.read_bytes()).decode("ascii")
    results = []
    for line in raw.splitlines():
        match = re.fullmatch(r"(.+): 0x([0-9a-fA-F]{8})", line)
        if not match:
            raise ValueError("Invalid manifest entry")
        name, expected = match.groups()
        rel = PurePosixPath(name)
        if rel.is_absolute() or ".." in rel.parts or "\\" in name:
            raise ValueError("Unsafe manifest path")
        path = (root / name).resolve()
        if not path.is_relative_to(root):
            raise ValueError("Path escapes root")
        actual = None
        if path.is_file():
            crc = 0
            with path.open("rb") as stream:
                for chunk in iter(lambda: stream.read(65536), b""):
                    crc = zlib.crc32(chunk, crc)
            actual = f"{crc ^ 0xffffffff:08X}"
        results.append({"path": name, "expected": expected.upper(), "actual": actual,
                        "status": "OK" if actual == expected.upper() else "MISSING" if actual is None else "DIFF"})
    if not results:
        raise ValueError("Empty manifest")
    return results

def main(argv=None):
    parser = argparse.ArgumentParser(prog="pf")
    sub = parser.add_subparsers(dest="command", required=True)
    check = sub.add_parser("verify", help="Verify an extracted H.OS manifest without writing")
    check.add_argument("root", type=Path)
    check.add_argument("--json", action="store_true")
    args = parser.parse_args(argv)
    try:
        results = verify(args.root)
    except (OSError, ValueError) as exc:
        print(f"pf: {exc}", file=sys.stderr)
        return 2
    if args.json:
        print(json.dumps(results, indent=2))
    else:
        for item in results:
            print(f"[{item['status']}] {item['path']}")
    return int(any(item["status"] != "OK" for item in results))

if __name__ == "__main__":
    raise SystemExit(main())
