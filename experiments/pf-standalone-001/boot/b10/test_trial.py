"""B10 only. Mock device access and use private synthetic reports."""
import contextlib
import io
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import trial as t
from trial import deploy as engine, p, r, v


class Trial(unittest.TestCase):
    def setUp(self):
        stack = contextlib.ExitStack()
        self.addCleanup(stack.close)
        lab = Path(stack.enter_context(tempfile.TemporaryDirectory())).resolve()
        stack.enter_context(patch.object(p, "LAB", lab))
        stack.enter_context(contextlib.redirect_stdout(io.StringIO()))
        self.plan = lab / "staging" / "b10-plan.example"
        self.run = self.plan / "volume.abc"
        self.run.mkdir(parents=True)
        for name in ("before.fat", "candidate.bin"):
            (self.run / name).touch()
        pair = {p.CORE: b"core", r.HELPER: b"elf"}
        hashes = {k:p.sha(data) for k,data in pair.items()}
        stack.enter_context(patch.object(r, "POST", hashes))
        r.stage(self.plan, pair)
        self.args = (self.plan.name, "1"*64, "2"*64)
        self.report = dict(plan=self.plan.name, experiment="B10-R1", before=r.PRE,
                           after=r.POST, protected=r.PROTECTED, partition_sha256=self.args[1],
                           trial_sha256=self.args[2], disk_at_inspection="disk10",
                           changed_sectors=41, start_lba=v.START, sector_count=v.COUNT,
                           relative_ranges=[[1,1],[3,1],[5,1],[7,1],[9,1],[11,36]])
        self.save()

    def save(self, **kw):
        (self.run / "volume.json").write_text(json.dumps({**self.report, **kw}))

    def test_plan_and_pins(self):
        self.assertEqual(t.locate(*self.args), (self.run, self.report))
        for args in [("b09-plan.example", *self.args[1:]), ("../x", *self.args[1:]),
                     (self.plan.name, "1"*64, "1"*64), (self.plan.name, "3"*64, "2"*64)]:
            with self.assertRaises(ValueError):
                t.locate(*args)
        for change in (dict(before={}), dict(after={}), dict(protected={}), dict(plan="other"),
                       dict(experiment="B09"), dict(relative_ranges=[[1,41]]),
                       dict(changed_sectors=42), dict(trial_sha256="3"*64)):
            self.save(**change)
            with self.assertRaises(ValueError):
                t.locate(*self.args)
        self.save()
        (self.plan / "after" / r.HELPER).write_bytes(b"changed")
        with self.assertRaisesRegex(ValueError, "changed staged"):
            t.locate(*self.args)

    def test_cli_and_privilege_boundary(self):
        with patch.object(t.sys, "platform", "darwin"), patch.object(engine.os, "getuid", return_value=501), \
             patch.object(engine.os, "geteuid", return_value=501), patch.object(t.sys.stdin, "isatty", return_value=True), \
             patch.object(p, "identify") as identify, patch.object(engine, "verified_delta") as verify, \
             patch.object(t.subprocess, "call", return_value=0) as call:
            args = ["trial.py", "disk10", *self.args]
            with patch.object(t.sys, "argv", args):
                self.assertEqual(t.main(), 0)
                verify.assert_called_once_with(self.run, self.report, r.SCOPE)
                identify.assert_not_called()
                call.assert_not_called()
            with patch.object(t.sys, "argv", ["trial.py", "disk11", *self.args, "--apply"]):
                with self.assertRaisesRegex(ValueError, "different disk"):
                    t.main()
                call.assert_not_called()
            for mode in ("--apply", "--restore"):
                with patch.object(t.sys, "argv", args+[mode]):
                    self.assertEqual(t.main(), 0)
                    self.assertEqual(call.call_args.args[0][-6:],
                                     [t.sys.executable, str(Path(t.__file__).resolve()), mode, *self.args])

    def test_confirmation(self):
        for phrase in ("", "APPLY B09 disk10", "RESTORE B10 disk10", "APPLY B10 disk11"):
            with patch.object(t.sys.stdin, "isatty", return_value=True), \
                 patch("builtins.input", return_value=phrase), self.assertRaisesRegex(ValueError, "cancelled"):
                engine.confirm("apply", "disk10", "B10")
        with patch.object(t.sys.stdin, "isatty", return_value=True), \
             patch("builtins.input", return_value="APPLY B10 disk10"):
            engine.confirm("apply", "disk10", "B10")


if __name__ == "__main__":
    unittest.main()
