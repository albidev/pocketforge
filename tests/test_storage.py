import os
import tempfile
import unittest
from pathlib import Path

from pocketforge.storage import atomic_write, game_id, safe_join

FIXTURE = Path(__file__).resolve().parent / "fixtures" / "storage" / "identity.tsv"


class StoragePathTests(unittest.TestCase):
    def test_rejects_unsafe_relative_paths(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            for path in ("", "/etc/passwd", "../outside", "a/../outside", "a/./b",
                         "a//b", "a/", "a\\b", "a:b", "a\0b", "x" * 1025):
                with self.subTest(path=repr(path)), self.assertRaises(ValueError):
                    safe_join(root, path)

    def test_safe_join_rejects_symlink_escape(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            root, outside = base / "root", base / "outside"
            root.mkdir()
            outside.mkdir()
            (root / "escape").symlink_to(outside, target_is_directory=True)
            (outside / "secret").write_text("outside", encoding="utf-8")
            (root / "final-link").symlink_to(outside / "secret")
            with self.assertRaises(ValueError):
                safe_join(root, "escape/secret")
            with self.assertRaises(ValueError):
                safe_join(root, "final-link")

    def test_missing_root_is_reported(self):
        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaises(FileNotFoundError):
                safe_join(Path(tmp) / "missing", "app/state")


class StorageIdentityTests(unittest.TestCase):
    def test_shared_golden_vectors(self):
        for line in FIXTURE.read_text(encoding="utf-8").splitlines():
            if not line or line.startswith("#"):
                continue
            system, path, expected = line.split("\t")
            with self.subTest(system=system, path=path):
                self.assertEqual(game_id(int(system), path), expected)

    def test_path_identity_tradeoffs_are_explicit_in_outputs(self):
        self.assertNotEqual(game_id(7, "FC/one.nes"), game_id(7, "FC/two.nes"))
        self.assertNotEqual(game_id(7, "FC/one.nes"), game_id(6, "FC/one.nes"))


class AtomicWriteTests(unittest.TestCase):
    def test_interruption_preserves_old_target_and_ignores_temp(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "settings").mkdir()
            target = root / "settings" / "state"
            target.write_bytes(b"old generation")
            for fault in ("after_temp_write", "before_rename"):
                with self.subTest(fault=fault):
                    with self.assertRaises(InterruptedError):
                        atomic_write(root, "settings/state", b"new generation", fault=fault)
                    self.assertEqual(target.read_bytes(), b"old generation")
                    remnants = [p for p in target.parent.iterdir() if p != target]
                    self.assertEqual(len(remnants), 1)
                    self.assertTrue(remnants[0].name.startswith(".state.pf-tmp-"))
                    remnants[0].unlink()

    def test_atomic_write_replaces_complete_file(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "settings").mkdir()
            atomic_write(root, "settings/state", b"generation one")
            atomic_write(root, "settings/state", b"generation two")
            self.assertEqual((root / "settings/state").read_bytes(), b"generation two")

    def test_missing_and_read_only_roots_fail_without_partial_target(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            missing = base / "missing"
            with self.assertRaises(FileNotFoundError):
                atomic_write(missing, "state", b"data")
            root = base / "readonly"
            root.mkdir()
            root.chmod(0o555)
            try:
                if hasattr(os, "geteuid") and os.geteuid() == 0:
                    self.skipTest("permission denial cannot be exercised as root")
                with self.assertRaises(PermissionError):
                    atomic_write(root, "state", b"data")
                self.assertFalse((root / "state").exists())
            finally:
                root.chmod(0o700)

    def test_app_data_write_preserves_rom_and_unowned_save(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            root, roms = base / "userdata", base / "roms"
            (root / "apps" / "sample.app").mkdir(parents=True)
            roms.mkdir()
            rom = roms / "Synthetic.zip"
            another_save = root / "apps" / "other.app" / "save.dat"
            another_save.parent.mkdir()
            rom.write_bytes(b"immutable synthetic ROM")
            another_save.write_bytes(b"unowned save")
            atomic_write(root, "apps/sample.app/state.dat", b"owned save")
            self.assertEqual(rom.read_bytes(), b"immutable synthetic ROM")
            self.assertEqual(another_save.read_bytes(), b"unowned save")
            self.assertEqual((root / "apps/sample.app/state.dat").read_bytes(), b"owned save")


if __name__ == "__main__":
    unittest.main()
