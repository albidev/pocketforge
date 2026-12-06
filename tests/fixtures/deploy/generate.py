"""Generate synthetic deploy source/target fixtures; contains no device assets."""
import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent
PAYLOADS = {"apps/demo.bin": b"PocketForge synthetic demo payload v1\n", "config/demo.json": b'{"fixture":true}\n'}


def expected_files():
    manifest = {"format_version": 1, "target_id": "fixture-host-a", "files": {
        rel: {"sha256": hashlib.sha256(data).hexdigest(), "size": len(data)}
        for rel, data in sorted(PAYLOADS.items())}}
    marker = {"format_version": 1, "kind": "host-directory", "target_id": "fixture-host-a", "label": "Synthetic deploy target"}
    return {
        **{f"source/{rel}": data for rel, data in PAYLOADS.items()},
        "source/deploy.json": (json.dumps(manifest, sort_keys=True, indent=2) + "\n").encode(),
        "target/.pocketforge-target.json": (json.dumps(marker, sort_keys=True, indent=2) + "\n").encode(),
    }


def generate():
    for relative, data in expected_files().items():
        path = ROOT / relative
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)


def check():
    expected = expected_files()
    actual = {}
    for area in ("source", "target"):
        for path in (ROOT / area).rglob("*"):
            if path.is_file() or path.is_symlink():
                if path.is_symlink():
                    return False
                actual[path.relative_to(ROOT).as_posix()] = path.read_bytes()
    return actual == expected


if __name__ == "__main__":
    import sys
    if "--check" in sys.argv:
        raise SystemExit(0 if check() else 1)
    generate()
