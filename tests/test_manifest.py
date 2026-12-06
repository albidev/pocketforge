import tempfile
import unittest
import zlib
from pathlib import Path
from pocketforge.cli import verify

class ManifestTests(unittest.TestCase):
    def test_valid_and_modified(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "cubegm").mkdir()
            payload = root / "sample"
            payload.write_bytes(b"test")
            crc = zlib.crc32(b"test") ^ 0xffffffff
            (root / "cubegm/AcXtrnal").write_bytes(bytes(b ^ 0x5a for b in f"sample: 0x{crc:08X}\n".encode()))
            self.assertEqual(verify(root)[0]["status"], "OK")
            payload.write_bytes(b"changed")
            self.assertEqual(verify(root)[0]["status"], "DIFF")
            payload.unlink()
            self.assertEqual(verify(root)[0]["status"], "MISSING")

    def test_traversal(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "cubegm").mkdir()
            (root / "cubegm/AcXtrnal").write_bytes(bytes(b ^ 0x5a for b in b"../outside: 0x00000000\n"))
            with self.assertRaises(ValueError):
                verify(root)
