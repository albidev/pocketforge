"""B09 SanDisk trial. Default is local verification only. No raw image flashing."""
import argparse
import errno
import hashlib
import json
import os
from pathlib import Path
import re
import stat
import subprocess
import sys
import tempfile

import card_plan as p
from card_plan import check, sha
import volume as v


def read_report(name, prefix):
    check(re.fullmatch(re.escape(prefix) + r"\.[A-Za-z0-9_-]+", name), "invalid plan name")
    plan = p.LAB / "staging" / name
    check(plan.is_dir() and plan.resolve() == plan, "invalid local plan path")
    reports = list(plan.glob("volume.*/volume.json"))
    check(len(reports) == 1, "need exactly one completed volume rehearsal")
    run = reports[0].parent
    for filename in ("volume.json", "before.fat", "candidate.bin"):
        path = run / filename
        check(path.is_file() and path.resolve() == path, "invalid " + filename)
    check((run / "volume.json").stat().st_size <= 2*v.MIB, "report too large")
    report = json.loads(reports[0].read_bytes())
    check(report["plan"] == name, "plan mismatch")
    return run, report


def locate(name):
    run, report = read_report(name, "b09-plan")
    v.validate_plan(run.parent, report["disk_at_inspection"])
    return run, report


def checked_ranges(report):
    check((report["start_lba"], report["sector_count"]) == (v.START, v.COUNT),
          "wrong partition")
    total, end = 0, 0
    for sector, count in report["relative_ranges"]:
        check(type(sector) is int and type(count) is int and sector > end and
              count > 0 and sector+count <= v.COUNT, "invalid or overlapping extent")
        end = sector+count
        total += count
    check(0 < total <= 32768 and total == report["changed_sectors"], "sector count mismatch")
    return total*v.SECTOR


def verified_delta(run, report, scope=None, *, recovery=False):
    length = checked_ranges(report)
    patch = run / "candidate.bin"
    backup = run / ("current.fat" if recovery else "before.fat")
    check(patch.stat().st_size == length and backup.stat().st_size == v.LENGTH,
          "local file size mismatch")
    data = patch.read_bytes()
    check(len(data) == length and sha(data) == report["patch_sha256"], "patch digest mismatch")
    delta, pos = [], 0
    # Rebuild the exact trial locally. Do not trust offsets from a JSON file alone.
    with tempfile.TemporaryDirectory(dir=run) as tmp:
        clone = Path(tmp) / "check.fat"
        subprocess.run(["/bin/cp", "-c", str(backup), str(clone)], check=True)
        check(not backup.samefile(clone), "copy is not independent")
        clone.chmod(0o600)
        with backup.open("rb") as old, clone.open("r+b") as new:
            for start, count in report["relative_ranges"]:
                original = p.local_reader(old)(start, count)
                trial = data[pos:pos+len(original)]
                pos += len(original)
                new.seek(start*v.SECTOR)
                check(new.write(trial) == len(trial), "short local write")
                delta.append((start, original, trial))
            new.flush()
            removed = scope[0].keys() - scope[1].keys() if recovery else set()
            allowed = v.allowed_changes(old, new, v.COUNT, scope, remove=removed)
            a, b, changed = v.compare(old, new, v.LENGTH, allowed)
            check(v.ranges(changed) == report["relative_ranges"], "unexpected sector set")
            check(a == report["partition_sha256"] and b == report["trial_sha256"],
                  "backup or trial digest mismatch")
    return delta


def read_at(dev, start, length):
    check(start > 0 and length > 0 and length % v.SECTOR == 0 and
          start*v.SECTOR + length <= v.LENGTH, "outside approved FAT32 data range")
    dev.seek((v.START+start)*v.SECTOR)
    block = dev.read(length)
    check(len(block) == length, "short sector read")
    return block


def pending(dev, delta, restore):
    """Reject third-party changes. Recover a mix of old/new sectors after interruption."""
    edits = []
    for start, old, new in delta:
        check(len(old) == len(new), "invalid delta")
        current = read_at(dev, start, len(old))
        if not restore:
            check(current == old, "changed target sectors, refusing apply")
            edits.append((start, old, new))
        else:
            for i in range(0, len(old), v.SECTOR):
                part = slice(i, i+v.SECTOR)
                check(current[part] in (old[part], new[part]),
                      "unexpected data in trial sectors, preserve card for recovery")
            if current != old:
                edits.append((start, current, old))
    return edits


