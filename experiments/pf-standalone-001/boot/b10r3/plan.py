"""R3 read-only capture and local FAT32 rehearsal. No physical write command."""
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "b10"))
import preserve
from preserve import check_card, deploy, p, r, v

R2 = "6473d0183ceb138b721186768547ad8f51171c1da44e8168debece285fe4b812"


def artifacts(build, digest):
    p.check(re.fullmatch("[0-9a-f]{64}", digest) and digest not in
            (R2, r.PRE[p.CORE], *r.POST.values()), "expected distinct R3 CI hash")
    marker = build / "stock-ok"
    p.check(marker.resolve() == marker and marker.is_file() and
            marker.read_bytes() == (digest + "\n").encode(), "expected R3 stock ABI check")
    pair = {}
    for path, target in ((p.CORE, digest), (r.HELPER, r.POST[r.HELPER])):
        src = build / Path(path).name
        p.check(src.resolve() == src and p.preflight.digest(src) == target,
                "unexpected R3 file " + path)
        pair[path] = src.read_bytes()
        p.check(p.sha(pair[path]) == target, "file changed while reading")
    return pair


def baseline(fs):
    p.check(fs.fat == fs.other, "FAT copies differ")
    for path, digest in {**r.PROTECTED, p.CORE: R2}.items():
        p.check(p.sha(fs.file(path)) == digest, "expected R2 baseline " + path)
    fs.file(r.HELPER, absent=True)


def rehearse(run, pair, digest, captured_hash):
    before, copy = run / "before.fat", run / "trial.fat"
    with before.open("rb") as stream:
        baseline(p.Fat(p.local_reader(stream), 0, v.COUNT))
    print("[PASS] R2 core, protected files and no helper", flush=True)
    post = {p.CORE: digest, r.HELPER: r.POST[r.HELPER]}
    for path, expected in post.items():
        dest = run / "after" / path
        dest.parent.mkdir(parents=True, exist_ok=True)
        with dest.open("xb") as out:
            out.write(pair[path])
        p.check(p.preflight.digest(dest) == expected, "staged file mismatch")
        print("REPLACE" if path == p.CORE else "ADD", path, expected, flush=True)
    preserve.clone(before, copy)
    v.copy_files(run, copy, post)
    result = v.rehearsal(before, copy, v.COUNT, ({p.CORE: R2}, post, r.PROTECTED))
    p.check(result["partition_sha256"] == captured_hash, "capture changed")
    copy.unlink()
    return result


def main():
    p.check(sys.platform == "darwin" and os.getuid() != 0 and os.geteuid() != 0
            and len(sys.argv) == 4, "usage: plan.py diskN b10-plan.NAME R3_SHA256")
    disk, seed, digest = sys.argv[1:]
    pair = artifacts(HERE / "build", digest)
    p.check(shutil.which("mcopy"), "install mtools before capture")
    # Use the old B09 backup only to reduce APFS space. Read every live byte.
    source, meta = deploy.read_report(seed, "b10-plan")
    p.check(meta["experiment"] == "B10-R1", "unexpected seed")
    p.identify(disk)
    run = Path(tempfile.mkdtemp(prefix="b10r3-plan.", dir=p.LAB / "staging"))
    print("PRIVATE R3 PLAN", run, flush=True)
    partial = run / "partial.fat"
    preserve.clone(source / "before.fat", partial)
    with partial.open("r+b") as output:
        capture = preserve.Capture(output)
        check_card.inspect(disk, source, [], meta, capture)
        capture.verify()
    partial.chmod(0o400)
    partial.rename(run / "before.fat")
    print("[PASS] fresh partition and local SHA256 readback", flush=True)
    report = rehearse(run, pair, digest, capture.digest)
    report.update(experiment="B10-R3-FILE", disk_at_inspection=disk,
                  start_lba=v.START, sector_count=v.COUNT, core_sha256=digest,
                  helper_sha256=r.POST[r.HELPER])
    with (run / "volume.json").open("x") as out:
        json.dump(report, out, indent=2)
        out.flush()
        os.fsync(out.fileno())
    print("PRIVATE R3 PLAN", run)
    print("PARTITION SHA256", report["partition_sha256"])
    print("TRIAL SHA256", report["trial_sha256"])
    print("CHANGED SECTORS", report["changed_sectors"], "RANGES", len(report["relative_ranges"]))
    print("[PASS] B10 R3 FILE ONLY / EXACT LOCAL UNDO / NO CARD WRITES")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, KeyError, TypeError, OSError, subprocess.SubprocessError) as error:
        sys.exit("STOP: " + str(error))
