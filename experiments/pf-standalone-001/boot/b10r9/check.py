"""Live local stream with the original R5 receiver. No host discovery or network."""
import contextlib
import io
from pathlib import Path
import socket
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "b10r5"))
import bridge


class Peer:
    def __init__(self, sock, reject):
        self.socket = sock
        self.reject = reject
        self.sent = False
        self.wire = bytearray()

    def settimeout(self, seconds):
        self.socket.settimeout(min(seconds, 8))

    def sendall(self, data):
        assert not self.sent and data == b"PF5\n"
        self.sent = True
        self.socket.sendall(b"BAD\n" if self.reject else data)

    def recv(self, count):
        # Split all frames, including a possible truncated final frame.
        data = self.socket.recv(min(count, 2))
        self.wire.extend(data)
        return data


def run(name, report, count, ids, length, expected):
    with contextlib.ExitStack() as stack:
        rx, tx = [stack.enter_context(s) for s in socket.socketpair()]
        proc = stack.enter_context(subprocess.Popen(
            ["build/lab", name], stdin=tx, stdout=tx, stderr=subprocess.PIPE))
        tx.close()
        peer = Peer(rx, name == "bad-ready")
        receipt = "accepted"
        try:
            with contextlib.redirect_stdout(io.StringIO()):
                bridge.capture(peer)
        except bridge.Stop as exc:
            receipt = {"partial or unexpected callback sequence": "partial",
                       "truncated event": "truncated"}.get(str(exc))
            if not receipt:
                raise
        finally:
            try:
                stderr = proc.communicate(timeout=4)[1].decode()
            except subprocess.TimeoutExpired:
                proc.kill()
                raise
        assert proc.returncode == int(report != "complete"), stderr
        assert f"R9 {name} retained={count} report={report} reaped=1" in stderr.splitlines(), stderr
        assert peer.sent and receipt == expected, (name, receipt, stderr)
        frames = b"".join(f"R5:{i:02}:{int(event, 16):02}\n".encode()
                          for i, event in enumerate(ids, 1))
        assert len(ids) == int(count) and peer.wire == frames[:int(length)], name
        Path(f"build/host/{name}.wire").write_bytes(peer.wire)
        print(f"[PASS] R9 {name} retained={count} report={report} receiver={receipt} bytes={length}")


if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("Assertions required")
    Path("build/host").mkdir(exist_ok=True)
    cases = [row.split() for row in Path("cases.txt").read_text().splitlines()]
    assert [row[0] for row in cases] == [
        "normal", "reverse", "consumed", "both", "resume", "stall",
        "close", "lost", "truncate", "bad-ready", "normal"]
    for case in cases:
        run(*case)
