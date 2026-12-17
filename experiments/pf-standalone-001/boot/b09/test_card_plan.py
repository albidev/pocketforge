"""Synthetic, small FAT tables. No device or privileged access."""
import contextlib
import io
import json
from pathlib import Path
import plistlib
import struct
import tempfile
import unittest
from unittest.mock import patch, Mock

import card_plan as p


def entry(raw, cluster, size=0, long=None):
    e = bytearray(32)
    assert len(raw) == 11
    e[:11] = raw
    e[11] = 32 if size else 16
    struct.pack_into("<HI", e, 26, cluster, size)
    if not long:
        return bytes(e)
    alias = bytearray(32)
    alias[0], alias[11] = 65, 15
    for b in raw:
        alias[13] = (((alias[13] & 1) << 7) + (alias[13] >> 1) + b) & 255
    name = (long + "\0").encode("utf-16le").ljust(26, b"\xff")
    alias[1:11], alias[14:26], alias[28:32] = name[:10], name[10:22], name[22:]
    return bytes(alias + e)


def image():
    mbr, boot, fat = bytearray(512), bytearray(512), bytearray(512)
    mbr[-2:] = boot[-2:] = b"\x55\xaa"
    mbr[450] = 12
    struct.pack_into("<II", mbr, 454, 2048, 100)
    struct.pack_into("<HBHB", boot, 11, 512, 1, 1, 2)
    struct.pack_into("<II", boot, 32, 100, 1)
    struct.pack_into("<I", boot, 44, 2)
    for i in range(2, 13):
        struct.pack_into("<I", fat, i*4, 12 if i == 10 else 0x0fffffff)
    data = {0: bytes(b ^ bytes.fromhex("efbeadde")[i % 4] for i, b in enumerate(mbr)),
            2048: boot, 2049: fat, 2050: fat[:]}
    for i, content in enumerate([
        entry(b"CUBEGM     ", 3) + entry(b"FC         ", 4),
        entry(b"CORES      ", 5) + entry(b"DTB     BIN", 6, 3) + entry(b"LIB        ", 7),
        entry(b"FILELISTCSV", 8, 4),
        entry(b"CONFIG  XML", 9, 3) + entry(b"FILELISTXML", 10, 515),
        b"dtb", entry(b"LIBC~1  6  ", 11, 4, "libc.so.6"), b"row\n", b"cfg",
        b"X"*512, b"libc", b"end"
    ]):
        data[2051+i] = content.ljust(512, b"\0")
    return data


def reader(sectors):
    return lambda start, count: b"".join(sectors[i] for i in range(start, start+count))


