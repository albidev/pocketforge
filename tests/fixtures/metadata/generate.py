#!/usr/bin/env python3
"""Generate synthetic metadata provider fixtures; --check verifies exact bytes."""

import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent
PROV = {
    "provider_name": "Synthetic Gazetteer",
    "version": "1",
    "license": "CC0-1.0",
    "source_description": "Synthetic test data",
    "date": "2026-12-06",
}
VALUES = {
    "valid_minimal.json": {"format_version": 1, "provenance": PROV, "entries": []},
    "valid_full.json": {
        "format_version": 1,
        "provenance": PROV,
        "entries": [
            {
                "mame_short_name": "pxrun",
                "parent_short_name": "pxbase",
                "regions": [{"value": "USA", "confidence": "declared"}],
                "languages": [{"value": "en", "confidence": "declared"}],
            },
            {
                "mame_short_name": "pxbase",
                "regions": [{"value": "Japan", "confidence": "declared"}],
            },
            {
                "system": "nes",
                "rom_name": "Pixel Run.nes",
                "languages": [{"value": "fr", "confidence": "declared"}],
            },
        ],
    },
}


def main():
    import sys

    check = "--check" in sys.argv
    for name, value in VALUES.items():
        path = ROOT / name
        data = (json.dumps(value, ensure_ascii=False, sort_keys=True, indent=2) + "\n").encode()
        if check:
            if not path.exists() or path.read_bytes() != data:
                print(f"stale fixture: {name}", file=sys.stderr)
                return 1
        else:
            path.write_bytes(data)
    return 0


if __name__ == "__main__":
    import sys

    raise SystemExit(main())
