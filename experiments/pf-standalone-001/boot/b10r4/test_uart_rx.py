"""Use only local pseudo-terminals, no USB device or console."""
import fcntl
import io
import json
import os
import pty
import select
import termios
import unittest
from unittest.mock import patch

import uart_rx as rx


class Serial(unittest.TestCase):
    def setUp(self):
        self.master, self.slave = pty.openpty()
        self.addCleanup(os.close, self.master)
        self.addCleanup(os.close, self.slave)
        self.path = os.ttyname(self.slave)

    def test_device_allowlist(self):
        for bad in (self.path, "/dev/rdisk10", "/dev/cu.Bluetooth-Incoming-Port",
                    "/dev/cu.usbserial-", "/dev/cu.usbserial-x/../z"):
            with self.assertRaises(ValueError):
                rx.port_node(bad)

    def test_capture_is_read_only_binary_and_restores(self):
        old = termios.tcgetattr(self.slave)
        payload = b"\x00\xff\x03\r\n\x11\x13\x1b[2J"
        for baud in rx.SPEEDS:
            out = io.StringIO()
            with patch.object(rx, "port_node", return_value=os.stat(self.path)), \
                 patch.object(rx, "LIMIT", len(payload)), rx.receiver(self.path, baud) as fd:
                self.assertEqual(fcntl.fcntl(fd, fcntl.F_GETFL) & os.O_ACCMODE, os.O_RDONLY)
                os.write(self.master, payload)
                self.assertEqual(rx.record(fd, out, 1, baud), (len(payload), "limit"))
                self.assertFalse(select.select([self.master], [], [], 0.02)[0])
            self.assertEqual(old, termios.tcgetattr(self.slave))
            rows = [json.loads(line) for line in out.getvalue().splitlines()]
            self.assertEqual(rows[0]["baud"], baud)
            self.assertEqual(rows[-1]["size"], len(payload))
            self.assertEqual(b"".join(bytes.fromhex(r["hex"]) for r in rows[1:-1]), payload)
            times = [r["us"] for r in rows]
            self.assertEqual(times, sorted(times))

    def test_error_restores_and_silence_is_empty(self):
        old = termios.tcgetattr(self.slave)
        with patch.object(rx, "port_node", return_value=os.stat(self.path)), \
             self.assertRaisesRegex(OSError, "disconnect"), rx.receiver(self.path, 115200) as fd:
            out = io.StringIO()
            self.assertEqual(rx.record(fd, out, 0, 115200), (0, "timeout"))
            with patch.object(select, "select", side_effect=OSError("disconnect")):
                rx.record(fd, out, 1, 115200)
        self.assertEqual(json.loads(out.getvalue().splitlines()[-1])["reason"], "error")
        self.assertEqual(old, termios.tcgetattr(self.slave))

    def test_no_capture_without_confirmation(self):
        import tempfile
        from pathlib import Path
        with tempfile.TemporaryDirectory() as tmp:
            home = Path(tmp).resolve()
            (home / "Projects/r36s-lab/staging").mkdir(parents=True)
            with patch.object(rx.sys, "platform", "darwin"), patch.object(os, "geteuid", return_value=501), \
                 patch.object(Path, "home", return_value=home), patch.object(rx, "receiver") as device, \
                 patch.object(rx.sys.stdin, "isatty", return_value=True), patch("builtins.input", return_value=""), \
                 patch.object(rx.sys, "argv", ["uart_rx.py", "--capture", "/dev/cu.usbserial-example"]):
                with self.assertRaisesRegex(ValueError, "cancelled"):
                    rx.main()
                device.assert_not_called()


if __name__ == "__main__":
    unittest.main()
