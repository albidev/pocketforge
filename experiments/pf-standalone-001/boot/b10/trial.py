"""B10 R1 only. Use the reviewed partition hashes as independent inputs."""
import re
import subprocess
import sys

import rehearse as r
from rehearse import p, v
import deploy  # B09 shared transaction engine, imported via rehearse and audit


def locate(name, before, trial):
    p.check(all(re.fullmatch(r"[a-f0-9]{64}", s) for s in (before, trial)) and before != trial,
            "supply distinct backup and trial SHA256 from the reviewed rehearsal")
    run, report = deploy.read_report(name, "b10-plan")
    p.check(report["experiment"] == "B10-R1" and report["before"] == r.PRE and
            report["after"] == r.POST and report["protected"] == r.PROTECTED,
            "unexpected B10 plan scope")
    p.check(report["partition_sha256"] == before and report["trial_sha256"] == trial,
            "different rehearsal hashes")
    p.check(deploy.checked_ranges(report) == 41 * v.SECTOR and len(report["relative_ranges"]) == 6,
            "outside reviewed B10 R1 sector budget")
    for path, digest in r.POST.items():
        item = run.parent / "after" / path
        p.check(item.resolve() == item and p.preflight.digest(item) == digest,
                "changed staged file " + path)
    return run, report


def main():
    return deploy.main(loader=locate, scope=r.SCOPE, label="B10", script=__file__, allow_apply=False)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (ValueError, KeyError, TypeError, OSError, EOFError, subprocess.SubprocessError) as error:
        sys.exit("STOP: " + str(error))
