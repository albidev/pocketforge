"""Preserve the current FAT32 partition and rehearse B09 on a local clone only."""
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

import check_card
import trial
from trial import deploy, p, r, v


def clone(src, dst):
    p.check(src.is_file() and src.resolve() == src and src.stat().st_size == v.LENGTH,
            "invalid clone source")
    p.check(not dst.exists() and dst.resolve() == dst, "invalid clone destination")
    subprocess.run(["/bin/cp", "-c", str(src), str(dst)], check=True)
    p.check(dst.is_file() and dst.resolve() == dst and dst.stat().st_nlink == 1
            and not dst.samefile(src) and dst.stat().st_size == v.LENGTH, "clone is not independent")
    dst.chmod(0o600)


class Capture:
    def __init__(self, stream):
        self.stream = stream
        self.digest = None
        self.changes = {}

    def save(self, offset, data):
        self.stream.seek(offset)
        p.check(self.stream.write(data) == len(data), "short local capture")

    def mark(self, sector, inside):
        if len(self.changes) < 32768:
            self.changes[sector] = inside

    def verify(self):
        self.stream.flush()
        os.fsync(self.stream.fileno())
        self.stream.seek(0)
        readback = hashlib.sha256()
        for block in iter(lambda: self.stream.read(4*v.MIB), b""):
            readback.update(block)
        p.check(self.digest == readback.hexdigest(), "capture readback failed")


def inventory(stream, changes):
    """Classify by current allocation. Do not list games, saves or private names."""
    read = p.local_reader(stream)
    boot = read(0, 1)
    fs = p.Fat(read, 0, v.COUNT)
    reserved, info = p.u16(boot, 14), p.u16(boot, 48)
    labels = {}
    def region(n):
        if n == 0:
            return "BOOT"
        if n < reserved:
            return "FSINFO" if n == info else "RESERVED"
        if n < fs.base:
            return "FAT"
        return labels.get(n, "OTHER DATA")

    def tracked(start, count):
        for sector in range(start, start+count):
            if sector in changes:
                labels[sector] = label
        return read(start, count)

    fs.read = tracked
    valid = boot[16] == 2 and fs.fat == fs.other
    print("FAT MIRRORS", "MATCH" if valid else "CHECK FAILED")
    label = "DIRECTORY"
    try:
        for folder in ("FC", "cubegm/cores", "cubegm/lib"):
            parent = fs.root
            for part in folder.split("/"):
                entry, = fs.directory(parent)[part.casefold()]
                parent = v.location(entry)
            fs.directory(parent)
        for path, digest in {**r.PROTECTED, **r.POST}.items():
            label = "B10 DATA" if path in r.POST else "PROTECTED DATA"
            ok = p.sha(fs.file(path)) == digest
            print("MATCH" if ok else "CHANGED", path)
            valid &= ok
    finally:
        for inside in (True, False):
            counts = Counter(region(n) for n, flag in changes.items() if flag == inside)
            print("IN PLAN" if inside else "OUTSIDE PLAN", dict(sorted(counts.items())))
    p.check(valid, "FAT mirror or known file mismatch. Preserve capture for review.")


def rehearse(source, captured, target, digest):
    """Replace the core and remove only the helper on an independent clone."""
    with source.open("rb") as stream:
        core = p.Fat(p.local_reader(stream), 0, v.COUNT).file(p.CORE)
    p.check(p.sha(core) == r.PRE[p.CORE], "unexpected B09 source core")
    stage = target / "after" / p.CORE
    stage.parent.mkdir(parents=True)
    with stage.open("xb") as out:
        out.write(core)
    trial_copy = target / "trial.fat"
    clone(captured, trial_copy)
    v.copy_files(target, trial_copy, r.PRE)
    subprocess.run(["mdel", "-i", str(trial_copy), "::/" + r.HELPER],
                   stdin=subprocess.DEVNULL, check=True)
    report = v.rehearsal(captured, trial_copy, v.COUNT, (r.POST, r.PRE, r.PROTECTED),
                         remove={r.HELPER})
    p.check(report["partition_sha256"] == digest, "capture changed during rehearsal")
    trial_copy.unlink()
    return report


def main():
    p.check(sys.platform == "darwin" and os.getuid() != 0 and os.geteuid() != 0
            and len(sys.argv) == 5, "usage: preserve.py diskN b10-plan.NAME BACKUP_SHA256 TRIAL_SHA256")
    disk, name, before, trial_hash = sys.argv[1:]
    run, report = trial.locate(name, before, trial_hash)
    p.identify(disk)
    print("Verifying private B09 backup and B10 trial...", flush=True)
    delta = deploy.verified_delta(run, report, r.SCOPE)
    target = Path(tempfile.mkdtemp(prefix="b10-capture.", dir=p.LAB / "staging"))
    print("PRIVATE CAPTURE", target, flush=True)
    source, partial, captured = run/"before.fat", target/"partial.fat", target/"current.fat"
    clone(source, partial)
    with partial.open("r+b") as output:
        capture = Capture(output)
        _, inside, outside = check_card.inspect(disk, run, delta, report, capture)
        print("Verifying local readback...", flush=True)
        capture.verify()
    partial.chmod(0o400)
    partial.rename(captured)
    print("CURRENT SHA256", capture.digest)
    print("DIFF VS B10 / IN PLAN", inside, "/ OUTSIDE PLAN", outside)
    print("[PASS] PRIVATE PARTITION CAPTURE / NO CARD WRITES", flush=True)
    p.check(inside+outside == len(capture.changes), "too many differences for classification")
    with captured.open("rb") as stream:
        inventory(stream, capture.changes)
    p.check((inside, outside) == (4, 1435), "difference counts changed since triage. Review capture.")
    print("Testing file-level recovery on a second local clone...", flush=True)
    result = rehearse(source, captured, target, capture.digest)
    result.update(source_plan=name, experiment="B10-OFFLINE-RECOVERY", disk_at_inspection=disk,
                  start_lba=v.START, sector_count=v.COUNT)
    with (target/"rehearsal.json").open("x") as out:
        json.dump(result, out, indent=2)
        out.flush()
        os.fsync(out.fileno())
    print("PRIVATE CAPTURE", target)
    print("CURRENT SHA256", capture.digest)
    print("LOCAL B09 SHA256", result["trial_sha256"])
    print("CHANGED SECTORS", result["changed_sectors"], "RANGES", len(result["relative_ranges"]))
    print("[PASS] B09 FILE RECOVERY REHEARSAL / EXACT LOCAL UNDO / NO CARD WRITES")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, KeyError, TypeError, OSError, subprocess.SubprocessError) as error:
        sys.exit("STOP: " + str(error))
