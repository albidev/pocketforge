import base64
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "src"))
import pocketforge
pocketforge.__path__.insert(0, str(Path(__file__).resolve().parents[1] / "src/pocketforge"))

from pocketforge.emulator import EmulatorError
from pocketforge.emulator import Status
from pocketforge.emulator_meta import parse_meta

ROOT = Path(__file__).parent / "fixtures/emulator"

class EmulatorMetaVectorsTest(unittest.TestCase):
    def test_shared_vectors(self):
        for number, line in enumerate((ROOT / "pfer_vectors.txt").read_text().splitlines(), 1):
            expected, encoded = line.split("\t")
            with self.subTest(vector=number, expected=expected):
                try:
                    parse_meta(b"" if encoded == "-" else base64.b64decode(encoded))
                    actual = "OK"
                except EmulatorError as exc:
                    actual = exc.status.name
                self.assertEqual(expected, actual)

if __name__ == "__main__":
    unittest.main()
