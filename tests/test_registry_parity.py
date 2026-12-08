"""Both readers consume identical golden, boundary, malformed and seeded PFA1 bytes."""
import ctypes as c
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest
from unittest import mock

from pocketforge import registry

ROOT = Path(__file__).resolve().parents[1]
GOLDEN = (ROOT / "tests/fixtures/registry/golden.pfa").read_bytes()
RECORD = struct.Struct("<BBH256s129s129s65s257s")


def record(directory=b"b.app", app_id=None, name=b"N", version=b"0.0.0", path=b"run",
           state=0, reason=0, caps=0):
    return RECORD.pack(state, reason, caps, directory, directory if app_id is None else app_id,
                       name, version, path)


def index(*rows):
    return struct.pack("<3sBI", b"PFA", 1, len(rows)) + b"".join(rows)


class View(c.Structure):
    _fields_ = [("data", c.c_void_p), ("count", c.c_uint32)]


class Entry(c.Structure):
    _fields_ = [(name, c.c_char_p) for name in registry.FIELDS] + [
        ("state", c.c_uint8), ("reason", c.c_uint8), ("required", c.c_uint16),
    ]


class ReaderParity:
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        lib = Path(tmp.name) / "registry.so"
        subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-fPIC", "-shared",
                        "-Isdk/include", "sdk/src/registry.c", "sdk/src/storage_id.c",
                        "-o", str(lib)], cwd=ROOT, check=True)
        cls.lib = c.CDLL(str(lib))
        cls.lib.pf_registry_open.argtypes = [c.POINTER(View), c.c_void_p, c.c_size_t]
        cls.lib.pf_registry_get.argtypes = [c.POINTER(View), c.c_uint32, c.POINTER(Entry)]

    def agree(self, data, expected=None):
        view = View()
        self.assertEqual(self.lib.pf_registry_open(c.byref(view), GOLDEN, len(GOLDEN)), 0)
        self.assertIsNotNone(view.data)
        self.assertEqual(view.count, 2)
        status = self.lib.pf_registry_open(c.byref(view), data, len(data))
        try:
            rows = registry.decode(data)
            code = "OK"
        except registry.RegistryError as error:
            rows = []
            code = error.code
        if expected is not None:
            self.assertEqual(code, expected)
        statuses = {"OK": 0, "INVALID": 1, "VERSION": 2}
        self.assertIn(status, statuses.values())
        self.assertEqual(status, statuses[code])
        if status != 0:
            self.assertIsNone(view.data)
        self.assertEqual(view.count, len(rows))
        for i, row in enumerate(rows):
            item = Entry()
            self.assertEqual(self.lib.pf_registry_get(c.byref(view), i, c.byref(item)), 1)
            self.assertEqual(os.fsdecode(item.directory), row["directory"])
            for field in registry.FIELDS[1:]:
                self.assertEqual(getattr(item, field).decode(), row[field])
            self.assertEqual(item.state, registry.STATES.index(row["state"]))
            self.assertEqual(item.reason, registry.REASONS.index(row["reason"]))
            mask = sum(1 << registry.CAPS.index(cap) for cap in row["required"])
            self.assertEqual(item.required, mask)
        return code


