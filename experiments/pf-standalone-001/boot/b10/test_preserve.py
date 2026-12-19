"""Synthetic comparisons only. No raw device or mount."""
import contextlib
import io
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import preserve as q
from preserve import check_card, p, r, v
import test_card_plan as fixture


class Preserve(unittest.TestCase):
    def test_overlay_capture_and_drift(self):
        old = bytes(4096)
        trial = old[:512]+b"A"*1024+old[1536:]
        live = bytearray(trial)
        live[1099] = 45
        live[3333] = 87
        report = {"partition_sha256":p.sha(old), "trial_sha256":p.sha(trial)}
        delta = [(1, bytes(1024), b"A"*1024)]
        with tempfile.TemporaryFile() as out, patch.multiple(v, LENGTH=4096, MIB=1024):
            out.write(old)
            cap = q.Capture(out)
            status = check_card.scan(io.BytesIO(live), io.BytesIO(old), delta, report, cap)
            self.assertEqual(status, ("CHANGED - DO NOT RESTORE", 1, 1))
            self.assertEqual(cap.changes, {2:True, 6:False})
            cap.verify()
            out.seek(0)
            self.assertEqual(out.read(), live)
            out.seek(0)
            out.write(b"!")
            with self.assertRaisesRegex(ValueError, "readback"):
                cap.verify()

    def test_independent_clones_only(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(v, "LENGTH", 4):
            root = Path(tmp).resolve()
            original = root/"before"
            original.write_bytes(b"keep")
            with patch.object(q.subprocess, "run") as copy:
                with self.assertRaisesRegex(ValueError, "destination"):
                    q.clone(original, original)
                copy.assert_not_called()
                copy.side_effect = lambda argv, **kw: q.os.link(*argv[-2:])
                with self.assertRaisesRegex(ValueError, "independent"):
                    q.clone(original, root/"copy")
            self.assertEqual(original.read_bytes(), b"keep")

    def test_classification_and_file_guards(self):
        sectors = fixture.image()
        raw = b"".join(sectors.get(i, bytes(512)) for i in range(2048, 2148))
        protected = {p.DT:p.sha(b"dtb"), p.CONFIG:p.sha(b"cfg"), p.LIBC:p.sha(b"libc")}
        pair = {p.CSV:p.sha(b"row\n"), p.XML:p.sha(b"X"*512+b"end")}
        with patch.object(v, "COUNT", 100), patch.multiple(r, POST=pair, PROTECTED=protected), \
             contextlib.redirect_stdout(io.StringIO()) as out:
            q.inventory(io.BytesIO(raw), {1:True, 6:True, 9:False, 10:False, 50:False})
            for label in ("FAT", "DIRECTORY", "B10 DATA", "PROTECTED DATA", "OTHER DATA"):
                self.assertIn(label, out.getvalue())
            for sector in (1, 9, 10):
                broken = bytearray(raw)
                broken[sector*512] ^= 1
                with self.assertRaises(ValueError):
                    q.inventory(io.BytesIO(broken), {})


if __name__ == "__main__":
    unittest.main()
