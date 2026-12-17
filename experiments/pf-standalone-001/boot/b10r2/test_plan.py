import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import plan
from plan import p, r, v


class Plan(unittest.TestCase):
    def test_require_control(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            data = b"control"
            digest = p.sha(data)
            core = root / Path(p.CORE).name
            core.write_bytes(data)
            (root/"stock-ok").write_text(digest+"\n")
            self.assertEqual(plan.candidate(root, digest), core)
            for wrong in ("", "b"*64, r.PRE[p.CORE], r.POST[p.CORE]):
                with self.assertRaises(ValueError):
                    plan.candidate(root, wrong)
            (root/"stock-ok").write_text("stale")
            with self.assertRaises(ValueError):
                plan.candidate(root, digest)
            (root/"stock-ok").write_text(digest+"\n")
            os.symlink("missing", root/"pfb10.elf")
            with self.assertRaises(ValueError):
                plan.candidate(root, digest)

    @unittest.skipUnless(shutil.which("mformat") and shutil.which("mcopy"), "mtools unavailable")
    def test_core_only(self):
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
            old = {p.CORE:b"A"*18000}
            keep = {p.CSV:b"catalog", p.XML:b"<files/>", p.NES:b"test",
                    p.CONFIG:b"cfg", p.DT:b"dtb", p.LIBC:b"libc"}
            for path, data in {**old, **keep, "FC/Test.sav":b"keep"}.items():
                (root/"input").write_bytes(data)
                run("mcopy", str(root/"input"), "::/"+path)
            core = root/"new.so"
            core.write_bytes(b"R2"*6400)
            digest = p.sha(core.read_bytes())
            base = p.sha(original.read_bytes())
            hashes = lambda files: {k:p.sha(b) for k,b in files.items()}
            with patch.multiple(r, PRE=hashes(old), PROTECTED=hashes(keep)), \
                 patch.multiple(v, COUNT=size//512, LENGTH=size), \
                 patch.object(plan.preserve, "clone", side_effect=shutil.copyfile):
                result = plan.rehearse(root, core, digest, base)
                self.assertEqual(p.sha(original.read_bytes()), base)
                self.assertGreater(result["changed_sectors"], 0)
                with original.open("rb") as stream:
                    fs = p.Fat(p.local_reader(stream), 0, v.COUNT)
                    self.assertEqual(fs.file("FC/Test.sav"), b"keep")
                run("mcopy", str(core), "::/"+r.HELPER)
                with self.assertRaisesRegex(ValueError, "existing destination"):
                    plan.rehearse(root, core, digest, base)


if __name__ == "__main__":
    unittest.main()
