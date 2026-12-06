import io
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
        err = io.StringIO()
        with redirect_stderr(err), tempfile.TemporaryDirectory() as tmp:
            self.assertEqual(cli_main(["manifest-check", str(Path(tmp) / "absent.json")]), 2)
        self.assertIn("FILE_READ", err.getvalue())


if __name__ == "__main__":
    unittest.main()
