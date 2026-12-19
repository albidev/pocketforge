import hashlib
from pathlib import Path
import tempfile
import unittest

from audit import check_pair


class PairTest(unittest.TestCase):
    def test_require_both_in_order(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            lines = []
            for name in ("libemu_pocketforge.so", "pfb10.elf"):
                (root / name).write_bytes(name.encode())
                lines.append(hashlib.sha256(name.encode()).hexdigest() + "  build/" + name + "\n")
            manifest = root / "SHA256SUMS"
            manifest.write_text("".join(lines))
            check_pair(root)
            manifest.write_text(lines[0])
            with self.assertRaises(SystemExit):
                check_pair(root)
            manifest.write_text("".join(lines))
            (root / "pfb10.elf").write_bytes(b"changed")
            with self.assertRaises(SystemExit):
                check_pair(root)


if __name__ == "__main__":
    unittest.main()
