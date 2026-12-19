"""Offline R5 receiver, protocol and privacy regression."""
import contextlib
import io
import os
from pathlib import Path
import socket
import unittest
from unittest.mock import patch

import bridge as b


class Bridge(unittest.TestCase):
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
