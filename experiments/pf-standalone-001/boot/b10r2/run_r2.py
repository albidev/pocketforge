"""Guard the single-core B10 R2 trial. Default to local verification."""
import json
import re
import subprocess
import sys

import plan
from plan import deploy, p, r, v

CORE_SHA256 = "6473d0183ceb138b721186768547ad8f51171c1da44e8168debece285fe4b812"
SCOPE = (r.PRE, {p.CORE: CORE_SHA256}, r.PROTECTED)


def locate(name, before, trial):
    p.check(re.fullmatch(r"b10r2-plan\.[A-Za-z0-9_-]+", name), "invalid R2 plan name")
    p.check(before != trial and all(re.fullmatch("[0-9a-f]{64}", digest)
                                    for digest in (before, trial)), "expected two distinct hashes")
    root = p.LAB / "staging" / name
    p.check(root.is_dir() and root.resolve() == root, "expected private R2 plan")
    for filename in ("volume.json", "before.fat", "candidate.bin", "after/" + p.CORE):
        item = root / filename
        p.check(item.resolve() == item and item.is_file() and item.stat().st_nlink == 1,
                "invalid plan file " + filename)
    manifest = root / "volume.json"
    p.check(manifest.stat().st_size <= 65536, "oversize R2 report")
    report = json.loads(manifest.read_bytes())
    p.check(report["experiment"] == "B10-R2-CONTROL" and report["core_sha256"] == CORE_SHA256,
            "expected the reviewed no-child build")
    p.check((report["partition_sha256"], report["trial_sha256"]) == (before, trial),
            "different R2 rehearsal hashes")
    p.check(deploy.checked_ranges(report) == 28 * v.SECTOR and len(report["relative_ranges"]) == 5,
            "different sector set from reviewed R2 rehearsal")
    p.check(p.preflight.digest(root / "after" / p.CORE) == CORE_SHA256,
            "changed staged core")
    image = root / "before.fat"
    p.check(image.stat().st_size == v.LENGTH and not (image.stat().st_mode & 0o222),
            "expected read-only R2 backup")
    with image.open("rb") as stream:
        r.baseline(p.Fat(p.local_reader(stream), 0, v.COUNT))
    return root, report


def main():
    return deploy.main(loader=locate, scope=SCOPE, label="B10 R2", script=__file__,
                       full_readback=True, absent=(r.HELPER,))


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (ValueError, KeyError, TypeError, OSError, EOFError, subprocess.SubprocessError) as error:
        sys.exit("STOP: " + str(error))
