"""One interactive session. Capture and exact local undo always precede a write."""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

import transition as t
from transition import p, r, v

SEED_HASH = "af49d71efdea85c15c7acee12d0deb24a2152e772f5c14fa236b468e84b2d122"


def build():
    repo = t.HERE.parents[3]
    tool = subprocess.check_output(["docker", "build", "--quiet", str(repo/"toolchain")],
                                   text=True).strip().splitlines()[-1]
    p.check(re.fullmatch("sha256:[0-9a-f]{64}", tool), "expected local toolchain")
    # Only emit the tested ELF on stdout. All build output remains in tmpfs.
    core = subprocess.check_output([
        "docker", "run", "--rm", "--network", "none", "--cap-drop", "ALL",
        "--security-opt", "no-new-privileges", "--read-only",
        "--tmpfs", "/tmp:rw,size=128m", "--tmpfs", "/out:rw,exec,size=64m",
        "-v", f"{repo}:/work:ro", "-w", "/work/" + str(t.HERE.relative_to(repo)),
        tool, "sh", "-ec", "sh check.sh candidate >&2 && cat /out/r6.so"])
    p.check(p.sha(core) == t.R6, "different R6 build from CI and stock preflight")
    print("[PASS] exact R6 core", t.R6, flush=True)
    return core


def seed(name):
    p.check(re.fullmatch(r"b10r3-plan\.[A-Za-z0-9_-]+", name), "expected private R3 plan")
    root = p.LAB / "staging" / name
    image = root / "before.fat"
    t.regular(image, v.LENGTH)
    p.check(image.stat().st_size == v.LENGTH and not image.stat().st_mode & 0o222,
            "expected original read-only R2 backup")
    t.regular(root/"volume.json", 65536)
    info = json.loads((root/"volume.json").read_bytes())
    p.check(info["experiment"] == "B10-R3-FILE" and info["partition_sha256"] == SEED_HASH
            and info["core_sha256"] == t.R3, "different seed")
    with image.open("rb") as f:
        saved = p.Fat(p.local_reader(f), 0, v.COUNT).file(p.CORE)
    p.check(p.sha(saved) == t.R2, "cannot verify safe R2 fallback core")
    return root, info, saved


def capture(disk, run, source, info):
    # APFS seed conserves local space only. The existing scanner streams
    # every byte from the selected device and verifies the local result.
    partial = run/"partial.fat"
    t.preserve.clone(source/"before.fat", partial)
    with partial.open("r+b") as output:
        current = t.preserve.Capture(output)
        t.check_card.inspect(disk, source, [], info, current)
        current.verify()
    partial.chmod(0o400)
    partial.rename(run/"current.fat")
    print("[PASS] fresh private partition and readback", current.digest, flush=True)
    return current.digest


def rehearse(run, kind, core, captured):
    before, copy = run/"current.fat", run/"trial.fat"
    pre, post, keep = t.scope(kind)
    p.check(p.sha(core) == post[p.CORE], "unexpected candidate")
    t.inspect(before, pre)
    stage = run/"after"/p.CORE
    stage.parent.mkdir(parents=True)
    with stage.open("xb") as f:
        f.write(core)
        f.flush()
        os.fsync(f.fileno())
    p.check(p.preflight.digest(stage) == post[p.CORE], "staging failed")
    t.preserve.clone(before, copy)
    v.copy_files(run, copy, post)
    if r.HELPER in pre:
        subprocess.run(["mdel", "-i", str(copy), "::/"+r.HELPER],
                       check=True, stdin=subprocess.DEVNULL)
    t.inspect(copy, post)
    report = v.rehearsal(before, copy, v.COUNT, (pre, post, keep), remove=pre.keys()-post.keys())
    p.check(report["partition_sha256"] == captured, "capture changed")
    report.update(experiment=kind, start_lba=v.START, sector_count=v.COUNT,
                  core_sha256=post[p.CORE])
    t.budget(report)
    copy.unlink()
    return report


def session(name, kind, write):
    p.check(sys.platform == "darwin" and os.getuid() != 0 and os.geteuid() != 0
            and sys.stdin.isatty(), "run in a normal Mac terminal")
    p.check(shutil.which("mcopy") and shutil.which("mdel"), "mtools required")
    image = p.LAB/"original.img"
    p.check(image.resolve() == image and image.is_file() and image.stat().st_size == p.ORIGINAL,
            "expected regular factory image")
    source, info, safe = seed(name)
    core = build() if kind == "r3-r6" else safe
    print("Only the experimental 31.9 GB SanDisk, no original media.", flush=True)
    subprocess.run(["/usr/sbin/diskutil", "list", "external", "physical"], check=True)
    disk = input("Select the SanDisk whole disk (diskN) > ").strip()
    who = p.identify(disk)
    run = Path(tempfile.mkdtemp(prefix="b10"+kind+".", dir=p.LAB/"staging"))
    print("PRIVATE PLAN", run, flush=True)
    digest = capture(disk, run, source, info)
    print("Checking protected files and rehearsing on a local clone...", flush=True)
    report = rehearse(run, kind, core, digest)
    report.update(disk_at_inspection=disk)
    with (run/"volume.json").open("x") as f:
        json.dump(report, f, indent=2)
        f.flush()
        os.fsync(f.fileno())
    print("PRIVATE PLAN", run)
    print("PARTITION SHA256", digest)
    print("TRIAL SHA256", report["trial_sha256"])
    print("CHANGED SECTORS", report["changed_sectors"], "RANGES", len(report["relative_ranges"]))
    print("[PASS]", kind, "EXACT LOCAL UNDO / NO CARD WRITES YET", flush=True)
    if not write:
        return 0
    p.check(p.identify(disk) == who, "device changed")
    # The child reconstructs and checks the trial, compares the full live
    # partition and asks for a typed disk-specific confirmation before writing.
    return subprocess.call([sys.executable, "-B", str(t.HERE/"transition.py"),
                            disk, run.name, digest, report["trial_sha256"], "--recover"])


def main():
    parser = argparse.ArgumentParser(allow_abbrev=False)
    parser.add_argument("seed", help="existing b10r3-plan.NAME, used only for a local clone and R2 core")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--install", action="store_true", help="R3 to R6 after confirmation")
    mode.add_argument("--fallback", action="store_true", help="fresh R6 to R2 after confirmation")
    args = parser.parse_args()
    return session(args.seed, "r6-r2" if args.fallback else "r3-r6", args.install or args.fallback)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (ValueError, KeyError, TypeError, IndexError, OSError, EOFError, subprocess.SubprocessError) as error:
        sys.exit("STOP: " + str(error))
