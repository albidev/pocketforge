import base64
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "src"))
import pocketforge
pocketforge.__path__.insert(0, str(Path(__file__).resolve().parents[1] / "src/pocketforge"))

from pocketforge.emulator import EmulatorError
from pocketforge.emulator import Status
from pocketforge.catalog import SYSTEM_IDS
from pocketforge.emulator_meta import parse_meta

ROOT = Path(__file__).parent / "fixtures/emulator"


def expand_vector(encoded):
    if not encoded.startswith("@"):
        return b"" if encoded == "-" else base64.b64decode(encoded)
    head = b"PFER 1" + bytes([10])
    def row(system="gb", ident="x"):
        fields = [system, ident, "host", "configured", "0", "display", "0", "*"]
        return chr(9).join(fields).encode("ascii") + bytes([10])
    if encoded == "@DUPLICATE":
        return head + row() + row(ident="y")
    if encoded.startswith("@ID"):
        return head + row(ident="a" * int(encoded[3:]))
    if encoded.startswith("@SIZE"):
        size = int(encoded[5:])
        valid = head + row()
        return valid + b" " * (size - len(valid))
    count = int(encoded[5:])
    rows = b"".join(row(system, f"emu-{i}") for i, system in enumerate(SYSTEM_IDS))
    return head + rows if count == 14 else head + rows + row("gb", "emu-14")

class EmulatorMetaVectorsTest(unittest.TestCase):
    def test_shared_vectors(self):
        lines = (ROOT / "pfer_vectors.txt").read_text().splitlines()
        self.assertGreaterEqual(len(lines), 45)
        for number, line in enumerate(lines, 1):
            expected, encoded = line.split("\t")
            with self.subTest(vector=number, expected=expected):
                try:
                    parse_meta(expand_vector(encoded))
                    actual = "OK"
                except EmulatorError as exc:
                    actual = exc.status.name
                self.assertEqual(expected, actual)

if __name__ == "__main__":
    unittest.main()
