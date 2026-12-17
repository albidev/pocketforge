import io
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import plan
from plan import p, r, v


class Plan(unittest.TestCase):
    def test_require_audited_pair(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            core, helper = root / Path(p.CORE).name, root / Path(r.HELPER).name
            pair = {p.CORE: b"new", r.HELPER: b"fixture"}
            core.write_bytes(pair[p.CORE])
            helper.write_bytes(pair[r.HELPER])
            digest = p.sha(pair[p.CORE])
            with patch.dict(r.POST, {r.HELPER: p.sha(pair[r.HELPER])}):
                with self.assertRaises(ValueError):
                    plan.artifacts(root, digest)
                (root / "stock-ok").write_text(digest + "\n")
                self.assertEqual(plan.artifacts(root, digest), pair)
                for bad in ("", plan.R2, r.POST[p.CORE], r.PRE[p.CORE], r.POST[r.HELPER]):
                    with self.assertRaises(ValueError):
                        plan.artifacts(root, bad)
                for path in (core, helper):
                    data = path.read_bytes()
                    path.write_bytes(data + b"x")
                    with self.assertRaises(ValueError):
                        plan.artifacts(root, digest)
                    path.write_bytes(data)
                helper.unlink()
                helper.symlink_to(core)
                with self.assertRaises(ValueError):
                    plan.artifacts(root, digest)

    def test_imports(self):
        def audit(names):
            lines = "".join(f"1: 0 0 FUNC GLOBAL DEFAULT UND {name}@GLIBC_2.0\n"
                            for name in names)
            return subprocess.run(["awk", "-f", "imports.awk"], text=True,
                                  input=lines, stdout=subprocess.PIPE).returncode
        allowed = ["getpid", "open", "read", "close", "memcmp"]
        self.assertEqual(audit(allowed), 0)
        self.assertNotEqual(audit(allowed[:-1]), 0)
        for name in ("write", "fork", "execve", "waitpid", "sigaction", "system"):
            self.assertNotEqual(audit(allowed + [name]), 0)

    @unittest.skipUnless(shutil.which("mformat") and shutil.which("mcopy"), "mtools unavailable")
    def test_r2_to_file_control(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            original = root / "before.fat"
            size = 64 * v.MIB
            with original.open("xb") as f:
                f.truncate(size)

            def run(tool, *args):
                subprocess.run([tool, "-i", str(original), *args], check=True)

            run("mformat", "-F", "::")
            for folder in ("FC", "cubegm", "cubegm/cores", "cubegm/lib"):
                run("mmd", "::/" + folder)
            old = b"R2"*6400
            keep = {p.CSV:b"catalog", p.XML:b"<files/>", p.NES:b"test",
                    p.CONFIG:b"cfg", p.DT:b"dtb", p.LIBC:b"libc"}
            for path, data in {p.CORE:old, **keep, "FC/Test.sav":b"save"}.items():
                (root/"input").write_bytes(data)
                run("mcopy", str(root/"input"), "::/"+path)
            pair = {p.CORE:b"R3"*7500, r.HELPER:b"fixture"*128}
            digest = p.sha(pair[p.CORE])
            base = p.sha(original.read_bytes())
            keep_hashes = {k:p.sha(b) for k,b in keep.items()}
            with patch.object(plan, "R2", p.sha(old)), \
                 patch.object(r, "PROTECTED", keep_hashes), \
                 patch.dict(r.POST, {r.HELPER:p.sha(pair[r.HELPER])}), \
                 patch.multiple(v, COUNT=size//512, LENGTH=size), \
                 patch.object(plan.preserve, "clone", side_effect=shutil.copyfile):
                with patch.object(plan, "R2", "0"*64), self.assertRaisesRegex(ValueError, "baseline"):
                    plan.rehearse(root, pair, digest, base)
                report = plan.rehearse(root, pair, digest, base)
                self.assertEqual(p.sha(original.read_bytes()), base)
                self.assertGreater(report["changed_sectors"], 0)
                report.update(start_lba=v.START, sector_count=v.COUNT)
                scope = ({p.CORE:plan.R2}, {p.CORE:digest, r.HELPER:r.POST[r.HELPER]}, keep_hashes)
                with patch.object(subprocess, "run", side_effect=lambda argv, **kw: shutil.copyfile(*argv[-2:])):
                    delta = plan.deploy.verified_delta(root, report, scope)
                prefix = bytes(v.START * v.SECTOR)
                dev = io.BytesIO(prefix + original.read_bytes())
                with tempfile.TemporaryFile(mode="w+") as log:
                    for restore, target in ((False, report["trial_sha256"]), (True, base)):
                        edits = plan.deploy.verify_live(dev, delta, report, restore)
                        plan.deploy.transact(dev, edits, log, lambda: None, lambda device: None)
                        plan.deploy.verify_recovered(dev, target, result="PARTITION")
                        fs = p.Fat(p.local_reader(dev), v.START, v.COUNT)
                        self.assertEqual(fs.fat, fs.other)
                        expected = {p.CORE:old} if restore else pair
                        for path, data in {**keep, **expected, "FC/Test.sav":b"save"}.items():
                            self.assertEqual(fs.file(path), data)
                        if restore:
                            fs.file(r.HELPER, absent=True)
                        else:
                            # A new byte outside the trial must block the old rollback.
                            dev.seek(len(prefix))
                            first = dev.read(1)
                            dev.seek(len(prefix))
                            dev.write(bytes([first[0] ^ 1]))
                            with self.assertRaisesRegex(ValueError, "outside the plan"):
                                plan.deploy.verify_live(dev, delta, report, True)
                            dev.seek(len(prefix))
                            dev.write(first)
                run("mcopy", str(root/"input"), "::/"+r.HELPER)
                with self.assertRaisesRegex(ValueError, "existing destination"):
                    plan.rehearse(root, pair, digest, base)


if __name__ == "__main__":
    unittest.main()