def verify_live(dev, delta, report, restore):
    # For rollback, normalize only individually checked old/trial sectors in RAM.
    # This rejects unrelated changes (including saves) anywhere else on the card's FAT.
    edits = pending(dev, delta, restore)
    digest = hashlib.sha256()
    previous = -1
    for offset in range(0, v.LENGTH, v.MIB):
        n = min(v.MIB, v.LENGTH-offset)
        dev.seek(v.START*v.SECTOR + offset)
        block = bytearray(dev.read(n))
        check(len(block) == n, "short live partition read")
        if restore:
            for sector, current, original in edits:
                start = sector*v.SECTOR
                lo, hi = max(start, offset), min(start+len(current), offset+n)
                if hi > lo:
                    check(block[lo-offset:hi-offset] == current[lo-start:hi-start],
                          "sector changed during verification")
                    block[lo-offset:hi-offset] = original[lo-start:hi-start]
        digest.update(block)
        progress = (offset+n)*10//v.LENGTH
        if progress != previous:
            print("SanDisk verification", progress*10, "%", flush=True)
            previous = progress
    check(digest.hexdigest() == report["partition_sha256"],
          "live partition differs outside the plan. No write. Preserve current data.")
    check(edits, "nothing to restore")
    return edits


def sync_device(dev):
    dev.flush()
    try:
        os.fsync(dev.fileno())
    except OSError as exc:
        if exc.errno not in (errno.EINVAL, errno.ENOTSUP):
            raise
        os.sync()


