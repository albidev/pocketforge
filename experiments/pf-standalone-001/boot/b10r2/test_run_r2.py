"""Synthetic R2 plans and simulated confirmations. No device I/O."""
import contextlib
import io
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import run_r2 as t
from run_r2 import deploy, p, r, v


class Trial(unittest.TestCase):
    def setUp(self):
        stack = contextlib.ExitStack()
        self.addCleanup(stack.close)
        lab = Path(stack.enter_context(tempfile.TemporaryDirectory())).resolve()
        stack.enter_context(patch.object(p, "LAB", lab))
        stack.enter_context(contextlib.redirect_stdout(io.StringIO()))
        self.run = lab / "staging" / "b10r2-plan.example"
        stage = self.run / "after" / p.CORE
        stage.parent.mkdir(parents=True)
        stage.write_bytes(b"synthetic")
        stack.enter_context(patch.object(t, "CORE_SHA256", p.sha(b"synthetic")))
        stack.enter_context(patch.object(v, "LENGTH", 512))
        stack.enter_context(patch.object(p, "Fat"))
        self.baseline = stack.enter_context(patch.object(r, "baseline"))
        (self.run / "candidate.bin").touch()
        (self.run / "before.fat").write_bytes(bytes(512))
        (self.run / "before.fat").chmod(0o400)
        self.args = (self.run.name, "1"*64, "2"*64)
        self.report = dict(experiment="B10-R2-CONTROL", core_sha256=t.CORE_SHA256,
                           partition_sha256=self.args[1], trial_sha256=self.args[2],
                           disk_at_inspection="disk10", changed_sectors=28, start_lba=v.START,
                           sector_count=v.COUNT, relative_ranges=[[1,1],[3,1],[5,1],[7,1],[9,24]])
        self.save()

    def save(self, **kw):
        (self.run / "volume.json").write_text(json.dumps({**self.report, **kw}))

    def test_require_plan(self):
        self.assertEqual(t.locate(*self.args), (self.run, self.report))
        self.baseline.assert_called_once()
        self.assertEqual(set(t.SCOPE[0]), {p.CORE})
        self.assertEqual(set(t.SCOPE[1]), {p.CORE})
        for args in [("b10-plan.example", *self.args[1:]), ("../x", *self.args[1:]),
                     (self.run.name, "1"*64, "1"*64), (self.run.name, "2"*64, "1"*64)]:
            with self.assertRaises(ValueError):
                t.locate(*args)
        for kw in [dict(experiment="B10-R1"), dict(changed_sectors=41), dict(relative_ranges=[[1,28]]),
                   dict(core_sha256=r.POST[p.CORE]), dict(trial_sha256="3"*64)]:
            self.save(**kw)
            with self.assertRaises(ValueError):
                t.locate(*self.args)
        self.save()
        (self.run / "after" / p.CORE).write_bytes(b"changed")
        with self.assertRaisesRegex(ValueError, "changed staged"):
            t.locate(*self.args)

    def test_default_and_target(self):
        with patch.object(t.sys, "platform", "darwin"), patch.object(deploy.os, "getuid", return_value=501), \
             patch.object(deploy.os, "geteuid", return_value=501), patch.object(t.sys.stdin, "isatty", return_value=True), \
             patch.object(p, "identify") as identify, patch.object(deploy, "verified_delta") as verify, \
             patch.object(t.subprocess, "call", return_value=0) as call:
            args = ["run_r2.py", "disk10", *self.args]
            with patch.object(t.sys, "argv", args):
                self.assertEqual(t.main(), 0)
                verify.assert_called_once_with(self.run, self.report, t.SCOPE)
            with patch.object(t.sys, "argv", args+["--app"]), contextlib.redirect_stderr(io.StringIO()), \
                 self.assertRaises(SystemExit):
                t.main()
            with patch.object(t.sys, "argv", ["run_r2.py", "disk11", *self.args, "--apply"]), \
                 self.assertRaisesRegex(ValueError, "different disk"):
                t.main()
            identify.assert_not_called()
            call.assert_not_called()
            for flag in ("--apply", "--restore"):
                with patch.object(t.sys, "argv", args+[flag]):
                    self.assertEqual(t.main(), 0)
                    self.assertEqual(call.call_args.args[0][-6:],
                                     [t.sys.executable, str(Path(t.__file__).resolve()), flag, *self.args])

    def test_no_r1_confirmation(self):
        with patch.object(t.sys.stdin, "isatty", return_value=True):
            for bad in ("", "APPLY B10 disk10", "APPLY B10 R2 disk11", "RESTORE B10 R2 disk10"):
                with patch("builtins.input", return_value=bad), self.assertRaises(ValueError):
                    deploy.confirm("apply", "disk10", "B10 R2")
            with patch("builtins.input", return_value="APPLY B10 R2 disk10"):
                deploy.confirm("apply", "disk10", "B10 R2")


if __name__ == "__main__":
    unittest.main()
