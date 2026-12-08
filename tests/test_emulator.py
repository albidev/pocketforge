"""PFEM contract vectors run against the host mirror and the actual C SDK."""
import contextlib
import ctypes as c
import io
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from pocketforge import cli, emulator
from pocketforge.catalog import SYSTEM_IDS

REPO = Path(__file__).resolve().parents[1]
FIXTURE = REPO / "tests/fixtures/emulator/example.pfem"
HEADER = b"PFEM 1\n"
OK, CORRUPT, UNSUPPORTED, NO_ADAPTER, INVALID, LIMIT, UNKNOWN, DUPLICATE = range(8)


def row(system=b"nes", exe=b"e", core=b"", args=(b"{rom}",)):
    return b"\t".join((system, exe, core, *args)) + b"\n"


class Span(c.Structure):
    _fields_ = [("data", c.c_char_p), ("length", c.c_size_t)]


class Entry(c.Structure):
    _fields_ = [("executable", Span), ("core", Span), ("args", Span * 15), ("count", c.c_size_t)]


class Map(c.Structure):
    _fields_ = [("entries", Entry * 14)]


class Plan(c.Structure):
    _fields_ = [
        ("argv", c.c_char_p * 17), ("argc", c.c_size_t),
        ("cwd", c.c_char * 1024), ("storage", c.c_char * 4096),
    ]


def python_result(function, *args):
    try:
        return OK, function(*args)
    except emulator.EmulatorError as exc:
        return int(exc.status), None


class EmulatorTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        scratch = tempfile.TemporaryDirectory()
        cls.addClassCleanup(scratch.cleanup)
        library = Path(scratch.name) / "emulator.so"
        subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-fPIC", "-shared",
                        "-Isdk/include", "sdk/src/emulator.c", "sdk/src/storage_id.c",
                        "sdk/src/catalog.c", "-o", library], cwd=REPO, check=True)
        cls.c = c.CDLL(str(library))
        cls.c.pf_emulator_parse.argtypes = [c.POINTER(Map), c.c_char_p, c.c_size_t]
        cls.c.pf_emulator_build.argtypes = [
            c.POINTER(Map), c.c_uint32, Span, Span, Span, c.POINTER(Plan),
        ]

    def parse(self, data, expected):
        parsed = Map()
        self.assertEqual(self.c.pf_emulator_parse(c.byref(parsed), data, len(data)), expected)
        status, mirror = python_result(emulator.parse_map, data)
        self.assertEqual(status, expected)
        if expected == OK:
            for key, entry in zip(SYSTEM_IDS, parsed.entries):
                self.assertEqual(bool(entry.count), key in mirror)
                if entry.count:
                    fields = (entry.executable, entry.core, *entry.args[:entry.count])
                    strings = tuple(field.data[:field.length].decode() for field in fields)
                    other = mirror[key]
                    self.assertEqual(strings, (other.executable, other.core, *other.args))
        return parsed, mirror

    def plan(self, data, expected=OK, key="nes", root="/e", rom_root="/r", rel="g"):
        parsed, mirror = self.parse(data, OK)
        plan = Plan()
        encoded = [p.encode("utf-8", "surrogateescape") for p in (root, rom_root, rel)]
        spans = [Span(p, len(p)) for p in encoded]
        system = SYSTEM_IDS.index(key) if key in SYSTEM_IDS else 14
        status = self.c.pf_emulator_build(c.byref(parsed), system, *spans, c.byref(plan))
        self.assertEqual(status, expected)
        status, result = python_result(emulator.build_argv, mirror, key, root, rom_root, rel)
        self.assertEqual(status, expected)
        if expected != OK:
            self.assertEqual((plan.argc, plan.argv[0], plan.cwd), (0, None, b""))
            return
        self.assertEqual(plan.argv[plan.argc], None)
        self.assertEqual(plan.cwd.decode(), root)
        self.assertEqual(result.cwd, root)
        actual = tuple(arg.decode() for arg in plan.argv[:plan.argc])
        self.assertEqual(actual, result.argv)
        return actual

    def test_literal_and_repeated_expansions(self):
        actual = self.plan(FIXTURE.read_bytes(), rel="星 $(x)/game")
        self.assertEqual(actual, ("/e/bin/test frontend", "--core", "/e/cores/test.so",
                                  "/r/星 $(x)/game", "/r/星 $(x)/game",
                                  " '$()`*;雪\" ", "pre{rom}"))
        data = HEADER + row(core=b"lib", args=(b"{core}", b"{core}", b"{rom}", b"{other}"))
        self.assertEqual(self.plan(data, root="/", rom_root="/"),
                         ("/e", "/lib", "/lib", "/g", "{other}"))
        data = HEADER + row(args=(b"{rom}", b"{rom}suffix", b"{ROM}", b"{unknown}"))
        self.assertEqual(self.plan(data, rel="{core}"), ("/e/e", "/r/{core}", "{rom}suffix",
                                                        "{ROM}", "{unknown}"))
        self.plan(HEADER, NO_ADAPTER, root="relative", rel="..")
        self.plan(HEADER, NO_ADAPTER)
        self.plan(HEADER, UNKNOWN, key="unknown")

    def test_header_and_full_consumption(self):
        for data in (b"", b"PFEM 1", b"PFEM 0\n", b"PFEM 01\n", b"PFEM +2\n",
                     b"PFEM 2x\n", b"PFEM 2", b"PFEM 1\r\n", b"\xef\xbb\xbf" + HEADER,
                     b"PFEM 1 \n", HEADER + row() + b"trailing", HEADER + row() + b"\n"):
            with self.subTest(data=data):
                self.parse(data, CORRUPT)
        for version in (b"2", b"10", b"9" * 4100):
            self.parse(b"PFEM " + version + b"\n\xff\0\r" + b"x" * 4097, UNSUPPORTED)
        for bom in (b"", b"\xef\xbb\xbf"):
            for ending in (b"\n", b"\r\n"):
                self.parse(bom + b"PFEM 2" + ending + b"\0", UNSUPPORTED)
        self.parse(HEADER, OK)

    def test_error_precedence(self):
        self.parse(b"PFEM 2\r3\n", CORRUPT)
        self.parse((b"\xef\xbb\xbf" + HEADER).ljust(emulator.MAX_FILE + 1, b"x"), LIMIT)
        self.parse(HEADER + row() + row(exe=b"../e"), DUPLICATE)
        self.parse(HEADER + row() + row(args=(b"{rom}", b"bad\0arg")), CORRUPT)
        self.parse(HEADER + row() + row(args=(b"{rom}", b"bad\xffarg")), CORRUPT)

    def test_malformed_fields_in_either_position(self):
        bad_paths = (b"", b"/x", b".", b"..", b"a//b", b"a/../b", b"a/.", b"a/",
                     b"x\0y", b"a:b", b"a\\b", b"\xed\xa0\x80")
        for prior in (b"", row(b"gb")):
            prefix = HEADER + prior
            for path in bad_paths:
                self.parse(prefix + row(exe=path), CORRUPT)
                if path:
                    self.parse(prefix + row(core=path, args=(b"{rom}", b"{core}")), CORRUPT)
            for token in (b"", b"bad\r", b"bad\0", b"\xc0\xaf", b"\xf4\x90\x80\x80",
                          b"\xe2\x82", b"\xf0\x28\x8c\x28"):
                for tokens in ((token, b"{rom}"), (b"{rom}", token)):
                    self.parse(prefix + row(args=tokens), CORRUPT)
            for line in (b"nes", b"nes\te\n", row(args=()), row(args=(b"x{rom}",)),
                         row(args=(b"{core}", b"{rom}")), row(core=b"unused"),
                         row()[:-1], row() + b"tail\n"):
                self.parse(prefix + line, CORRUPT)
            self.parse(prefix + row(system=b"NES"), UNKNOWN)
        self.parse(HEADER + row() * 2, DUPLICATE)

    def test_map_and_entry_limits(self):
        all_rows = HEADER + b"".join(row(key.encode()) for key in reversed(SYSTEM_IDS))
        for key in SYSTEM_IDS:
            self.plan(all_rows, key=key)
        self.parse(all_rows + row(), DUPLICATE)
        for n in (4096, 4097):
            # Two executable paths and literal tokens fill a structurally valid v1 map.
            base = HEADER + row(b"gb", b"e" * 1023) + row(exe=b"e" * 1023,
                    args=(b"{rom}",) + (b"x" * 255,) * 7 + (b"x",))
            data = base[:-1] + b"x" * (n - len(base)) + b"\n"
            self.assertEqual(len(data), n)
            self.assertNotIn(b"\0", data)
            self.parse(data, OK if n == 4096 else LIMIT)

    def test_argument_and_path_limits(self):
        for n, status in ((255, OK), (256, LIMIT)):
            token = ("é" * 127).encode() + b"x" * (n - 254)
            self.parse(HEADER + row(args=(b"{rom}", token)), status)
        for argc, status in ((16, OK), (17, LIMIT)):
            self.parse(HEADER + row(args=(b"{rom}",) * (argc - 1)), status)
        for n, status in ((1023, OK), (1024, CORRUPT)):
            path = b"e" * n
            self.parse(HEADER + row(exe=path), status)
            self.parse(HEADER + row(core=path, args=(b"{core}", b"{rom}")), status)
        data = HEADER + row()
        for n, status in ((1023, OK), (1024, INVALID)):
            self.plan(data, status, root="/" + "x" * (n - 1))
            self.plan(data, status, rom_root="/" + "x" * (n - 1))
            self.plan(data, status, rel="x" * n)
        # argv[0] "/e/e" and two copies of a joined ROM plus a final literal, NULs included.
        for n, status in ((4096, OK), (4097, LIMIT)):
            # Use two 2043-byte joined paths and vary the trailing literal.
            literal = b"x" * (n - 5 - 2 * 2044 - 1)
            data = HEADER + row(args=(b"{rom}", b"{rom}", literal))
            self.plan(data, status, rom_root="/" + "r" * 1022, rel="g" * 1019)

    def test_lexical_inputs(self):
        data = HEADER + row()
        for text in ("", "/", "/x", ".", "..", "a//b", "a/../b", "a/./b", "a/", "a:b", "a\\b",
                     "a\0b", "\udcff"):
            self.plan(data, INVALID, rel=text)
        for root in ("", "relative", "//", "/trailing/", "/a/..", "/a:b", "/bad\0x", "/\udcff"):
            self.plan(data, INVALID, root=root)
            self.plan(data, INVALID, rom_root=root)
        self.assertEqual(self.plan(data, rel="a\nb"), ("/e/e", "/r/a\nb"))

    def test_path_spelling(self):
        data = HEADER + row(exe=b"Bin/Run", core="Cores/Café".encode(),
                            args=(b"{core}", b"{rom}"))
        actual = self.plan(data, root="/EmU", rom_root="/ROMs", rel="Cafe\u0301/Game.GB")
        self.assertEqual(tuple(arg.encode() for arg in actual),
                         (b"/EmU/Bin/Run", b"/EmU/Cores/Caf\xc3\xa9",
                          b"/ROMs/Cafe\xcc\x81/Game.GB"))

    def test_dot_root(self):
        for param in ("root", "rom_root"):
            with self.subTest(param=param):
                self.plan(HEADER + row(), INVALID, **{param: "/a/."})

    def test_cli(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "example.pfem"
            for data, code, summary in (
                (FIXTURE.read_bytes(), 0, {"status": "OK", "systems": ["gb", "nes"]}),
                (b"", 1, {"status": "CORRUPT"}),
                (b"PFEM 2\n" + b"x" * 4096, 2, {"status": "UNSUPPORTED"}),
                (b"PFEM " + b"9" * 9000 + b"\n", 2, {"status": "UNSUPPORTED"}),
                (b"PFEM " + b"9" * 4091 + b"\r\n", 2, {"status": "UNSUPPORTED"}),
                (b"PFEM " + b"9" * 4091 + b"\r2\n", 1, {"status": "CORRUPT"}),
                (b"PFEM " + b"9" * 8187 + b"\r\n", 2, {"status": "UNSUPPORTED"}),
                (b"\xef\xbb\xbfPFEM " + b"9" * 9000 + b"x\n", 1, {"status": "CORRUPT"}),
                (b"PFEM " + b"9" * 9000, 1, {"status": "CORRUPT"}),
                (None, 8, {"status": "IO"}),
            ):
                if data is None:
                    path.unlink()
                else:
                    path.write_bytes(data)
                with contextlib.redirect_stdout(io.StringIO()) as out:
                    self.assertEqual(cli.main(["emulator-check", str(path)]), code)
                self.assertEqual(json.loads(out.getvalue()), summary)

    def test_cli_input_errors(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "malformed.pfem"
            path.write_bytes(HEADER + row(args=(b"{rom}", b"bad\xfftoken")))
            for target, code, status in ((Path(directory), 8, "IO"), (path, 1, "CORRUPT")):
                with self.subTest(target=target):
                    result = subprocess.run(
                        [sys.executable, "-m", "pocketforge.cli", "emulator-check", str(target)],
                        cwd=REPO / "src", capture_output=True, check=False,
                    )
                    self.assertEqual((result.returncode, json.loads(result.stdout)),
                                     (code, {"status": status}))
