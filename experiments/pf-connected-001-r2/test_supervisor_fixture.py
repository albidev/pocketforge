"""Host-only private supervisor process, synthetic telemetry and ownership."""
import fcntl
import os
from pathlib import Path
import socket
import struct
import subprocess
import sys
import tempfile
import time

ATTACH, BEGIN, CANCEL, POLL, STATE = range(1, 6)
OK, DENIED, PENDING, RESULT, MALFORMED = range(1, 6)
IDLE, BUSY, DRAINING = 1, 2, 3

def exchange(sock, op, view=0, ticket=0, packet=None):
    data = struct.pack("<BBBBQ4x", 1, op, view, 0, ticket) if packet is None else packet
    assert sock.send(data) == len(data)
    reply = sock.recv(65)
    assert len(reply) == 64
    version, actual, code, phase, epoch, client, token = struct.unpack_from("<BBBBQQQ", reply)
    assert version == 1 and actual == (0 if code == MALFORMED else op)
    assert epoch == 1
    assert not any(reply[52:])
    return code, phase, client, token, reply

def until(call, predicate):
    deadline = time.monotonic() + 5
    while True:
        reply = call()
        if predicate(reply):
            return reply
        assert time.monotonic() < deadline, reply
        time.sleep(0.01)

def blocked(path):
    with open(path, "rb") as file:
        try:
            fcntl.flock(file, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            return
        raise AssertionError("a second lease was admitted")

def test(binary):
    with tempfile.TemporaryDirectory(prefix="pf-supervisor-test-") as directory:
        path = Path(directory) / "lease"
        fd = os.open(path, os.O_CREAT | os.O_EXCL | os.O_RDWR, 0o600)
        a, server_a = socket.socketpair(socket.AF_UNIX, socket.SOCK_SEQPACKET)
        b, server_b = socket.socketpair(socket.AF_UNIX, socket.SOCK_SEQPACKET)
        a.settimeout(5)
        b.settimeout(5)
        gate, release = os.pipe()
        inherited = (server_a.fileno(), server_b.fileno(), gate, fd)
        proc = subprocess.Popen([binary, *map(str, inherited)], pass_fds=inherited)
        server_a.close()
        server_b.close()
        os.close(gate)
        os.close(fd)
        try:
            code, phase, client, _, _ = exchange(a, ATTACH)
            assert (code, phase, client) == (OK, IDLE, 1)
            blocked(path)
            assert exchange(b, ATTACH)[0] == DENIED
            for raw in (b"\x01", bytes([2, BEGIN, 1]) + bytes(13),
                        struct.pack("<BBBBQ4x", 1, BEGIN, 4, 0, 0),
                        struct.pack("<BBBBQ4x", 1, BEGIN, 1, 1, 0),
                        bytes(17)):
                assert exchange(a, BEGIN, packet=raw)[0] == MALFORMED
            code, phase, _, first, _ = exchange(a, BEGIN, view=1)
            assert (code, phase, first) == (OK, BUSY, 1)
            assert exchange(a, POLL, ticket=first)[:2] == (PENDING, BUSY)
            assert exchange(a, CANCEL, ticket=first + 1)[0] == DENIED
            assert exchange(a, BEGIN, view=2)[0] == DENIED
            # Actual channel closure, not just a synthetic generation change.
            a.close()
            attached = until(lambda: exchange(b, ATTACH), lambda r: r[0] == OK)
            assert attached[1:3] == (DRAINING, 2)
            assert exchange(b, BEGIN, view=1)[0] == DENIED
            blocked(path)
            os.write(release, b"S")
            until(lambda: exchange(b, STATE), lambda r: r[1] == IDLE)
            assert exchange(b, POLL, ticket=first)[0] == DENIED
            code, phase, _, second, _ = exchange(b, BEGIN, view=3)
            assert (code, phase, second) == (OK, BUSY, 2)
            os.write(release, b"S")
            result = until(lambda: exchange(b, POLL, ticket=second), lambda r: r[0] == RESULT)
            assert result[1:4] == (IDLE, 2, second)
            assert result[4][28:35] == bytes([3, 1, 2, 2, 2, 60, 1])
            assert struct.unpack_from("<IIII", result[4], 36) == (0xc0000202, 0xc0000201, 0xffffff00, 0xc0000201)
            assert exchange(b, POLL, ticket=second)[0] == DENIED
            code, _, _, third, _ = exchange(b, BEGIN, view=2)
            assert code == OK and third == 3
            assert exchange(b, CANCEL, ticket=third)[:2] == (OK, DRAINING)
            assert exchange(b, BEGIN, view=2)[0] == DENIED
            os.write(release, b"S")
            until(lambda: exchange(b, STATE), lambda r: r[1] == IDLE)
            assert exchange(b, POLL, ticket=third)[0] == DENIED
            code, _, _, fourth, _ = exchange(b, BEGIN, view=1)
            assert code == OK and fourth == 4
            os.write(release, b"X")
            crashed = until(lambda: exchange(b, POLL, ticket=fourth), lambda r: r[0] == RESULT)
            assert crashed[4][29] == 0 and not any(crashed[4][30:])
            code, _, _, fifth, _ = exchange(b, BEGIN, view=1)
            assert code == OK and fifth == 5
            # Closing the last client cannot terminate the outstanding child.
            b.close()
            blocked(path)
            assert proc.poll() is None
            os.close(release)
            release = -1
            assert proc.wait(timeout=5) == 0
            with open(path, "rb") as file:
                fcntl.flock(file, fcntl.LOCK_EX | fcntl.LOCK_NB)
        finally:
            a.close()
            b.close()
            if release >= 0:
                os.close(release)
            try:
                proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait(timeout=5)
    print("PASS standalone fixture: real private channels, stalled child, reload, late result, cancel, crash and final lease release")

if __name__ == "__main__":
    assert len(sys.argv) == 2
    test(sys.argv[1])
