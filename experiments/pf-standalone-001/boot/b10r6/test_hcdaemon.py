import hashlib
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import patch

import hcdaemon as hc


def synthetic():
    names = b"\0libc.so.6\0secret.so\0flock\0private_watchdog_job\0"
    header = bytearray(52)
    header[:7] = b"\x7fELF\1\1\1"
    struct.pack_into("<HH", header, 16, 2, 8)
    struct.pack_into("<I", header, 32, 52)
    struct.pack_into("<HH", header, 46, 40, 4)
    header.extend(bytes(40))
    start = 52 + 4 * 40
    dyn = struct.pack("<6I", 1, 1, 1, names.index(b"secret"), 0, 0)
    syms = bytes(16) + struct.pack("<IIIBBH", names.index(b"flock"), 0, 0, 18, 0, 0)
    syms += struct.pack("<IIIBBH", names.index(b"private"), 0, 0, 2, 0, 1)
    for typ, buf, link, stride in [(3, names, 0, 0), (6, dyn, 1, 8), (11, syms, 1, 16)]:
        header.extend(struct.pack("<10I", 0, typ, 0, 0, start, len(buf), link, 0, 1, stride))
        start += len(buf)
    return bytes(header) + names + dyn + syms + b"/dev/watchdog\0cubevol\0"


class TestDaemon(unittest.TestCase):
    def test_substring_context(self):
        blob = b"\0/dev/mem\0/proc/cpuinfo\0clock block UNLOCK\0private-value"
        result = hc.indicators(blob)
        self.assertIn("LOCK CONTEXT BLOCK CLOCK UNLOCK", result)
        self.assertIn("NUL STRINGS /dev/mem /proc/cpuinfo", result)
        self.assertNotIn("private", str(result))
        self.assertIn("LOCK CONTEXT OTHER_PREFIX SUFFIX TOKEN", hc.indicators(b"lock flock locked"))
        self.assertNotIn("MATCH OBSERVED S41 CANDIDATE", hc.describe(blob))
        with patch.object(hc, "OBSERVED", hashlib.sha256(blob).hexdigest()):
            self.assertIn("PROC cpuinfo", hc.describe(blob))

    def test_known_indicators_only(self):
        rows = hc.describe(synthetic())
        self.assertIn("FORMAT ELF32 LE MIPS EXEC", rows)
        self.assertIn("NEEDED libc.so.6 OTHER=1", rows)
        self.assertIn("DYNSYM UNDEFINED=1 SELECTED flock", rows)
        self.assertIn("DEFINED FUNCTION SUBSTRINGS watchdog", rows)
        self.assertIn("PEERS cubevol", rows)
        self.assertNotRegex(str(rows), "private|secret")

    def test_malformed_and_non_elf(self):
        blob = synthetic()
        for size in range(len(blob)):
            hc.elf32(blob[:size])
        for offset in (32, 52+40+16, 52+120+24, 52+120+36):
            data = bytearray(blob)
            struct.pack_into("<I", data, offset, 0xffffffff)
            self.assertNotIn("flock", str(hc.elf32(data)))
        self.assertIn("FORMAT SHEBANG", hc.describe(b"#!/bin/sh\nexit 1"))
        self.assertIn("FORMAT OTHER", hc.describe(b"unknown"))

    def test_no_follow_and_size(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root/"a").symlink_to(root)
            self.assertEqual(hc.read_optional(root, "a/b"), "LINK")
            self.assertEqual(hc.read_optional(root, "missing"), "MISSING")
            (root/"b").write_bytes(b"abc")
            with patch.object(hc, "LIMIT", 2):
                self.assertEqual(hc.read_optional(root, "b"), "SKIPPED")

    def test_fixed_inventory(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(hc.startup, "inventory"), \
                patch.object(hc, "verify_refs"), patch("subprocess.Popen", side_effect=AssertionError):
            root = Path(tmp)
            init = root / "rootfs/etc/init.d"
            init.mkdir(parents=True)
            folder = root / "rootfs/usr/bin"
            folder.mkdir(parents=True)
            (folder/"hcdaemon").write_bytes(synthetic())
            (folder/"cubevol").write_bytes(b"\x7fELFhcdaemon")
            script = init / "S41hcdaemon"
            for cmd in (b"/usr/bin/hcdaemon &\n", b"hcdaemon&", b"hcdaemon &\nother"):
                script.write_bytes(cmd)
                with self.assertRaises(SystemExit):
                    hc.inventory(root)
                with patch.object(hc, "S41", hashlib.sha256(cmd).hexdigest()):
                    if b"other" in cmd:
                        with self.assertRaises(SystemExit):
                            hc.inventory(root)
                        continue
                    rows = hc.inventory(root)
                    if cmd.startswith(b"/"):
                        self.assertIn("rootfs/usr/bin/hcdaemon EXACT PATH", rows)
                    else:
                        self.assertIn("S41 MATCH PATH LOOKUP", rows)
                    self.assertIn("PEER rootfs/usr/bin/cubevol NAME HIT", rows)


if __name__ == "__main__":
    unittest.main()
