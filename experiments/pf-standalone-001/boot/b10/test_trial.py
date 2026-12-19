"""B10 only. Mock device access and use private synthetic reports."""
import contextlib
import io
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import trial as t
import check_card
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
            for flag in ("--apply", "--app"):
                with patch.object(t.sys, "argv", args+[flag]), self.assertRaisesRegex(ValueError, "apply blocked"):
                    t.main()
                identify.assert_not_called()
                call.assert_not_called()
            with patch.object(t.sys, "argv", args+["--restore"]):
                self.assertEqual(t.main(), 0)
                self.assertEqual(call.call_args.args[0][-6:],
                                 [t.sys.executable, str(Path(t.__file__).resolve()), "--restore", *self.args])

    def test_card_comparison(self):
        old = bytes(3072)
        new = bytes(512) + b"A"*1024 + bytes(1536)
        pins = dict(partition_sha256=p.sha(old), trial_sha256=p.sha(new))
        def scan(data):
            return check_card.scan(io.BytesIO(data), io.BytesIO(old),
                                   [(1, bytes(1024), b"A"*1024)], pins)
        with patch.multiple(v, LENGTH=len(old), MIB=1024):
            self.assertEqual(scan(new), ("B10 EXACT", 0, 0))
            self.assertEqual(scan(old), ("B09 EXACT", 2, 0))
            self.assertEqual(scan(new[:-1]+b"x"), ("CHANGED - DO NOT RESTORE", 0, 1))
            self.assertEqual(scan(old[:1024]+new[1024:]), ("CHANGED - DO NOT RESTORE", 1, 0))
            with self.assertRaisesRegex(ValueError, "short"):
                scan(new[:-1])

    def test_card_input_only(self):
        with patch.object(p, "identify", return_value="fixture"), patch.object(r, "headers"), \
             patch.object(t.subprocess, "run"), patch.object(t.subprocess, "Popen") as popen, \
             patch.object(check_card, "scan", return_value=("B10 EXACT", 0, 0)):
            (p.LAB / "original.img").touch()
            proc = popen.return_value.__enter__.return_value
            proc.stdout.read.return_value = b""
            proc.wait.return_value = 0
            self.assertEqual(check_card.inspect("disk11", self.run, [], {}), ("B10 EXACT", 0, 0))
            popen.assert_called_once_with(["/usr/bin/sudo", "-n", "/bin/dd", "if=/dev/rdisk11",
                                           "bs=1m", "skip=1", "count=14909"], stdout=t.subprocess.PIPE)
            with self.assertRaises(ValueError):
                check_card.inspect("disk11s1", self.run, [], {})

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
