import tempfile
import unittest
from pathlib import Path
from stage import plan, digest

class StageTests(unittest.TestCase):
    def test_plan_and_rejection(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp) / "sd"
            paths = ["cubegm/cores/config.xml", "cubegm/cores/filelist.xml",
                     "cubegm/cores/libemu_nes.so", "cubegm/AcXtrnal"]
            for name in paths:
                p = root / name
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_bytes(name.encode())
            core = Path(tmp) / "candidate.so"
            header = bytearray(52)
            header[:6] = b"\x7fELF\x01\x01"
            header[16:20] = b"\x03\x00\x08\x00"
            core.write_bytes(header)
            before = {name: digest(root / name) for name in paths}
            result = plan(root, core)
            self.assertEqual(result["original_sha256"], before)
            self.assertEqual(result["mode"], "read-only")
            self.assertEqual(before, {name: digest(root / name) for name in paths})
            core.write_bytes(b"invalid")
            with self.assertRaises(ValueError):
                plan(root, core)
            core.write_bytes(header)
            (root / paths[0]).unlink()
            with self.assertRaises(OSError):
                plan(root, core)

if __name__ == "__main__":
    unittest.main()
