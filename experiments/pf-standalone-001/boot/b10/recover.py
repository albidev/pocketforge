"""Reconstruct B09 from the post-freeze capture. Default to local verification."""
import json
import re
import subprocess
import sys

from trial import deploy, p, r, v

SCOPE = (r.POST, r.PRE, r.PROTECTED)


def locate(name, current, recovered):
    p.check(re.fullmatch(r"b10-capture\.[A-Za-z0-9_-]+", name), "invalid private capture name")
    p.check(current != recovered and all(re.fullmatch("[0-9a-f]{64}", digest)
                                        for digest in (current, recovered)), "expected two distinct hashes")
    root = p.LAB / "staging" / name
    p.check(root.is_dir() and root.resolve() == root, "expected private capture directory")
    for filename in ("rehearsal.json", "current.fat", "candidate.bin"):
        item = root / filename
        p.check(item.resolve() == item and item.is_file() and item.stat().st_nlink == 1,
                "invalid capture file " + filename)
    manifest = root / "rehearsal.json"
    p.check(manifest.stat().st_size <= 65536, "oversize recovery report")
    report = json.loads(manifest.read_bytes())
    p.check(report["experiment"] == "B10-OFFLINE-RECOVERY" and
            re.fullmatch(r"b10-plan\.[A-Za-z0-9_-]+", report["source_plan"]),
            "unexpected recovery source")
    p.check((report["partition_sha256"], report["trial_sha256"]) == (current, recovered),
            "different current or recovered partition hash")
    p.check(deploy.checked_ranges(report) == 37 * v.SECTOR and len(report["relative_ranges"]) == 5,
            "different sector set from reviewed recovery")
    p.check(not root.joinpath("current.fat").stat().st_mode & 0o222, "expected read-only capture")
    return root, report


def main():
    return deploy.main(loader=locate, scope=SCOPE, label="B09", script=__file__, recovery=True)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (ValueError, KeyError, TypeError, OSError, EOFError, subprocess.SubprocessError) as error:
        sys.exit("STOP: " + str(error))
