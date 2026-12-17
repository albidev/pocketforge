"""Rehearse B09 on a private copy of the live FAT32 partition. No device output."""
import hashlib
import json
import os
import re
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

import card_plan as p
from card_plan import check, sha

START, COUNT = 2048, 30533632
SECTOR, MIB = 512, 1024**2
LENGTH = COUNT * SECTOR
PRE = {p.XML: p.STOCK[p.XML], p.CSV: p.STOCK[p.CSV]}
POST = {**p.KNOWN, p.CSV: "0f46ac81c201f73b85fdccac29a9fe3d9ffc52cda9ce4b229780463d95c88bc0"}
PROTECTED = {p.CONFIG: p.STOCK[p.CONFIG], p.DT: p.STOCK[p.DT],
             p.LIBC: "e0323ea4296c12076078e08c4994f149d494b7cac4197ae40298149c964d5053"}


def validate_plan(plan, disk):
    meta = json.loads((plan / "plan.json").read_bytes())
    check(meta["disk_at_inspection"] == disk and set(meta["files"]) == set(POST),
          "unexpected plan target or files")
    for path, digest in POST.items():
        check(meta["files"][path] == {"before": PRE.get(path), "after": digest},
              "unexpected manifest " + path)
        for group, expected in (("after", digest), ("before", PRE.get(path))):
            item = plan / group / path
            if expected is not None:
                check(item.resolve() == item and p.preflight.digest(item) == expected,
                      "invalid local plan file " + path)
    p.verify_csv((plan / "before" / p.CSV).read_bytes(), (plan / "after" / p.CSV).read_bytes())


def live_check(disk):
    who = p.identify(disk)
    read = p.card_reader(disk)
    with (p.LAB / "original.img").open("rb") as ref:
        check(p.partition(ref.read(512)) == (START, COUNT), "unexpected factory layout")
        p.inventory(p.local_reader(ref), read)
    return who


def backup(disk, dst):
    # dd inherits a newly created regular file as stdout. No privileged file creation.
    check(re.fullmatch(r"disk[0-9]+", disk), "invalid whole disk")
    check(shutil.disk_usage(dst.parent).free >= LENGTH + 1024*MIB, "need 17 GB free on Mac")
    print("READING 14909 MiB from SanDisk. Ctrl-T on macOS reports progress.", flush=True)
    with dst.open("xb") as out:
        subprocess.run(["/usr/bin/sudo", "-n", "/bin/dd", "if=/dev/r" + disk,
                        "bs=1m", "skip=1", "count=14909"], stdout=out, check=True)
        out.flush()
        os.fsync(out.fileno())
    check(dst.stat().st_size == LENGTH, "incomplete partition backup")
    dst.chmod(0o400)


def copy_files(plan, dest, targets=None):
    # Only the private disposable clone is ever passed to mcopy.
    check(dest.is_file() and not dest.is_symlink() and dest.stat().st_nlink == 1,
          "expected a private regular file")
    for path in (POST if targets is None else targets):
        subprocess.run(["mcopy", "-i", str(dest), "-o", str(plan / "after" / path),
                        "::/" + path], check=True, stdin=subprocess.DEVNULL)


def location(e):
    return p.u16(e, 20) << 16 | p.u16(e, 26)


def directory_files(fs, folder, targets):
    """Preserve unrelated live entries, including their raw long-name records."""
    parent = fs.root
    for part in folder.split("/"):
        entry, = fs.directory(parent)[part.casefold()]
        parent = location(entry)
    contents = fs.directory(parent)
    ignore = set()
    for path in targets:
        item, = contents[Path(path).name.casefold()]
        ignore.add(item)
    data = fs.chain(parent)
    keep, lfn = [], []
    for pos in range(0, len(data), 32):
        e = data[pos:pos+32]
        if e[0] == 0:
            break
        if e[0] == 229:
            lfn.clear()
        elif e[11] == 15:
            lfn.append(e)
        else:
            if e not in ignore:
                keep.extend(lfn)
                keep.append(e)
            lfn.clear()
    return keep


