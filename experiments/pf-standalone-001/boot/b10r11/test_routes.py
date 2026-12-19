"""Synthetic files only. The reader must not echo any unknown name or value."""
import contextlib
import hashlib
import io
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import routes as r


class Shapes(unittest.TestCase):
    def test_factory_fragment_shapes(self):
        prefix = b'<?xml version="1.0" encoding="UTF-8"?>'
        settings = prefix + b'<other/><autorun file="" driver=""/>'
        self.assertEqual(r.registry(settings),
                         "FRAGMENT DRIVER_EMPTY=1 FILE_EMPTY=1 TAG_AUTORUN=1")
        self.assertEqual(r.registry(b'\xef\xbb\xbf' + prefix + b'\r\n<a/>\r\n<b/>'),
                         "FRAGMENT -")
        files = prefix + b'\n<file name="private" core="secret"/>' * 136
        self.assertEqual(r.registry(files), "FRAGMENT FILE_CORE=136")

    def test_fragment_boundaries(self):
        self.assertEqual(r.registry(b'<!-- <autorun/> --><x/><y/>'), "FRAGMENT -")
        self.assertEqual(r.registry(b'<?xml-stylesheet href="private"?><x/><y/>'),
                         "FRAGMENT -")
        self.assertEqual(r.registry(b'<x/><autorun file="secret"/>'),
                         "FRAGMENT DRIVER_ABSENT=1 FILE_SET=1 TAG_AUTORUN=1")
        self.assertEqual(r.registry(b'<x><y/></x>'), "PARSED -")
        for data in (b'<x/>trailing', b'<x/> private <y/>', b'<x/><y/>tail',
                     b'<x/><y>', b'<x/><?xml version="1.0"?><y/>', b'<x/><y>&fake;</y>',
                     b'<?xml version="1.0" encoding="ISO-8859-1"?><x/><y/>'):
            with self.subTest(data=data):
                self.assertEqual(r.registry(data), "UNPARSED")
        self.assertEqual(r.registry(b'<x/><!DOCTYPE x><y/>'), "UNSUPPORTED")

    def test_autorun_and_registry(self):
        xml = b'''<config><autorun file="/private/test" driver="" />
            <autorun driver="secret"/><file name="private" core="secret"/>
            <launch command="private"/><!-- <autorun/> --></config>'''
        row = r.registry(xml)
        for item in ("TAG_AUTORUN=2", "FILE_SET=1", "FILE_ABSENT=1", "DRIVER_SET=1",
                     "DRIVER_EMPTY=1", "TAG_LAUNCH=1", "ATTR_COMMAND=1", "FILE_CORE=1"):
            self.assertIn(item, row)
        self.assertNotIn("private", row)
        self.assertNotIn("secret", row)

    def test_malformed_and_opaque(self):
        self.assertEqual(r.registry(b"<bad"), "UNPARSED")
        self.assertEqual(r.registry(b'<!DOCTYPE xml><xml/>'), "UNSUPPORTED")
        self.assertEqual(r.registry(b'<file/>'.decode().encode("utf-16")), "UNSUPPORTED")
        self.assertEqual(r.registry(b"X"*(r.MAX_XML+1)), "TOO_LARGE")
        self.assertEqual(r.peer(b"opaque icube.sh"), "NON_ELF_SKIPPED")
        self.assertEqual(r.script(b"\0secret"), "NOT_INSPECTED")

    def test_lines(self):
        row = r.script(b"""#!/bin/sh
# rkgame
export LD_LIBRARY_PATH=private
/mnt/sdcard/cubegm/icube &
init -q
killall rkgame
echo 'icube'
./rkgame
""")
        self.assertEqual(row, "lines=6 3=LD_LIBRARY_PATH_REF 4=ICUBE_BG 5=INIT_RELOAD "
                              "6=RKGAME_REF,KILLALL_REF 7=ICUBE_REF 8=RKGAME_FG")
        self.assertIn("TRUNCATED", r.script(b"private\n"*33))

    def test_literal_boundaries(self):
        data = (b"\x7fELF\x00/mnt/sdcard/cubegm/icube.sh\0"
                b"/mnt/sdcard/cubegm/icubemp_start.sh &\0"
                b"/private/icube_start.sh\0rkgame.sh.bak\0")
        self.assertEqual(r.peer(data), "ELF_LITERALS icube.sh=PATH_SUFFIX "
                         "icube_start.sh=TOKEN icubemp_start.sh=PATH_SPACE")

    def test_usb_counts(self):
        self.assertEqual(r.mdev(b"# 303a 1001\nUSB 303A # 1001\nttyACM 1001\n"),
                         "1001=1 303A=1 ROWS=2 TTYACM=1 USB=1")
        self.assertIn("BOTH_IDS=1", r.mdev(b"303a/1001"))


