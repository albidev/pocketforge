"""Host integration of the C client against the existing private fixture."""
import os
import socket
import subprocess
import sys
import tempfile

def main():
    assert len(sys.argv) in (3, 4)
    with tempfile.TemporaryFile() as lease:
        a, sa = socket.socketpair(socket.AF_UNIX, socket.SOCK_SEQPACKET)
        b, sb = socket.socketpair(socket.AF_UNIX, socket.SOCK_SEQPACKET)
        gate, release = os.pipe()
        inherited = (sa.fileno(), sb.fileno(), gate, lease.fileno())
        supervisor = subprocess.Popen([sys.argv[1], *map(str, inherited)], pass_fds=inherited)
        sa.close()
        sb.close()
        os.close(gate)
        b.close()
        client = None
        try:
            # One completion signal; the synthetic worker consumes it only after BEGIN.
            os.write(release, b"S")
            client = subprocess.Popen([sys.argv[2], *sys.argv[3:], str(a.fileno())], pass_fds=(a.fileno(),))
            a.close()
            assert client.wait(timeout=5) == 0
            assert supervisor.wait(timeout=5) == 0
        finally:
            a.close()
            os.close(release)
            for proc in (client, supervisor):
                if proc is not None and proc.poll() is None:
                    try:
                        proc.wait(timeout=5)
                    except subprocess.TimeoutExpired:
                        proc.kill()
                        proc.wait(timeout=5)

if __name__ == "__main__":
    main()
