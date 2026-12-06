import errno
import os
import stat
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from pocketforge import storage
from pocketforge.catalog import SYSTEM_IDS
from pocketforge.storage import StorageError, atomic_write, game_id, safe_join

FIXTURES = Path(__file__).resolve().parent / "fixtures" / "storage"


def path_vectors():
    for line in (FIXTURES / "paths.tsv").read_text(encoding="utf-8").splitlines():
        if not line or line.startswith("#"):
            continue
        encoded, verdict = line.split("\t")
        raw = b"" if encoded == "-" else bytes.fromhex(encoded)
        yield raw, verdict == "valid"


def as_str(raw):
    """Python receives text; invalid UTF-8 arrives as surrogate escapes, like os.fsdecode."""
    return raw.decode("utf-8", "surrogateescape")


class Workspace:
    def __enter__(self):
        self._tmp = tempfile.TemporaryDirectory()
        self.base = Path(os.path.realpath(self._tmp.name))
        self.root, self.outside = self.base / "user", self.base / "outside"
        self.root.mkdir()
        self.outside.mkdir()
        return self

    def __exit__(self, *exc):
        for path in self.base.rglob("*"):
            if path.is_dir() and not path.is_symlink():
                path.chmod(0o700)
        self._tmp.cleanup()

    def temps(self, directory):
        return sorted(p.name for p in directory.iterdir() if p.name.startswith(storage.TEMP_PREFIX))


class StoragePathTests(unittest.TestCase):
    def test_shared_path_vectors(self):
        with Workspace() as ws:
            rows = 0
            for raw, valid in path_vectors():
                rows += 1
                with self.subTest(path=raw[:40]):
                    if valid:
                        self.assertEqual(safe_join(ws.root, as_str(raw)), ws.root / as_str(raw))
                    else:
                        with self.assertRaises(StorageError) as caught:
                            safe_join(ws.root, as_str(raw))
                        self.assertEqual(caught.exception.status, "invalid")
            self.assertGreaterEqual(rows, 30)

    def test_symlinks_and_entry_types(self):
        with Workspace() as ws:
            (ws.root / "escape").symlink_to(ws.outside, target_is_directory=True)
            (ws.root / "dangling").symlink_to("/pf-storage-test-missing-target")
            (ws.root / "plain").write_bytes(b"x")
            os.mkfifo(ws.root / "fifo")
            (ws.root / "dir").mkdir()
            for relative in ("escape/secret", "escape", "dangling", "dangling/x", "plain/child", "fifo"):
                with self.subTest(relative=relative), self.assertRaises(StorageError) as caught:
                    safe_join(ws.root, relative)
                self.assertEqual(caught.exception.status, "invalid")
            for relative in ("plain", "dir", "dir/missing/deeper"):
                self.assertEqual(safe_join(ws.root, relative), ws.root / relative)

    def test_roots(self):
        with Workspace() as ws:
            (ws.base / "root-file").write_bytes(b"x")
            loop = ws.base / "loop"
            loop.symlink_to(loop)
            for root, status in (("", "invalid"), (None, "invalid"), (ws.base / "missing", "io"),
                                 (ws.base / "root-file", "io"), (loop, "io")):
                with self.subTest(root=root), self.assertRaises(StorageError) as caught:
                    safe_join(root, "x")
                self.assertEqual(caught.exception.status, status)
            link = ws.base / "root-link"
            link.symlink_to(ws.root, target_is_directory=True)
            self.assertEqual(safe_join(link, "x"), ws.root / "x")
            self.assertEqual(safe_join("/", "pf-storage-test-missing"), Path("/pf-storage-test-missing"))


