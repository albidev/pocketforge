"""B10 R5 lab. One local ESP32 check, one synthetic test or one Tailnet capture."""
import argparse
import contextlib
import fcntl
import ipaddress
import os
import plistlib
import re
import select
import socket
import stat
import subprocess
import sys
import termios
import time

READY = b"PF5\n"
SMOKE = b"R5:00:00\n"
PORT = 43105
EVENTS = ("SMOKE", "INIT_ENTER", "INIT_END", "LOAD_ENTER", "LOAD_OK",
          "FIRST_RUN_ENTER", "FIRST_RUN_END", "MENU_KEY", "UNLOAD_ENTER",
          "UNLOAD_END", "DEINIT_ENTER", "DEINIT_END", "LOAD_FAILED")
TAILNET = ipaddress.IPv4Network("100.64.0.0/10")


class Stop(Exception):
    pass


def ports(nodes):
    # A nested USB device begins a new identity, even below a matching hub.
    found = set()
    matched = False

    def visit(item, match=False):
        nonlocal matched
        if "idVendor" in item or "idProduct" in item:
            match = (item.get("idVendor"), item.get("idProduct")) == (0x303A, 0x1001)
            matched |= match
        path = item.get("IOCalloutDevice", "")
        if match and isinstance(path, str) and re.fullmatch(r"/dev/cu\.usbmodem[A-Za-z0-9_-]+", path):
            found.add(path)
        for child in item.get("IORegistryEntryChildren", []):
            visit(child, match)

    for node in nodes:
        visit(node)
    if not matched:
        raise Stop("no USB device 303a:1001 detected, check XIAO and data cable")
    if not found:
        raise Stop("303a:1001 detected but no matching /dev/cu.usbmodem* callout")
    if len(found) > 1:
        raise Stop(f"{len(found)} matching serial ports, leave only the lab XIAO connected")
    return found.pop()


def inventory():
    if sys.platform != "darwin":
        raise Stop("USB check requires macOS")
    # -c selects USB roots. -l also includes properties of their serial children.
    data = subprocess.check_output(
        ["/usr/sbin/ioreg", "-a", "-l", "-r", "-c", "IOUSBHostDevice"], timeout=8)
    return plistlib.loads(data)


def discover():
    return ports(inventory())


def settle(fd, *, startup=False):
    """Consume only pre-request bytes. Never use them to satisfy a request."""
    # Boot logs can arrive in hundreds of small endpoint transfers.
    timeout, reads, limit, quiet = (90, 16384, 524288, 0.8) if startup else (3, 128, 16384, 0.4)
    start = time.monotonic()
    deadline = start + timeout
    report = start + 10
    total = 0
    for _ in range(reads):
        now = time.monotonic()
        if now >= report:
            print(f"Waiting for USB quiet / {total} bytes discarded", flush=True)
            report = now + 10
        if deadline - now < quiet:
            break
        if not select.select([fd], [], [], quiet)[0]:
            return total
        try:
            chunk = os.read(fd, min(1024, limit - total))
        except BlockingIOError:
            continue
        if not chunk:
            raise Stop("USB disconnect before handshake")
        total += len(chunk)
        if total >= limit:
            break
    raise Stop(f"serial input still active ({total} bytes), no commands sent")


@contextlib.contextmanager
def board(*, startup=False):
    path = discover()
    print("ESP32 USB candidate", path)
    node = os.lstat(path)
    if not stat.S_ISCHR(node.st_mode):
        raise Stop("invalid serial node")
    if input("Only the lab XIAO connected, console unplugged. Type XIAO to confirm: ") != "XIAO":
        raise Stop("cancelled")
    if discover() != path:
        raise Stop("USB selection changed during confirmation")
    with serial_session(path, node, startup=startup) as fd:
        yield fd


