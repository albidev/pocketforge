"""B10 macOS rehearsal. Only read the card. Modify a private APFS clone."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

import audit  # shares the B09 read-only helpers via the sibling directory
import card_plan as p
from card_plan import check, sha
import volume as v

HELPER = "cubegm/cores/pfb10.elf"
PRE = {p.CORE: v.POST[p.CORE]}
POST = {
    p.CORE: "b9b5ca4ffbc4ecde6af4f8ef44416244ba9f499666d9ca0aa83f6fd3e3a101a8",
    HELPER: "61091ed07ac240f7ce2f2b943b78e4f5dd7972bcabf1da881f3428d366f9a36b",
}
PROTECTED = {**v.PROTECTED, **{k: v.POST[k] for k in (p.XML, p.CSV, p.NES)}}
SCOPE = (PRE, POST, PROTECTED)


def artifacts(build):
    pair = {}
    for path, digest in POST.items():
        src = build / Path(path).name
        check(src.resolve() == src and p.preflight.digest(src) == digest,
              "expected B10 R1 CI artifact " + src.name)
        pair[path] = src.read_bytes()
        check(sha(pair[path]) == digest, "candidate changed while reading")
    return pair


def baseline(fs):
    check(fs.fat == fs.other, "FAT copies differ")
    for path, digest in {**PROTECTED, **PRE}.items():
        check(sha(fs.file(path)) == digest, "expected accepted B09 file " + path)
    fs.file(HELPER, absent=True)


def headers(ref, read):
    source = p.local_reader(ref)
    mbr = source(0, 1)
    check(p.partition(mbr) == (v.START, v.COUNT) and read(0, 1) == mbr,
          "unexpected factory partition or MBR")
    boot = source(v.START, 1)
    check(read(v.START, 1) == boot, "unexpected FAT boot sector")
    return boot


def stage(plan, pair):
    for path, digest in POST.items():
        dest = plan / "after" / path
        dest.parent.mkdir(parents=True, exist_ok=True)
        with dest.open("xb") as out:
            out.write(pair[path])
        check(p.preflight.digest(dest) == digest, "local staging mismatch")
        print("REPLACE" if path in PRE else "ADD", path, digest, flush=True)


def main():
    check(sys.platform == "darwin" and os.getuid() != 0 and os.geteuid() != 0
          and len(sys.argv) == 2, "usage: python3 -B rehearse.py diskN as regular macOS user")
    disk = sys.argv[1]
    staging, ref = p.LAB / "staging", p.LAB / "original.img"
    check(staging.is_dir() and staging.resolve() == staging, "expected local staging directory")
    check(ref.is_file() and ref.resolve() == ref and ref.stat().st_size == p.ORIGINAL,
          "expected original.img")
    check(shutil.which("mcopy"), "install mtools on the Mac before capture")
    pair = artifacts(audit.HERE / "build")
    ident = p.identify(disk)
    print("READ ONLY", ident, flush=True)
    subprocess.run(["/usr/bin/sudo", "-v"], check=True)
    check(p.identify(disk) == ident, "disk changed")
    read = p.card_reader(disk)
    with ref.open("rb") as src:
        boot = headers(src, read)
    baseline(p.Fat(read, v.START, v.COUNT))
    print("[PASS] B09 live core, FC entry, catalogs and stock fingerprints", flush=True)

    plan = Path(tempfile.mkdtemp(prefix="b10-plan.", dir=staging))
    print("PRIVATE PLAN", plan, flush=True)
    stage(plan, pair)
    run = Path(tempfile.mkdtemp(prefix="volume.", dir=plan))
    before, clone = run / "before.fat", run / "trial.fat"
    check(p.identify(disk) == ident, "disk changed before capture")
    v.backup(disk, before)
    check(p.identify(disk) == ident, "disk changed during capture")
    with before.open("rb") as src:
        check(src.read(512) == boot, "backup boot sector mismatch")
        baseline(p.Fat(p.local_reader(src), 0, v.COUNT))
    print("[PASS] captured B09 partition. Rehearsing locally.", flush=True)
    subprocess.run(["/bin/cp", "-c", str(before), str(clone)], check=True)
    check(clone.is_file() and clone.resolve() == clone and not clone.samefile(before),
          "expected independent clone")
    clone.chmod(0o600)
    v.copy_files(plan, clone, POST)
    report = v.rehearsal(before, clone, v.COUNT, SCOPE)
    clone.unlink()
    report.update(plan=plan.name, disk_at_inspection=disk, start_lba=v.START,
                  sector_count=v.COUNT, experiment="B10-R1", before=PRE,
                  after=POST, protected=PROTECTED)
    with (run / "volume.json").open("x") as out:
        json.dump(report, out, indent=2)
        out.flush()
        os.fsync(out.fileno())
    print("PARTITION SHA256", report["partition_sha256"])
    print("TRIAL SHA256", report["trial_sha256"])
    print("CHANGED SECTORS", report["changed_sectors"], "RANGES", len(report["relative_ranges"]))
    print("PRIVATE PLAN", plan)
    print("[PASS] B10 FAT32 REHEARSAL / EXACT LOCAL RESTORE / NO CARD WRITES")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, KeyError, OSError, subprocess.SubprocessError) as error:
        sys.exit("STOP: " + str(error))