class StorageIdentityTests(unittest.TestCase):
    def test_shared_golden_vectors(self):
        rows = 0
        for line in (FIXTURES / "identity.tsv").read_text(encoding="utf-8").splitlines():
            if not line or line.startswith("#"):
                continue
            root_id, system, path, expected = line.split("\t")
            rows += 1
            with self.subTest(root_id=root_id, system=system, path=path):
                self.assertEqual(game_id(root_id, int(system), path), expected)
        self.assertGreaterEqual(rows, 6)

    def test_identity_inputs(self):
        self.assertEqual(storage.SYSTEM_COUNT, len(SYSTEM_IDS))
        self.assertNotEqual(game_id("main", 7, "FC/x.nes"), game_id("sd2", 7, "FC/x.nes"))
        self.assertNotEqual(game_id("main", 7, "FC/x.nes"), game_id("main", 6, "FC/x.nes"))
        self.assertEqual(game_id("abcdefghijklmnopqrstuvwxyz012345", 0, "x")[:8], "game:v1:")
        for root_id in ("", "Main", "-x", ".x", "_x", "a:b", "a/b", "a b",
                        "abcdefghijklmnopqrstuvwxyz0123456", None, "main\n"):
            with self.subTest(root_id=root_id), self.assertRaises(StorageError):
                game_id(root_id, 0, "x")
        for system in (-1, len(SYSTEM_IDS), True, "1", 1.0):
            with self.subTest(system=system), self.assertRaises(StorageError):
                game_id("main", system, "x")


