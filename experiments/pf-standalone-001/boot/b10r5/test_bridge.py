"""Offline R5 receiver, protocol and privacy regression."""
import contextlib
import io
import os
from pathlib import Path
import plistlib
import socket
import stat
import sys
import unittest
from unittest.mock import patch

import bridge as b


class Bridge(unittest.TestCase):
    def test_pre_request_data_is_never_an_ack(self):
        busy, quiet = ([4], [], []), ([], [], [])
        with patch.object(b.select, "select", side_effect=[busy, busy, quiet, busy]), \
                patch.object(os, "read", side_effect=[b"OK 1\n", b"private\n", b"ERR\n"]), \
                patch.object(os, "write", return_value=8) as write, \
                contextlib.redirect_stdout(io.StringIO()) as log:
            self.assertEqual(b.settle(4), 13)
            write.assert_not_called()
            with self.assertRaisesRegex(b.Stop, "development gateway"):
                b.check(4)
            write.assert_called_once_with(4, b"HELLO 1\n")
            self.assertNotIn("private", log.getvalue())

    def test_quiet_and_busy_limits(self):
        with patch.object(b.select, "select", return_value=([], [], [])), \
                patch.object(os, "read") as read:
            self.assertEqual(b.settle(4), 0)
            read.assert_not_called()
        with patch.object(b.select, "select", return_value=([4], [], [])), \
                patch.object(os, "write") as write:
            for block, count in [(b"x"*1024, 16), (b"x", 128)]:
                with patch.object(os, "read", return_value=block) as read:
                    with self.assertRaisesRegex(b.Stop, "still active"):
                        b.settle(4)
                    self.assertEqual(read.call_count, count)
            with patch.object(os, "read", return_value=b""):
                with self.assertRaisesRegex(b.Stop, "disconnect"):
                    b.settle(4)
            with patch.object(b.time, "monotonic", side_effect=[0, 0, 2.8]), \
                    patch.object(os, "read", side_effect=BlockingIOError):
                with self.assertRaisesRegex(b.Stop, "still active"):
                    b.settle(4)
            write.assert_not_called()

    def test_startup_burst_and_bounds(self):
        busy, quiet = ([4], [], []), ([], [], [])
        # Synthetic 9127-byte burst fragmented beyond the ordinary read limit.
        packets = [b"x"*64]*142 + [b"x"*39]
        with patch.object(b.select, "select", side_effect=[busy]*len(packets)+[quiet]), \
                patch.object(os, "read", side_effect=packets), patch.object(os, "write") as tx:
            self.assertEqual(b.settle(4, startup=True), 9127)
            tx.assert_not_called()
        with patch.object(b.select, "select", return_value=busy), \
                patch.object(os, "read", return_value=b"x"*1024) as rx, \
                patch.object(os, "write") as tx:
            with self.assertRaisesRegex(b.Stop, "still active"):
                b.settle(4, startup=True)
            self.assertEqual(rx.call_count, 512)
            with patch.object(b.time, "monotonic", side_effect=[0, 0, 90]), \
                    self.assertRaisesRegex(b.Stop, "still active"):
                b.settle(4, startup=True)
            with patch.object(os, "read", return_value=b""), \
                    self.assertRaisesRegex(b.Stop, "disconnect"):
                b.settle(4, startup=True)
            tx.assert_not_called()

    def test_serial_child_properties(self):
        path = "/dev/cu.usbmodem1101"
        def registry(command, timeout):
            self.assertEqual(command[0], "/usr/sbin/ioreg")
            self.assertLessEqual(timeout, 8)
            # The Mac reported the same IDs at three successive levels with -l.
            ids = {"idVendor": 12346, "idProduct": 4097}
            leaf = dict(ids, IOCalloutDevice=path) if "-l" in command else {}
            interface = dict(ids, IORegistryEntryChildren=[leaf])
            board = dict(ids, IORegistryEntryChildren=[interface])
            return plistlib.dumps([board, board])

        with patch.object(sys, "platform", "darwin"), \
                patch.object(b.subprocess, "check_output", side_effect=registry), \
                patch.object(sys, "argv", ["bridge.py", "--detect"]), \
                patch.object(os, "open") as opening, \
                contextlib.redirect_stdout(io.StringIO()) as log:
            b.main()
            opening.assert_not_called()
            self.assertIn(path, log.getvalue())

    def test_missing_usb_vs_missing_callout(self):
        with self.assertRaisesRegex(b.Stop, "no USB device"):
            b.ports([])
        board = {"idVendor": 0x303a, "idProduct": 0x1001}
        with self.assertRaisesRegex(b.Stop, "no matching"):
            b.ports([board])
        other = {"idVendor": 1, "idProduct": 2, "IOCalloutDevice": "/dev/cu.usbmodem11"}
        with self.assertRaisesRegex(b.Stop, "no matching"):
            b.ports([dict(board, IORegistryEntryChildren=[other])])
        with self.assertRaisesRegex(b.Stop, "2 matching"):
            b.ports([dict(board, IOCalloutDevice=f"/dev/cu.usbmodem{i}") for i in (1, 2)])

    def test_change_during_confirmation(self):
        with patch.object(b, "discover", side_effect=["/dev/cu.usbmodem1", "/dev/cu.usbmodem2"]), \
                patch.object(os, "lstat", return_value=os.stat_result((stat.S_IFCHR,) + (0,)*9)), \
                patch("builtins.input", return_value="XIAO"), patch.object(os, "open") as opening, \
                self.assertRaisesRegex(b.Stop, "selection changed"), b.board():
            self.fail("unexpected serial access")
        opening.assert_not_called()

    def test_device_selection(self):
        def device(vid, path):
            return {"idVendor": vid, "idProduct": 0x1001,
                    "IORegistryEntryChildren": [{"IOCalloutDevice": path}]}
        x = device(0x303a, "/dev/cu.usbmodem123")
        self.assertEqual(b.ports([x]), "/dev/cu.usbmodem123")
        for devices in ([], [device(1, "/dev/cu.usbmodem123")],
                        [device(0x303a, "/dev/cu.usbserial-FTDI")],
                        [x, device(0x303a, "/dev/cu.usbmodem2")]):
            with self.assertRaises(b.Stop):
                b.ports(devices)

    def test_usb_framing(self):
        with patch.object(os, "write", return_value=8), \
                patch.object(b.select, "select", return_value=([1], [], [])), \
                patch.object(os, "read", side_effect=[b"OK", b" 1\n", b"OK 1\nextra"]):
            self.assertEqual(b.exchange(1, b"HELLO 1"), b"OK 1")
            with self.assertRaises(b.Stop):
                b.exchange(1, b"HELLO 1")

    def test_no_endpoint_use_in_check(self):
        with patch.object(b, "exchange", side_effect=[b"OK 1", b"CFG DEVELOPMENT",
                                                   b"NET 1 1 1"]) as tx:
            b.check(1)
            self.assertEqual([x.args[1] for x in tx.call_args_list],
                             [b"HELLO 1", b"CFG MODE", b"NET STATUS"])

    def test_stream_skips_only_complete_diagnostics(self):
        diagnostic = b"\x1b[0;32mI (2019) net: private " + b"x"*135 + b"\x1b[0m\r\n"
        with patch.object(b.select, "select", return_value=([1], [], [])), \
                patch.object(os, "read", side_effect=[diagnostic[:64], diagnostic[64:]+b"OK ",
                                                     b"OPEN\nW (2) private", b" text\n"]), \
                patch.object(os, "write", return_value=5) as send, \
                contextlib.redirect_stdout(io.StringIO()) as log:
            self.assertEqual(b.exchange(1, b"OPEN"), b"OK OPEN")
            send.assert_called_once_with(1, b"OPEN\n")
            self.assertIn("OPEN / skipped 2", log.getvalue())
            self.assertNotIn("private", log.getvalue())

    def test_stream_stops_on_ambiguity_and_floods(self):
        bad = [[b"private" + b"x"*70 + b"OK OPEN\n"], [b"OK OPEN\nOK OPEN\n"],
               [b"I (10) embedded OK OPEN\n", b""], [b"X"*512]*2,
               [b"I (3) usb\n"]*33, [b"W (2) " + b"z"*505 + b"\n"]*17]
        with patch.object(b.select, "select", return_value=([1], [], [])):
            for frames in bad:
                with patch.object(os, "read", side_effect=frames), \
                        patch.object(os, "write", return_value=5) as send, \
                        self.assertRaisesRegex(b.Stop, "OPEN /") as exc:
                    b.exchange(1, b"OPEN")
                self.assertNotIn("private", str(exc.exception))
                send.assert_called_once()
        with patch.object(b.select, "select", return_value=([], [], [])), \
                patch.object(os, "write", return_value=5), \
                self.assertRaisesRegex(b.Stop, "RECV / USB timeout"):
            b.exchange(1, b"RECV")

    def test_stream_does_not_change_config_framing(self):
        with patch.object(b.select, "select", return_value=([1], [], [])), \
                patch.object(os, "read", return_value=b"W (2) log\nOK CONFIG\n"), \
                patch.object(os, "write", return_value=11), self.assertRaisesRegex(b.Stop, "mixed"):
            b.exchange(1, b"CFG CANCEL")

    def test_keep_first_error_if_cleanup_fails(self):
        with patch.object(b, "exchange", side_effect=[
                b"OK 1", b"CFG DEVELOPMENT", b"NET 1 1 1", b"OK OPEN",
                b"DATA 5046350a", b.Stop("SEND / USB timeout"), b.Stop("CLOSE / USB timeout")
        ]) as exchange, self.assertRaisesRegex(b.Stop, "SEND / USB timeout"):
            b.check(1, True)
        self.assertEqual(exchange.call_args_list[-1].args[1], b"CLOSE")
        self.assertEqual(sum(call.args[1].startswith(b"SEND ") for call in exchange.call_args_list), 1)

    def test_gateway_errors(self):
        for replies in ([b"ERR"], [b"OK 1", b"CFG PROTECTED"],
                        [b"OK 1", b"CFG DEVELOPMENT", b"NET 1 1 0"],
                        [b"OK 1", b"CFG DEVELOPMENT", b"NET 1 1 1", b"ERR PROBE_DISABLED"]):
            with patch.object(b, "exchange", side_effect=replies), self.assertRaises(b.Stop):
                b.check(1, True)

    def test_smoke(self):
        prefix = [b"OK 1", b"CFG DEVELOPMENT", b"NET 1 1 1", b"OK OPEN"]
        with patch.object(b, "exchange", side_effect=prefix + [
                b"WAIT", b"DATA 5046", b"DATA 350a", b"OK SEND", b"OK CLOSE"]) as tx:
            b.check(1, True)
            self.assertEqual(tx.call_args_list[-2].args[1], b"SEND 52353a30303a30300a")
            self.assertEqual(tx.call_args_list[-1].args[1], b"CLOSE")
        with patch.object(b, "exchange", side_effect=prefix + [b"DATA 00", b"OK CLOSE"]) as tx:
            with self.assertRaises(b.Stop):
                b.check(1, True)
            self.assertEqual(tx.call_args_list[-1].args[1], b"CLOSE")
            self.assertFalse(any(c.args[1].startswith(b"SEND") for c in tx.call_args_list))

    def test_endpoint_filter(self):
        for local, peer in (("0.0.0.0", "100.72.0.1"), ("100.72.0.1", "127.0.0.1"),
                            ("100.72.0.1", "100.72.0.1")):
            with self.assertRaises(b.Stop):
                b.listen(local, peer)

    def receive(self, data):
        rx, tx = socket.socketpair()
        with rx, tx, contextlib.redirect_stdout(io.StringIO()) as log:
            tx.sendall(data)
            tx.shutdown(socket.SHUT_WR)
            b.capture(rx)
            self.assertEqual(tx.recv(4), b.READY)
            return log.getvalue()

    def test_c_to_mac(self):
        wire = Path("build/wire.txt").read_bytes()
        self.assertIn("DEINIT_END", self.receive(wire))
        self.assertIn("SMOKE", self.receive(b.SMOKE))
        for bad in (b"", wire[:-1], wire[:54], wire[9:], wire[:9]*2, wire+b.SMOKE,
                    b"R5:01:99\n", b"R5:01:00\n", b"R5:00:00\n"*2, b"bad\x1b[31m\n"):
            with self.assertRaises(b.Stop):
                self.receive(bad)


if __name__ == "__main__":
    unittest.main()
