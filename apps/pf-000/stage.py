"""Read-only deployment planner. Never writes to an SD or changes firmware."""
import argparse
import hashlib
import json
from pathlib import Path

def digest(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()

def plan(root, core):
    root = Path(root).resolve(strict=True)
    core = Path(core).resolve(strict=True)
    if not root.is_dir() or not core.is_file():
        raise ValueError("Expected SD directory and core file")
    with core.open("rb") as f:
        h = f.read(52)
    if len(h) != 52 or h[:6] != b"\x7fELF\x01\x01" or int.from_bytes(h[16:18], "little") != 3 or int.from_bytes(h[18:20], "little") != 8:
        raise ValueError("Expected ELF32 little-endian MIPS shared object")
    paths = ["cubegm/cores/config.xml", "cubegm/cores/filelist.xml",
             "cubegm/cores/libemu_nes.so", "cubegm/AcXtrnal"]
    originals = {}
    for rel in paths:
        p = (root / rel).resolve(strict=True)
        if not p.is_relative_to(root) or not p.is_file():
            raise ValueError("Unsafe or missing stock path: " + rel)
        originals[rel] = digest(p)
    return {"schema": 1, "mode": "read-only", "target": str(root),
            "candidate_sha256": digest(core), "original_sha256": originals,
            "activation": "BLOCKED: inspect registry, verify replacement SD, obtain approval",
            "rollback": "Restore original bytes from verified private backup; compare all original hashes"}

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root")
    parser.add_argument("core")
    args = parser.parse_args()
    try:
        print(json.dumps(plan(args.root, args.core), indent=2))
    except (OSError, ValueError) as e:
        parser.exit(1, str(e) + "\n")

if __name__ == "__main__":
    main()