class AtomicWriteTests(unittest.TestCase):
    def test_replaces_file_with_private_mode(self):
        with Workspace() as ws:
            (ws.root / "settings").mkdir()
            target = ws.root / "settings" / "state"
            atomic_write(ws.root, "settings/state", b"generation one")
            atomic_write(ws.root, "settings/state", b"generation two")
            self.assertEqual(target.read_bytes(), b"generation two")
            self.assertEqual(stat.S_IMODE(target.stat().st_mode), 0o600)
            self.assertEqual(ws.temps(target.parent), [])
            atomic_write(ws.root, "settings/" + "n" * 250, b"long")
            self.assertEqual((target.parent / ("n" * 250)).read_bytes(), b"long")

    def test_syscall_order(self):
        """write, fsync file, rename, fsync directory: the same order the C test asserts."""
        with Workspace() as ws:
            (ws.root / "settings").mkdir()
            calls = []
            real_write, real_fsync, real_replace = os.write, os.fsync, os.replace

            def write(fd, data):
                if not calls or calls[-1] != "W":
                    calls.append("W")
                return real_write(fd, data[:3])  # short writes must be completed

            def fsync(fd):
                calls.append("D" if stat.S_ISDIR(os.fstat(fd).st_mode) else "F")
                return real_fsync(fd)

            def replace(source, target):
                calls.append("R")
                return real_replace(source, target)

            with mock.patch.object(storage.os, "write", side_effect=write), \
                    mock.patch.object(storage.os, "fsync", side_effect=fsync), \
                    mock.patch.object(storage.os, "replace", side_effect=replace):
                atomic_write(ws.root, "settings/state", b"written three bytes at a time")
            self.assertEqual("".join(calls), "WFRD")
            self.assertEqual((ws.root / "settings/state").read_bytes(), b"written three bytes at a time")

    def test_fault_points_leave_target_and_temp(self):
        with Workspace() as ws:
            (ws.root / "settings").mkdir()
            target = ws.root / "settings" / "state"
            target.write_bytes(b"old generation")
            for fault in storage.FAULTS:
                with self.subTest(fault=fault):
                    with self.assertRaises(StorageError) as caught:
                        atomic_write(ws.root, "settings/state", b"new generation", fault=fault)
                    self.assertEqual(caught.exception.status, "interrupted")
                    self.assertEqual(target.read_bytes(), b"old generation")
                    remnants = ws.temps(target.parent)
                    self.assertEqual(len(remnants), 1)
                    (target.parent / remnants[0]).unlink()

    def test_injected_errors_map_like_c(self):
        before = (("tempfile.mkstemp", errno.EROFS, "read_only"), ("tempfile.mkstemp", errno.ENOSPC, "io"),
                  ("os.write", errno.ENOSPC, "io"), ("os.fsync", errno.EIO, "io"),
                  ("os.replace", errno.EROFS, "read_only"), ("os.replace", errno.EXDEV, "io"))
        with Workspace() as ws:
            (ws.root / "settings").mkdir()
            target = ws.root / "settings" / "state"
            target.write_bytes(b"kept")
            for name, code, status in before:
                with self.subTest(name=name, code=code):
                    module, attr = name.split(".")
                    with mock.patch.object(getattr(storage, module), attr, side_effect=OSError(code, "injected")):
                        with self.assertRaises(StorageError) as caught:
                            atomic_write(ws.root, "settings/state", b"lost")
                    self.assertEqual(caught.exception.status, status)
                    self.assertEqual(target.read_bytes(), b"kept")
                    self.assertEqual(ws.temps(target.parent), [])
            # After the rename the write is committed; only durability is reported.
            real_open = os.open

            def failing_open(path, flags, *args):
                if Path(path) == target.parent:
                    raise OSError(errno.EACCES, "injected")
                return real_open(path, flags, *args)

            with mock.patch.object(storage.os, "open", side_effect=failing_open):
                with self.assertRaises(StorageError) as caught:
                    atomic_write(ws.root, "settings/state", b"committed")
            self.assertEqual(caught.exception.status, "read_only")
            self.assertEqual(target.read_bytes(), b"committed")

    def test_refused_targets(self):
        with Workspace() as ws:
            settings = ws.root / "settings"
            settings.mkdir()
            (settings / "state").write_bytes(b"x")
            (settings / "link").symlink_to(settings / "state")
            os.mkfifo(settings / "fifo")
            (settings / "subdir").mkdir()
            (ws.root / "redirect").symlink_to(ws.outside, target_is_directory=True)
            for relative in ("settings/link", "settings/fifo", "settings/subdir", "redirect/state"):
                with self.subTest(relative=relative), self.assertRaises(StorageError) as caught:
                    atomic_write(ws.root, relative, b"x")
                self.assertEqual(caught.exception.status, "invalid")
            self.assertFalse((ws.outside / "state").exists())
            for kwargs in ({"fault": "elsewhere"},):
                with self.assertRaises(StorageError):
                    atomic_write(ws.root, "settings/state", b"x", **kwargs)
            with self.assertRaises(StorageError):
                atomic_write(ws.root, "settings/state", "text is not bytes")

    def test_missing_and_read_only(self):
        with Workspace() as ws:
            cases = ((ws.base / "missing", "state", "io"), (ws.root, "absent/state", "io"), ("", "state", "invalid"))
            for root, relative, status in cases:
                with self.subTest(root=root, relative=relative), self.assertRaises(StorageError) as caught:
                    atomic_write(root, relative, b"data")
                self.assertEqual(caught.exception.status, status)
            readonly = ws.root / "readonly"
            readonly.mkdir()
            readonly.chmod(0o555)
            with self.assertRaises(StorageError) as caught:
                atomic_write(ws.root, "readonly/state", b"data")
            self.assertEqual(caught.exception.status, "read_only")
            self.assertFalse((readonly / "state").exists())

    def test_app_data_write_preserves_rom_and_unowned_save(self):
        with Workspace() as ws:
            (ws.root / "apps" / "sample.app").mkdir(parents=True)
            rom = ws.outside / "Synthetic.zip"
            another_save = ws.root / "apps" / "other.app" / "save.dat"
            another_save.parent.mkdir()
            rom.write_bytes(b"immutable synthetic ROM")
            another_save.write_bytes(b"unowned save")
            atomic_write(ws.root, "apps/sample.app/state.dat", b"owned save")
            self.assertEqual(rom.read_bytes(), b"immutable synthetic ROM")
            self.assertEqual(another_save.read_bytes(), b"unowned save")
            self.assertEqual((ws.root / "apps/sample.app/state.dat").read_bytes(), b"owned save")


if __name__ == "__main__":
    unittest.main()
