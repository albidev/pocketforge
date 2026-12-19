"""Private regular files only. No raw device, Docker or elevated commands."""
import io
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

import sandisk as lab
from sandisk import t, p, r, v


class Guard(unittest.TestCase):
    def test_scopes(self):
        for kind, old, new in (("r3-r6", t.R3, t.R6), ("r6-r2", t.R6, t.R2)):
            pre, post, keep = t.scope(kind)
            self.assertEqual(pre[p.CORE], old)
            self.assertEqual(post, {p.CORE:new})
            self.assertEqual(r.HELPER in pre, old == t.R3)
            self.assertTrue(keep.items() >= r.PROTECTED.items())
            self.assertEqual(t.direction("b10"+kind+".test"), kind)
        for name in ("b10r3-plan.x", "b10r6-r3.x", "b10r3-r6../folder", "../x"):
            with self.assertRaises(ValueError):
                t.direction(name)
        with self.assertRaises(ValueError):
            t.scope("r6-r3")
        with self.assertRaises(ValueError):
            lab.seed("../b10r3-plan.x")

    def test_bad_image_or_elf(self):
        with patch.object(subprocess, "check_output", side_effect=["sha256:"+"0"*64, b"wrong"]) as call:
            with self.assertRaisesRegex(ValueError, "different R6"):
                lab.build()
            self.assertIn("none", call.call_args.args[0])
            self.assertNotIn("--device", call.call_args.args[0])
        with patch.object(subprocess, "check_output", return_value="not an ID"):
            with self.assertRaises(ValueError):
                lab.build()

    def test_budget(self):
        report = dict(start_lba=v.START, sector_count=v.COUNT, changed_sectors=50, relative_ranges=[[3,50]])
        t.budget(report)
        for n in (0, 257):
            with self.assertRaises(ValueError):
                t.budget(dict(report, changed_sectors=n, relative_ranges=[[3,n]]))
        with self.assertRaises(ValueError):
            t.budget(dict(report, changed_sectors=33, relative_ranges=[[i*2+1,1] for i in range(33)]))

    def test_plan_default(self):
        with patch.object(lab, "session") as session, patch.object(sys, "argv", ["sandisk.py","b10r3-plan.x"]):
            lab.main()
            session.assert_called_once_with("b10r3-plan.x", "r3-r6", False)

    def test_no_reverse_and_no_disk_change(self):
        with patch.object(sys, "platform", "darwin"), patch.object(t.os, "getuid", return_value=501), \
             patch.object(t.os, "geteuid", return_value=501), patch.object(t, "locate", return_value=(
                 Path("/unused"), {"disk_at_inspection":"disk8"})), patch.object(p,"identify") as identify, \
             patch.object(subprocess,"call") as call, patch.object(sys,"stderr",io.StringIO()):
            args = ["transition.py","disk10","b10r3-r6.x","1"*64,"2"*64]
            for option in ("--restore", "--apply", "--rec"):
                with patch.object(sys,"argv",args+[option]), self.assertRaises(SystemExit):
                    t.main()
            with patch.object(sys,"argv",args+["--recover"]), self.assertRaisesRegex(ValueError,"different disk"):
                t.main()
            identify.assert_not_called()
            call.assert_not_called()

    @unittest.skipUnless(shutil.which("mformat") and shutil.which("mdel"), "requires mtools")
    def test_direct_and_fresh_fallback(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            image = root/"test.fat"
            length = 64*v.MIB
            with image.open("xb") as f:
                f.truncate(length)

            def tool(binary, *args):
                subprocess.run([binary, "-i", str(image), *args], check=True)

            def add(path, data):
                (root/"in").write_bytes(data)
                tool("mcopy", str(root/"in"), "::/"+path)

            tool("mformat", "-F", "::")
            for folder in ("FC","cubegm","cubegm/cores","cubegm/lib","rootfs","rootfs/etc","rootfs/etc/init.d"):
                tool("mmd", "::/"+folder)
            saved = {k:k.encode() for k in t.KEEP}
            old, helper, new, fallback = b"old"*4500, b"helper"*120, b"new"*8000, b"safe"*3100
            for name, content in {**saved,p.CORE:old,r.HELPER:helper}.items():
                add(name, content)
            with patch.multiple(t, R3=p.sha(old), R6=p.sha(new), R2=p.sha(fallback),
                                KEEP={k:p.sha(b) for k,b in saved.items()}), \
                 patch.dict(r.POST, {r.HELPER:p.sha(helper)}), patch.object(p, "LAB", root), \
                 patch.multiple(v, COUNT=length//512, LENGTH=length), \
                 patch.object(t.preserve, "clone", side_effect=shutil.copyfile):
                for kind, core in (("r3-r6", new), ("r6-r2", fallback)):
                    if kind=="r6-r2":
                        add("FC/Game.sav", b"after boot")
                    run=root/"staging"/("b10"+kind+".fake")
                    run.mkdir(mode=0o700,parents=True)
                    captured=run/"current.fat"
                    shutil.copyfile(image, captured)
                    captured.chmod(0o400)
                    before = p.sha(captured.read_bytes())
                    with self.assertRaises(ValueError):
                        lab.rehearse(run,kind,old,before)
                    report=lab.rehearse(run,kind,core,before)
                    self.assertEqual(p.sha(captured.read_bytes()),before)
                    (run/"volume.json").write_text(json.dumps(report))
                    args = (run.name, before, report["trial_sha256"])
                    self.assertEqual(t.locate(*args),(run,report))
                    with self.assertRaises(ValueError):
                        t.locate(run.name, args[2], before)
                    with patch.object(subprocess, "run", side_effect=lambda argv, **_: shutil.copyfile(*argv[-2:])):
                        delta=t.deploy.verified_delta(run,report,t.scope(kind),recovery=True)
                    with image.open("r+b") as f:
                        for sector, original, change in delta:
                            self.assertEqual(p.local_reader(f)(sector,len(original)//512),original)
                            f.seek(sector*512)
                            f.write(change)
                    self.assertEqual(p.sha(image.read_bytes()),args[2])
                    t.inspect(image,{p.CORE:p.sha(core)})
                    (run/"after"/p.CORE).write_bytes(old)
                    with self.assertRaises(ValueError):
                        t.locate(*args)
                with image.open("rb") as f:
                    self.assertEqual(p.Fat(p.local_reader(f),0,v.COUNT).file("FC/Game.sav"),b"after boot")


if __name__ == "__main__":
    unittest.main()
