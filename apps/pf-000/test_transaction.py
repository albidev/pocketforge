import tempfile
import unittest
from pathlib import Path
from package import prepare
from lab_transaction import Lab, CORE, ROM, CONFIG, FILES

class TransactionTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        base = Path(self.temp.name)
        root = base / "source"
        for rel, data in {
            CONFIG: b'<core><emucore name="NES" file="libemu_nes.so"/></core>',
            FILES: b'<file name="FC/example.nes" core="libemu_nes.so"/>',
            "cubegm/cores/libemu_nes.so": b"stock",
            "cubegm/AcXtrnal": b"manifest",
        }.items():
            p = root / rel
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_bytes(data)
        h = bytearray(52)
        h[:6] = b"\x7fELF\x01\x01"
        h[16:20] = b"\x03\x00\x08\x00"
        core = base / "core.so"
        core.write_bytes(h)
        self.bundle = base / "bundle"
        prepare(root, core, self.bundle)

    def test_interruptions(self):
        for boundary in (None, 1, 2, 3, 4):
            with self.subTest(boundary=boundary):
                lab = Lab(self.bundle)
                try:
                    if boundary is None:
                        lab.activate()
                        for rel, data in lab.new.items():
                            self.assertEqual((lab.root / rel).read_bytes(), data)
                    else:
                        with self.assertRaises(InterruptedError):
                            lab.activate(boundary)
                    lab.rollback()
                    lab.rollback()
                    for rel, data in lab.original.items():
                        self.assertEqual((lab.root / rel).read_bytes(), data)
                    self.assertFalse((lab.root / CORE).exists())
                    self.assertFalse((lab.root / ROM).exists())
                finally:
                    lab.close()

    def test_collision_and_tamper(self):
        lab = Lab(self.bundle)
        self.addCleanup(lab.close)
        (lab.root / ROM).write_bytes(b"unrelated")
        with self.assertRaises(ValueError):
            lab.activate()
        (lab.root / ROM).unlink()
        lab.activate()
        (lab.root / CORE).write_bytes(b"changed")
        with self.assertRaises(ValueError):
            lab.rollback()
        self.assertEqual((lab.root / CONFIG).read_bytes(), lab.new[CONFIG])
