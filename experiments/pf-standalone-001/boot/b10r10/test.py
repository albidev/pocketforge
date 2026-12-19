"""Linux host. No named sockets, device discovery or stock files."""
import contextlib
from pathlib import Path
import io
import os
import socket
import subprocess
import tempfile
import unittest
from unittest.mock import patch
import stock


def sample(label, pids):
    # A point sample of the host processes, never a target peak or bound.
    try:
        total = 0
        for pid in pids:
            rows = Path(f"/proc/{pid}/smaps_rollup").read_text().splitlines()
            total += int(next(row for row in rows if row.startswith("Pss:")).split()[1])
    except (OSError, StopIteration):
        print(f"HOST {label} PSS unavailable", flush=True)
        return
    print(f"HOST {label} processes={len(pids)} PSS_KiB={total}", flush=True)


class Lifecycle(unittest.TestCase):
    @contextlib.contextmanager
    def relay(self, mode="observe"):
        with contextlib.ExitStack() as stack:
            rx, tx = [stack.enter_context(x) for x in socket.socketpair(socket.AF_UNIX, socket.SOCK_DGRAM)]
            # Avoid readline() buffering the final report ahead of the
            # descriptor reads performed by communicate(timeout=...).
            p = stack.enter_context(subprocess.Popen(["build/relay", mode], stdin=rx,
                                                    stdout=subprocess.PIPE, bufsize=0))
            rx.close()
            try:
                self.assertEqual(p.stdout.readline(), b"R10 ARMED\n")
                yield p, tx
            finally:
                if p.poll() is None:
                    p.kill()

    def check_exit(self, p, status, line):
        out = p.communicate(timeout=7)[0]
        self.assertEqual((p.returncode, out.decode().strip()), (status, line))

    def worker_pid(self, p):
        row = p.stdout.readline().decode().strip()
        self.assertRegex(row, r"^R10 WORKER [1-9][0-9]*$")
        return int(row.split()[-1])

    def test_idle_and_invalid(self):
        with self.relay() as (p, tx):
            sample("armed", [p.pid])
            self.check_exit(p, 4, "R10 IDLE worker=0")
        for msg in (b"", b"\x01", b"\x01\x01\x01", b"\x02\x02", b"\x01\x02"):
            with self.relay() as (p, tx):
                tx.send(msg)
                self.check_exit(p, 5, "R10 INVALID worker=0")

    def test_partial(self):
        with self.relay() as (p, tx):
            for i in range(1, 7):
                tx.send(bytes((i, i)))
            worker = self.worker_pid(p)
            sample("active", [p.pid, worker])
            self.check_exit(p, 1, "R10 PARTIAL retained=6 acked=6 close=1 release=1 reaped=1")
            self.assertFalse(Path(f"/proc/{worker}").exists())

    def test_exit_before_worker_line_is_read(self):
        # Both short lines must still be readable after the relay exits.
        with self.relay() as (p, tx):
            subprocess.run(["build/frontend", "normal"], stdin=tx, timeout=4, check=True)
            p.wait(timeout=7)
            self.worker_pid(p)
            self.check_exit(p, 0, "R10 DONE retained=11 acked=11 close=1 release=1 reaped=1")

    def test_processes(self):
        for mode, order in (("observe", "normal"), ("stall", "normal"), ("observe", "reverse")):
            with self.relay(mode) as (p, tx):
                subprocess.run(["build/frontend", order], stdin=tx, timeout=4, check=True)
                self.worker_pid(p)
                if mode == "stall":
                    self.check_exit(p, 6, "R10 UNCONFIRMED retained=11 queued=11 reaped=1")
                else:
                    self.check_exit(p, 0, "R10 DONE retained=11 acked=11 close=1 release=1 reaped=1")


class Preflight(unittest.TestCase):
    def test_load_segments(self):
        rows = ("LOAD 0x0 0x0000 0x0 0x0432 0x0800 R 0x1000\n"
                "LOAD 0x0 0x0fff 0x0 0x0001 0x0002 RW 0x1000\n")
        def parse(text):
            return subprocess.run(["awk", "-v", "name=demo", "-v", "bytes=9000",
                                   "-f", "loads.awk"], input=text, capture_output=True, text=True)
        self.assertEqual(parse(rows).stdout.strip(),
                         "R10 ELF demo file_bytes=9000 load_bytes=2050 zero_bytes=975 pages4k=2")
        for bad in ("", rows.replace("0x0432", "0x0900"), rows.replace("0x0fff", "not-hex")):
            self.assertNotEqual(parse(bad).returncode, 0)

    def test_local_only(self):
        with patch.dict(os.environ, {}, clear=True), patch.object(subprocess, "check_output") as run:
            for endpoint in ("ssh://remote", "tcp://remote", ""):
                run.return_value = endpoint
                with self.assertRaises(SystemExit):
                    stock.local_docker()
            run.return_value = "unix:///var/run/docker.sock"
            self.assertEqual(stock.local_docker()[-1], run.return_value)
            os.environ["DOCKER_HOST"] = "tcp://remote"
            with self.assertRaises(SystemExit):
                stock.local_docker()

    def test_private_stage(self):
        with tempfile.TemporaryDirectory() as tmp, contextlib.ExitStack() as stack:
            (Path(tmp)/"staging").mkdir()
            stack.enter_context(patch.object(stock.offline.preflight, "LAB", Path(tmp)))
            stack.enter_context(patch.object(stock.offline, "local_image", return_value="fixture"))
            stack.enter_context(patch.object(stock, "local_docker", return_value=["docker"]))
            inspect = stack.enter_context(patch.object(stock.offline, "inspect_image"))
            build = stack.enter_context(patch.object(subprocess, "check_output"))
            run = stack.enter_context(patch.object(subprocess, "run"))
            build.return_value = "bad-id"
            with self.assertRaises(SystemExit):
                stock.main()
            inspect.assert_not_called()
            build.return_value = "sha256:" + "a"*64
            with contextlib.redirect_stdout(io.StringIO()):
                stock.main()
            directory = inspect.call_args.args[1]
            self.assertFalse(directory.exists())
            cmd = run.call_args.args[0]
            self.assertIn(f"{directory}:/stock:ro", cmd)
            self.assertIn("--read-only", cmd)
            self.assertEqual(cmd[cmd.index("--network")+1], "none")
            self.assertEqual(cmd[-3:], ["sh", "check.sh", "stock"])


if __name__ == "__main__":
    unittest.main(verbosity=2)
