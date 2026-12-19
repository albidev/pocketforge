"""Local stored destination check for the development XIAO. No network probe."""
import contextlib
import hashlib
import ipaddress
import os
import resource
import struct
import subprocess
import sys
import zlib

import bridge


def require(ok):
    if not ok:
        raise ValueError("unrecognized storage")


def check_table(table):
    # ESP-IDF 5.3.3 partitions_singleapp_large.csv, plus table checksum.
    expected = [(1, 2, 0x9000, 0x6000, b"nvs"),
                (1, 1, 0xf000, 0x1000, b"phy_init"),
                (0, 0, 0x10000, 0x177000, b"factory")]
    for i, fields in enumerate(expected):
        magic, kind, sub, start, size, name, flags = struct.unpack_from(
            "<HBBII16sI", table, 32*i)
        require(magic == 0x50aa and flags == 0)
        require((kind, sub, start, size, name.rstrip(b"\0")) == fields)
    require(table[96:112] == b"\xeb\xeb" + b"\xff"*14)
    require(table[112:] == hashlib.md5(table[:96], usedforsecurity=False).digest())


def crc(data):
    return struct.pack("<I", zlib.crc32(data, 0xffffffff))


def headers(read):
    # ESP-IDF nvs_page.hpp and nvs_types.hpp. Skip erased slots and payloads.
    seen = set()
    for base in range(0x9000, 0xf000, 4096):
        page = read(base, 64)
        if page == b"\xff"*64:
            continue
        state, sequence, version = struct.unpack_from("<IIB", page)
        require(state in (0xfffffffe, 0xfffffffc) and version == 0xfe)
        require(sequence not in seen and crc(page[4:28]) == page[28:32])
        seen.add(sequence)
        bitmap = int.from_bytes(page[32:], "little")
        slots = [(bitmap >> (2*i)) & 3 for i in range(126)]
        require(1 not in slots)
        i = 0
        while i < 126:
            if slots[i] != 2:
                i += 1
                continue
            address = base + 64 + 32*i
            h = read(address, 32)
            require(crc(h[:4] + h[8:]) == h[4:8] and b"\0" in h[8:24])
            span = h[2]
            require(span and i + span <= 126 and slots[i:i+span] == [2]*span)
            if h[1] in (0x21, 0x41, 0x42):
                length = int.from_bytes(h[24:26], "little")
                require(span == 1 + (length + 31)//32)
            else:
                require(span == 1)
            yield h[0], h[8:24].split(b"\0", 1)[0], h, address + 32
            i += span


def stored_record(read):
    rows = list(headers(read))
    namespace, = [h for ns, key, h, _ in rows if ns == 0 and key == b"pf_gateway"]
    owner = namespace[24]
    require(namespace[1] == 1 and 0 < owner < 255)
    require(sum(ns == 0 and h[1] == 1 and h[24] == owner for ns, _, h, _ in rows) == 1)
    # Match the two firmware ABIs. Never fall back on a damaged current key.
    for key, size in ((b"config_v2", 900), (b"config_v1", 116)):
        items = [(h, addr) for ns, name, h, addr in rows if ns == owner and name == key]
        if not items:
            continue
        index, = [h for h, _ in items if h[1] == 0x48]
        total, count, first = struct.unpack_from("<IBB", index, 24)
        require(index[3] == 255 and total == size and first in (0, 128))
        require(1 <= count <= 6 and len(items) == count + 1)
        record = bytearray()
        for number in range(first, first + count):
            (h, addr), = [(h, addr) for h, addr in items if h[1] == 0x42 and h[3] == number]
            length = int.from_bytes(h[24:26], "little")
            require(0 < length <= size - len(record))
            payload = read(addr, length)
            require(crc(payload) == h[28:32])
            record.extend(payload)
        require(len(record) == size)
        return record
    raise ValueError("missing gateway record")


def classify(record, local):
    # pf_settings is the leading struct in both versions. Ignore Wi-Fi fields.
    require(len(record) in (116, 900))
    field = bytes(record[97:113])
    require(b"\0" in field)
    host = field.split(b"\0", 1)[0]
    port, = struct.unpack_from("<H", record, 114)
    if not host and port == 0:
        return "EMPTY"
    require(host and port)
    dest = ipaddress.IPv4Address(host.decode("ascii"))
    require(dest in bridge.TAILNET)
    if port == bridge.PORT and local is None:
        return "SET / MAC IP UNKNOWN / PRESERVE"
    if (dest, port) == (local, bridge.PORT):
        return "MATCH MAC TCP 43105"
    return "OTHER TARGET / PRESERVE"


def inspect_chip(api, path, local):
    with api.detect_chip(port=path, connect_attempts=3) as esp:
        try:
            require(esp.CHIP_NAME == "ESP32-S3" and not esp.IS_STUB)
            require(not esp.secure_download_mode and not esp.get_secure_boot_enabled()
                    and not esp.get_flash_encryption_enabled())
            api.attach_flash(esp)
            esp.flash_set_parameters(8 * 1024 * 1024)

            def read(address, size):
                require((address == 0x8000 and size == 128) or
                        (address >= 0x9000 and 0 < size <= 900 and address + size <= 0xf000))
                data = esp.read_flash(address, size)
                require(len(data) == size)
                return data

            check_table(read(0x8000, 128))
            record = stored_record(read)
            try:
                return classify(record, local)
            finally:
                record[:] = bytes(len(record))
        finally:
            api.reset_chip(esp, "hard-reset")


def local_ip():
    for tool in ("tailscale", "/Applications/Tailscale.app/Contents/MacOS/Tailscale"):
        try:
            raw = subprocess.check_output([tool, "ip", "-4"], stderr=subprocess.DEVNULL,
                                          timeout=5)
            addr = ipaddress.IPv4Address(raw.decode("ascii").strip())
            if addr in bridge.TAILNET:
                return addr
        except (OSError, ValueError, subprocess.SubprocessError):
            continue
    return None


def private_read(path, local):
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    with open(os.devnull, "w") as sink:
        try:
            with contextlib.redirect_stdout(sink), contextlib.redirect_stderr(sink):
                import esptool
                from esptool import cmds
                require(esptool.__version__.startswith("5."))
        except (Exception, SystemExit):
            sys.exit("STOP: run with the Python environment containing esptool 5")
        print("Checking stored destination privately...", flush=True)
        try:
            with contextlib.redirect_stdout(sink), contextlib.redirect_stderr(sink):
                result = inspect_chip(cmds, path, local)
        except (ValueError, struct.error):
            sys.exit("STOP: unverified board or storage / preserve settings")
        except (Exception, SystemExit, KeyboardInterrupt):
            sys.exit("STOP: USB ROM session incomplete / reconnect XIAO to Mac")
    return result


def main():
    if len(sys.argv) != 1 or sys.platform != "darwin":
        sys.exit("STOP: use endpoint.py on macOS without arguments")
    local = local_ip()
    path = bridge.discover()
    before = os.lstat(path)
    print("Read stored destination in RAM only. USB reset and reboot required.")
    with bridge.board() as fd:
        require(os.path.samestat(before, os.fstat(fd)))
        bridge.check(fd)
    require(bridge.discover() == path and os.path.samestat(before, os.lstat(path)))
    print("STORED ENDPOINT", private_read(path, local))


if __name__ == "__main__":
    try:
        main()
    except bridge.Stop as exc:
        sys.exit("STOP: " + str(exc))
    except (Exception, KeyboardInterrupt):
        sys.exit("STOP: check Mac USB selection and environment")
