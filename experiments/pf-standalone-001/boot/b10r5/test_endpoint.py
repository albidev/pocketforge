"""Synthetic ESP-IDF NVS and ROM sessions. No serial port or network."""
import contextlib
import hashlib
import io
import ipaddress
import struct
import unittest
from unittest.mock import Mock, MagicMock, patch
import sys

import endpoint as e

MAC = ipaddress.IPv4Address("100.70.1.2")
TABLE = b"".join(struct.pack("<HBBII16sI", 0x50aa, *item, 0) for item in (
    (1, 2, 0x9000, 0x6000, b"nvs"), (1, 1, 0xf000, 4096, b"phy_init"),
    (0, 0, 0x10000, 1500*1024, b"factory")))
TABLE += b"\xeb\xeb" + b"\xff"*14 + hashlib.md5(TABLE, usedforsecurity=False).digest()


def config(dest=b"", port=0, size=900):
    return struct.pack("<33s64s16sxH", b"private-fixture", b"hidden-fixture",
                       dest, port).ljust(size, b"\0")


class Image:
    def __init__(self):
        self.data = bytearray(b"\xff"*0xf000)
        self.data[0x8000:0x8080] = TABLE
        self.calls = []
        self.page(0)
        self.add(0, b"pf_gateway", 1, b"\x03")

    def page(self, index):
        self.start = 0x9000 + index*4096
        h = struct.pack("<IIB", 0xfffffffe, index, 0xfe).ljust(28, b"\xff")
        self.data[self.start:self.start+32] = h + e.crc(h[4:])
        self.slot = 0

    def add(self, ns, key, kind, value, chunk=255, payload=b"", erased=False):
        span = 1 + (len(payload)+31)//32
        h = bytearray(struct.pack("<BBBBI16s8s", ns, kind, span, chunk, 0, key, value))
        h[4:8] = e.crc(h[:4] + h[8:])
        a = self.start + 64 + self.slot*32
        self.data[a:a+32+len(payload)] = h + payload
        for i in range(self.slot, self.slot+span):
            self.data[self.start+32+i//4] &= ~((3 if erased else 1) << (2*(i%4)))
        self.slot += span
        return a

    def blob(self, data, key=b"config_v2", ns=3, split=False, erased=False):
        chunks = [data[:64], data[64:]] if split else [data]
        first = 128 if split else 0
        for i, part in enumerate(chunks):
            if i:
                self.page(1)
            meta = struct.pack("<H2x", len(part)) + e.crc(part)
            addr = self.add(ns, key, 0x42, meta, first+i, part, erased)
        self.add(ns, key, 0x48, struct.pack("<IBB", len(data), len(chunks), first),
                 erased=erased)
        return addr

    def read(self, address, length):
        self.calls.append((address, length))
        return bytes(self.data[address:address+length])


class Endpoint(unittest.TestCase):
    def setUp(self):
        self.image = Image()
        self.api = Mock()
        self.esp = MagicMock(CHIP_NAME="ESP32-S3", IS_STUB=False, secure_download_mode=False)
        self.api.detect_chip.return_value = contextlib.nullcontext(self.esp)
        self.esp.get_secure_boot_enabled.return_value = False
        self.esp.get_flash_encryption_enabled.return_value = False
        self.esp.read_flash.side_effect = self.image.read

    def inspect(self):
        return e.inspect_chip(self.api, "fake", MAC)

    def test_empty_ignores_erased_and_other_namespace(self):
        old = self.image.blob(config(str(MAC).encode(), 43105), erased=True)
        other = self.image.blob(config(str(MAC).encode(), 43105), ns=2)
        self.image.blob(config())
        self.assertEqual(self.inspect(), "EMPTY")
        self.assertNotIn((old, 32), self.image.calls)
        self.assertNotIn((other+32, 900), self.image.calls)
        self.api.reset_chip.assert_called_once_with(self.esp, "hard-reset")

    def test_match_split_v2_over_v1(self):
        self.image.blob(config(size=116), b"config_v1")
        self.image.blob(config(str(MAC).encode(), 43105), split=True)
        self.assertEqual(self.inspect(), "MATCH MAC TCP 43105")

    def test_legacy_and_other(self):
        self.image.blob(config(str(MAC).encode(), 443, 116), b"config_v1")
        self.assertEqual(self.inspect(), "OTHER TARGET / PRESERVE")
        self.assertEqual(e.classify(config(b"100.70.1.3", 43105), MAC), "OTHER TARGET / PRESERVE")
        self.assertIn("UNKNOWN", e.classify(config(str(MAC).encode(), 43105), None))

    def test_bad_or_partial_target(self):
        for record in [config(b"", 443), config(b"127.0.0.1", 43105), config(b"invalid", 1),
                       config(b"1"*16, 1), config(str(MAC).encode()), b""]:
            with self.assertRaises(ValueError):
                e.classify(record, MAC)

    def test_damaged_v2_never_falls_back(self):
        for offset in (0x9004, 0x9020, 0x9048, 0x9160):
            image = Image()
            image.blob(config(size=116), b"config_v1")
            image.blob(config())
            image.data[offset] ^= 1
            with self.assertRaises(ValueError):
                e.stored_record(image.read)

    def test_missing_duplicate_wrong_size(self):
        for records in [[], [config(), config()], [config(size=116)]]:
            image = Image()
            for data in records:
                image.blob(data)
            with self.assertRaises(ValueError):
                e.stored_record(image.read)

    def test_protected_or_wrong_target(self):
        for field in ("secure_download_mode", "IS_STUB", "CHIP_NAME"):
            with patch.object(self.esp, field, True), self.assertRaises(ValueError):
                self.inspect()
        for attr in ("get_flash_encryption_enabled", "get_secure_boot_enabled"):
            with patch.object(self.esp, attr, return_value=True), self.assertRaises(ValueError):
                self.inspect()
        self.assertEqual(self.image.calls, [])
        self.api.attach_flash.assert_not_called()

    def test_partition_mismatch(self):
        self.image.data[0x8070] ^= 1
        with self.assertRaises(ValueError):
            self.inspect()
        self.assertEqual(self.image.calls, [(0x8000, 128)])
        self.api.reset_chip.assert_called_once()

    def test_usb_failure_resets(self):
        self.esp.read_flash.side_effect = OSError("private-fixture")
        with self.assertRaises(OSError):
            self.inspect()
        self.api.reset_chip.assert_called_once()

    def test_redact_driver_and_exception(self):
        tool = Mock(__version__="5.7.0", cmds=self.api)
        def fail(*args):
            print("hidden-fixture", file=sys.stderr)
            raise OSError("private-fixture")
        self.esp.read_flash.side_effect = fail
        out = io.StringIO()
        with (patch.dict(sys.modules, esptool=tool), patch.object(sys, "argv", ["endpoint.py"]),
              patch.object(sys, "platform", "darwin"), patch.object(e.resource, "setrlimit"),
              patch.object(e, "local_ip", return_value=MAC),
              patch.object(e.bridge, "discover", return_value="/dev/null"),
              open("/dev/null") as f, patch.object(e.bridge, "check") as check,
              patch.object(e.bridge, "board", return_value=contextlib.nullcontext(f.fileno())),
              contextlib.redirect_stdout(out), contextlib.redirect_stderr(out),
              self.assertRaises(SystemExit) as exc):
            e.main()
        check.assert_called_once()
        self.assertEqual(len(check.call_args.args), 1)
        self.assertNotIn("fixture", out.getvalue() + str(exc.exception))
        self.assertIn("STOP", str(exc.exception))


if __name__ == "__main__":
    unittest.main()
