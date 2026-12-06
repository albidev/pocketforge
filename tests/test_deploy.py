import hashlib
import json
import os
from pathlib import Path
import shutil
import tempfile
import unittest
from unittest import mock

from pocketforge import deploy

FIXTURE = Path(__file__).parent / "fixtures" / "deploy"


def copy_tree(source, destination):
    shutil.copytree(source, destination)


def snapshot(root):
    result = {}
    for path in sorted(Path(root).rglob("*")):
        rel = path.relative_to(root).as_posix()
        if path.is_symlink():
            result[rel] = ("symlink", os.readlink(path))
        elif path.is_file():
            result[rel] = ("file", path.read_bytes())
        elif path.is_dir():
            result[rel] = ("dir",)
    return result


def set_marker(target, *, kind="host-directory", target_id="fixture-host-a"):
    (target / deploy.MARKER).write_text(json.dumps({
        "format_version": 1, "kind": kind, "target_id": target_id, "label": "Synthetic"}))


def mutate_source(source, payload=b"replacement synthetic payload\n"):
    path = source / "apps/demo.bin"
    path.write_bytes(payload)
    manifest_path = source / "deploy.json"
    manifest = json.loads(manifest_path.read_text())
    manifest["files"]["apps/demo.bin"] = {"sha256": hashlib.sha256(payload).hexdigest(), "size": len(payload)}
    manifest_path.write_text(json.dumps(manifest, sort_keys=True))


class DeployTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.base = Path(self.temp.name)
        self.source = self.base / "source"
        self.target = self.base / "target"
        copy_tree(FIXTURE / "source", self.source)
        copy_tree(FIXTURE / "target", self.target)
        self.target_id = "fixture-host-a"

    def tearDown(self):
        self.temp.cleanup()

    def test_refusal_cases(self):
        target = self.base / "empty"
        target.mkdir()
        with self.assertRaisesRegex(deploy.DeployError, "marker"):
            deploy.plan(target, self.target_id, self.source)
        set_marker(target, kind="stock")
        with self.assertRaisesRegex(deploy.DeployError, "prohibited"):
            deploy.plan(target, self.target_id, self.source)
        set_marker(target, target_id="other-target")
        with self.assertRaisesRegex(deploy.DeployError, "does not match"):
            deploy.plan(target, self.target_id, self.source)
        link = self.base / "target-link"
        link.symlink_to(self.target, target_is_directory=True)
        with self.assertRaisesRegex(deploy.DeployError, "symlink"):
            deploy.plan(link, self.target_id, self.source)
        with self.assertRaises(deploy.DeployError):
            deploy.plan(Path("/dev/null"), self.target_id, self.source)
        with mock.patch.object(deploy.os.path, "ismount", return_value=True):
            with self.assertRaisesRegex(deploy.DeployError, "mount point"):
                deploy.plan(self.target, self.target_id, self.source)
        with mock.patch.object(deploy.Path, "resolve", return_value=Path("/Volumes/synthetic")):
            with self.assertRaisesRegex(deploy.DeployError, "/Volumes"):
                deploy.plan(self.target, self.target_id, self.source)
        with self.assertRaisesRegex(deploy.DeployError, "does not match"):
            deploy.plan(self.target, "wrong-id", self.source)

    def test_dry_run_writes_nothing_and_reports_payload(self):
        before = snapshot(self.target)
        report = deploy.plan(self.target, self.target_id, self.source)
        self.assertEqual("DRY_RUN", report["status"])
        self.assertEqual(0, report["writes"])
        self.assertEqual(before, snapshot(self.target))
        self.assertEqual(2, len(report["files"]))

    def test_checksum_mismatch_aborts_before_activation_or_state(self):
        (self.source / "apps/demo.bin").write_bytes(b"corrupt")
        before = snapshot(self.target)
        with self.assertRaisesRegex(deploy.DeployError, "checksum"):
            deploy.apply(self.target, self.target_id, self.source)
        self.assertEqual(before, snapshot(self.target))

    def test_staged_checksum_mismatch_aborts_before_activation(self):
        deploy.apply(self.target, self.target_id, self.source)
        old = deploy.verify(self.target, self.target_id)["generation"]
        mutate_source(self.source)

        def corrupt(name):
            if name == "file_staged:apps/demo.bin":
                journal = json.loads((self.target / deploy.STATE_DIR / deploy.JOURNAL).read_text())
                staged = self.target / deploy.STATE_DIR / "generations" / journal["next"] / "apps/demo.bin"
                staged.write_bytes(b"corrupt after stage")
        with self.assertRaisesRegex(deploy.DeployError, "checksum"):
            deploy.apply(self.target, self.target_id, self.source, hook=corrupt)
        self.assertEqual(old, deploy.verify(self.target, self.target_id)["generation"])

    def test_backup_retained_before_new_generation_and_rollback_restores_old(self):
        old = deploy.apply(self.target, self.target_id, self.source)
        old_active = deploy.verify(self.target, self.target_id)["generation"]
        old_bytes = (self.target / deploy.STATE_DIR / "generations" / old_active / "apps/demo.bin").read_bytes()
        (self.target / "saves").mkdir()
        (self.target / "saves/game.sav").write_bytes(b"user save")
        mutate_source(self.source)
        events = []
        result = deploy.apply(self.target, self.target_id, self.source, hook=events.append)
        self.assertEqual(old_active, result["backup_generation"])
        self.assertEqual(old_bytes, (self.target / deploy.STATE_DIR / "generations" / old_active / "apps/demo.bin").read_bytes())
        self.assertEqual("VERIFIED", deploy.verify(self.target, self.target_id)["status"])
        rolled = deploy.recover(self.target, self.target_id, rollback_committed=True)
        self.assertEqual(old_active, rolled["generation"])
        self.assertEqual(old_active, deploy.verify(self.target, self.target_id)["generation"])
        self.assertEqual(b"user save", (self.target / "saves/game.sav").read_bytes())
        self.assertIn("journal_staging_durable", events)

    def test_interrupted_rollback_is_completed_by_recover(self):
        deploy.apply(self.target, self.target_id, self.source)
        old = deploy.verify(self.target, self.target_id)["generation"]
        mutate_source(self.source)
        deploy.apply(self.target, self.target_id, self.source)

        def crash(name):
            if name == "activation_restored":
                raise RuntimeError("crash after rollback activation")
        with self.assertRaisesRegex(RuntimeError, "after rollback"):
            deploy.recover(self.target, self.target_id, hook=crash, rollback_committed=True)
        result = deploy.recover(self.target, self.target_id)
        self.assertEqual("ROLLED_BACK", result["status"])
        self.assertEqual(old, deploy.verify(self.target, self.target_id)["generation"])

    def test_step_order_and_fault_recovery_at_every_apply_seam(self):
        first = deploy.apply(self.target, self.target_id, self.source)
        old = first["generation"]
        mutate_source(self.source)
        events = []
        def observe(name):
            events.append(name)
            journal_path = self.target / deploy.STATE_DIR / deploy.JOURNAL
            if name == "journal_staging_durable":
                self.assertEqual("staging", json.loads(journal_path.read_text())["state"])
            if name == "generation_created":
                self.assertEqual("staging", json.loads(journal_path.read_text())["state"])
            if name == "activation_durable":
                active = json.loads((self.target / deploy.STATE_DIR / deploy.ACTIVE).read_text())
                self.assertEqual("verified", json.loads(journal_path.read_text())["state"])
                self.assertEqual(active["generation"], json.loads(journal_path.read_text())["next"])
        deploy.apply(self.target, self.target_id, self.source, hook=observe)
        required = ["journal_staging_durable", "generation_created", "file_staged:apps/demo.bin",
                    "manifest_durable", "verified", "journal_verified_durable", "activation_durable",
                    "journal_committed_durable"]
        positions = [events.index(x) for x in required]
        self.assertEqual(sorted(positions), positions)

        for fault in events:
            with self.subTest(fault=fault):
                target = self.base / ("fault-" + str(events.index(fault)))
                source = self.base / ("source-" + str(events.index(fault)))
                copy_tree(FIXTURE / "target", target)
                copy_tree(FIXTURE / "source", source)
                deploy.apply(target, self.target_id, source)
                old_generation = deploy.verify(target, self.target_id)["generation"]
                mutate_source(source)
                (target / "saves").mkdir()
                (target / "saves/save.bin").write_bytes(b"keep")

                def crash(name):
                    if name == fault:
                        raise RuntimeError("synthetic power loss at " + name)
                with self.assertRaisesRegex(RuntimeError, "power loss"):
                    deploy.apply(target, self.target_id, source, hook=crash)
                outcome = deploy.recover(target, self.target_id)
                active = deploy.verify(target, self.target_id)["generation"] if (target / deploy.STATE_DIR / deploy.ACTIVE).exists() else None
                journal_path = target / deploy.STATE_DIR / deploy.JOURNAL
                journal = json.loads(journal_path.read_text()) if journal_path.exists() else None
                self.assertIn(active, (old_generation, None) if journal is None else (old_generation, journal["next"]))
                self.assertEqual(b"keep", (target / "saves/save.bin").read_bytes())
                # A non-committed journal is rolled back; committed is already wholly new.
                if journal is None:
                    self.assertEqual(old_generation, active)
                    self.assertEqual("NOTHING_TO_RECOVER", outcome["status"])
                elif journal["state"] == "rolled_back":
                    self.assertEqual(old_generation, active)
                else:
                    self.assertEqual("committed", journal["state"])
                    self.assertEqual(journal["next"], active)

    def test_cli_plan_default_is_read_only_and_apply_needs_confirmation(self):
        from pocketforge.cli import main
        from io import StringIO
        import contextlib
        out = StringIO()
        with contextlib.redirect_stdout(out):
            code = main(["deploy", "plan", "--target", str(self.target), "--target-id", self.target_id,
                         "--source", str(self.source)])
        self.assertEqual(0, code)
        self.assertEqual("DRY_RUN", json.loads(out.getvalue())["status"])
        error_out = StringIO()
        with contextlib.redirect_stdout(error_out):
            code = main(["deploy", "apply", "--target", str(self.target), "--target-id", self.target_id,
                         "--source", str(self.source)])
        self.assertEqual(2, code)
        self.assertEqual("CONFIRM_REQUIRED", json.loads(error_out.getvalue())["code"])


if __name__ == "__main__":
    unittest.main()
