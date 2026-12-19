"""Read the experimental partition after the Quit freeze. No write modes."""
import hashlib
import os
import re
import subprocess
import sys

import trial
from trial import deploy, p, r, v


def scan(stream, backup, delta, report, capture=None):
    """Compare every sector. Only the explicit capture workflow keeps local data."""
    edits = {}
    for start, old, new in delta:
        for i in range(0, len(new), v.SECTOR):
            edits[start * v.SECTOR + i] = new[i:i + v.SECTOR]
    digest = hashlib.sha256()
    inside = outside = 0
    for offset in range(0, v.LENGTH, v.MIB):
        n = min(v.MIB, v.LENGTH - offset)
        actual = stream.read(n)
        expected = bytearray(backup.read(n))
        p.check(len(actual) == len(expected) == n, "short card or backup read")
        digest.update(actual)
        if capture is not None and actual != expected:
            capture.save(offset, actual)
        for pos, data in edits.items():
            if offset <= pos < offset + n:
                expected[pos-offset:pos-offset+v.SECTOR] = data
        if actual == expected:
            continue
        for i in range(0, n, v.SECTOR):
            if actual[i:i+v.SECTOR] != expected[i:i+v.SECTOR]:
                if capture is not None:
                    capture.mark((offset+i)//v.SECTOR, offset+i in edits)
                if offset+i in edits:
                    inside += 1
                else:
                    outside += 1
    value = digest.hexdigest()
    if capture is not None:
        capture.digest = value
    if value == report["trial_sha256"]:
        p.check(not (inside or outside), "inconsistent trial comparison")
        state = "B10 EXACT"
    elif value == report["partition_sha256"]:
        state = "B09 EXACT"
    else:
        state = "CHANGED - DO NOT RESTORE"
    return state, inside, outside


def inspect(disk, run, delta, report, capture=None):
    p.check(re.fullmatch(r"disk[0-9]+", disk), "expected diskN")
    ident = p.identify(disk)
    print("READ ONLY", ident, flush=True)
    subprocess.run(["/usr/bin/sudo", "-v"], check=True)
    p.check(p.identify(disk) == ident, "disk changed")
    with (p.LAB / "original.img").open("rb") as ref:
        r.headers(ref, p.card_reader(disk))
    p.check(p.identify(disk) == ident, "disk changed before scan")
    p.check(v.START * v.SECTOR == v.MIB and v.LENGTH == 14909 * v.MIB, "unexpected layout")
    cmd = ["/usr/bin/sudo", "-n", "/bin/dd", "if=/dev/r"+disk,
           "bs=1m", "skip=1", "count=14909"]
    print("Reading 14909 MiB. Ctrl-T for progress.", flush=True)
    with (run / "before.fat").open("rb") as backup, subprocess.Popen(cmd, stdout=subprocess.PIPE) as proc:
        result = scan(proc.stdout, backup, delta, report, capture)
        p.check(proc.stdout.read(1) == b"" and proc.wait() == 0, "card read failed")
    p.check(p.identify(disk) == ident, "disk changed during scan")
    return result


def main():
    p.check(sys.platform == "darwin" and os.getuid() != 0 and os.geteuid() != 0
            and len(sys.argv) == 5, "usage: check_card.py diskN b10-plan.NAME BACKUP_SHA256 TRIAL_SHA256")
    disk, name, before, trial_hash = sys.argv[1:]
    run, report = trial.locate(name, before, trial_hash)
    print("Checking the private backup and trial locally...", flush=True)
    delta = deploy.verified_delta(run, report, r.SCOPE)
    state, inside, outside = inspect(disk, run, delta, report)
    print("DIFF VS B10 / IN PLAN", inside, "/ OUTSIDE PLAN", outside)
    print("CARD STATE", state)
    print("READ ONLY / NO CARD WRITES")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, KeyError, TypeError, OSError, subprocess.SubprocessError) as error:
        sys.exit("STOP: " + str(error))
