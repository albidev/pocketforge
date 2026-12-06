import argparse
from . import intelligence, gaming, catalog, manifest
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
    for name in ("inspect", "fingerprint", "compare", "doctor", "games"):
        cmd = sub.add_parser(name)
        if name != "doctor":
            cmd.add_argument("path", type=Path)
        if name == "compare":
            cmd.add_argument("right", type=Path)
        cmd.add_argument("--json", action="store_true")
        if name == "games":
            cmd.add_argument("--stats", action="store_true")
            cmd.add_argument("--hash", action="store_true")
            cmd.add_argument("--english-first", action="store_true")
    compile_cmd = sub.add_parser("catalog", help="Compile JSON to a new PFC1 file")
    compile_cmd.add_argument("path", type=Path)
    compile_cmd.add_argument("output", type=Path)
    info_cmd = sub.add_parser("catalog-info", help="Validate a PFC1 file read-only and print per-system counts")
    info_cmd.add_argument("path", type=Path)
    manifest_cmd = sub.add_parser("manifest-check", help="Validate a Q06 app manifest read-only")
    manifest_cmd.add_argument("path", type=Path)
    args = parser.parse_args(argv)
    if args.command == "manifest-check":
        result = manifest.validate_file(args.path)
        print(json.dumps(result, indent=2))
        if result["errors"] and result["errors"][0]["code"] == "FILE_READ":
            print(f"pf: FILE_READ: {result['errors'][0]['message']}", file=sys.stderr)
            return 2
        return 0 if result["valid"] else 1
    if args.command != "verify":
        try:
            if args.command == "catalog":
                result = catalog.write_catalog(json.loads(args.path.read_text(encoding="utf-8")), args.output)
            elif args.command == "catalog-info":
                result = catalog.catalog_summary(args.path)
            elif args.command == "doctor":
                result = intelligence.doctor()
            elif args.command == "games":
                result = gaming.scan(args.path, hashes=args.hash)
                if args.english_first:
                    result.sort(key=lambda g:(g["english_rank"],g["system"],g["display_title"].casefold()))
                if args.stats:
                    result = gaming.statistics(result)
            elif args.command == "compare":
                result = intelligence.compare(args.path, args.right)
            else:
                result = getattr(intelligence, args.command)(args.path)
        except (OSError, ValueError, RuntimeError) as exc:
            print(f"pf: {exc}", file=sys.stderr)
            return 2
        if args.command == "compare" and not args.json:
            for item in result:
                print(f"[{item['status']}] {item['path']}")
        else:
            print(json.dumps(result, indent=2))
        return 0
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