@contextlib.contextmanager
def serial_session(path, node, *, startup=False):
    """Exclusive session on a previously verified device node."""
    fd = os.open(path, os.O_RDWR | os.O_NONBLOCK | os.O_NOFOLLOW | os.O_NOCTTY)
    try:
        actual = os.fstat(fd)
        if not os.path.samestat(node, actual) or node.st_rdev != actual.st_rdev or not os.isatty(fd):
            raise Stop("port changed")
        fcntl.ioctl(fd, termios.TIOCEXCL)
        try:
            old = termios.tcgetattr(fd)
            cfg = termios.tcgetattr(fd)
            cfg[:6] = [0, 0, termios.CS8 | termios.CREAD | termios.CLOCAL, 0,
                       termios.B115200, termios.B115200]
            cfg[6][termios.VMIN], cfg[6][termios.VTIME] = 1, 0
            try:
                termios.tcsetattr(fd, termios.TCSANOW, cfg)
                discarded = settle(fd, startup=startup)
                if discarded:
                    print(f"USB quiet after discarding {discarded} pre-request bytes")
                yield fd
            finally:
                termios.tcsetattr(fd, termios.TCSANOW, old)
        finally:
            fcntl.ioctl(fd, termios.TIOCNXCL)
    finally:
        os.close(fd)


# Same ESP-IDF console prefix as the development setup CLI. Only complete
# lines are discarded. Never search within a line for an acknowledgement.
LOG_PREFIX = re.compile(rb"^(?:\x1b\[[0-9;]{0,16}m){0,4}[EWIDV] \([0-9]{1,16}\) ")


def stream_reply(fd, end):
    pending = bytearray()
    reply = None
    skipped = total = 0
    while True:
        wait = end - time.monotonic()
        if wait <= 0 or not select.select([fd], [], [], wait)[0]:
            raise Stop("USB timeout")
        chunk = os.read(fd, 512)
        if not chunk:
            raise Stop("USB disconnect")
        total += len(chunk)
        if total > 8192:
            raise Stop("stream input budget exceeded")
        pending.extend(chunk)
        while b"\n" in pending:
            line, _, pending = pending.partition(b"\n")
            if len(line) > 1023:
                raise Stop("oversize serial line")
            if LOG_PREFIX.match(line):
                skipped += 1
                if skipped > 32:
                    raise Stop("too many diagnostic lines")
                continue
            if reply is not None:
                raise Stop("mixed response")
            if len(line) > 63:
                raise Stop(f"unrecognized serial line ({len(line)} bytes)")
            reply = bytes(line)
        if len(pending) > 1023:
            raise Stop("oversize serial line")
        if reply is not None and not pending:
            return reply, skipped


def exchange(fd, cmd):
    wire = cmd + b"\n"
    if os.write(fd, wire) != len(wire):
        raise Stop("short USB write")
    end = time.monotonic() + 4
    if cmd in (b"OPEN", b"RECV", b"CLOSE") or cmd.startswith(b"SEND "):
        phase = cmd.split()[0].decode("ascii")
        try:
            reply, skipped = stream_reply(fd, end)
        except Stop as exc:
            raise Stop(f"{phase} / {exc}") from None
        if skipped:
            print(f"USB {phase} / skipped {skipped} ESP-IDF log lines", flush=True)
        return reply
    line = bytearray()
    while len(line) < 64:
        wait = end - time.monotonic()
        if wait <= 0 or not select.select([fd], [], [], wait)[0]:
            raise Stop("USB timeout")
        chunk = os.read(fd, 64 - len(line))
        if not chunk:
            raise Stop("USB disconnect")
        line.extend(chunk)
        if b"\n" in line:
            if line.count(b"\n") != 1 or line[-1] != 10:
                raise Stop("mixed response")
            return bytes(line[:-1])
    raise Stop("reply too long")


