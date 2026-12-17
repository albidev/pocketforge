"""B09 volume checks. All I/O is synthetic or mocked."""
import io
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import deploy as d
import card_plan as p
import test_card_plan as fixture
import volume as v


class Volume(unittest.TestCase):
    def test_backup_is_input_only(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(v.subprocess, "run") as call, \
             patch.object(v.shutil, "disk_usage") as usage:
            usage.return_value.free = v.LENGTH * 2
            with patch("builtins.print"), self.assertRaisesRegex(ValueError, "incomplete"):
                v.backup("disk10", Path(tmp) / "snapshot")
            self.assertEqual(call.call_args[0][0],
                             ["/usr/bin/sudo", "-n", "/bin/dd", "if=/dev/rdisk10",
                              "bs=1m", "skip=1", "count=14909"])
            self.assertEqual(call.call_args[1]["stdout"].mode, "xb")
            self.assertEqual(v.LENGTH, 14909 * v.MIB)
            self.assertEqual(v.START * v.SECTOR, v.MIB)

    def test_diff_scope(self):
        base = bytes(4096)
        for offset in (0, 512, 3000):
            trial = bytearray(base)
            trial[offset] = 1
            with self.assertRaisesRegex(ValueError, "unexpected change"):
                v.compare(io.BytesIO(base), io.BytesIO(trial), len(base), {0, 2, 3})
        self.assertEqual(v.ranges([1, 2, 4, 5, 6]), [[1, 2], [4, 3]])

    def test_local_restore(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(v, "allowed_changes", return_value={1,2,4}):
            root = Path(tmp)
            before, clone = root / "before", root / "clone"
            before.write_bytes(bytes(2560))
            changed = b"A"*1024 + bytes(512) + b"B"*512
            clone.write_bytes(bytes(512) + changed)
            report = v.rehearsal(before, clone, 5)
            self.assertEqual(report["relative_ranges"], [[1,2],[4,1]])
            self.assertEqual((root / "candidate.bin").read_bytes(), b"A"*1024 + b"B"*512)
            self.assertEqual(clone.read_bytes(), before.read_bytes())

    def test_fat_inspection(self):
        sectors = fixture.image()
        raw = b"".join(sectors.get(i, bytes(512)) for i in range(2048, 2148))
        protected = {p.DT:p.sha(b"dtb"), p.CONFIG:p.sha(b"cfg"), p.LIBC:p.sha(b"libc")}
        expected = {p.CSV:p.sha(b"row\n"), p.XML:p.sha(b"X"*512+b"end")}
        with patch.object(v, "PROTECTED", protected):
            fs, touched, _ = v.inspect(io.BytesIO(raw), 100, expected)
            self.assertEqual(touched, {5, 6, 9, 11, 13})
            self.assertEqual(fs.base, 3)
            with self.assertRaisesRegex(ValueError, "unexpected FAT file"):
                v.inspect(io.BytesIO(raw), 100, {**expected, p.CSV:"wrong"})

    @unittest.skipUnless(shutil.which("mformat") and shutil.which("mcopy"), "mtools unavailable")
    def test_actual_mtools(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            original, clone = root / "base.fat", root / "trial"
            size = 64 * v.MIB
            with original.open("xb") as f:
                f.truncate(size)
            def run(tool, *args):
                subprocess.run([tool, "-i", str(original), *args], check=True)

            run("mformat", "-F", "::")
            for folder in ("FC", "cubegm", "cubegm/cores", "cubegm/lib"):
                run("mmd", "::/" + folder)
            old = {p.CSV:b"game,example,FC\n"*512, p.XML:b"<files/>"}
            new = {p.CORE:b"A"*12000, p.NES:b"B"*16400,
                   p.XML:b"<files>test</files>", p.CSV:old[p.CSV]+p.ROW+b"\n"}
            protected = {p.DT:b"dtb", p.CONFIG:b"cfg", p.LIBC:b"libc"}
            for path, data in {**old, **protected, "FC/Other.nes":b"untouched"}.items():
                (root/"in").write_bytes(data)
                run("mcopy", str(root/"in"), "::/" + path)
            digests = lambda files: {path:p.sha(data) for path,data in files.items()}
            pre, post = digests(old), digests(new)
            meta = {"disk_at_inspection":"disk10", "files":{}}
            for path, data in new.items():
                dest = root/"after"/path
                dest.parent.mkdir(parents=True, exist_ok=True)
                dest.write_bytes(data)
                if path in old:
                    src = root/"before"/path
                    src.parent.mkdir(parents=True, exist_ok=True)
                    src.write_bytes(old[path])
                meta["files"][path] = {"before":pre.get(path), "after":post[path]}
            (root/"plan.json").write_text(json.dumps(meta))
            shutil.copyfile(original, clone)
            with patch.object(v, "PRE", pre), patch.object(v, "POST", post), \
                 patch.object(v, "PROTECTED", digests(protected)), patch.dict(p.STOCK, pre):
                v.validate_plan(root, "disk10")
                v.copy_files(root, clone)
                report = v.rehearsal(original, clone, size//512)
                self.assertGreater(report["changed_sectors"], 0)
                self.assertEqual(original.read_bytes(), clone.read_bytes())
                report.update(start_lba=2048, sector_count=size//512)
                def copy(argv, **kwargs):
                    shutil.copyfile(*argv[-2:])
                with patch.multiple(v, COUNT=size//512, LENGTH=size), \
                     patch.object(d.subprocess, "run", side_effect=copy):
                    original.rename(root/"before.fat")
                    delta = d.verified_delta(root, report)
                    self.assertEqual(len(delta), len(report["relative_ranges"]))
                (root/"after"/p.CORE).write_bytes(b"bad")
                with self.assertRaisesRegex(ValueError, "invalid local plan"):
                    v.validate_plan(root, "disk10")


if __name__ == "__main__":
    unittest.main()
