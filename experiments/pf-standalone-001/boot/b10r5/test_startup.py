from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import startup


class Inventory(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.etc = self.root / "rootfs/etc"
        self.init = self.etc / "init.d"
        self.init.mkdir(parents=True)
        self.registry = self.enterContext(patch.object(startup, "check_registry"))

    def test_literal_references_only(self):
        (self.etc/"inittab").write_text(
            "::sysinit:/etc/init.d/rcS\n::shutdown:/etc/init.d/rcK\n"
            "  # ::respawn:/usr/bin/rkgame\n::respawn:/usr/bin/cubevol\n")
        (self.init/"rcS").write_text("for i in /etc/init.d/S??*; do $i start; done\n")
        (self.init/"rcK").write_text("for i in /etc/init.d/S[0-9][0-9]*; do $i stop; done\n")
        (self.init/"S01private").write_text(
            "#!/bin/sh\n# rkgame\nstart stop /mnt/sdcard/cubegm/private\n")
        (self.init/"S02private").write_bytes(b"\0cubevol")
        (self.init/"S03private").write_bytes(b"X"*(startup.LIMIT+1))
        (self.init/"unrelated").write_text("start stop")
        rows = startup.inventory(self.root)
        self.registry.assert_called_once_with(self.root)
        self.assertEqual(len(rows[0].split()[1]), 64)
        self.assertEqual(rows[0].split()[2:],
                         ["CUBEVOL", "INIT_DIR", "RCK", "RCS", "RESPAWN", "SHUTDOWN", "SYSINIT"])
        self.assertIn("START_GLOB", rows[1])
        self.assertIn("START_GLOB", rows[2])
        self.assertEqual(rows[3], "rc.local MISSING")
        self.assertEqual(rows[4], "Snn BOTH=1 CANDIDATES=3 CUBEGM=1 SD=1 SKIPPED=2 START=1 STOP=1 TEXT=1")
        self.assertNotIn("private", str(rows))

    def test_links_and_directory_limits(self):
        link = self.init/"S99link"
        link.symlink_to(self.root/"elsewhere")
        with self.assertRaises(SystemExit):
            startup.inventory(self.root)
        link.unlink()
        with patch.object(startup, "MAX_ENTRIES", 0):
            (self.init/"rcS").touch()
            with self.assertRaises(SystemExit):
                startup.inventory(self.root)
        (self.init/"rcS").unlink()
        self.init.rmdir()
        self.init.symlink_to(self.etc)
        with self.assertRaises(SystemExit):
            startup.inventory(self.root)

    def test_reject_registry(self):
        self.registry.side_effect = SystemExit("STOP registry")
        with self.assertRaises(SystemExit):
            startup.inventory(self.root)

    def test_empty(self):
        self.assertEqual(startup.inventory(self.root)[-1],
                         "Snn BOTH=0 CANDIDATES=0 SKIPPED=0 TEXT=0")


if __name__ == "__main__":
    unittest.main()
