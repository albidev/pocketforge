"""Differential test: the Python mirror and the C SDK make the same decision for
the same inputs. The C library is built with the host compiler; the test is
skipped (not failed) when no compiler is available."""
import ctypes
import os
import random
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

from pocketforge import storage
from pocketforge.storage import StorageError

REPO = Path(__file__).resolve().parent.parent
STATUS = {0: "ok", 1: "invalid", 2: "io", 3: "read_only", 4: "interrupted"}
ALPHABET = ["a", "b", "/", ".", "..", "\\", ":", "\0", "é", "e\u0301", "庭", " ", "-", "x" * 40]


def build_library(directory):
    compiler = os.environ.get("CC") or shutil.which("cc")
    if not compiler:
        return None
    output = Path(directory) / "libpfstorage.so"
    subprocess.run([compiler, "-std=c11", "-Wall", "-Wextra", "-Werror", "-shared", "-fPIC",
                    "-I", str(REPO / "sdk/include"), str(REPO / "sdk/src/storage.c"),
                    str(REPO / "sdk/src/storage_id.c"), "-o", str(output)],
                   check=True, capture_output=True)
    library = ctypes.CDLL(str(output))
    library.pf_storage_join.argtypes = [ctypes.c_char_p, ctypes.c_char_p, ctypes.c_size_t,
                                        ctypes.c_char_p, ctypes.c_size_t]
    library.pf_storage_game_id.argtypes = [ctypes.c_char_p, ctypes.c_uint32, ctypes.c_char_p,
                                           ctypes.c_size_t, ctypes.c_char_p, ctypes.c_size_t]
    library.pf_storage_atomic_write.argtypes = [ctypes.c_char_p, ctypes.c_char_p, ctypes.c_size_t,
                                                ctypes.c_char_p, ctypes.c_size_t, ctypes.c_int]
    return library


def python_status(call):
    try:
        return "ok", call()
    except StorageError as error:
        return error.status, None


class StorageParityTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls._build = tempfile.TemporaryDirectory()
        try:
            cls.c = build_library(cls._build.name)
        except subprocess.CalledProcessError as error:
            raise AssertionError(error.stderr.decode(errors="replace")) from None
        if cls.c is None:
            raise unittest.SkipTest("no C compiler for the parity test")

    @classmethod
    def tearDownClass(cls):
        cls._build.cleanup()

    def c_join(self, root, raw):
        out = ctypes.create_string_buffer(4096)
        status = STATUS[self.c.pf_storage_join(os.fsencode(root), raw, len(raw), out, len(out))]
        return status, Path(os.fsdecode(out.value)) if status == "ok" else None

    def tree(self, base):
        """Fixture tree with every entry type the contract distinguishes."""
        root, outside = base / "root", base / "outside"
        (root / "a" / "b").mkdir(parents=True)
        outside.mkdir()
        (root / "file").write_bytes(b"x")
        (root / "a" / "file").write_bytes(b"x")
        os.mkfifo(root / "fifo")
        (root / "link").symlink_to(outside, target_is_directory=True)
        (root / "a" / "dangling").symlink_to("/pf-storage-test-missing-target")
        return root

    def test_join_matches_on_vectors_and_random_paths(self):
        rng = random.Random(7)
        with tempfile.TemporaryDirectory() as tmp:
            root = self.tree(Path(os.path.realpath(tmp)))
            candidates = [raw for raw, _ in self.vectors()]
            names = ["a", "b", "file", "fifo", "link", "dangling", "missing", "x"]
            candidates += ["/".join(rng.choice(names) for _ in range(rng.randint(1, 4))).encode()
                           for _ in range(400)]
            candidates += ["".join(rng.choice(ALPHABET) for _ in range(rng.randint(0, 8))).encode()
                           for _ in range(600)]
            for raw in candidates:
                with self.subTest(path=raw[:60]):
                    c_status, c_path = self.c_join(root, raw)
                    py_status, py_path = python_status(
                        lambda: storage.safe_join(root, raw.decode("utf-8", "surrogateescape")))
                    self.assertEqual(c_status, py_status)
                    self.assertEqual(c_path, py_path)

    def test_roots_match(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(os.path.realpath(tmp))
            root = self.tree(base)
            loop = base / "loop"
            loop.symlink_to(loop)
            for candidate in (root, root / "file", root / "fifo", root / "link", base / "missing", loop, Path("/")):
                with self.subTest(root=candidate):
                    self.assertEqual(self.c_join(candidate, b"x")[0],
                                     python_status(lambda: storage.safe_join(candidate, "x"))[0])

    def test_game_id_matches(self):
        rng = random.Random(11)
        out = ctypes.create_string_buffer(2048)
        roots = ["main", "sd2", "usb-1.b_c", "", "Main", "-x", "a:b", "a" * 32, "a" * 33]
        for _ in range(500):
            root_id = rng.choice(roots)
            system = rng.choice([0, 7, 13, len(storage.SYSTEM_IDS) - 1, len(storage.SYSTEM_IDS), 99])
            raw = "/".join(rng.choice(["FC", "x.nes", "..", "", "星", "a:b"]) for _ in range(rng.randint(1, 3))).encode()
            with self.subTest(root_id=root_id, system=system, path=raw):
                c_status = STATUS[self.c.pf_storage_game_id(root_id.encode(), system, raw, len(raw), out, len(out))]
                py_status, py_id = python_status(lambda: storage.game_id(root_id, system, raw.decode()))
                self.assertEqual(c_status, py_status)
                if c_status == "ok":
                    self.assertEqual(out.value.decode(), py_id)

    def test_atomic_write_matches(self):
        cases = ["settings/state", "settings/link", "settings/fifo", "settings/subdir",
                 "redirect/state", "absent/state", "readonly/state", "../escape", "settings/" + "n" * 250]
        for fault_index, fault in enumerate((None,) + storage.FAULTS):
            for relative in cases:
                outcomes = []
                for side in ("c", "py"):
                    with tempfile.TemporaryDirectory() as tmp:
                        base = Path(os.path.realpath(tmp))
                        root, outside = base / "root", base / "outside"
                        (root / "settings" / "subdir").mkdir(parents=True)
                        outside.mkdir()
                        (root / "settings" / "state").write_bytes(b"old")
                        (root / "settings" / "link").symlink_to(root / "settings" / "state")
                        os.mkfifo(root / "settings" / "fifo")
                        (root / "redirect").symlink_to(outside, target_is_directory=True)
                        (root / "readonly").mkdir(mode=0o555)
                        raw = relative.encode()
                        if side == "c":
                            status = STATUS[self.c.pf_storage_atomic_write(
                                os.fsencode(root), raw, len(raw), b"new", 3, fault_index)]
                        else:
                            status = python_status(lambda: storage.atomic_write(root, relative, b"new", fault=fault))[0]
                        state = (root / "settings" / "state").read_bytes()
                        leftovers = sorted(p.parent.name for p in root.rglob(storage.TEMP_PREFIX + "*"))
                        (root / "readonly").chmod(0o700)
                        outcomes.append((status, state, leftovers, sorted(p.name for p in outside.iterdir())))
                with self.subTest(relative=relative, fault=fault):
                    self.assertEqual(outcomes[0], outcomes[1])

    @staticmethod
    def vectors():
        fixture = REPO / "tests" / "fixtures" / "storage" / "paths.tsv"
        for line in fixture.read_text(encoding="utf-8").splitlines():
            if line and not line.startswith("#"):
                encoded, verdict = line.split("\t")
                yield (b"" if encoded == "-" else bytes.fromhex(encoded)), verdict


if __name__ == "__main__":
    unittest.main()
