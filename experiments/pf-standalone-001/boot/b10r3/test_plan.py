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
            with patch.object(plan, "R2", p.sha(old)), \
                 patch.object(r, "PROTECTED", {k:p.sha(b) for k,b in keep.items()}), \
                 patch.dict(r.POST, {r.HELPER:p.sha(pair[r.HELPER])}), \
                 patch.multiple(v, COUNT=size//512, LENGTH=size), \
                 patch.object(plan.preserve, "clone", side_effect=shutil.copyfile):
                with patch.object(plan, "R2", "0"*64), self.assertRaisesRegex(ValueError, "baseline"):
                    plan.rehearse(root, pair, digest, base)
                report = plan.rehearse(root, pair, digest, base)
                self.assertEqual(p.sha(original.read_bytes()), base)
                self.assertGreater(report["changed_sectors"], 0)
                payload = (root / "candidate.bin").read_bytes()
                trial = bytearray(original.read_bytes())
                pos = 0
                for sector, count in report["relative_ranges"]:
                    start, n = sector*512, count*512
                    trial[start:start+n] = payload[pos:pos+n]
                    pos += n
                self.assertEqual(pos, len(payload))
                self.assertEqual(p.sha(trial), report["trial_sha256"])
                fs = p.Fat(lambda i,n: bytes(trial[i*512:(i+n)*512]), 0, v.COUNT)
                for path, data in {**keep, **pair, "FC/Test.sav":b"save"}.items():
                    self.assertEqual(fs.file(path), data)
                run("mcopy", str(root/"input"), "::/"+r.HELPER)
                with self.assertRaisesRegex(ValueError, "existing destination"):
                    plan.rehearse(root, pair, digest, base)


if __name__ == "__main__":
    unittest.main()
