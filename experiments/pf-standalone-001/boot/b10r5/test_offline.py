"""No image, Docker, real USB, ROM or proprietary content needed."""
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch
import offline as o


class Offline(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.out = self.root / "private"
        self.out.mkdir()
        self.cores = self.root / "cubegm/cores"
        self.lib = self.root / "cubegm/lib"
        self.cores.mkdir(parents=True)
        self.lib.mkdir()
        for path in [self.cores/"config.xml", self.cores/"filelist.xml",
                     self.lib/"libc.so.6", self.lib/"ld.so.1", self.lib/"extra"]:
            path.write_bytes(path.name.encode())
        self.enterContext(patch.object(o.preflight, "CONFIG", o.preflight.digest(self.cores/"config.xml")))
        self.enterContext(patch.object(o.preflight, "LIST", o.preflight.digest(self.cores/"filelist.xml")))
        self.enterContext(patch.object(o, "LIBS", {k:o.preflight.digest(self.lib/k) for k in o.LIBS}))

    def test_limit_to_verified_pair(self):
        o.stage(self.root, self.out)
        self.assertEqual(sorted(p.name for p in self.out.iterdir()), ["ld.so.1", "libc.so.6"])
        self.assertEqual((self.out/"ld.so.1").read_bytes(), b"ld.so.1")

    def test_mismatch_and_symlink(self):
        (self.lib/"libc.so.6").write_bytes(b"bad")
        with self.assertRaises(SystemExit):
            o.stage(self.root, self.out)
        (self.lib/"libc.so.6").unlink()
        (self.lib/"libc.so.6").symlink_to(self.lib/"extra")
        with self.assertRaises(SystemExit):
            o.stage(self.root, self.out)
        self.assertFalse(list(self.out.iterdir()))

    def test_detach_on_mismatch(self):
        with patch.object(subprocess, "run") as call, self.assertRaises(SystemExit):
            o.inspect_image(self.root/"image", self.out)
        first, second = [c.args[0] for c in call.call_args_list]
        self.assertIn("-readonly", first)
        self.assertEqual(second, ["hdiutil", "detach", first[first.index("-mountpoint")+1]])

    def test_reject_changed_registry(self):
        (self.cores/"filelist.xml").write_bytes(b"bad")
        with self.assertRaises(SystemExit):
            o.stage(self.root, self.out)


if __name__ == "__main__":
    unittest.main()
