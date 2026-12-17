"""Read the recovered B09 card and test a core-only change on a private clone."""
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "b10"))
import preserve
from preserve import check_card, deploy, p, r, v


def candidate(build, expected):
    core = build / Path(p.CORE).name
    p.check(re.fullmatch("[0-9a-f]{64}", expected) and expected not in (r.POST[p.CORE], r.PRE[p.CORE]),
            "supply the separate R2 CI digest")
    p.check(core.resolve() == core and p.preflight.digest(core) == expected
            and (build / "stock-ok").read_text() == expected + "\n"
            and not os.path.lexists(build / "pfb10.elf"), "expected audited R2 core only")
    return core


def rehearse(run, core, expected, captured_hash):
    before, copy = run / "before.fat", run / "trial.fat"
    with before.open("rb") as stream:
        r.baseline(p.Fat(p.local_reader(stream), 0, v.COUNT))
    print("[PASS] B09 core, protected files and no helper", flush=True)
    post = {p.CORE: expected}
    stage = run / "after" / p.CORE
    stage.parent.mkdir(parents=True)
    with stage.open("xb") as out:
        out.write(core.read_bytes())
    p.check(p.preflight.digest(stage) == expected, "staged core mismatch")
    preserve.clone(before, copy)
    v.copy_files(run, copy, post)
    with copy.open("rb") as stream:
        p.Fat(p.local_reader(stream), 0, v.COUNT).file(r.HELPER, absent=True)
    result = v.rehearsal(before, copy, v.COUNT, (r.PRE, post, r.PROTECTED))
    p.check(result["partition_sha256"] == captured_hash, "capture changed")
    copy.unlink()
    return result


def main():
    p.check(sys.platform == "darwin" and os.getuid() != 0 and os.geteuid() != 0
            and len(sys.argv) == 4, "usage: plan.py diskN b10-plan.NAME R2_SHA256")
    disk, seed, expected = sys.argv[1:]
    core = candidate(HERE / "build", expected)
    # Only use the old B09 image to save APFS space. Never reuse R1 sector edits.
    source, meta = deploy.read_report(seed, "b10-plan")
    p.check(meta["experiment"] == "B10-R1", "unexpected seed")
    p.identify(disk)
    run = Path(tempfile.mkdtemp(prefix="b10r2-plan.", dir=p.LAB / "staging"))
    print("PRIVATE R2 PLAN", run, flush=True)
    partial = run / "partial.fat"
    preserve.clone(source / "before.fat", partial)
    with partial.open("r+b") as output:
        capture = preserve.Capture(output)
        check_card.inspect(disk, source, [], meta, capture)
        capture.verify()
    partial.chmod(0o400)
    partial.rename(run / "before.fat")
    print("[PASS] fresh partition and local SHA256 readback", flush=True)
    report = rehearse(run, core, expected, capture.digest)
    report.update(experiment="B10-R2-CONTROL", disk_at_inspection=disk,
                  start_lba=v.START, sector_count=v.COUNT, core_sha256=expected)
    with (run / "volume.json").open("x") as out:
        json.dump(report, out, indent=2)
        out.flush()
        os.fsync(out.fileno())
    print("PRIVATE R2 PLAN", run)
    print("PARTITION SHA256", report["partition_sha256"])
    print("TRIAL SHA256", report["trial_sha256"])
    print("CHANGED SECTORS", report["changed_sectors"], "RANGES", len(report["relative_ranges"]))
    print("[PASS] B10 R2 CORE ONLY / EXACT LOCAL UNDO / NO CARD WRITES")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, KeyError, TypeError, OSError, subprocess.SubprocessError) as error:
        sys.exit("STOP: " + str(error))
