import io
import os
import json
import subprocess
import sys
import tempfile
import unittest
import zlib
from contextlib import redirect_stderr, redirect_stdout
from pathlib import Path

from pocketforge.cli import main as cli_main, verify
from pocketforge.manifest import validate_bytes

FIXTURES = Path(__file__).resolve().parent / "fixtures" / "manifest"


class ExistingFirmwareManifestTests(unittest.TestCase):
    def test_valid_and_modified(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "cubegm").mkdir()
            payload = root / "sample"
            payload.write_bytes(b"test")
            crc = zlib.crc32(b"test") ^ 0xffffffff
            (root / "cubegm/AcXtrnal").write_bytes(bytes(b ^ 0x5a for b in f"sample: 0x{crc:08X}\n".encode()))
            self.assertEqual(verify(root)[0]["status"], "OK")
            payload.write_bytes(b"changed")
            self.assertEqual(verify(root)[0]["status"], "DIFF")
            payload.unlink()
            self.assertEqual(verify(root)[0]["status"], "MISSING")

    def test_traversal(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "cubegm").mkdir()
            (root / "cubegm/AcXtrnal").write_bytes(bytes(b ^ 0x5a for b in b"../outside: 0x00000000\n"))
            with self.assertRaises(ValueError):
                verify(root)