def inspect(stream, sectors, expected, targets=None, protected=None):
    targets = POST if targets is None else targets
    protected = PROTECTED if protected is None else protected
    read = p.local_reader(stream)
    fs = p.Fat(read, 0, sectors)
    for path, digest in protected.items():
        check(sha(fs.file(path)) == digest, "protected file changed " + path)
    # Cache only the ancestors before recording target directory and file extents.
    cubegm = location(fs.directory(fs.root)["cubegm"][0])
    fs.dirs = {fs.root: fs.directory(fs.root), cubegm: fs.directory(cubegm)}
    touched = set()

    def track(lba, count):
        touched.update(range(lba, lba+count))
        return read(lba, count)
    fs.read = track
    dirs = {}
    for folder in sorted({str(Path(path).parent) for path in targets}):
        paths = [path for path in expected if path.startswith(folder + "/")]
        dirs[folder] = directory_files(fs, folder, paths)
    for path in targets:
        if path in expected:
            check(sha(fs.file(path)) == expected[path], "unexpected FAT file " + path)
        else:
            fs.file(path, absent=True)
    return fs, touched, dirs


def allowed_changes(old, new, sectors, scope=None, *, remove=frozenset()):
    pre, post, protected = (PRE, POST, PROTECTED) if scope is None else scope
    targets = pre.keys() | post.keys()
    check(pre.keys() - post.keys() == remove and protected.keys().isdisjoint(targets),
          "invalid change scope")
    b = p.local_reader(old)(0, 1)
    first, a, dirs = inspect(old, sectors, pre, targets, protected)
    second, z, updated = inspect(new, sectors, post, targets, protected)
    check(dirs == updated, "unrelated directory entries changed")
    check(first.other == first.fat and second.other == second.fat,
          "FAT copies differ")
    check(first.base == second.base and first.spc == second.spc, "FAT geometry changed")
    clusters = {(n-first.base)//first.spc + 2 for n in a | z}
    before, after = bytearray(first.fat), bytearray(second.fat)
    for c in clusters:
        # A newly allocated cluster must have been free on the captured card.
        if first.base + (c-2)*first.spc not in a:
            check((p.u32(before, c*4) & 0x0fffffff) == 0, "collision with allocated cluster")
        before[c*4:c*4+4] = after[c*4:c*4+4]
    check(before == after, "unrelated FAT links changed")
    reserved = p.u16(b, 14)
    allowed = a | z | set(range(reserved, first.base))
    info = p.u16(b, 48)
    if 0 < info < reserved:
        original = p.local_reader(old)(info, 1)
        candidate = p.local_reader(new)(info, 1)
        check(original[:488] == candidate[:488] and original[496:] == candidate[496:],
              "unexpected FSInfo changes")
        allowed.add(info)
    return allowed


def compare(old, new, length, allowed):
    """Compare every byte, recording only actually changed 512-byte sectors."""
    old.seek(0)
    new.seek(0)
    base, candidate, changed = hashlib.sha256(), hashlib.sha256(), []
    for offset in range(0, length, 4*MIB):
        n = min(length-offset, 4*MIB)
        a, b = old.read(n), new.read(n)
        check(len(a) == len(b) == n, "short volume comparison")
        base.update(a)
        candidate.update(b)
        if a == b:
            continue
        for pos in range(0, n, SECTOR):
            if a[pos:pos+SECTOR] != b[pos:pos+SECTOR]:
                sector = (offset+pos)//SECTOR
                check(0 < sector < length//SECTOR and sector in allowed,
                      "unexpected change at partition sector " + str(sector))
                changed.append(sector)
                check(len(changed) <= 32768, "change exceeds 16 MiB ceiling")
    check(changed, "empty sector delta")
    return base.hexdigest(), candidate.hexdigest(), changed


def ranges(changed):
    result = []
    for sector in changed:
        if result and sum(result[-1]) == sector:
            result[-1][1] += 1
        else:
            result.append([sector, 1])
    return result


def rehearsal(before, clone, sectors, scope=None, *, remove=frozenset()):
    length = sectors * SECTOR
    check(before.stat().st_size == clone.stat().st_size == length, "unexpected volume size")
    check(not before.samefile(clone) and clone.is_file() and not clone.is_symlink(),
          "expected independent clone")
    with before.open("rb") as old, clone.open("r+b") as new:
        allowed = allowed_changes(old, new, sectors, scope, remove=remove)
        original, candidate, changed = compare(old, new, length, allowed)
        delta = ranges(changed)
        payload = b"".join(p.local_reader(new)(start, count) for start, count in delta)
        patch = clone.parent / "candidate.bin"
        with patch.open("xb") as f:
            check(f.write(payload) == len(payload), "short local patch")
            f.flush()
            os.fsync(f.fileno())
        check(patch.read_bytes() == payload, "local patch readback")
        # Rehearse exact sector restoration on the clone and hash the full result.
        for start, count in delta:
            new.seek(start*SECTOR)
            data = p.local_reader(old)(start, count)
            check(new.write(data) == len(data), "short simulated restore")
        new.flush()
        os.fsync(new.fileno())
        new.seek(0)
        restored = hashlib.sha256()
        for block in iter(lambda: new.read(4*MIB), b""):
            restored.update(block)
        check(restored.hexdigest() == original, "volume rollback mismatch")
    return {"partition_sha256": original, "trial_sha256": candidate,
            "patch_sha256": sha(payload), "changed_sectors": len(changed), "relative_ranges": delta}


def main():
    check(sys.platform == "darwin" and os.geteuid() != 0 and len(sys.argv) == 3,
          "usage: python3 -B volume.py diskN b09-plan.XXXXXXXX as regular macOS user")
    disk, name = sys.argv[1:]
    check(re.fullmatch(r"b09-plan\.[A-Za-z0-9_-]+", name), "invalid plan directory")
    plan = p.LAB / "staging" / name
    check(plan.resolve() == plan and plan.is_dir(), "expected original local plan")
    check(shutil.which("mcopy"), "install mtools on the Mac before capture")
    validate_plan(plan, disk)
    p.identify(disk)
    subprocess.run(["/usr/bin/sudo", "-v"], check=True)
    ident = live_check(disk)
    run = Path(tempfile.mkdtemp(prefix="volume.", dir=plan))
    print("PRIVATE BACKUP", run, flush=True)
    before, clone = run / "before.fat", run / "trial.fat"
    check(p.identify(disk) == ident, "disk changed")
    backup(disk, before)
    check(p.identify(disk) == ident, "disk changed during capture")
    print("[PASS] partition captured. Checking the local copy.", flush=True)
    subprocess.run(["/bin/cp", "-c", str(before), str(clone)], check=True)
    clone.chmod(0o600)
    copy_files(plan, clone)
    report = rehearsal(before, clone, COUNT)
    report.update(plan=name, start_lba=START, sector_count=COUNT, disk_at_inspection=disk)
    with (run / "volume.json").open("x") as f:
        json.dump(report, f, indent=2)
        f.flush()
        os.fsync(f.fileno())
    clone.unlink()
    print("PARTITION SHA256", report["partition_sha256"])
    print("TRIAL SHA256", report["trial_sha256"])
    print("CHANGED SECTORS", report["changed_sectors"], "RANGES", len(report["relative_ranges"]))
    print("[PASS] B09 FAT32 REHEARSAL / EXACT LOCAL RESTORE / NO CARD WRITES")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, KeyError, OSError, subprocess.SubprocessError) as error:
        sys.exit("STOP: " + str(error))
