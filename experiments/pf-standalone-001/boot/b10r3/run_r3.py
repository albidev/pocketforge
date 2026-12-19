"""Keep local verification and guarded rollback. R3 reapplication is blocked."""
import json
import re
import subprocess
import sys

import plan
from plan import deploy, p, r, v

CORE = "9710d91f046e6f75db90bad53375e4d2affe528ed6ef86fb2e1bf0e6f3f0ee0f"
SCOPE = ({p.CORE: plan.R2}, {p.CORE: CORE, r.HELPER: r.POST[r.HELPER]}, r.PROTECTED)
SECTORS, RANGES = 39, 6


def locate(name, before, trial):
    p.check(re.fullmatch(r"b10r3-plan\.[A-Za-z0-9_-]+", name), "invalid R3 plan name")
    p.check(before != trial and all(re.fullmatch("[0-9a-f]{64}", digest)
                                    for digest in (before, trial)), "expected two distinct hashes")
    root = p.LAB / "staging" / name
    p.check(root.is_dir() and root.resolve() == root, "expected private R3 plan")
    for item in (root / "volume.json", root / "before.fat", root / "candidate.bin",
                 root / "after" / p.CORE, root / "after" / r.HELPER):
        p.check(item.resolve() == item and item.is_file() and item.stat().st_nlink == 1,
                "invalid plan file " + item.name)
    manifest = root / "volume.json"
    p.check(manifest.stat().st_size <= 65536, "oversize R3 report")
    report = json.loads(manifest.read_bytes())
    p.check(report["experiment"] == "B10-R3-FILE" and report["core_sha256"] == CORE
            and report["helper_sha256"] == r.POST[r.HELPER], "wrong R3 artifacts")
    p.check((report["partition_sha256"], report["trial_sha256"]) == (before, trial),
            "different R3 rehearsal hashes")
    p.check(deploy.checked_ranges(report) == SECTORS * v.SECTOR and
            len(report["relative_ranges"]) == RANGES, "unexpected R3 sector set")
    for path, digest in SCOPE[1].items():
        p.check(p.preflight.digest(root / "after" / path) == digest, "changed staged " + path)
    image = root / "before.fat"
    p.check(image.stat().st_size == v.LENGTH and not (image.stat().st_mode & 0o222),
            "expected read-only R2 backup")
    with image.open("rb") as stream:
        plan.baseline(p.Fat(p.local_reader(stream), 0, v.COUNT))
    return root, report


def main():
    return deploy.main(loader=locate, scope=SCOPE, label="B10 R3", script=__file__,
                       allow_apply=False, full_readback=True)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (ValueError, KeyError, TypeError, OSError, EOFError, subprocess.SubprocessError) as error:
        sys.exit("STOP: " + str(error))
