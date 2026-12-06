import struct
import tempfile
import unittest
from pathlib import Path
from pocketforge.intelligence import inspect, compare, fingerprint, doctor

class IntelligenceTests(unittest.TestCase):
    def test_mbr(self):
        with tempfile.TemporaryDirectory() as tmp:
            p = Path(tmp)/"disk.img"
            m = bytearray(512)
            m[510:] = b"\x55\xaa"
            m[450] = 12
            struct.pack_into("<II", m, 454, 1, 1)
            for encoded in (False, True):
                key = bytes.fromhex("efbeadde")
                sector = bytes(b ^ key[i%4] for i,b in enumerate(m)) if encoded else m
                p.write_bytes(sector + bytes(512))
                r = inspect(p)
                self.assertEqual(r["mbr_encoding"], "xor-deadbeef" if encoded else "plain")
                self.assertTrue(r["partitions"][0]["within_image"])
            p.write_bytes(b"bad")
            with self.assertRaises(ValueError):
                inspect(p)

    def test_compare(self):
        with tempfile.TemporaryDirectory() as tmp:
            a,b = Path(tmp)/"a",Path(tmp)/"b"
            for root in (a,b):
                (root/"cubegm").mkdir(parents=True)
                (root/"cubegm/rkgame").write_bytes(b"same")
            self.assertEqual(compare(a,b)[3]["status"],"UNCHANGED")
            (b/"cubegm/rkgame").write_bytes(b"changed")
            self.assertEqual(compare(a,b)[3]["status"],"MODIFIED")
            self.assertFalse(fingerprint(a)["physical_validation"])
            self.assertIn("tools",doctor())
