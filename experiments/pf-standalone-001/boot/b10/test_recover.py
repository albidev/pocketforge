"""Post-freeze recovery checks on synthetic reports and ordinary files."""
import contextlib
import io
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import recover
from recover import deploy, p, v


class Recovery(unittest.TestCase):
    def setUp(self):
        stack = contextlib.ExitStack()
        self.addCleanup(stack.close)
        lab = Path(stack.enter_context(tempfile.TemporaryDirectory())).resolve()
        stack.enter_context(patch.object(p, "LAB", lab))
        stack.enter_context(contextlib.redirect_stdout(io.StringIO()))
        self.run = lab / "staging" / "b10-capture.example"
        self.run.mkdir(parents=True)
        (self.run / "candidate.bin").touch()
        (self.run / "current.fat").touch(mode=0o400)
        self.args = (self.run.name, "1"*64, "2"*64)
        self.report = dict(experiment="B10-OFFLINE-RECOVERY", source_plan="b10-plan.example",
                           partition_sha256=self.args[1], trial_sha256=self.args[2],
                           disk_at_inspection="disk10", changed_sectors=37, start_lba=v.START,
                           sector_count=v.COUNT, relative_ranges=[[1,1],[3,1],[5,1],[7,1],[9,33]])
        self.save()

    def save(self, **kw):
        (self.run / "rehearsal.json").write_text(json.dumps({**self.report, **kw}))

    def test_requires_capture_and_reviewed_pins(self):
        self.assertEqual(recover.locate(*self.args), (self.run, self.report))
        for args in [("b10-plan.example", *self.args[1:]), ("../x", *self.args[1:]),
                     (self.run.name, "1"*64, "1"*64), (self.run.name, "2"*64, "1"*64)]:
            with self.assertRaises(ValueError):
                recover.locate(*args)
        for kw in [dict(experiment="B10-R1"), dict(changed_sectors=41),
                   dict(relative_ranges=[[1,37]]), dict(trial_sha256="3"*64)]:
            self.save(**kw)
            with self.assertRaises(ValueError):
                recover.locate(*self.args)
        self.save()
        (self.run / "current.fat").chmod(0o600)
        with self.assertRaisesRegex(ValueError, "read-only"):
            recover.locate(*self.args)

    def test_local_default_and_only_one_write_mode(self):
        with patch.object(recover.sys, "platform", "darwin"), patch.object(deploy.os, "getuid", return_value=501), \
             patch.object(deploy.os, "geteuid", return_value=501), patch.object(recover.sys.stdin, "isatty", return_value=True), \
             patch.object(p, "identify") as identify, patch.object(deploy, "verified_delta") as verify, \
             patch.object(recover.subprocess, "call", return_value=0) as call:
            args = ["recover.py", "disk10", *self.args]
            with patch.object(recover.sys, "argv", args):
                self.assertEqual(recover.main(), 0)
                verify.assert_called_once_with(self.run, self.report, recover.SCOPE, recovery=True)
            for flag in ("--restore", "--apply", "--rec"):
                with patch.object(recover.sys, "argv", args+[flag]), contextlib.redirect_stderr(io.StringIO()), \
                     self.assertRaises(SystemExit):
                    recover.main()
            with patch.object(recover.sys, "argv", ["recover.py", "disk11", *self.args, "--recover"]), \
                 self.assertRaisesRegex(ValueError, "different disk"):
                recover.main()
            identify.assert_not_called()
            call.assert_not_called()
            with patch.object(recover.sys, "argv", args+["--recover"]):
                self.assertEqual(recover.main(), 0)
                self.assertEqual(call.call_args.args[0][-6:],
                                 [recover.sys.executable, str(Path(recover.__file__).resolve()), "--recover", *self.args])

    def test_complete_readback(self):
        prefix = bytes(1024)
        partition = bytes(8192)
        with patch.multiple(v, START=2, LENGTH=8192, MIB=1024):
            deploy.verify_recovered(io.BytesIO(prefix + partition), p.sha(partition))
            for bad in [partition[:-1], partition[:-1]+b"x"]:
                with self.assertRaises(ValueError):
                    deploy.verify_recovered(io.BytesIO(prefix + bad), p.sha(partition))


if __name__ == "__main__":
    unittest.main()
