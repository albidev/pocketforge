"""Synthetic B09 transaction, refusal, interruption and recovery tests."""
import contextlib
import io
import os
from pathlib import Path
import shutil
import tempfile
import unittest
from unittest.mock import patch

import deploy as d
import volume as v
from card_plan import sha


class Deployment(unittest.TestCase):
    def setUp(self):
        self.stack = contextlib.ExitStack()
        self.addCleanup(self.stack.close)
        self.stack.enter_context(patch.multiple(v, COUNT=16, START=2, LENGTH=8192, MIB=1024))
        self.stack.enter_context(contextlib.redirect_stdout(io.StringIO()))
        self.base = bytes(8192)
        self.head = b"H"*1024
        self.delta = [(1, bytes(1024), b"A"*1024), (14, bytes(512), b"B"*512)]
        self.report = {"partition_sha256": sha(self.base), "start_lba": 2, "sector_count":16,
                       "relative_ranges":[[1,2],[14,1]], "changed_sectors":3}
        self.dev = io.BytesIO(self.head+self.base)
        self.log = self.stack.enter_context(tempfile.TemporaryFile(mode="w+"))

    def execute(self, restore=False):
        edits = d.verify_live(self.dev, self.delta, self.report, restore)
        d.transact(self.dev, edits, self.log, lambda: None, lambda dev: None)

    def test_exact_apply_restore(self):
        self.execute()
        trial = self.dev.getvalue()
        self.assertEqual(trial[:1536], self.head + bytes(512))
        self.assertEqual(trial[1536:2560], b"A"*1024)
        self.assertEqual(trial[-1024:], b"B"*512+bytes(512))
        with self.assertRaises(ValueError):
            self.execute()
        self.execute(True)
        self.assertEqual(self.dev.getvalue(), self.head+self.base)
        with self.assertRaises(ValueError):
            self.execute(True)

    def test_restore_interrupted(self):
        self.dev.seek(1536)
        self.dev.write(b"A"*512)
        self.execute(True)
        self.assertEqual(self.dev.getvalue(), self.head+self.base)

    def test_no_write_on_drift(self):
        for offset in (2048, 4096):
            for restore in (False, True):
                self.dev = io.BytesIO(self.head+self.base)
                self.dev.seek(offset)
                self.dev.write(b"unexpected")
                before = self.dev.getvalue()
                with self.assertRaises(ValueError):
                    self.execute(restore)
                self.assertEqual(self.dev.getvalue(), before)

    def test_guard_and_readback(self):
        with self.assertRaisesRegex(ValueError, "identity"):
            d.transact(self.dev, self.delta, self.log, lambda: d.check(False, "identity"))
        self.assertEqual(self.dev.getvalue(), self.head+self.base)
        def corrupt(dev):
            dev.seek(1536)
            dev.write(b"!")
        with self.assertRaisesRegex(ValueError, "readback"):
            d.transact(self.dev, self.delta, self.log, lambda: None, corrupt)

    def test_extent_validation(self):
        self.assertEqual(d.checked_ranges(self.report), 1536)
        for ranges in ([[0,3]], [[-1,3]], [[1,2],[2,1]], [[14,3]], [[True,3]],
                       [[1,1]], [[1,2],[3,1]], [[14,1],[1,2]], [[1,3],[8,0]]):
            with self.assertRaises(ValueError):
                d.checked_ranges({**self.report, "relative_ranges":ranges})
        for change in ({"start_lba":0}, {"sector_count":17}, {"changed_sectors":4}):
            with self.assertRaises(ValueError):
                d.checked_ranges({**self.report, **change})

    def test_cancel_no_implicit_consent(self):
        for tty, response in ((True, ""), (True, "APPLY B09 disk9"), (True, "yes"),
                              (False, "APPLY B09 disk10"), (True, "RESTORE B09 disk10")):
            with patch.object(d.sys.stdin, "isatty", return_value=tty), \
                 patch("builtins.input", return_value=response), self.assertRaises(ValueError):
                d.confirm("apply", "disk10")
        with patch.object(d.sys.stdin, "isatty", return_value=True), \
             patch("builtins.input", return_value="APPLY B09 disk10"):
            d.confirm("apply", "disk10")

    def test_rebuild_and_reject_corruption(self):
        with tempfile.TemporaryDirectory() as tmp, \
             patch.object(d.subprocess, "run", side_effect=lambda argv, **kw: shutil.copyfile(*argv[-2:])), \
             patch.object(v, "allowed_changes", return_value={1,2,14}):
            root = Path(tmp)
            (root/"before.fat").write_bytes(self.base)
            payload = b"A"*1024+b"B"*512
            (root/"candidate.bin").write_bytes(payload)
            self.execute()
            report = dict(self.report, patch_sha256=sha(payload),
                          trial_sha256=sha(self.dev.getvalue()[len(self.head):]))
            self.assertEqual(d.verified_delta(root, report), self.delta)
            for key in ("partition_sha256","patch_sha256","trial_sha256"):
                with self.assertRaises(ValueError):
                    d.verified_delta(root, {**report,key:"wrong"})
            self.assertEqual((root/"before.fat").read_bytes(), self.base)

    def test_root_bootstrap_syntax_and_drop_order(self):
        compile(d.OPEN_DEVICE, "<open>", "exec")
        self.assertLess(d.OPEN_DEVICE.index("os.setuid(uid)"), d.OPEN_DEVICE.index("os.execv("))
        self.assertNotIn("O_TRUNC", d.OPEN_DEVICE)
        self.assertNotIn("O_CREAT", d.OPEN_DEVICE)


if __name__ == "__main__":
    unittest.main()