class ManifestContractTests(unittest.TestCase):
    def test_valid_minimal_and_full(self):
        for name in ("valid_minimal.json", "valid_full.json"):
            with self.subTest(name=name):
                result = validate_bytes((FIXTURES / name).read_bytes())
                self.assertTrue(result["valid"], result)
                self.assertEqual(result["errors"], [])

    def test_unknown_optional_capability_is_accepted_with_warning(self):
        result = validate_bytes((FIXTURES / "malformed" / "unknown_optional_capability.json").read_bytes())
        self.assertTrue(result["valid"])
        self.assertEqual([w["code"] for w in result["warnings"]], ["CAPABILITY_UNKNOWN_OPTIONAL"])

    def test_malformed_corpus_has_exact_codes(self):
        cases = json.loads((FIXTURES / "cases.json").read_text(encoding="utf-8"))
        self.assertGreaterEqual(len(cases), 15)
        for case in cases:
            with self.subTest(case=case["name"]):
                actual = validate_bytes((FIXTURES / "malformed" / case["name"]).read_bytes())
                if case["name"] == "unknown_optional_capability.json":
                    self.assertTrue(actual["valid"])
                    self.assertEqual([w["code"] for w in actual["warnings"]], ["CAPABILITY_UNKNOWN_OPTIONAL"])
                else:
                    self.assertFalse(actual["valid"])
                    self.assertEqual([e["code"] for e in actual["errors"]], [case["code"]])

    def test_future_version_precedes_v1_field_checks(self):
        for data in (b'{"format_version":2}', b'{"format_version":2,"future_field":true}'):
            with self.subTest(data=data):
                result = validate_bytes(data)
                self.assertFalse(result["valid"])
                self.assertEqual([e["code"] for e in result["errors"]],
                                 ["FORMAT_VERSION_UNSUPPORTED"])

    def test_limits_accept_n_and_reject_n_plus_one(self):
        """Every documented byte/count bound, measured in UTF-8 bytes (multibyte where possible)."""
        def at(n, unit="é"):  # n UTF-8 bytes: 2-byte characters plus one ASCII if odd
            return unit * (n // 2) + "a" * (n % 2)

        def segment_id(n):  # reverse-DNS ID of exactly n bytes, every segment <= 63
            return f"{'a' * 63}.{'b' * (n - 67)}.cc"

        cases = [
            ("name", lambda v, n: v.update(name=at(n)), 128, "LIMIT_EXCEEDED"),
            ("id", lambda v, n: v.update(id=segment_id(n)), 128, "APP_ID_INVALID"),
            ("version", lambda v, n: v.update(version="1.2.3-" + "a" * (n - 6)), 64, "VERSION_INVALID"),
            ("abi.version", lambda v, n: v["abi"].update(version="1.0.0+" + "a" * (n - 6)), 64, "VERSION_INVALID"),
            ("min_runtime", lambda v, n: v.update(min_runtime="0.1.0+" + "a" * (n - 6)), 64, "VERSION_INVALID"),
            ("entrypoint", lambda v, n: v.update(entrypoint=at(n)), 256, "PATH_UNSAFE"),
            ("icon", lambda v, n: v.update(assets={"icon": at(n)}), 256, "PATH_UNSAFE"),
            ("capability", lambda v, n: v["capabilities"].update(optional=["x" * n]), 64, "LIMIT_EXCEEDED"),
            ("required list", lambda v, n: v["capabilities"].update(
                required=["display", "input", "audio", "storage.app_data", "storage.readonly",
                          "power.battery", "power.backlight", "usb.host", "network.client"][:min(n, 9)]
                + [f"x{i}" for i in range(max(0, n - 9))]), 32, None),
            ("optional list", lambda v, n: v["capabilities"].update(optional=[f"x{i}" for i in range(n)]), 32, "LIMIT_EXCEEDED"),
            ("screenshots", lambda v, n: v.update(assets={"screenshots": [f"s{i}.png" for i in range(n)]}), 16, "LIMIT_EXCEEDED"),
        ]
        base = json.loads((FIXTURES / "valid_full.json").read_text(encoding="utf-8"))
        for label, mutate, limit, code in cases:
            for n, ok in ((limit, True), (limit + 1, False)):
                value = json.loads(json.dumps(base))
                mutate(value, n)
                result = validate_bytes(json.dumps(value, ensure_ascii=False).encode())
                with self.subTest(field=label, size=n):
                    if label == "required list":  # unknown required entries reject before the bound
                        self.assertFalse(result["valid"])
                        continue
                    self.assertEqual(result["valid"], ok, result["errors"])
                    if not ok:
                        self.assertEqual(result["errors"][0]["code"], code)
        minimal = (FIXTURES / "valid_minimal.json").read_bytes()
        padded = minimal.rstrip(b"\n") + b" " * (65536 - len(minimal) + 1)
        self.assertTrue(validate_bytes(padded[:65536])["valid"])
        self.assertEqual(validate_bytes(padded + b" ")["errors"][0]["code"], "FILE_TOO_LARGE")

    def test_lone_surrogates_never_raise(self):
        source = (FIXTURES / "valid_full.json").read_text(encoding="utf-8")
        targets = ['"1.2.3"', '"1.0.0"', '"0.1.0"', '"Synthetic Demo"', '"bin/demo.pfapp"',
                   '"assets/icon.png"', '"audio"', '"pocketforge.c11"', '"org.pocketforge.demo"', '"name"']
        for target in targets:
            for escape in ('"\\ud800"', '"\\udfff"', '"a\\ud800b"'):
                with self.subTest(target=target, escape=escape):
                    result = validate_bytes(source.replace(target, escape, 1).encode())
                    self.assertEqual(result["errors"][0]["code"], "JSON_UTF8_INVALID")
        paired = source.replace('"Synthetic Demo"', '"Demo \\ud83c\\udfae"', 1)
        result = validate_bytes(paired.encode())
        self.assertTrue(result["valid"], result)
        self.assertEqual(result["manifest"]["name"], "Demo \U0001F3AE")

    def test_reserved_device_names_are_not_app_ids(self):
        for app_id in ("con.app", "nul.app", "com1.app", "lpt9.app", "aux.example.app", "prn.x"):
            with self.subTest(app_id=app_id):
                result = validate_bytes(self._with(id=app_id))
                self.assertEqual(result["errors"][0]["code"], "APP_ID_INVALID")
        for app_id in ("app.con", "console.app", "com10.app", "org.nul"):
            with self.subTest(app_id=app_id):
                self.assertTrue(validate_bytes(self._with(id=app_id))["valid"])

    def test_first_error_ignores_member_order(self):
        errors = {"icon": "", "splash": 1, "screenshots": "x"}
        import itertools
        codes = set()
        for order in itertools.permutations(errors):
            codes.add(validate_bytes(self._with(assets={k: errors[k] for k in order}))["errors"][0]["code"])
        self.assertEqual(codes, {"PATH_UNSAFE"})  # icon comes first in schema order

    def test_integer_classification_ignores_process_limits(self):
        data = (FIXTURES / "valid_minimal.json").read_bytes().replace(
            b'"format_version": 1', b'"format_version": ' + b"9" * 5000)
        results = []
        for limit in (4300, 0):
            previous = sys.get_int_max_str_digits()
            sys.set_int_max_str_digits(limit)
            try:
                results.append(validate_bytes(data)["errors"][0]["code"])
            finally:
                sys.set_int_max_str_digits(previous)
        self.assertEqual(results, ["LIMIT_EXCEEDED", "LIMIT_EXCEEDED"])
        self.assertEqual(validate_bytes(self._with(format_version=10 ** 17))["errors"][0]["code"],
                         "FORMAT_VERSION_UNSUPPORTED")

    @staticmethod
    def _with(**changes):
        value = json.loads((FIXTURES / "valid_full.json").read_text(encoding="utf-8"))
        value.update(changes)
        return json.dumps(value).encode()

    def test_generator_check(self):
        result = subprocess.run([sys.executable, str(FIXTURES / "generate.py"), "--check"],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_cli_json_and_exit_codes(self):
        out = io.StringIO()
        with redirect_stdout(out):
            self.assertEqual(cli_main(["manifest-check", str(FIXTURES / "valid_minimal.json")]), 0)
        self.assertTrue(json.loads(out.getvalue())["valid"])
        out = io.StringIO()
        with redirect_stdout(out):
            self.assertEqual(cli_main(["manifest-check", str(FIXTURES / "malformed" / "unsafe_parent.json")]), 1)
        self.assertEqual(json.loads(out.getvalue())["errors"][0]["code"], "PATH_UNSAFE")
        with tempfile.TemporaryDirectory() as tmp:
            unreadable = Path(tmp) / "unreadable.json"
            unreadable.write_bytes(b"{}")
            unreadable.chmod(0)
            targets = [Path(tmp) / "absent.json", Path(tmp)]
            if hasattr(os, "geteuid") and os.geteuid() != 0:
                targets.append(unreadable)  # root can read mode-0 files
            for target in targets:
                out, err = io.StringIO(), io.StringIO()
                with self.subTest(target=target.name), redirect_stdout(out), redirect_stderr(err):
                    self.assertEqual(cli_main(["manifest-check", str(target)]), 2)
                result = json.loads(out.getvalue())
                self.assertFalse(result["valid"])
                self.assertEqual([e["code"] for e in result["errors"]], ["FILE_READ"])
                self.assertIn("FILE_READ", err.getvalue())
            unreadable.chmod(0o600)


if __name__ == "__main__":
    unittest.main()