def check(fd, smoke=False):
    if exchange(fd, b"HELLO 1") != b"OK 1" or exchange(fd, b"CFG MODE") != b"CFG DEVELOPMENT":
        raise Stop("expected development gateway")
    net = exchange(fd, b"NET STATUS")
    if net not in (b"NET 0 0 0", b"NET 1 0 0", b"NET 1 1 0", b"NET 1 1 1"):
        raise Stop("invalid NET status")
    print(net.decode("ascii"))
    if net != b"NET 1 1 1":
        raise Stop("Tailnet not ready")
    if not smoke:
        print("[PASS] USB development gateway / NET only / endpoint untested")
        return
    print("USB OPEN / waiting for gateway", flush=True)
    reply = exchange(fd, b"OPEN")
    if reply == b"ERR PROBE_DISABLED":
        raise Stop("no configured Tailnet endpoint")
    if reply in (b"ERR UNREACHABLE", b"ERR BUSY", b"ERR OFFLINE"):
        raise Stop("OPEN / " + reply.decode("ascii"))
    if reply != b"OK OPEN":
        raise Stop("OPEN / unexpected response")
    print("USB OPEN acknowledged / waiting for PF5", flush=True)
    try:
        banner = b""
        for _ in range(12):
            reply = exchange(fd, b"RECV")
            if reply == b"WAIT":
                continue
            if not re.fullmatch(rb"DATA (?:[0-9a-f]{2}){1,4}", reply):
                raise Stop("invalid receiver response")
            banner += bytes.fromhex(reply[5:].decode())
            if not READY.startswith(banner):
                raise Stop("unexpected receiver")
            if banner == READY:
                break
        else:
            raise Stop("receiver not ready")
        print("USB RECV verified PF5 / sending one SMOKE", flush=True)
        if exchange(fd, b"SEND " + SMOKE.hex().encode()) != b"OK SEND":
            raise Stop("send failed")
    finally:
        previous = sys.exc_info()[1]
        try:
            if exchange(fd, b"CLOSE") != b"OK CLOSE":
                raise Stop("CLOSE / stream cleanup unknown")
        except (Stop, OSError):
            if previous is None:
                raise
            print("USB CLOSE unconfirmed / wait for stream expiry", flush=True)
    print("Gateway acknowledged SMOKE. Verify receipt on the Mac.")


def capture(conn):
    start = time.monotonic()
    conn.settimeout(3)
    conn.sendall(READY)
    pending = bytearray()
    seq = 0
    history = []
    while True:
        wait = start + 75 - time.monotonic()
        if wait <= 0:
            raise Stop("time budget exceeded")
        conn.settimeout(min(wait, 28))
        chunk = conn.recv(9 - len(pending))
        if not chunk:
            break
        pending.extend(chunk)
        if len(pending) != 9:
            continue
        if pending == SMOKE and not seq:
            history.append(0)
            seq = 1
        else:
            if not re.fullmatch(rb"R5:[0-9]{2}:[0-9]{2}\n", pending):
                raise Stop("invalid event")
            number, event = int(pending[3:5]), int(pending[6:8])
            if number != seq + 1 or not 1 <= event < len(EVENTS) or event in history or 0 in history:
                raise Stop("gap, duplicate or invalid event")
            history.append(event)
            seq = number
        print(f"{time.monotonic()-start:7.3f}s  {seq:02}  {EVENTS[history[-1]]}", flush=True)
        pending.clear()
    if pending:
        raise Stop("truncated event")
    if history == [0]:
        print("[PASS] Mac received synthetic R5 SMOKE")
        return
    prefix = [1, 2, 3, 4, 5, 6]
    if not any(history == prefix + keys + tail for keys in ([], [7])
               for tail in ([8, 9, 10, 11], [10, 11, 8, 9])):
        raise Stop("partial or unexpected callback sequence")
    print("[PASS] callback markers received / stock menu return unverified")


def listen(local, peer):
    local, peer = map(ipaddress.IPv4Address, (local, peer))
    if local not in TAILNET or peer not in TAILNET or local == peer:
        raise Stop("two distinct Tailnet IPv4 addresses required")
    with socket.socket() as server:
        server.bind((str(local), PORT))
        server.listen(1)
        server.settimeout(90)
        print("Waiting for one authorized ESP32 on Tailnet TCP", PORT, flush=True)
        conn, remote = server.accept()
        with conn:
            if remote[0] != str(peer):
                raise Stop("unexpected peer")
            capture(conn)


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--detect", action="store_true", help="check USB inventory without opening a port")
    mode.add_argument("--check", action="store_true")
    mode.add_argument("--listen", nargs=2, metavar=("MAC_IP", "ESP_IP"))
    mode.add_argument("--smoke", action="store_true",
                      help="only with the approved lab Mac already provisioned as endpoint")
    args = parser.parse_args()
    if args.detect:
        print("[PASS] USB candidate", discover(), "/ port not opened")
    elif args.listen:
        listen(*args.listen)
    else:
        if args.smoke and input("Authorized lab Mac already configured on TCP 43105? Type SMOKE: ") != "SMOKE":
            raise Stop("cancelled")
        with board() as fd:
            check(fd, args.smoke)


if __name__ == "__main__":
    try:
        main()
    except Stop as exc:
        sys.exit("STOP: " + str(exc))
    except (OSError, EOFError, ValueError, subprocess.SubprocessError, termios.error, KeyboardInterrupt):
        sys.exit("STOP: check USB connection, port ownership or Tailnet settings")
