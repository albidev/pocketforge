import unittest
from registry import preview, fragments, synthetic_nes

class RegistryTests(unittest.TestCase):
    def test_append(self):
        c = b'<?xml version="1.0" ?>\r\n<core><emucore name="NES" file="libemu_nes.so"/></core>\r\n'
        f = b'<?xml version="1.0" ?>\n<file name="FC/example.nes" core="libemu_nes.so"/>'
        nc, nf = preview(c, f)
        self.assertTrue(nc.startswith(c))
        self.assertTrue(nf.startswith(f))
        self.assertEqual(len(fragments(nc)), 2)
        self.assertEqual(len(fragments(nf)), 2)
        with self.assertRaises(ValueError):
            preview(nc, f)
        with self.assertRaises(ValueError):
            preview(c, nf)
        self.assertEqual(len(synthetic_nes()), 16400)
        self.assertEqual(synthetic_nes()[:4], b"NES\x1a")

if __name__ == "__main__":
    unittest.main()