class Inventory(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        for rel in ("cubegm/cores/config.xml", "cubegm/cores/filelist.xml",
                    "rootfs/etc/inittab", "rootfs/etc/init.d/rcS", "rootfs/etc/init.d/rcK",
                    "rootfs/etc/init.d/S41hcdaemon", "rootfs/usr/bin/hcdaemon"):
            dest = self.root / rel
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(b"<test/>")
        digest = hashlib.sha256(b"<test/>").hexdigest()
        self.enterContext(patch.multiple(r.r6.offline.preflight, CONFIG=digest, LIST=digest))
        self.enterContext(patch.multiple(r.r6, S41=digest, OBSERVED=digest))
        self.enterContext(patch.object(r.r6, "verify_refs"))
        self.enterContext(patch.object(r.r6.subprocess, "Popen", side_effect=AssertionError))

    def test_read_only(self):
        f = self.root / "cubegm/icube.sh"
        f.write_bytes(b"echo NEVER_PRINT\n")
        (self.root / "cubegm/NEVER_PRINT.sh").write_bytes(b"secret")
        (self.root / "cubegm/icube_start.sh").symlink_to(f)
        rows = "\n".join(r.inventory(self.root))
        self.assertIn("OTHER_SH_NAMES=1", rows)
        self.assertIn("icube_start.sh LINK", rows)
        self.assertIn("icubemp_start.sh MISSING", rows)
        self.assertNotIn("NEVER_PRINT", rows)
        self.assertIn("LIVE START UNKNOWN", rows)
        self.assertEqual(f.read_bytes(), b"echo NEVER_PRINT\n")

    def test_drift(self):
        (self.root / "rootfs/usr/bin/hcdaemon").write_bytes(b"changed")
        with self.assertRaisesRegex(SystemExit, "fingerprint"):
            r.inventory(self.root)
        (self.root / "cubegm/cores/config.xml").write_bytes(b"changed")
        with self.assertRaisesRegex(SystemExit, "registry"):
            r.inventory(self.root)

    def test_link_and_limit(self):
        with patch.object(r, "MAX_ENTRIES", 0), self.assertRaisesRegex(SystemExit, "limit"):
            r.inventory(self.root)
        folder = self.root / "cubegm"
        folder.rename(self.root / "other")
        folder.symlink_to(self.root / "other")
        with self.assertRaisesRegex(SystemExit, "directory"):
            r.inventory(self.root)

    def test_detach_before_output(self):
        out = io.StringIO()
        @contextlib.contextmanager
        def image(_):
            yield self.root
            self.assertEqual(out.getvalue(), "")
        with patch.object(r.r6.offline, "local_image", return_value="fixture"), \
             patch.object(r.r6.offline, "mounted_image", image), contextlib.redirect_stdout(out):
            r.main()
        self.assertTrue(out.getvalue().strip().endswith("PHYSICAL CARD ACCESS"))


if __name__ == "__main__":
    unittest.main(verbosity=2)