def transact(dev, edits, journal, guard, sync=sync_device):
    def record(line):
        journal.write(line+"\n")
        journal.flush()
        os.fsync(journal.fileno())

    guard()
    for start, before, after in edits:
        check(len(before) == len(after) and read_at(dev, start, len(before)) == before,
              "pre-write verification failed")
    record("BEGIN")
    for start, before, after in edits:
        check(read_at(dev, start, len(before)) == before, "sector changed before write")
        record("PENDING %d %d %s %s" % (start, len(after)//v.SECTOR, sha(before), sha(after)))
        dev.seek((v.START+start)*v.SECTOR)
        check(dev.write(after) == len(after), "short device write")
        record("WRITTEN %d" % start)
    sync(dev)
    guard()
    for start, _, after in edits:
        check(read_at(dev, start, len(after)) == after, "device readback failed")
    record("READBACK OK")


def confirm(action, disk, label="B09"):
    phrase = " ".join((action.upper(), label, disk))
    check(sys.stdin.isatty() and input("Type " + phrase + " to write this SanDisk: ") == phrase,
          "cancelled without writing")


# Only the fixed open operation needs elevated privileges. Never run repo
# modules as root. Hold one character-device descriptor until verification.
OPEN_DEVICE = r"""
import os, re, stat, sys
disk, exe, script, mode, plan, *pins = sys.argv[1:]
uid, gid = int(os.environ["SUDO_UID"]), int(os.environ["SUDO_GID"])
if uid <= 0 or gid <= 0 or not re.fullmatch(r"disk[0-9]+", disk):
    sys.exit("STOP invalid caller or disk")
fd = os.open("/dev/r"+disk, os.O_RDWR | os.O_NOFOLLOW)
if not stat.S_ISCHR(os.fstat(fd).st_mode):
    sys.exit("STOP not a raw device")
os.setgroups([gid])
os.setgid(gid)
os.setuid(uid)
if os.getuid() != uid or os.geteuid() != uid:
    sys.exit("STOP could not drop privileges")
import pwd
os.environ["HOME"] = pwd.getpwuid(uid).pw_dir
os.set_inheritable(fd, True)
os.execv(exe, [exe, "-B", script, disk, plan, *pins, mode, "--fd", str(fd)])
"""


def verify_recovered(dev, expected, *, result="RECOVERED"):
    print("Reading back the complete partition...", flush=True)
    digest = hashlib.sha256()
    dev.seek(v.START * v.SECTOR)
    for offset in range(0, v.LENGTH, v.MIB):
        n = min(v.MIB, v.LENGTH - offset)
        block = dev.read(n)
        check(len(block) == n, "short partition readback")
        digest.update(block)
    check(digest.hexdigest() == expected, "partition SHA256 mismatch")
    print("[PASS]", result, "SHA256", expected, flush=True)


def device_session(dev, disk, run, report, delta, restore, *, scope=None, label="B09", recovery=False,
                   full_readback=False, absent=()):
    check(not (recovery and restore), "recovery cannot reinstall the failed trial")
    pre, post, protected = (v.PRE, v.POST, v.PROTECTED) if scope is None else scope
    who = p.identify(disk)
    node = "/dev/r" + disk
    def guard():
        actual = os.fstat(dev.fileno())
        check(stat.S_ISCHR(actual.st_mode) and os.path.samestat(actual, os.stat(node))
              and actual.st_rdev == os.stat(node).st_rdev and p.identify(disk) == who,
              "device identity changed")

    guard()
    with (p.LAB / "original.img").open("rb") as src:
        mbr = src.read(512)
    check(p.partition(mbr) == (v.START, v.COUNT) and p.local_reader(dev)(0, 1) == mbr,
          "different factory MBR")
    edits = verify_live(dev, delta, report, restore)
    guard()
    action = "recover" if recovery else ("restore" if restore else "apply")
    name = run.name if recovery or full_readback else run.parent.name
    print("[PASS] verified target", who, "plan", name, flush=True)
    print("Sectors to write", sum(len(e[2])//512 for e in edits), "ranges", len(edits))
    backup = run / ("current.fat" if recovery else "before.fat")
    print("Backup", backup, "SHA256", report["partition_sha256"])
    print(label, "file changes plus FAT metadata")
    source, expected = (post, pre) if restore else (pre, post)
    for path in sorted(source.keys() | expected.keys()):
        verb = "REMOVE" if path not in expected else ("REPLACE" if path in source else "ADD")
        print(verb, path)
    print("Do not remove the card or interrupt writes. A failed write can corrupt FAT32.")
    confirm(action, disk, label)
    with tempfile.NamedTemporaryFile(mode="w", dir=run, prefix=action+"-", delete=False) as journal:
        print("PRIVATE JOURNAL", journal.name, flush=True)
        journal.write(action+" "+disk+" "+report["patch_sha256"]+"\n")
        try:
            # Write higher data ranges before the low FAT and FSInfo sectors.
            transact(dev, list(reversed(edits)), journal, guard)
            dev.seek(v.START*v.SECTOR)
            fs = p.Fat(p.local_reader(dev), v.START, v.COUNT)
            for path, digest in {**protected, **expected}.items():
                check(sha(fs.file(path)) == digest, "live verification failed " + path)
            for path in (source.keys() - expected.keys()) | set(absent):
                fs.file(path, absent=True)
            if recovery or full_readback:
                check(fs.fat == fs.other, "FAT mirrors differ after write")
                final_digest = report["partition_sha256" if restore else "trial_sha256"]
                verify_recovered(dev, final_digest, result="RECOVERED" if recovery else "PARTITION")
                journal.write("PARTITION OK " + final_digest + "\n")
                journal.flush()
                os.fsync(journal.fileno())
            guard()
        except BaseException:
            print("STOP: do not boot. Keep the backup and journal. Do not retry or force a restore.")
            raise


def main(*, loader=locate, scope=None, label="B09", script=__file__, allow_apply=True, recovery=False,
         full_readback=False, absent=()):
    parser = argparse.ArgumentParser(description=label + " SanDisk trial. Default is local verification only.")
    parser.add_argument("disk")
    parser.add_argument("plan")
    if scope is not None:
        parser.add_argument("pins", nargs=2, metavar="SHA256", help="backup and trial digests from rehearsal")
    if recovery or full_readback:
        parser.allow_abbrev = False
    if recovery:
        parser.set_defaults(restore=False)
        parser.add_argument("--recover", dest="apply", action="store_true")
    else:
        mode = parser.add_mutually_exclusive_group()
        mode.add_argument("--apply", action="store_true")
        mode.add_argument("--restore", action="store_true")
    parser.add_argument("--fd", type=int, help=argparse.SUPPRESS)
    args = parser.parse_args()
    check(allow_apply or not args.apply, label + " apply blocked after physical Quit freeze")
    disk = args.disk
    check(sys.platform == "darwin" and os.getuid() != 0 and os.geteuid() != 0,
          "use normal macOS user, not sudo")
    check(re.fullmatch(r"disk[0-9]+", disk), "expected whole disk ID")
    pins = getattr(args, "pins", [])
    run, report = loader(args.plan, *pins)
    check(args.restore or disk == report["disk_at_inspection"], "different disk from rehearsal")
    if args.fd is None and (args.apply or args.restore):
        print("Selected USB", p.identify(disk), flush=True)
        check(sys.stdin.isatty(), "an interactive terminal is required")
        # macOS authorizes raw device access here. A second, target-specific
        # confirmation is still required before the first sector can change.
        flag = "--recover" if recovery else ("--apply" if args.apply else "--restore")
        return subprocess.call(["/usr/bin/sudo", "/usr/bin/python3", "-I", "-S", "-c",
                                OPEN_DEVICE, disk, sys.executable, str(Path(script).resolve()),
                                flag, args.plan, *pins])
    print("Checking backup, local trial and permitted sector set...", flush=True)
    delta = verified_delta(run, report, scope, recovery=True) if recovery else verified_delta(run, report, scope)
    print("[PASS] trial", report["trial_sha256"], flush=True)
    if not (args.apply or args.restore):
        print("[PASS] local verification only / no device access")
        return 0
    check(args.fd is not None and args.fd >= 3, "missing device descriptor")
    with os.fdopen(args.fd, "r+b", buffering=0) as dev:
        device_session(dev, disk, run, report, delta, args.restore, scope=scope, label=label,
                       recovery=recovery, full_readback=full_readback, absent=absent)
    p.identify(disk)
    subprocess.run(["/usr/sbin/diskutil", "eject", "/dev/"+disk], check=True)
    result = "RECOVERED" if recovery else ("RESTORED" if args.restore else "APPLIED")
    print("[PASS]", label, result, "/ VERIFIED / EJECTED")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (ValueError, KeyError, TypeError, OSError, EOFError, subprocess.SubprocessError) as error:
        sys.exit("STOP: " + str(error))
