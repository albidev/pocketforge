"""Offline tests for the owner-operated R5 trial."""
import contextlib
import io
import ipaddress
import socket
import unittest
from unittest.mock import patch, MagicMock

import mac_trial as m

MAC, PEER = map(ipaddress.ip_address, ("100.72.0.1", "100.72.0.2"))
PAIR = MAC, PEER
real_identity = m.identity
real_reset = m.after_reset
TARGET = "/dev/cu.usbmodem123", "private-serial"


class Trial(unittest.TestCase):
    def setUp(self):
        stack = contextlib.ExitStack()
        self.addCleanup(stack.close)
        self.log = stack.enter_context(contextlib.redirect_stdout(io.StringIO()))
        self.pick = stack.enter_context(patch.object(m, "identity", return_value=TARGET))
        self.network = stack.enter_context(patch.object(m, "network", return_value=PAIR))
        self.usb = stack.enter_context(patch.object(m.bridge, "exchange"))
        self.board = stack.enter_context(patch.object(m.bridge, "board"))
        self.wait = stack.enter_context(patch.object(m, "after_reset"))
        self.read = stack.enter_context(patch.object(m.endpoint, "private_read"))
        self.quiet = stack.enter_context(patch.object(m.bridge, "settle", return_value=0))
        self.check = stack.enter_context(patch.object(m.bridge, "check"))
        self.answer = stack.enter_context(patch("builtins.input", return_value="SAVE R5"))

    def commands(self):
        return [args.args[1] for args in self.usb.call_args_list]

    def test_select_one_peer(self):
        peer = dict(HostName="pocketforge-gateway", Online=True, TailscaleIPs=[str(PEER)])
        status = {"BackendState": "Running", "Self": {"TailscaleIPs": [str(MAC), "::1"]},
                  "Peer": {"a": peer}}
        self.assertEqual(m.pair(status), PAIR)
        for peers in ({}, {"a": peer, "b": peer}, {"a": dict(peer, Online=False)},
                      {"a": dict(peer, TailscaleIPs=[str(MAC)])},
                      {"a": dict(peer, TailscaleIPs=["192.168.1.1"])}):
            with self.assertRaises(m.Stop):
                m.pair(dict(status, Peer=peers))

    def test_identity(self):
        device = {"idVendor": 0x303a, "idProduct": 0x1001, "USB Serial Number": TARGET[1],
                  "IORegistryEntryChildren": [{"IOCalloutDevice": TARGET[0]}]}
        with patch.object(m.bridge, "inventory", return_value=[device]):
            self.assertEqual(real_identity(), TARGET)
            device.pop("USB Serial Number")
            with self.assertRaises(m.Stop):
                real_identity()

    def test_reset_waits_for_net_and_rechecks_identity(self):
        handshake = [b"OK 1", b"CFG DEVELOPMENT"]
        self.usb.side_effect = handshake + [b"NET 1 1 0"] + handshake + [b"NET 1 1 1"]
        with patch.object(m.time, "sleep"), patch.object(m.os.path, "exists", return_value=True), \
                patch.object(m.os, "lstat", return_value=MagicMock(st_mode=0o020600)), \
                patch.object(m.bridge, "serial_session", return_value=contextlib.nullcontext(3)), \
                patch.object(m.bridge, "settle"), real_reset(TARGET) as fd:
            self.assertEqual(fd, 3)
        self.assertEqual(self.pick.call_count, 3)
        self.assertEqual(self.commands(), [b"HELLO 1", b"CFG MODE", b"NET STATUS"]*2)

    def test_reject_noise_then_require_fresh_triple(self):
        triple = [b"OK 1", b"CFG DEVELOPMENT", b"NET 1 1 1"]
        self.usb.side_effect = triple[:2] + [b"private-startup-line", m.Stop("mixed response")] + triple
        with patch.object(m.time, "sleep"), patch.object(m.bridge, "settle") as settle:
            m.wait_net(1)
        self.assertEqual(settle.call_count, 2)
        self.assertEqual(self.commands()[-3:], [b"HELLO 1", b"CFG MODE", b"NET STATUS"])
        self.assertNotIn("private-startup-line", self.log.getvalue())

    def test_slow_net_and_timeout(self):
        replies = [b"OK 1", b"CFG DEVELOPMENT", b"NET 1 1 0"]
        self.usb.side_effect = replies + replies[:2] + [b"NET 1 1 1"]
        with patch.object(m.time, "sleep"), patch.object(m.bridge, "settle"), \
                patch.object(m.time, "monotonic", side_effect=[0, 0, 1, 82, 83]):
            m.wait_net(1)
        self.assertIn("USB +83s NET 1 1 1", self.log.getvalue())
        self.usb.side_effect = replies
        with patch.object(m.time, "sleep"), patch.object(m.bridge, "settle"), \
                patch.object(m.time, "monotonic", side_effect=[0, 0, 1, 151]), \
                self.assertRaisesRegex(m.Stop, "timeout"):
            m.wait_net(1)

    def test_bad_mode_disconnect_or_persistent_noise_stops(self):
        for replies in ([b"OK 1", b"CFG PROTECTED"], [m.Stop("USB disconnect")], [b"bad"]*4):
            self.usb.side_effect = replies
            with patch.object(m.time, "sleep"), patch.object(m.bridge, "settle"), \
                    self.assertRaises(m.Stop):
                m.wait_net(1)
        self.assertTrue(set(self.commands()) <= {b"HELLO 1", b"CFG MODE"})

    def test_setup_already_matches_preserves_state_without_sending(self):
        self.read.return_value = m.MATCH
        with patch.object(m.socket, "socket") as sock, patch.object(m, "smoke") as smoke:
            with self.assertRaisesRegex(m.Stop, "already configured.*mac_trial.py smoke"):
                m.trial("setup")
            sock.return_value.__enter__.return_value.listen.assert_not_called()
            self.answer.assert_not_called()
            self.usb.assert_not_called()
            self.wait.assert_not_called()
            smoke.assert_not_called()

    def test_setup(self):
        self.read.side_effect = ["EMPTY", m.MATCH]
        self.usb.side_effect = [b"OK CONFIG"]*3 + [b"OK REBOOT_REQUIRED"]
        with patch.object(m.socket, "socket") as sock, patch.object(m, "smoke") as smoke:
            m.trial("setup")
            sock.return_value.__enter__.return_value.bind.assert_called_once_with((str(MAC), 43105))
            smoke.assert_called_once()
        self.assertEqual(self.commands(), [b"CFG CANCEL", b"CFG IP 100.72.0.1",
                                           b"CFG PORT 43105", b"CFG SAVE"])
        self.assertEqual(self.read.call_count, 2)
        for private in (str(MAC), str(PEER), TARGET[1]):
            self.assertNotIn(private, self.log.getvalue())

    def test_rollback_only(self):
        self.network.return_value = MAC, None
        self.answer.return_value = "CLEAR R5"
        self.read.side_effect = [m.MATCH, "EMPTY"]
        self.usb.side_effect = [b"OK CONFIG"]*2 + [b"OK REBOOT_REQUIRED"]
        with patch.object(m.socket, "socket") as sock, patch.object(m, "smoke") as smoke:
            m.trial("clear")
            sock.assert_not_called()
            smoke.assert_not_called()
        self.assertEqual(self.commands(), [b"CFG CANCEL", b"CFG CLEAR ENDPOINT", b"CFG SAVE"])

    def test_occupied_port_and_cancel(self):
        with patch.object(m.socket, "socket") as sock:
            server = sock.return_value.__enter__.return_value
            server.bind.side_effect = OSError()
            with self.assertRaises(m.Stop):
                m.trial("setup")
            self.read.assert_not_called()
            server.bind.side_effect = None
            self.read.return_value = "EMPTY"
            self.answer.return_value = ""
            with self.assertRaises(m.Stop):
                m.trial("setup")
        self.usb.assert_not_called()

    def test_preserve_unknown_or_wrong_state(self):
        with patch.object(m.socket, "socket"), patch.object(m, "smoke") as smoke:
            for mode, value in [("setup", m.MATCH), ("clear", "EMPTY"), ("smoke", "EMPTY"),
                                ("setup", "OTHER TARGET"), ("clear", "OTHER TARGET")]:
                self.read.return_value = value
                with self.assertRaises(m.Stop):
                    m.trial(mode)
            self.usb.assert_not_called()
            smoke.assert_not_called()

    def test_change_during_staging(self):
        self.usb.return_value = b"OK CONFIG"
        self.pick.side_effect = [TARGET, (TARGET[0], "other")]
        with self.assertRaises(m.Stop):
            m.configure(1, TARGET, PAIR, False)
        self.assertNotIn(b"CFG SAVE", self.commands())
        self.assertEqual(self.commands()[-1], b"CFG CANCEL")

    def test_change_of_address(self):
        self.network.side_effect = [PAIR, (PEER, MAC)]
        self.usb.return_value = b"OK CONFIG"
        with self.assertRaises(m.Stop):
            m.configure(1, TARGET, PAIR, False)
        self.assertNotIn(b"CFG SAVE", self.commands())

    def test_bad_ack_or_failed_readback_never_opens(self):
        for ack in (OSError(), b"ERR CONFIG", b"OK REBOOT_REQUIRED"):
            self.usb.reset_mock()
            self.usb.side_effect = [b"OK CONFIG"]*3 + [ack]
            self.read.side_effect = ["EMPTY", "EMPTY"]
            with patch.object(m.socket, "socket"), patch.object(m, "smoke") as smoke:
                with self.assertRaises(m.Stop):
                    m.trial("setup")
                smoke.assert_not_called()
            self.assertEqual(self.commands().count(b"CFG SAVE"), 1)

    def test_smoke_without_save(self):
        self.read.return_value = m.MATCH
        with patch.object(m.socket, "socket"), patch.object(m, "smoke") as smoke:
            m.trial("smoke")
            smoke.assert_called_once()
        self.usb.assert_not_called()
        self.answer.assert_not_called()

    def test_receiver(self):
        for address, data in [(MAC, m.bridge.SMOKE), (PEER, b""),
                              (PEER, m.bridge.SMOKE*2), (PEER, m.bridge.SMOKE[:-1])]:
            rx, tx = socket.socketpair()
            with rx, tx:
                server = MagicMock()
                server.accept.return_value = rx, (str(address), 123)
                tx.sendall(data)
                tx.shutdown(socket.SHUT_WR)
                with self.assertRaises(m.Stop):
                    m.receive(server, PEER)

    def test_ack_and_receipt(self):
        rx, tx = socket.socketpair()
        with rx, tx:
            server = MagicMock()
            server.accept.return_value = rx, (str(PEER), 123)
            tx.settimeout(2)
            def gateway(fd, smoke):
                self.assertTrue(smoke)
                self.assertEqual(tx.recv(4), m.bridge.READY)
                tx.sendall(m.bridge.SMOKE)
                tx.shutdown(socket.SHUT_WR)
            self.check.side_effect = gateway
            m.smoke(1, server, PEER)
        self.assertIn("[PASS] Mac received one", self.log.getvalue())


if __name__ == "__main__":
    unittest.main()
