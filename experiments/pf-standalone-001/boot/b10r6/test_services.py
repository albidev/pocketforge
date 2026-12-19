from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import services


class ServiceReview(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.etc = Path(tmp.name)
        self.d = self.etc / "init.d"
        self.d.mkdir()
        (self.etc / "inittab").write_text("#::respawn:cubevol\n::respawn:/usr/bin/cubevol 2>/dev/null\n")
        for i, prefix in enumerate(services.PREFIXES):
            (self.d / (prefix + str(i))).write_text("#!/bin/sh\n# stop\ncase $1 in\nstart) : ;;\nesac\n")

    def test_inventory(self):
        (self.etc / "mdev.conf").write_bytes(b"# 303a\nUSB 303A ttyACM\n")
        with patch("subprocess.Popen", side_effect=AssertionError):
            rows = services.inspect_services(self.etc)
        self.assertIn("L2 respawn OTHER_FORM SHELL_CHARS /usr/bin/cubevol 2 > /dev/null", rows)
        self.assertEqual(len([s for s in rows if " BR=" in s]), 7)
        self.assertIn("3=ARG,case 4=start 5=esac", rows)
        self.assertIn("303a=1 1001=0 ttyacm=1", rows[-1])

    def test_shapes(self):
        self.assertEqual(services.s10_shape(b"# test\necho /sbin/mdev >/proc/sys/kernel/hotplug\nmdev -s"),
                         "SET_HOTPLUG SCAN")
        self.assertEqual(services.s10_shape(b"echo mdev -s\nif true; then mdev -s; fi"), "OTHER OTHER")
        self.assertIn("BARE PLAIN", services.respawn(b"::respawn:/usr/bin/cubevol")[0])
        self.assertIn("UNPARSED", services.respawn(b"::respawn:'cubevol")[0])

    def test_strict_shapes(self):
        self.assertEqual(services.s10_shape(b'echo "/sbin/mdev > /proc/sys/kernel/hotplug'), "OTHER")
        self.assertEqual(services.s10_shape(b'echo "/sbin/mdev" > /proc/sys/kernel/hotplug'), "SET_HOTPLUG")
        self.assertIn("BARE PLAIN", services.respawn(b"::respawn:/usr/bin/cubevol # note")[0])
        self.assertEqual(services.respawn(b"::respawn:other # cubevol"), ["NO CUBEVOL ROW"])
        self.assertIn("SHELL_CHARS", services.respawn(b"::respawn:VAR=value cubevol")[0])
        self.assertIn("TRUNCATED", services.respawn(b"::respawn:cubevol" + 32 * b" arg")[0])

    def test_no_payloads(self):
        (self.etc / "inittab").write_text("::respawn:/bin/sh -c 'cubevol hidden'\n")
        (self.d / "S103").write_text("echo hidden\n# /sbin/mdev -s\n")
        result = "\n".join(services.inspect_services(self.etc))
        self.assertIn("/bin/sh -c OTHER", result)
        self.assertNotIn("hidden", result)
        self.assertNotIn("SCAN", result)

    def test_service_shapes(self):
        prefix = b"::respawn:/usr/bin/cubevol >/dev/console 2>&1"
        self.assertIn("CONSOLE_STDOUT_STDERR", services.respawn(prefix)[0])
        self.assertNotIn("CONSOLE_STDOUT_STDERR", services.respawn(prefix + b" &")[0])
        scan = services.s10_shape(b"opaque\n" * 36 + b"/sbin/mdev -s")
        self.assertIn("TRUNCATED", scan)
        self.assertTrue(scan.endswith(" SCAN"))
        for cmd in (b"hcdaemon &", b"/usr/bin/hcdaemon&"):
            self.assertIn("SINGLE_HCDAEMON_BACKGROUND", services.service_shape("S41hcdaemon", cmd))
        for cmd in (b"echo hcdaemon &", b"hcdaemon $1 &", b"test\nhcdaemon &"):
            self.assertNotIn("SINGLE_HCDAEMON_BACKGROUND", services.service_shape("S41hcdaemon", cmd))
        report = services.service_shape("S23kmod", b"/x/hcmusb.ko /x/private.ko\n*) ;;\n")
        self.assertIn("hcmusb.ko OTHER_MODULE EMPTY_DEFAULT_LINE", report)
        self.assertNotIn("private", report)

    def test_new_service_and_invalid_files(self):
        extra = self.d / "Sxy"
        extra.touch()
        with self.assertRaises(SystemExit):
            services.inspect_services(self.etc)
        extra.unlink()
        for data in (b"\x00", b"a" * (services.startup.LIMIT + 1)):
            (self.d / "S103").write_bytes(data)
            with self.assertRaises(SystemExit):
                services.inspect_services(self.etc)
        (self.d / "S103").unlink()
        (self.d / "S103").symlink_to(self.etc / "inittab")
        with self.assertRaises(SystemExit):
            services.inspect_services(self.etc)


if __name__ == "__main__":
    unittest.main()
