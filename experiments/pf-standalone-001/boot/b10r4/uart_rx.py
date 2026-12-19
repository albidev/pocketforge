"""Private, bounded macOS USB serial observation. No terminal or transmit mode."""
import argparse
import contextlib
import fcntl
import json
import os
from pathlib import Path
import re
import select
import stat
import sys
import tempfile
import termios
import time

SPEEDS = {115200: termios.B115200, 19200: termios.B19200}
LIMIT = 2 * 1024 * 1024
MAX_CHUNKS = 8192
FLAGS = os.O_RDONLY | os.O_NOCTTY | os.O_NONBLOCK | os.O_NOFOLLOW


def port_node(name):
    if not re.fullmatch(r"/dev/cu\.usbserial-[A-Za-z0-9_-]+", name):
        raise ValueError("expected an explicit /dev/cu.usbserial-* adapter")
    node = os.lstat(name)
    if not stat.S_ISCHR(node.st_mode):
        raise ValueError("expected a serial character device")
    return node


@contextlib.contextmanager
def receiver(name, baud):
    node = port_node(name)
    fd = os.open(name, FLAGS)
    try:
        actual = os.fstat(fd)
        if not os.path.samestat(node, actual) or actual.st_rdev != node.st_rdev or not os.isatty(fd):
            raise ValueError("port changed or is not a tty")
        fcntl.ioctl(fd, termios.TIOCEXCL)
        try:
            old = termios.tcgetattr(fd)
            cfg = termios.tcgetattr(fd)
            cfg[:6] = [0, 0, termios.CS8 | termios.CREAD | termios.CLOCAL, 0, SPEEDS[baud], SPEEDS[baud]]
            cfg[6][termios.VMIN], cfg[6][termios.VTIME] = 1, 0
            try:
                termios.tcsetattr(fd, termios.TCSANOW, cfg)
                check = termios.tcgetattr(fd)
                mask = termios.CSIZE | termios.PARENB | termios.CSTOPB | termios.CREAD
                if (check[0] or check[3] or (check[2] & mask) != (termios.CS8 | termios.CREAD)
                        or check[4:6] != cfg[4:6]):
                    raise ValueError("raw 8N1 configuration rejected")
                yield fd
            finally:
                termios.tcsetattr(fd, termios.TCSANOW, old)
        finally:
            fcntl.ioctl(fd, termios.TIOCNXCL)
    finally:
        os.close(fd)


def record(fd, output, seconds, baud):
    start = time.monotonic_ns()
    deadline = start + seconds * 1_000_000_000
    total = chunks = 0

    def event(**data):
        data["us"] = (time.monotonic_ns() - start) // 1000
        output.write(json.dumps(data, separators=(",", ":")) + "\n")
        output.flush()

    event(kind="start", baud=baud, format="8N1")
    reason = "timeout"
    try:
        while total < LIMIT and chunks < MAX_CHUNKS:
            remaining = deadline - time.monotonic_ns()
            if remaining <= 0 or not select.select([fd], [], [], remaining / 1e9)[0]:
                break
            try:
                data = os.read(fd, min(4096, LIMIT - total))
            except BlockingIOError:
                continue
            if not data:
                raise OSError("serial port closed")
            event(kind="rx", hex=data.hex())
            total += len(data)
            chunks += 1
        else:
            reason = "limit"
    except KeyboardInterrupt:
        reason = "interrupted"
    except OSError:
        reason = "error"
        raise
    finally:
        event(kind="end", reason=reason, size=total, chunks=chunks)
    return total, reason


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--list", action="store_true", help="list names without opening any port")
    mode.add_argument("--check-port", metavar="PORT", help="check the USB adapter with all leads disconnected")
    mode.add_argument("--capture", metavar="PORT", help="only after board-specific electrical review")
    parser.add_argument("--baud", type=int, choices=SPEEDS, default=115200)
    parser.add_argument("--seconds", type=int, default=90)
    args = parser.parse_args()
    if sys.platform != "darwin" or os.geteuid() == 0:
        parser.error("normal macOS user required")
    if args.list:
        for path in sorted(Path("/dev").glob("cu.usbserial-*")):
            port_node(str(path))
            print(path)
        return
    if args.check_port:
        with receiver(args.check_port, args.baud):
            pass
        print("[PASS] adapter open / raw 8N1 / restored", args.baud)
        return
    if not 1 <= args.seconds <= 180:
        parser.error("duration must be 1..180 seconds")
    staging = Path.home() / "Projects/r36s-lab/staging"
    if not staging.is_dir() or staging.resolve() != staging:
        parser.error("expected a private local staging directory")
    if not sys.stdin.isatty() or input("Verified ground, TX pad, level and RX-only wiring? Type RX ONLY: ") != "RX ONLY":
        raise ValueError("capture cancelled before opening port")
    folder = Path(tempfile.mkdtemp(prefix="b10r4-rx.", dir=staging))
    print("PRIVATE CAPTURE", folder, flush=True)
    with (folder / "rx.jsonl").open("x", encoding="ascii") as output:
        with receiver(args.capture, args.baud) as fd:
            print("Listening. Ctrl-C stops local recording.", flush=True)
            count, reason = record(fd, output, args.seconds, args.baud)
    print("RX bytes", count, "stop", reason)
    if not count:
        raise ValueError("no bytes observed in this window. Cause unknown")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, EOFError, OSError, termios.error) as error:
        sys.exit("STOP: " + str(error))
