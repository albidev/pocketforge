"""One-way, hash-pinned transitions. Reuse the B09 full-readback recovery engine."""
import json
import os
from pathlib import Path
import re
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "b10"))
import preserve
from preserve import check_card, deploy, p, r, v

R2 = "6473d0183ceb138b721186768547ad8f51171c1da44e8168debece285fe4b812"
R3 = "9710d91f046e6f75db90bad53375e4d2affe528ed6ef86fb2e1bf0e6f3f0ee0f"
R6 = "ab23c5900ee8f31e5c7c683b68c2a2e37cdfeb7c649950ae83ae7cecfeb25191"
KEEP = {
    **r.PROTECTED,
    "cubegm/lib/ld.so.1": "6b9679ae7ae869da0ac4be2e3361b4d68238612f55d57faf3e2fb85fb1ce31bb",
    "rootfs/etc/inittab": "23fe38a970d7a5f575b99893d0cb351a80bd364d7289aebb87e12be7fcaa710e",
    "rootfs/etc/init.d/rcS": "dc1615df9f2012b20b81ffad8e07e16293039ba7fd897854ca3646d6cfea0c0f",
    "rootfs/etc/init.d/rcK": "29f26aa195e47ceaf9b505961f47227675127ce9837ff1b0139a5b49ba43e266",
}


def scope(kind):
    if kind == "r3-r6":
        return ({p.CORE: R3, r.HELPER: r.POST[r.HELPER]}, {p.CORE: R6}, KEEP)
    p.check(kind == "r6-r2", "unsupported transition")
    return ({p.CORE: R6}, {p.CORE: R2}, KEEP)


def inspect(image, expected):
    with image.open("rb") as stream:
        read = p.local_reader(stream)
        p.check(read(0, 1)[16] == 2, "expected two FATs")
        fs = p.Fat(read, 0, v.COUNT)
        p.check(fs.fat == fs.other, "FAT copies differ")
        for path, digest in {**KEEP, **expected}.items():
            p.check(p.sha(fs.file(path)) == digest, "unexpected file " + path)
        if r.HELPER not in expected:
            fs.file(r.HELPER, absent=True)


def regular(file, limit):
    p.check(file.resolve() == file and file.is_file() and file.stat().st_nlink == 1
            and 0 < file.stat().st_size <= limit, "invalid private file " + file.name)


def budget(report):
    size = deploy.checked_ranges(report)
    p.check(size <= 256 * v.SECTOR and len(report["relative_ranges"]) <= 32,
            "unexpected R6 delta size")


def direction(name):
    match = re.fullmatch(r"b10(r3-r6|r6-r2)\.[A-Za-z0-9_-]+", name)
    p.check(match, "expected R6 private transition directory")
    return match.group(1)


def locate(name, before, trial):
    kind = direction(name)
    pre, post, _ = scope(kind)
    p.check(before != trial and all(re.fullmatch("[0-9a-f]{64}", s) for s in (before, trial)),
            "expected two distinct hashes")
    run = p.LAB / "staging" / name
    p.check(run.resolve() == run and run.is_dir() and run.stat().st_uid == os.getuid()
            and not run.stat().st_mode & 0o077, "expected private plan")
    manifest = run / "volume.json"
    regular(manifest, 65536)
    meta = json.loads(manifest.read_bytes())
    p.check(meta["experiment"] == kind and meta["core_sha256"] == post[p.CORE] and
            (meta["partition_sha256"], meta["trial_sha256"]) == (before, trial),
            "different rehearsal or wrong core")
    budget(meta)
    backup = run / "current.fat"
    regular(backup, v.LENGTH)
    p.check(backup.stat().st_size == v.LENGTH and not backup.stat().st_mode & 0o222,
            "expected locked partition capture")
    regular(run / "candidate.bin", 256 * v.SECTOR)
    staged = run / "after" / p.CORE
    regular(staged, 128 * 1024)
    p.check(p.preflight.digest(staged) == post[p.CORE], "staged core changed")
    inspect(backup, pre)
    return run, meta


def main():
    p.check(len(sys.argv) >= 5 and re.fullmatch(r"disk[0-9]+", sys.argv[1]),
            "expected diskN plan backup_hash trial_hash")
    kind = direction(sys.argv[2])
    label = "B10 R2" if kind == "r6-r2" else "B10 R6"
    # Recovery mode permits helper removal, enforces full readback and has
    # no reverse command. A fallback needs a new, verified capture of R6.
    return deploy.main(loader=locate, scope=scope(kind), label=label, script=__file__,
                       recovery=True, absent=(r.HELPER,))


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (ValueError, KeyError, TypeError, OSError, EOFError, subprocess.SubprocessError) as error:
        sys.exit("STOP: " + str(error))
