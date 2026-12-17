"""Synthetic B09 to B10 upgrade. No block devices or privileged calls."""
import io
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import preserve
import trial as cli
import rehearse as r
from rehearse import p, v
import test_card_plan as fixture


def hashes(files):
    return {path: p.sha(data) for path, data in files.items()}


class Rehearsal(unittest.TestCase):
    def test_fixed_scope_and_pair(self):
        self.assertEqual(set(r.PRE), {p.CORE})
        self.assertEqual(set(r.POST), {p.CORE, r.HELPER})
        self.assertEqual({**r.PROTECTED, **r.PRE}, {**v.PROTECTED, **v.POST})
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            data = {p.CORE: b"core", r.HELPER: b"helper"}
            for path, content in data.items():
                (root / Path(path).name).write_bytes(content)
            with self.assertRaisesRegex(ValueError, "CI artifact"):
                r.artifacts(root)
            with patch.object(r, "POST", hashes(data)):
                self.assertEqual(r.artifacts(root), data)
                (root / "pfb10.elf").write_bytes(b"other")
                with self.assertRaisesRegex(ValueError, "CI artifact"):
                    r.artifacts(root)

    def test_diff_and_restore(self):
        sectors = fixture.image()
        old, new = {"cubegm/cores/old.so": b"B09"}, {"cubegm/cores/old.so": b"B10",
                                                     r.HELPER: b"elf"}
        protected = {p.CSV: b"row\n", p.XML: b"X"*512+b"end",
                     p.DT: b"dtb", p.CONFIG: b"cfg", p.LIBC: b"libc"}
        scope = hashes(old), hashes(new), hashes(protected)
        def add(offset, name, cluster, content):
            entry = fixture.entry(name, cluster, len(content))
            buf = bytearray(sectors[2054])
            buf[offset:offset+32] = entry
            sectors[2054] = bytes(buf)
            for i in [2049, 2050]:
                struct.pack_into("<I", sectors[i], cluster*4, 0x0fffffff)
            sectors[2049+cluster] = content.ljust(512, b"\0")
        def raw():
            return b"".join(sectors.get(i, bytes(512)) for i in range(2048, 2148))
        add(64, b"OLD     SO ", 13, b"B09")
        before = raw()
        add(96, b"PFB10   ELF", 14, b"elf")
        with patch.object(r, "PRE", scope[0]), patch.object(r, "PROTECTED", scope[2]):
            r.baseline(p.Fat(p.local_reader(io.BytesIO(before)), 0, 100))
            with self.assertRaisesRegex(ValueError, "existing destination"):
                r.baseline(p.Fat(p.local_reader(io.BytesIO(raw())), 0, 100))
        sectors[2062] = b"B10".ljust(512, b"\0")
        trial = raw()
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            base, clone = root / "before.fat", root / "trial.fat"
            base.write_bytes(before)
            clone.write_bytes(trial)
            record = v.rehearsal(base, clone, 100, scope)
            self.assertEqual(record["trial_sha256"], p.sha(trial))
            self.assertEqual(clone.read_bytes(), before)
            self.assertEqual(record["changed_sectors"], 5)
            inverse = (scope[1], scope[0], scope[2])
            with self.assertRaisesRegex(ValueError, "invalid change scope"):
                v.allowed_changes(io.BytesIO(trial), io.BytesIO(before), 100, inverse)
            allowed = v.allowed_changes(io.BytesIO(trial), io.BytesIO(before), 100, inverse,
                                        remove={r.HELPER})
            self.assertNotIn(9, allowed)
            record.update(start_lba=2048, sector_count=100)
            engine = cli.deploy
            with patch.multiple(v, COUNT=100, LENGTH=len(before)), \
                 patch.object(subprocess, "run", side_effect=lambda argv, **kw: shutil.copyfile(*argv[-2:])), \
                 tempfile.TemporaryFile(mode="w+") as journal:
                delta = engine.verified_delta(root, record, scope)
                prefix = bytes(2048 * 512)
                device = io.BytesIO(prefix + before)
                for restore, expected in [(False, trial), (True, before)]:
                    edits = engine.verify_live(device, delta, record, restore)
                    engine.transact(device, edits, journal, lambda: None, lambda dev: None)
                    self.assertEqual(device.getvalue(), prefix + expected)
                # Reconstruct the inverse on a separate post-freeze capture.
                recovered = root / "recovery"
                recovered.mkdir()
                current, dest = recovered / "current.fat", recovered / "trial.fat"
                current.write_bytes(trial)
                dest.write_bytes(before)
                inv = v.rehearsal(current, dest, 100, inverse, remove={r.HELPER})
                inv.update(start_lba=2048, sector_count=100)
                reverse = engine.verified_delta(recovered, inv, inverse, recovery=True)
                self.assertEqual(reverse, [(i, new, old) for i, old, new in delta])
                self.assertEqual(current.read_bytes(), trial)
                with self.assertRaisesRegex(ValueError, "digest mismatch"):
                    engine.verified_delta(recovered, dict(inv, trial_sha256="bad"), inverse, recovery=True)
        allowed = v.allowed_changes(io.BytesIO(before), io.BytesIO(trial), 100, scope)
        self.assertNotIn(5, allowed)  # FC directory
        self.assertNotIn(9, allowed)  # FC catalog
        for sector, match in [(9, "protected file"), (6, "unrelated directory"),
                              (1, "FAT copies"), (14, "unexpected FAT file")]:
            altered = bytearray(trial)
            altered[sector*512 + (12 if sector == 6 else 0)] ^= 1
            with self.assertRaisesRegex(ValueError, match):
                v.allowed_changes(io.BytesIO(before), io.BytesIO(altered), 100, scope)

    @unittest.skipUnless(shutil.which("mformat") and shutil.which("mcopy"), "mtools unavailable")
    def test_mtools_upgrade(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            orig, trial = root / "old.fat", root / "trial.fat"
            size = 64 * v.MIB
            with orig.open("xb") as f:
                f.truncate(size)
            def run(tool, *args):
                subprocess.run([tool, "-i", str(orig), *args], check=True)
            run("mformat", "-F", "::")
            for folder in ("FC", "cubegm", "cubegm/cores", "cubegm/lib"):
                run("mmd", "::/" + folder)
            old = {p.CORE: b"A"*14000}
            new = {p.CORE: b"B"*21000, r.HELPER: b"C"*1500}
            protected = {p.CSV: b"test,FC", p.XML: b"<files/>", p.NES: b"fixture",
                         p.CONFIG: b"cfg", p.DT: b"dtb", p.LIBC: b"libc"}
            for path, data in {**old, **protected, "cubegm/cores/Other.so": b"stock"}.items():
                (root / "in").write_bytes(data)
                run("mcopy", str(root / "in"), "::/" + path)
            shutil.copyfile(orig, trial)
            with patch.object(r, "POST", hashes(new)):
                r.stage(root, new)
                v.copy_files(root, trial, r.POST)
                result = v.rehearsal(orig, trial, size//512, (hashes(old), r.POST, hashes(protected)))
                self.assertGreater(result["changed_sectors"], 0)
                self.assertEqual(trial.read_bytes(), orig.read_bytes())
                # Stock files may change after the first launch. Exercise a fresh
                # capture with a private save absent from the B09 backup.
                v.copy_files(root, trial, r.POST)
                (root/"save").write_bytes(b"keep me")
                subprocess.run(["mcopy", "-i", str(trial), str(root/"save"), "::/FC/Test.sav"], check=True)
                target = root/"recovery"
                target.mkdir()
                digest = p.sha(trial.read_bytes())
                copy = lambda a,b: shutil.copyfile(a,b)
                with patch.multiple(v, COUNT=size//512, LENGTH=size), \
                     patch.multiple(r, PRE=hashes(old), PROTECTED=hashes(protected)), \
                     patch.object(preserve, "clone", side_effect=copy):
                    recovery = preserve.rehearse(orig, trial, target, digest)
                self.assertEqual(p.sha(trial.read_bytes()), digest)
                shutil.copyfile(trial, target/"current.fat")
                recovery.update(start_lba=2048, sector_count=size//512)
                with patch.multiple(v, COUNT=size//512, LENGTH=size), \
                     patch.object(subprocess, "run", side_effect=lambda argv, **kw: shutil.copyfile(*argv[-2:])):
                    cli.deploy.verified_delta(target, recovery, (hashes(new), hashes(old), hashes(protected)),
                                              recovery=True)
                self.assertNotEqual(recovery["trial_sha256"], p.sha(orig.read_bytes()))
                image = bytearray(trial.read_bytes())
                payload = (target/"candidate.bin").read_bytes()
                off = 0
                for lba, count in recovery["relative_ranges"]:
                    image[lba*512:(lba+count)*512] = payload[off:off+count*512]
                    off += count*512
                fs = p.Fat(p.local_reader(io.BytesIO(image)), 0, size//512)
                self.assertEqual(fs.file("FC/Test.sav"), b"keep me")
                self.assertEqual(fs.file(p.CORE), old[p.CORE])
                fs.file(r.HELPER, absent=True)


if __name__ == "__main__":
    unittest.main()
