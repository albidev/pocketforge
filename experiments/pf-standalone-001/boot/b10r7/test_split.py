"""Linux host. No physical devices or network listeners."""
import contextlib
import io
from pathlib import Path
import socket
import subprocess
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "b10r5"))
import bridge


def packets(events):
    return [bytes((n, event)) for n, event in enumerate(events, 1)]


def wire(events):
    return b"".join(f"R5:{n:02}:{event:02}\n".encode() for n, event in enumerate(events, 1))


NORMAL = list(range(1, 12))
REVERSE = NORMAL[:7] + [10, 11, 8, 9]


def verify_receiver(data):
    with contextlib.redirect_stdout(io.StringIO()), contextlib.ExitStack() as stack:
        mac, peer = [stack.enter_context(s) for s in socket.socketpair()]
        peer.sendall(data)
        peer.shutdown(socket.SHUT_WR)
        bridge.capture(mac)
        assert peer.recv(4) == bridge.READY


class Split(unittest.TestCase):
    def run_trace(self, source, mode="ready", expect="DONE"):
        with contextlib.ExitStack() as stack:
            rx, tx = [stack.enter_context(s) for s in socket.socketpair(socket.AF_UNIX, socket.SOCK_DGRAM)]
            proc = stack.enter_context(subprocess.Popen(["build/fixture", mode], stdin=rx,
                                                        stdout=subprocess.PIPE))
            try:
                self.assertEqual(proc.stdout.readline(), b"R7 ARMED\n")
                if isinstance(source, str):
                    subprocess.run(["build/frontend", source], stdin=tx, timeout=3, check=True,
                                   stdout=subprocess.DEVNULL)
                else:
                    for part in source:
                        tx.send(part)
                result = proc.communicate(timeout=6)[0]
            finally:
                if proc.poll() is None:
                    proc.kill()
            self.assertEqual(proc.returncode, int(expect != "DONE"), result)
        status, _, data = result.partition(b"\n")
        items = status.decode().split()
        self.assertEqual(items[:2], ["R7", expect], status)
        counts = {k: int(v) for k, v in (pair.split("=") for pair in items[2:])}
        self.assertEqual(counts["claims"], counts["releases"])
        self.assertEqual(counts["opens"], counts["closes"])
        self.assertLessEqual(counts["opens"], 1)
        return counts, data

    def test_external_frontend(self):
        for mode, order, sequence in (("ready", "normal", NORMAL), ("delayed", "reverse", REVERSE)):
            counts, data = self.run_trace(order, mode)
            self.assertEqual(counts["attempts"], 3 if mode == "delayed" else 1)
            self.assertEqual(counts["claims"], 2 if mode == "delayed" else 1)
            self.assertEqual(counts["opens"], 1)
            self.assertEqual(data, wire(sequence))
            verify_receiver(data)

    def test_menu_consumed(self):
        for order in (NORMAL, REVERSE):
            sequence = [n for n in order if n != 7]
            _, data = self.run_trace(packets(sequence))
            self.assertEqual(data, wire(sequence))
            verify_receiver(data)

    def test_live_before_quit(self):
        with contextlib.ExitStack() as stack:
            rx, tx = [stack.enter_context(s) for s in socket.socketpair(socket.AF_UNIX, socket.SOCK_DGRAM)]
            proc = stack.enter_context(subprocess.Popen(["build/fixture", "live"], stdin=rx,
                                                        stdout=subprocess.PIPE))
            self.assertEqual(proc.stdout.readline(), b"R7 ARMED\n")
            frames = packets(NORMAL)
            for part in frames[:6]:
                tx.send(part)
            # Withhold the menu and teardown until the delayed USB has drained the prefix.
            self.assertEqual(proc.stdout.read(54), wire(NORMAL[:6]))
            self.assertIsNone(proc.poll())
            for part in frames[6:]:
                tx.send(part)
            self.assertEqual(proc.stdout.read(45), wire(NORMAL)[54:])
            self.assertTrue(proc.stdout.readline().startswith(b"R7 DONE "))
            self.assertEqual(proc.wait(timeout=3), 0)

    def test_invalid_sequences(self):
        complete = packets(NORMAL)
        for group in ([b""], [b"\x01"], [b"\x01\x01\x00"], [b"\x01\x00"],
                      complete[1:2], complete[:1]*2, packets([1, 1]), packets([1, 3]),
                      packets([1, 2, 3, 12]), packets(NORMAL[:8] + [10]),
                      packets(NORMAL[:9] + [8]), packets(NORMAL[:7] + [7])):
            counts, data = self.run_trace(group, "delayed", "INVALID")
            self.assertFalse(data or counts["opens"])
        # A second launch cannot extend a completed but still buffered session.
        self.run_trace(complete + complete[:1], "delayed", "INVALID")

    def test_idle_without_usb(self):
        counts, data = self.run_trace([], expect="IDLE")
        self.assertFalse(data or any(counts.values()))

    def test_partial_then_fresh(self):
        counts, data = self.run_trace(packets(NORMAL[:-1]), expect="PARTIAL")
        self.assertEqual(counts["closes"], 1)
        self.assertEqual(data, wire(NORMAL[:-1]))
        with self.assertRaises(bridge.Stop):
            verify_receiver(data)
        _, data = self.run_trace("normal")
        verify_receiver(data)

    def test_usb_unavailable(self):
        for mode in ("absent", "offline"):
            counts, data = self.run_trace("normal", mode, "OFFLINE")
            self.assertGreater(counts["attempts"], 1)
            self.assertEqual(counts["claims"], 0 if mode == "absent" else counts["attempts"])
            self.assertFalse(data or counts["opens"])

    def test_failures_never_replay(self):
        for mode in ("protected", "stale", "bad-banner", "lost", "bad-close", "release-failed"):
            cleanup = mode in ("bad-close", "release-failed")
            counts, _ = self.run_trace("normal", mode, "CLEANUP" if cleanup else "LINK")
            self.assertEqual(counts["attempts"], 1)
            self.assertEqual(counts["sends"], 11 if cleanup else int(mode == "lost"))
            self.assertEqual(counts["opens"], int(mode not in ("protected", "stale")))


if __name__ == "__main__":
    unittest.main()
