"""Local USB setup. Requires pyserial. Never logs credentials or pairing URLs."""
import argparse
import getpass
import ipaddress
import os
import re
import time
import serial

# ESP-IDF console messages can share the USB serial channel.
_LOG = re.compile(rb"^(?:\x1b\[[0-9;]*m)*[EWIDV] \(\d+\) ")

def exchange(port, command):
    raw = command.encode("ascii")
    if len(raw) > 128 or any(c < 32 or c > 126 for c in raw):
        raise ValueError("invalid command frame")
    port.write(raw + b"\n")
    port.flush()
    deadline = time.monotonic() + 8
    pending = bytearray()
    while time.monotonic() < deadline:
        pending.extend(port.read_until(b"\n", 263 - len(pending)))
        if not pending.endswith(b"\n"):
            if len(pending) >= 263:
                raise RuntimeError("oversized response; reconnect before retrying")
            continue
        response = bytes(pending[:-1])
        pending.clear()
        if _LOG.match(response):
            continue
        if not response.startswith((b"OK ", b"ERR ", b"CFG ")):
            raise RuntimeError("unexpected response; reconnect before retrying")
        try:
            return response.decode("ascii")
        except UnicodeDecodeError:
            raise RuntimeError("invalid response; reconnect before retrying") from None
    raise RuntimeError("response timeout; reconnect before retrying")

def main(argv=None):
    parser = argparse.ArgumentParser()
    parser.add_argument("device")
    parser.add_argument("--wifi-only", action="store_true",
                        help="configure Wi-Fi without changing the service endpoint")
    args = parser.parse_args(argv)
    if args.wifi_only:
        ssid = os.environ.get("PF_WIFI_SSID") or input("Wi-Fi SSID: ")
        password = os.environ.get("PF_WIFI_PASSWORD") or getpass.getpass("Wi-Fi password: ")
    else:
        ssid = input("Wi-Fi SSID: ")
        password = getpass.getpass("Wi-Fi password: ")
    if not 1 <= len(ssid) <= 32 or not 8 <= len(password) <= 63:
        raise ValueError("invalid Wi-Fi configuration")
    if any(not 32 <= ord(c) <= 126 for c in ssid + password):
        raise ValueError("only printable ASCII supported")

    commands = ["CFG SSID " + ssid, "CFG PASS " + password]
    if not args.wifi_only:
        ip = ipaddress.IPv4Address(input("Authorized Tailnet IPv4: "))
        if ip not in ipaddress.IPv4Network("100.64.0.0/10"):
            raise ValueError("not a Tailnet IPv4 address")
        service_port = int(input("Service port: "))
        if not 1 <= service_port <= 65535:
            raise ValueError("invalid service port")
        commands += ["CFG IP " + str(ip), "CFG PORT " + str(service_port)]

    with serial.Serial(args.device, 115200, timeout=0.2, write_timeout=5, exclusive=True) as port:
        port.reset_input_buffer()
        if exchange(port, "HELLO 1") != "OK 1":
            raise RuntimeError("handshake failed")
        if exchange(port, "CFG MODE") != "CFG DEVELOPMENT":
            raise RuntimeError("legacy provisioning disabled; use protected vault_cli")
        if exchange(port, "CFG CANCEL") != "OK CONFIG":
            raise RuntimeError("could not reset staged configuration")
        for cmd in commands:
            if exchange(port, cmd) != "OK CONFIG":
                exchange(port, "CFG CANCEL")
                raise RuntimeError("configuration rejected")
        if exchange(port, "CFG SAVE") != "OK REBOOT_REQUIRED":
            raise RuntimeError("save failed")
    print("Configuration saved. Power cycle the ESP32.")

if __name__ == "__main__":
    main()