class Plan(unittest.TestCase):
    def setUp(self):
        self.ref = image()
        self.card = image()
        self.expected = {p.XML: b"X"*512+b"end", p.CSV: b"row\n"}
        self.new = {p.CORE: b"elf", p.NES: b"nes",
                    p.XML: self.expected[p.XML]+b"\n"+p.ENTRY+b"\n",
                    p.CSV: self.expected[p.CSV]+p.ROW+b"\n"}

    def compare(self):
        with patch.object(p, "STOCK", {p.XML: p.sha(self.expected[p.XML])}):
            return p.inventory(reader(self.ref), reader(self.card))

    def test_roundtrip(self):
        with tempfile.TemporaryDirectory() as tmp, contextlib.redirect_stdout(io.StringIO()), \
             patch.dict(p.STOCK, {p.CSV: p.sha(self.expected[p.CSV])}), \
             patch.object(p, "KNOWN", {k:p.sha(v) for k,v in self.new.items() if k != p.CSV}):
            old = self.compare()
            self.assertEqual(self.expected, old)
            new = p.prepare(old, b"elf", b"nes")
            self.assertEqual(self.new, new)
            p.stage(Path(tmp), "disk10", old, new)
            run, = Path(tmp).iterdir()
            manifest = json.loads((run/"plan.json").read_text())
            self.assertEqual(len(manifest["files"]), 4)
            self.assertEqual(manifest["files"][p.CSV], {"before": p.sha(old[p.CSV]),
                                                        "after": p.sha(new[p.CSV])})
            self.assertEqual((run/"before"/p.XML).read_bytes(), old[p.XML])
            self.assertFalse((run/"before"/p.CORE).exists())
            self.assertEqual(self.card, self.ref)
            with self.assertRaises(ValueError):
                p.prepare(old, b"wrong", b"nes")

    def test_factory_csv_append_only(self):
        for sep in (b"\n", b"\r\n", b"\r"):
            for trailing in (False, True):
                old = b"\xef\xbb\xbfA.nes,\xff,FC" + sep + b"B.nes,\x81,FC" + (sep if trailing else b"")
                with self.subTest(sep=sep, trailing=trailing), patch.dict(p.STOCK, {p.CSV: p.sha(old)}):
                    new = p.extended_csv(old)
                    self.assertEqual(new, old + (p.ROW + sep if trailing else sep + p.ROW))
                    p.verify_csv(old, new)
                    for bad in (new[1:], new + sep + p.ROW, new + b"extra", old):
                        with self.assertRaises(ValueError):
                            p.verify_csv(old, bad)

    def test_reject_unknown_or_duplicate_csv(self):
        with self.assertRaisesRegex(ValueError, "unverified"):
            p.extended_csv(b"unknown\n")
        for old in (b"", b"bad\x00row", b"POCKETFORGE.NES,old,FC\n"):
            with patch.dict(p.STOCK, {p.CSV: p.sha(old)}), self.assertRaises(ValueError):
                p.extended_csv(old)

    def test_reject_bad_media(self):
        with contextlib.redirect_stdout(io.StringIO()):
            for index in (0, 2048, 2050, 2055, 2056, 2057, 2058, 2059, 2060, 2061):
                self.card = image()
                self.card[index] = bytes(512)
                with self.subTest(index=index), self.assertRaises(ValueError):
                    self.compare()
            self.card = image()
            for sector in (2049, 2050):
                struct.pack_into("<I", self.card[sector], 40, 10)
            with self.assertRaisesRegex(ValueError, "broken FAT"):
                self.compare()
            self.card = image()
            self.card[2053] = self.card[2053][:32] + entry(b"POCKET~1NES", 8, 4, "PocketForge") + bytes(416)
            fs = p.Fat(reader(self.card), 2048, 100)
            with self.assertRaisesRegex(ValueError, "existing"):
                fs.file("FC/PocketForge", absent=True)

    def test_dd_input_only(self):
        with patch.object(p.subprocess, "run", return_value=Mock(returncode=0, stdout=bytes(512), stderr=b"")) as run:
            read = p.card_reader("disk10")
            read(0, 1)
            self.assertEqual(run.call_args[0][0],
                             ["/usr/bin/sudo", "-n", "/bin/dd", "if=/dev/rdisk10", "bs=512", "skip=0", "count=1"])
            for arguments in ((-1, 1), (0, 32769), (p.ORIGINAL//512, 1)):
                with self.assertRaises(ValueError):
                    read(*arguments)
            self.assertEqual(run.call_count, 1)
            with self.assertRaisesRegex(ValueError, "short read"):
                read(0, 2)

    def identify(self, *, whole=("disk10",), item=None, **fields):
        entry = {"DeviceIdentifier": "disk10", **(item or {})}
        data = {"WholeDisks": list(whole), "AllDisksAndPartitions": [entry]}
        info = {"DeviceIdentifier": "disk10", "Internal": False, "Removable": True,
                "BusProtocol": "USB", "DeviceBlockSize": 512, "TotalSize": p.SIZE, **fields}
        with patch.object(p.subprocess, "check_output",
                          side_effect=[plistlib.dumps(data), plistlib.dumps(info)]):
            return p.identify("disk10")

    def test_info_without_whole(self):
        for fields in ({}, {"WholeDisk": True, "ParentWholeDisk": "disk10"},
                       {"Whole": True, "PartOfWhole": "disk10"}):
            with self.subTest(fields=fields):
                self.assertEqual(self.identify(**fields)[:2], ("disk10", p.SIZE))

    def test_reject_conflicting_identity(self):
        for change in ({"Internal": True}, {"TotalSize": p.SIZE-512}, {"DeviceIdentifier": "disk9"},
                       {"MountPoint": "/Volumes/test"}, {"Removable": False}, {"Mounted": True},
                       {"Whole": False}, {"WholeDisk": False}, {"Whole": True, "WholeDisk": False},
                       {"ParentWholeDisk": "disk8"}, {"PartOfWhole": "disk9"},
                       {"BusProtocol": "PCI"}, {"DeviceBlockSize": 4096},
                       {"whole": ()}, {"whole": ("disk10", "disk11")},
                       {"item": {"DeviceIdentifier": "disk9"}}, {"item": {"Partitions": [{}]}}):
            with self.subTest(change=change), self.assertRaises(ValueError):
                self.identify(**change)


if __name__ == "__main__":
    unittest.main()
