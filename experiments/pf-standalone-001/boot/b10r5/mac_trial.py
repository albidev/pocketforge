"""One owner-operated R5 trial from the development XIAO to this Mac."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import contextlib
import ipaddress
import json
import os
import socket
import stat
import subprocess
import sys
import time

import bridge
import endpoint
from bridge import Stop

MATCH = "MATCH MAC TCP 43105"


def identity():
    roots = bridge.inventory()
    path = bridge.ports(roots)
    devices = [d for d in roots if (d.get("idVendor"), d.get("idProduct")) == (0x303a, 0x1001)]
    if len(devices) != 1 or not devices[0].get("USB Serial Number"):
        raise Stop("one identifiable XIAO required")
    if bridge.ports(devices) != path:
        raise Stop("port not under the selected XIAO")
    return path, devices[0]["USB Serial Number"]


def same_board(target):
    if identity() != target:
        raise Stop("USB identity changed")


def pair(status):
    def address(node):
        addrs = [ipaddress.ip_address(a) for a in node["TailscaleIPs"]]
        valid = [a for a in addrs if a in bridge.TAILNET]
        if len(valid) != 1:
            raise Stop("missing or ambiguous Tailnet address")
        return valid[0]

    peers = [p for p in (status.get("Peer") or {}).values()
             if p.get("HostName", "").lower() == "pocketforge-gateway"]
    if status.get("BackendState") != "Running" or len(peers) != 1:
        raise Stop("one pocketforge-gateway on a running Tailnet required")
    if peers[0].get("Online") is not True:
        raise Stop("gateway offline on Tailnet")
    mac, peer = address(status["Self"]), address(peers[0])
    if mac == peer:
        raise Stop("duplicate address")
    return mac, peer


def network(clear=False):
    local = endpoint.local_ip()
    if local is None:
        raise Stop("cannot identify this Mac on Tailscale")
    if clear:
        return local, None
    status = json.loads(subprocess.check_output(
        ["tailscale", "status", "--json"], stderr=subprocess.DEVNULL, timeout=6))
    mac, peer = pair(status)
    if mac != local:
        raise Stop("inconsistent local Tailscale address")
    return mac, peer


def recheck(target, addresses):
    same_board(target)
    if network(addresses[1] is None) != addresses:
        raise Stop("Tailnet selection changed")


def wait_net(fd):
    # Only the read-only post-reset handshake may be repeated. Never accept
    # a substring, a delayed NET line, or a partial exchange as readiness.
    start = time.monotonic()
    noise = 0
    last = None
    report = 0
    while time.monotonic() - start < 150:
        try:
            hello = bridge.exchange(fd, b"HELLO 1")
            if hello != b"OK 1":
                raise Stop("unexpected startup reply")
            mode = bridge.exchange(fd, b"CFG MODE")
            if mode != b"CFG DEVELOPMENT":
                raise Stop("development mode not confirmed after reset")
            net = bridge.exchange(fd, b"NET STATUS")
            if net not in (b"NET 0 0 0", b"NET 1 0 0", b"NET 1 1 0", b"NET 1 1 1"):
                raise Stop("unexpected startup reply")
        except Stop as exc:
            if str(exc) not in ("mixed response", "reply too long", "unexpected startup reply"):
                raise
            noise += 1
            if noise > 3:
                raise Stop("unexpected serial replies during startup") from None
            print("Startup serial noise / retrying read-only handshake", flush=True)
        else:
            elapsed = int(time.monotonic() - start)
            if net != last or elapsed >= report:
                print(f"USB +{elapsed}s", net.decode("ascii"), flush=True)
                last, report = net, elapsed + 10
            if net == b"NET 1 1 1":
                return
        time.sleep(2)
        bridge.settle(fd, startup=True)
    raise Stop("NET readiness timeout after reset / check last USB status")


@contextlib.contextmanager
def after_reset(target):
    # The ROM session requested a hard reset. Wait for the same USB device.
    print("Waiting for the same XIAO and NET 1 1 1...", flush=True)
    time.sleep(16)
    path = target[0]
    for _ in range(15):
        if os.path.exists(path):
            break
        time.sleep(1)
    same_board(target)
    node = os.lstat(path)
    if not stat.S_ISCHR(node.st_mode):
        raise Stop("invalid serial node")
    with bridge.serial_session(path, node, startup=True) as fd:
        same_board(target)
        wait_net(fd)
        same_board(target)
        print("[PASS] same XIAO / NET 1 1 1")
        yield fd


def configure(fd, target, addresses, clear):
    mac, peer = addresses
    if mac not in bridge.TAILNET or (peer is None) != clear:
        raise Stop("invalid destination")
    commands = [b"CFG CLEAR ENDPOINT"] if clear else [
        f"CFG IP {mac}".encode(), f"CFG PORT {bridge.PORT}".encode()]
    recheck(target, addresses)
    bridge.settle(fd, startup=True)
    try:
        for cmd in [b"CFG CANCEL", *commands]:
            if bridge.exchange(fd, cmd) != b"OK CONFIG":
                raise Stop("configuration rejected before save")
        recheck(target, addresses)
    except (Exception, KeyboardInterrupt):
        with contextlib.suppress(Exception):
            bridge.exchange(fd, b"CFG CANCEL")
        raise
    print("Saving once. Keep USB connected until readback.", flush=True)
    try:
        if bridge.exchange(fd, b"CFG SAVE") != b"OK REBOOT_REQUIRED":
            raise Stop("save not acknowledged")
    except (Exception, KeyboardInterrupt):
        raise Stop("save uncertain / inspect with endpoint.py before any retry") from None
    print("[PASS] save acknowledged / readback pending", flush=True)


def receive(server, peer):
    conn, remote = server.accept()
    with conn:
        if remote[0] != str(peer):
            raise Stop("unexpected Tailnet peer")
        conn.settimeout(8)
        conn.sendall(bridge.READY)
        print("Mac accepted expected gateway / PF5 sent", flush=True)
        data = bytearray()
        while len(data) <= len(bridge.SMOKE):
            part = conn.recv(len(bridge.SMOKE) + 1 - len(data))
            if not part:
                break
            data.extend(part)
        if data != bridge.SMOKE:
            raise Stop("missing, incomplete or extra event")
        print("Mac verified one SMOKE and EOF", flush=True)


def smoke(fd, server, peer):
    server.settimeout(10)
    server.listen(1)
    with ThreadPoolExecutor(max_workers=1) as pool:
        result = pool.submit(receive, server, peer)
        bridge.check(fd, smoke=True)
        result.result()
    print("[PASS] Mac received one synthetic R5 SMOKE from the expected gateway")


def trial(mode):
    clear = mode == "clear"
    addresses = network(clear)
    mac, peer = addresses
    target = identity()
    with contextlib.ExitStack() as stack:
        if not clear:
            server = stack.enter_context(socket.socket(socket.AF_INET, socket.SOCK_STREAM))
            try:
                server.bind((str(mac), bridge.PORT))
            except OSError:
                raise Stop("cannot reserve this Mac's Tailnet TCP 43105") from None
        print("USB inspection resets the XIAO. Keep only this board connected.")
        with bridge.board(startup=True) as fd:
            same_board(target)
            bridge.check(fd)
        same_board(target)
        before = endpoint.private_read(target[0], mac)
        print("STORED ENDPOINT", before)
        if mode == "setup" and before == MATCH:
            raise Stop("already configured for this Mac / no change or connection / "
                       "use mac_trial.py smoke only if receipt is still pending")
        expected = "EMPTY" if mode == "setup" else MATCH
        if before != expected:
            raise Stop("unexpected stored destination / no change or connection")
        if mode != "smoke":
            action = "CLEAR R5" if clear else "SAVE R5"
            change = "restore empty endpoint" if clear else "this Mac TCP 43105 and one SMOKE"
            print("[PASS] dry run /", change, "/ no changes yet")
            if input(f"Rewrite development settings and reset? Type {action}: ") != action:
                raise Stop("cancelled before save")
            with after_reset(target) as fd:
                configure(fd, target, addresses, clear)
            # ROM readback itself resets the board, loading the committed settings.
            same_board(target)
            after = endpoint.private_read(target[0], mac)
            if after != ("EMPTY" if clear else MATCH):
                raise Stop("stored destination readback mismatch / do not retry")
            print("[PASS] stored destination verified /", after)
        with after_reset(target) as fd:
            if clear:
                print("[PASS] empty destination restored / no stream")
            else:
                recheck(target, addresses)
                bridge.settle(fd, startup=True)
                smoke(fd, server, peer)


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("mode", choices=("setup", "smoke", "clear"))
    args = parser.parse_args()
    if sys.platform != "darwin":
        raise Stop("macOS required")
    trial(args.mode)


if __name__ == "__main__":
    try:
        main()
    except Stop as exc:
        sys.exit("STOP: " + str(exc))
    except (Exception, KeyboardInterrupt):
        sys.exit("STOP: USB or Tailnet trial incomplete / check endpoint.py before another save")
