import tempfile
import unittest
from pathlib import Path
from package import prepare, verify
from stage import digest

class PackageTests(unittest.TestCase):
    def test_backup_and_tamper(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            root = base / "sd"
            paths = ["cubegm/cores/config.xml", "cubegm/cores/filelist.xml",
                     "cubegm/cores/libemu_nes.so", "cubegm/AcXtrnal"]
            for name in paths:
                p = root / name
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_bytes(name.encode())
            core = base / "core.so"
            h = bytearray(52)
            h[:6] = b"\x7fELF\x01\x01"
            h[16:20] = b"\x03\x00\x08\x00"
            core.write_bytes(h)
            before = {name: digest(root / name) for name in paths}
            with self.assertRaises(ValueError):
                prepare(root, core, root / "unsafe")
            bundle = base / "bundle"
            manifest = prepare(root, core, bundle)
            self.assertEqual(verify(bundle), manifest)
            self.assertEqual(before, {name: digest(root / name) for name in paths})
            with self.assertRaises(FileExistsError):
                prepare(root, core, bundle)
            (bundle / "original" / paths[0]).write_bytes(b"tampered")
            with self.assertRaises(ValueError):
                verify(bundle)

if __name__ == "__main__":
    unittest.main()
