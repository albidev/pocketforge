"""Check the QEMU invocation without starting the cross toolchain."""
from pathlib import Path
import shlex
import subprocess
import unittest


class QemuPrefix(unittest.TestCase):
    def test_prefix(self):
        for qemu, prefix, expected in (
            ("qemu-mipsel", "/alternate", "/alternate"),
            ("qemu-mipsel -L /caller", "/alternate", "/caller"),
        ):
            with self.subTest(qemu=qemu):
                result = subprocess.run(
                    ["make", "-n", "test-pf000-mipsel", "QEMU=" + qemu, "QEMU_LD_PREFIX=" + prefix],
                    cwd=Path(__file__).resolve().parents[1], check=True,
                    capture_output=True, text=True,
                )
                commands = result.stdout.replace("\\\n", " ").splitlines()
                invocation, = (shlex.split(line) for line in commands if "qemu-mipsel " in line)
                self.assertIn("build/pf000-test-mipsel", invocation)
                args = invocation
                prefixes = [args[i + 1] for i, arg in enumerate(args) if arg == "-L"]
                self.assertLessEqual(len(prefixes), 1)
                if prefixes:
                    self.assertEqual(prefixes[0], expected)
                else:
                    self.assertIn("QEMU_LD_PREFIX=" + expected, args)