class Parity(ReaderParity, unittest.TestCase):
    def test_parity_rejects_bad_api_results(self):
        real_open = self.lib.pf_registry_open
        real_get = self.lib.pf_registry_get

        def bad_mask(view, i, entry):
            result = real_get(view, i, entry)
            c.cast(entry, c.POINTER(Entry)).contents.required |= 0x8000
            return result

        with self.subTest(wrong="reserved capability bit"):
            with mock.patch.object(self.lib, "pf_registry_get", side_effect=bad_mask):
                with self.assertRaises(AssertionError):
                    self.agree(index(record(caps=511)), "OK")

        for wrong in (-1, 3, 1, "stale pointer"):
            def bad_open(view, data, size):
                previous = c.cast(view, c.POINTER(View)).contents.data
                result = real_open(view, data, size)
                if result != 2:
                    return result
                if wrong == "stale pointer":
                    c.cast(view, c.POINTER(View)).contents.data = previous
                    return result
                return wrong

            with self.subTest(wrong=wrong):
                with mock.patch.object(self.lib, "pf_registry_open", side_effect=bad_open):
                    with self.assertRaises(AssertionError):
                        self.agree(b"PFA\x02", "VERSION")

    def test_envelope_and_limits(self):
        for size in range(len(GOLDEN)):
            self.agree(GOLDEN[:size], "INVALID")
        self.agree(GOLDEN, "OK")
        self.agree(index(), "OK")
        for count in (256, 65536, 1 << 29, 0xffffffff):
            self.agree(struct.pack("<3sBI", b"PFA", 1, count), "INVALID")
        self.agree(GOLDEN + b"x", "INVALID")
        self.agree(b"bad\x02", "INVALID")
        for version in (0, 2, 255):
            self.agree(b"PFA" + bytes([version]), "VERSION")
            self.agree(b"PFA" + bytes([version]) + b"x" * 107525, "VERSION")
        rows = [record(f"org.{n:03d}".encode()) for n in range(129)]
        self.agree(index(*rows[:128]), "OK")
        self.agree(index(*rows), "INVALID")
        self.agree(index(*rows[:128]) + b"x", "INVALID")
        self.agree(b"x" * 107529, "INVALID")

    def test_rows_at_both_positions(self):
        max_id = b"a" * 63 + b"." + b"b" * 62 + b".c"
        cases = [
            (record(name=b"n" * 128), True), (record(name=b"n" * 129), False),
            (record(path=b"x" * 256), True), (record(path=b"x" * 257), False),
            (record(version=b"1.0.0+" + b"b" * 58), True),
            (record(version=b"1.0.0+" + b"b" * 59), False),
            (record(directory=b"b" * 255, app_id=b"x.y", state=4, reason=18), True),
            (record(directory=b"b" * 256, app_id=b"x.y", state=4, reason=18), False),
            (record(directory=max_id), True), (record(directory=max_id + b"d"), False),
            (record(directory=b"b." + b"c" * 64), False),
            (record(caps=511), True), (record(caps=512), False),
        ]
        for value in (b"com0.x", b"lpt9.x", b"con.x", b"a-", b"A.b", b"a..b", b"a.-b",
                      b"a.b-", b"a_b.c"):
            cases.append((record(directory=value), False))
        for value in (b"01.2.3", b"1.0", b"1.2.3-00", b"1.2.3+", b"1.2.3+.", b"1.2.3/x"):
            cases.append((record(version=value), False))
        for value in (b"1.2.3-a.0+00", b"0.0.0", b"1.2.3-01x", b"1.2.3--"):
            cases.append((record(version=value), True))
        for value in (b"", b"/x", b"x/../y", b"x//y", b"x/.", b"x/", b"x:y", b"x\\y"):
            cases.append((record(path=value), False))
        for value in (b"", b"x\0y", b"\xc0\xaf", b"\xed\xa0\x80", b"\xf4\x90\x80\x80",
                      b"\xe2\x81", b"\xc2A"):
            cases.append((record(name=value), False))
        for directory in (b"", b".tmp", b"b/x"):
            cases.append((record(directory=directory, app_id=b"b.app", state=4, reason=18), False))
        for offset in (4, 260, 389, 518, 583):
            row = bytearray(record())
            row[offset + 10] = 77
            cases.append((bytes(row), False))
        for state, reason in ((1, 0), (0, 1), (2, 5), (3, 2), (4, 0), (5, 0), (6, 0), (0, 255)):
            cases.append((record(state=state, reason=reason), False))
        cases.extend([(record(state=1, reason=1), True), (record(state=2, reason=2), True),
                      (record(state=2, reason=3), True), (record(state=3, reason=4), False),
                      (record(state=4, reason=18), False), (record(state=5, reason=19), False),
                      (record(app_id=b"other.id"), False)])
        for reason in range(4, 18):
            row = dict(state=3, reason=reason, app_id=b"", name=b"", path=b"", version=b"")
            cases.append((record(**row), True))
            cases.append((record(**row, caps=1), False))
        for i, (row, valid) in enumerate(cases):
            expected = "OK" if valid else "INVALID"
            for data in (index(row), index(record(b"0.a"), row)):
                with self.subTest(case=i, size=len(data)):
                    self.agree(data, expected)

    def test_invalid_reason_boundary(self):
        for reason, status in ((17, "OK"), (18, "INVALID")):
            row = record(state=3, reason=reason, app_id=b"", name=b"", path=b"", version=b"")
            for rows in ((row,), (record(b"a.a"), row)):
                with self.subTest(reason=reason, position=len(rows)):
                    self.agree(index(*rows), status)

    def test_duplicate_and_order(self):
        a = record(b"a.x", state=5, reason=19)
        b = record(b"b.x", app_id=b"a.x", state=5, reason=19)
        self.agree(index(a), "INVALID")
        self.agree(index(a, b), "OK")
        self.agree(index(b, a), "INVALID")
        self.agree(index(a, a), "INVALID")
        self.agree(index(record(b"a.x"), b), "INVALID")
        self.agree(index(a, record(b"b.x", app_id=b"a.x", state=4, reason=18)), "INVALID")

    def test_seeded_mutations(self):
        seed = 0x50464131

        def rand():
            nonlocal seed
            seed = (1664525 * seed + 1013904223) & 0xffffffff
            return seed

        accepted = 0
        for i in range(4000):
            data = bytearray(GOLDEN + b"\0")
            for _ in range(1 + rand() % 4):
                offset = rand() % len(GOLDEN)
                data[offset] ^= 1 << (rand() % 8)
            size = rand() % (len(data) + 1) if i % 7 == 0 else len(GOLDEN)
            accepted += self.agree(bytes(data[:size])) == "OK"
        print(f"registry parity: 4000 mutations, {accepted} accepted")
