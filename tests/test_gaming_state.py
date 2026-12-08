import copy
import ctypes
import dataclasses
import errno
import os
import random
import subprocess
import tempfile
import unittest
import zlib
from unittest import mock
from pathlib import Path

from pocketforge import gaming_state as gs


A = "game:v1:main:7:synthetic/alpha.nes"
B = "game:v1:main:4:synthetic/beta.gba"
_C_API = []


class _Favorite(ctypes.Structure):
    _fields_ = [("game_id", ctypes.c_char * (gs.MAX_GAME_ID + 1))]


class _History(ctypes.Structure):
    _fields_ = [
        ("play_count", ctypes.c_uint32),
        ("last_seq", ctypes.c_uint32),
        ("game_id", ctypes.c_char * (gs.MAX_GAME_ID + 1)),
    ]


class _State(ctypes.Structure):
    _fields_ = [
        ("generation", ctypes.c_uint32),
        ("next_seq", ctypes.c_uint32),
        ("favorite_count", ctypes.c_size_t),
        ("history_count", ctypes.c_size_t),
        ("favorites", _Favorite * gs.MAX_FAVORITES),
        ("history", _History * gs.MAX_HISTORY),
        ("revision", ctypes.c_uint64),
    ]


def _c_api():
    """Build the C store once as a shared library for parity checks."""
    if not _C_API:
        base = Path(__file__).resolve().parents[1]
        build = tempfile.mkdtemp(prefix="pf-gs-ctypes-")
        library = Path(build) / "gaming_state.so"
        command = [os.environ.get("CC", "cc"), "-std=c11", "-fPIC"]
        command += ["-dynamiclib"] if os.uname().sysname == "Darwin" else ["-shared"]
        command += ["-Isdk/include", "sdk/src/storage.c", "sdk/src/storage_id.c",
                    "sdk/src/gaming_state.c", "sdk/src/gaming_state_core.c"]
        command += ["-o", str(library)]
        subprocess.run(command, cwd=base, check=True, capture_output=True)
        api = ctypes.CDLL(str(library))
        library.unlink()
        os.rmdir(build)
        api.pf_gs_init.argtypes = [ctypes.POINTER(_State)]
        api.pf_gs_set_favorite.argtypes = [
            ctypes.POINTER(_State), ctypes.c_char_p, ctypes.c_int
        ]
        api.pf_gs_record_play.argtypes = [
            ctypes.POINTER(_State), ctypes.c_char_p, ctypes.c_int
        ]
        api.pf_gs_save.argtypes = [ctypes.POINTER(_State), ctypes.c_char_p]
        api.pf_gs_load.argtypes = [ctypes.POINTER(_State), ctypes.c_char_p]
        api.pf_gs_status_name.argtypes = [ctypes.c_int]
        api.pf_gs_status_name.restype = ctypes.c_char_p
        _C_API.append(api)
    return _C_API[0], _State


def _c_status(api, value):
    return api.pf_gs_status_name(value).decode("ascii")


def _status(call):
    try:
        call()
    except gs.GamingStateError as error:
        return error.status
    return gs.OK


def _crc_file(body):
    return body + f"crc32 {zlib.crc32(body):08x}\n".encode("ascii")


def _identity(path):
    """Inode plus bytes: an atomic replace changes the inode even within one mtime tick."""
    info = path.stat()
    try:
        content = path.read_bytes()
    except PermissionError:
        content = None
    return info.st_ino, info.st_size, content


def _max_id(index):
    return f"game:v1:{'a' * 32}:13:{index:04d}" + "x" * 1019


class GamingStateTests(unittest.TestCase):
    def test_roundtrip_success_and_non_success(self):
        with tempfile.TemporaryDirectory() as temporary:
            rom = Path(temporary) / "synthetic-rom.bin"
            rom.write_bytes(b"synthetic immutable ROM bytes")
            original_rom = rom.read_bytes()
            gaming_root = Path(temporary) / "data" / "gaming"
            gaming_root.mkdir(parents=True)
            state = gs.GamingState()
            state.set_favorite(A, True)
            before = gs._encode(state)
            state.record_play(B, "FAILED")
            self.assertEqual(gs._encode(state), before)
            state.record_play(B, "CANCELLED")
            self.assertEqual(gs._encode(state), before)
            state.record_play(B, "SUCCESS")
            state.save(gaming_root)
            loaded, status = gs.load(gaming_root)
            self.assertEqual(status, gs.OK)
            self.assertEqual(loaded.favorites, [A])
            self.assertEqual(loaded.history[0].game_id, B)
            self.assertEqual(rom.read_bytes(), original_rom)

    def test_alternating_slots_and_fallback(self):
        with tempfile.TemporaryDirectory() as temporary:
            state = gs.GamingState()
            state.set_favorite(A, True)
            state.save(temporary)
            state.set_favorite(B, True)
            state.save(temporary)
            state.set_favorite(A, False)
            state.save(temporary)
            newest = Path(temporary) / "gaming-state.a"
            newest.write_bytes(b"corrupt\n")
            loaded, status = gs.load(temporary)
            self.assertEqual(status, gs.FALLBACK)
            self.assertEqual(loaded.favorites, [B, A])

    def test_save_avoids_selected_slot_even_if_generation_parity_is_unusual(self):
        with tempfile.TemporaryDirectory() as temporary:
            state = gs.GamingState()
            state.set_favorite(A, True)
            state.save(temporary)
            (Path(temporary) / "gaming-state.a").rename(
                Path(temporary) / "gaming-state.b"
            )
            state.set_favorite(B, True)
            state.save(temporary)
            slot_a, slot_b = (Path(temporary) / "gaming-state.a",
                              Path(temporary) / "gaming-state.b")
            self.assertTrue(slot_a.exists())
            self.assertEqual(gs._parse(slot_a.read_bytes()).generation, 2)
            self.assertEqual(gs._parse(slot_b.read_bytes()).generation, 1)

    def test_future_schema_blocks_save_and_is_untouched(self):
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "gaming-state.a"
            path.write_bytes(b"PFGS 2\nfuture\n")
            original = path.read_bytes()
            state = gs.GamingState()
            with self.assertRaises(gs.GamingStateError) as caught:
                state.save(temporary)
            self.assertEqual(caught.exception.status, gs.UNSUPPORTED)
            self.assertEqual(path.read_bytes(), original)

    def test_corrupt_checks_and_noncanonical_lines(self):
        body = b"PFGS 1\ngeneration 1\nnext_seq 1\n"
        data = body + f"crc32 {__import__('zlib').crc32(body):08x}\n".encode()
        for bad in (data.replace(b"generation 1", b"generation 01"),
                    data.replace(b"\n", b"\r\n", 1), data[:-1],
                    data[:-2] + b"0\n"):
            with self.subTest(bad=bad), self.assertRaises(gs.GamingStateError):
                gs._parse(bad)
        duplicate_body = body + f"F {A}\nF {A}\n".encode()
        checksum = __import__("zlib").crc32(duplicate_body)
        duplicate = duplicate_body + f"crc32 {checksum:08x}\n".encode()
        with self.assertRaises(gs.GamingStateError):
            gs._parse(duplicate)
        crlf_body = b"PFGS 1\r\ngeneration 1\r\nnext_seq 1\r\n"
        crlf = crlf_body + f"crc32 {__import__('zlib').crc32(crlf_body):08x}\r\n".encode()
        with self.assertRaises(gs.GamingStateError):
            gs._parse(crlf)
        leading_body = b"PFGS 1\ngeneration 01\nnext_seq 1\n"
        leading = leading_body + (
            f"crc32 {__import__('zlib').crc32(leading_body):08x}\n".encode()
        )
        with self.assertRaises(gs.GamingStateError):
            gs._parse(leading)
        unknown_body = body + b"X unknown\n"
        unknown = unknown_body + (
            f"crc32 {__import__('zlib').crc32(unknown_body):08x}\n".encode()
        )
        with self.assertRaises(gs.GamingStateError):
            gs._parse(unknown)

    def test_replaced_store_owns_favorites(self):
        for clone in (dataclasses.replace, copy.copy):
            with self.subTest(clone=clone.__name__):
                original = gs.GamingState()
                original.record_play(A, "SUCCESS")
                original.record_play(B, "SUCCESS")
                before = original.revision
                other = clone(original)
                self.assertNotEqual(other.revision, before)
                other.set_favorite(A, True)
                self.assertFalse(original.is_favorite(A))
                self.assertTrue(other.is_favorite(A))
                other.record_play(A, "SUCCESS")
                self.assertEqual(other.history,
                                 [gs.HistoryEntry(2, 3, A), gs.HistoryEntry(1, 2, B)])
                self.assertEqual(original.history,
                                 [gs.HistoryEntry(1, 2, B), gs.HistoryEntry(1, 1, A)])
                self.assertEqual(original.revision, before)

    def test_constructor_owns_history_and_lists(self):
        for same_list in (False, True):
            with self.subTest(same_list=same_list):
                history = [gs.HistoryEntry(1, 1, A)]
                favorites = [A]
                first = gs.GamingState(0, 2, favorites, history)
                second = gs.GamingState(0, 2, favorites, history if same_list else history[:])
                before = first.revision
                second.record_play(A, "SUCCESS")
                second.record_play(B, "SUCCESS")
                second.set_favorite(A, False)
                self.assertEqual(first.history, [gs.HistoryEntry(1, 1, A)])
                self.assertEqual(first.next_seq, 2)
                self.assertEqual(first.favorites, [A])
                self.assertEqual(first.revision, before)
                self.assertEqual((favorites, history), ([A], [gs.HistoryEntry(1, 1, A)]))
                self.assertEqual(second.history,
                                 [gs.HistoryEntry(1, 3, B), gs.HistoryEntry(2, 2, A)])

    def test_constructor_preserves_history_subclass_values(self):
        class PathEntry(gs.HistoryEntry):
            def __init__(self, path):
                super().__init__(1, 1, path)

        @dataclasses.dataclass
        class CountingEntry(gs.HistoryEntry):
            def __post_init__(self):
                self.play_count += 1

        for entry in (PathEntry(A), CountingEntry(1, 1, B)):
            with self.subTest(entry=type(entry).__name__):
                expected = gs.HistoryEntry(entry.play_count, entry.last_seq, entry.game_id)
                state = gs.GamingState(next_seq=2, history=[entry])
                self.assertEqual(state.history, [expected])
                state.record_play(entry.game_id, "SUCCESS")
                self.assertEqual(entry.play_count, expected.play_count)
                self.assertEqual(entry.last_seq, expected.last_seq)
                self.assertEqual(state.history, [gs.HistoryEntry(expected.play_count + 1, 2,
                                                                expected.game_id)])

    def test_loaded_stores_own_payload(self):
        with tempfile.TemporaryDirectory() as root:
            gs.GamingState(0, 2, [A], [gs.HistoryEntry(1, 1, B)]).save(root)
            first, status = gs.load(root)
            self.assertEqual(status, gs.OK)
            second, status = gs.load(root)
            self.assertEqual(status, gs.OK)
            before = first.revision
            second.record_play(B, "SUCCESS")
            second.set_favorite(A, False)
            self.assertEqual(first, gs.GamingState(1, 2, [A], [gs.HistoryEntry(1, 1, B)]))
            self.assertEqual(first.revision, before)
            self.assertNotEqual(second.revision, before)

    def test_revision_parity(self):
        api, State = _c_api()
        c = State()
        ptr = ctypes.byref(c)
        api.pf_gs_init(ptr)
        py = gs.GamingState()
        for enabled, changed in ((False, False), (True, True), (True, False), (False, True)):
            with self.subTest(enabled=enabled, changed=changed):
                old_c, old_py = c.revision, py.revision
                self.assertEqual(api.pf_gs_set_favorite(ptr, A.encode(), enabled), 0)
                py.set_favorite(A, enabled)
                check = self.assertGreater if changed else self.assertEqual
                check(c.revision, old_c)
                check(py.revision, old_py)

        for code, outcome in enumerate(("SUCCESS", "FAILED", "CANCELLED", "UNKNOWN")):
            with self.subTest(outcome=outcome):
                old_c, old_py = c.revision, py.revision
                status = _c_status(api, api.pf_gs_record_play(ptr, A.encode(), code))
                self.assertEqual(_status(lambda: py.record_play(A, outcome)), status)
                self.assertEqual(status, gs.INVALID if code == 3 else gs.OK)
                self.assertEqual(c.revision != old_c, code == 0)
                self.assertEqual(py.revision != old_py, code == 0)

        old_c, old_py = c.revision, py.revision
        self.assertEqual(api.pf_gs_record_play(ptr, A.encode(), 0), 0)
        py.record_play(A, "SUCCESS")
        self.assertEqual((c.history[0].play_count, py.history[0].play_count), (2, 2))
        self.assertNotEqual(c.revision, old_c)
        self.assertNotEqual(py.revision, old_py)

        api.pf_gs_init(ptr)
        py = gs.GamingState()
        for game, expected in ((A, [(A, 1)]), (B, [(B, 1), (A, 1)]), (A, [(A, 2), (B, 1)])):
            with self.subTest(play=game, history=expected):
                old_c, old_py = c.revision, py.revision
                self.assertEqual(api.pf_gs_record_play(ptr, game.encode(), 0), 0)
                py.record_play(game, "SUCCESS")
                self.assertEqual([(e.game_id.decode(), e.play_count)
                                  for e in c.history[:c.history_count]], expected)
                self.assertEqual([(e.game_id, e.play_count) for e in py.history], expected)
                self.assertGreater(c.revision, old_c)
                self.assertGreater(py.revision, old_py)

        with tempfile.TemporaryDirectory() as root:
            for expected in (gs.EMPTY, gs.OK, gs.FALLBACK, gs.CORRUPT):
                with self.subTest(load=expected):
                    old_c, old_py = c.revision, py.revision
                    status = _c_status(api, api.pf_gs_load(ptr, os.fsencode(root)))
                    self.assertEqual(status, expected)
                    if expected == gs.CORRUPT:
                        self.assertEqual(_status(lambda: gs.load(root)), expected)
                        self.assertEqual((c.revision, py.revision), (old_c, old_py))
                        continue
                    py, status = gs.load(root)
                    self.assertEqual(status, expected)
                    self.assertGreater(c.revision, old_c)
                    self.assertGreater(py.revision, old_py)
                    before_save = py.revision
                    if expected == gs.EMPTY:
                        py.save(root)
                    elif expected == gs.OK:
                        (Path(root) / "gaming-state.b").write_bytes(b"bad")
                    else:
                        (Path(root) / "gaming-state.a").write_bytes(b"bad")
                    self.assertEqual(py.revision, before_save)

    def test_revision_parity_at_capacity(self):
        api, State = _c_api()
        favorites = [f"game:v1:main:7:f{i:04}.nes" for i in range(gs.MAX_FAVORITES)]
        history = [gs.HistoryEntry(1, i, favorites[i]) for i in range(gs.MAX_HISTORY, 0, -1)]
        seed = gs.GamingState(0, 0xfffffffe, favorites, history)
        with tempfile.TemporaryDirectory() as root:
            seed.save(root)
            seed.save(root)
            py, status = gs.load(root)
            peer, peer_status = gs.load(root)
            c, c_peer = State(), State()
            ptr = ctypes.byref(c)
            for store, expected in ((c, status), (c_peer, peer_status)):
                code = api.pf_gs_load(ctypes.byref(store), os.fsencode(root))
                self.assertEqual(_c_status(api, code), expected)
                self.assertEqual(expected, gs.OK)
                self.assertEqual(store.generation, py.generation)
            self.assertNotEqual(c.revision, c_peer.revision)
            self.assertNotEqual(py.revision, peer.revision)

            # A is absent from both full lists. The first play evicts, the second overflows.
            for operation, expected, changes in (("favorite", gs.INVALID, False),
                                                 ("play", gs.OK, True),
                                                 ("play", gs.OVERFLOW, False)):
                with self.subTest(operation=operation, expected=expected):
                    c_before, py_before = c.revision, py.revision
                    if operation == "favorite":
                        code = api.pf_gs_set_favorite(ptr, A.encode(), 1)
                        status = _status(lambda: py.set_favorite(A, True))
                    else:
                        code = api.pf_gs_record_play(ptr, A.encode(), 0)
                        status = _status(lambda: py.record_play(A, "SUCCESS"))
                    self.assertEqual((_c_status(api, code), status), (expected, expected))
                    self.assertEqual((c.revision != c_before, py.revision != py_before),
                                     (changes, changes))

    def test_revision_wrap(self):
        maximum = (1 << 64) - 1
        with mock.patch.object(gs, "_revisions", iter((maximum, maximum + 1, maximum + 2))):
            state = gs.GamingState()
            self.assertEqual(state.revision, maximum)
            state.set_favorite(A, True)
            self.assertEqual(state.revision, 0)
            state.set_favorite(A, False)
            self.assertEqual(state.revision, 1)

    def test_ctypes_serialization_matches_python(self):
        api, State = _c_api()
        with tempfile.TemporaryDirectory() as temporary:
            base = Path(__file__).resolve().parents[1]
            c_root = Path(temporary) / "c-root"
            py_root = Path(temporary) / "py-root"
            c_root.mkdir()
            py_root.mkdir()
            c_state = State()
            api.pf_gs_init(ctypes.byref(c_state))
            self.assertEqual(api.pf_gs_set_favorite(ctypes.byref(c_state),
                                                    A.encode(), 1), 0)
            self.assertEqual(api.pf_gs_record_play(ctypes.byref(c_state),
                                                  B.encode(), 0), 0)
            self.assertEqual(api.pf_gs_save(ctypes.byref(c_state),
                                            os.fsencode(c_root)), 0)
            py_state = gs.GamingState()
            py_state.set_favorite(A, True)
            py_state.record_play(B, "SUCCESS")
            py_state.save(py_root)
            c_bytes = (c_root / "gaming-state.a").read_bytes()
            py_bytes = (py_root / "gaming-state.a").read_bytes()
            self.assertEqual(c_bytes, py_bytes)

            fixture_dir = base / "tests" / "fixtures" / "gaming_state"
            vector_count = 0
            for row in (fixture_dir / "cases.txt").read_text().splitlines():
                name, filename, want = row.split()
                vector = (fixture_dir / filename).read_bytes()
                try:
                    gs._parse(vector)
                    python_status = gs.OK
                except gs.GamingStateError as error:
                    python_status = error.status
                for slot in ("gaming-state.a", "gaming-state.b"):
                    (c_root / slot).unlink(missing_ok=True)
                (c_root / "gaming-state.a").write_bytes(vector)
                api.pf_gs_init(ctypes.byref(c_state))
                c_status = api.pf_gs_status_name(
                    api.pf_gs_load(ctypes.byref(c_state), os.fsencode(c_root))
                ).decode("ascii")
                with self.subTest(vector=name):
                    self.assertEqual(python_status, want)
                    self.assertEqual(c_status, want)
                vector_count += 1
            self.assertEqual(vector_count, 45)

            rng = random.Random(0x51309)
            valid_count = 0
            ids = [f"game:v1:main:{index % 14}:random/{index}.rom"
                   for index in range(24)]
            for unused in range(500):
                for slot in ("gaming-state.a", "gaming-state.b"):
                    (c_root / slot).unlink(missing_ok=True)
                    (py_root / slot).unlink(missing_ok=True)
                api.pf_gs_init(ctypes.byref(c_state))
                py_state = gs.GamingState()
                for game_id in rng.sample(ids, rng.randrange(0, 7)):
                    self.assertEqual(api.pf_gs_set_favorite(
                        ctypes.byref(c_state), game_id.encode(), 1), 0)
                    py_state.set_favorite(game_id, True)
                for unused_play in range(rng.randrange(0, 10)):
                    game_id = rng.choice(ids)
                    self.assertEqual(api.pf_gs_record_play(
                        ctypes.byref(c_state), game_id.encode(), 0), 0)
                    py_state.record_play(game_id, "SUCCESS")
                self.assertEqual(api.pf_gs_save(
                    ctypes.byref(c_state), os.fsencode(c_root)), 0)
                py_state.save(py_root)
                self.assertEqual((c_root / "gaming-state.a").read_bytes(),
                                 (py_root / "gaming-state.a").read_bytes())
                valid_count += 1
            self.assertEqual(valid_count, 500)

            seed = gs._encode(gs.GamingState(
                8, 3, [A], [gs.HistoryEntry(2, 2, B)]
            ))
            mutation_count = 0
            for unused in range(500):
                mutation = bytearray(seed)
                index = rng.randrange(len(mutation))
                replacement = rng.randrange(256)
                while replacement == mutation[index]:
                    replacement = rng.randrange(256)
                mutation[index] = replacement
                try:
                    gs._parse(bytes(mutation))
                    python_status = gs.OK
                except gs.GamingStateError as error:
                    python_status = error.status
                for slot in ("gaming-state.a", "gaming-state.b"):
                    (c_root / slot).unlink(missing_ok=True)
                (c_root / "gaming-state.a").write_bytes(mutation)
                api.pf_gs_init(ctypes.byref(c_state))
                c_status = api.pf_gs_status_name(
                    api.pf_gs_load(ctypes.byref(c_state), os.fsencode(c_root))
                ).decode("ascii")
                self.assertEqual(c_status, python_status)
                mutation_count += 1
            self.assertEqual(mutation_count, 500)
            print(
                "gaming-state parity: "
                f"vectors={vector_count}, valid_states={valid_count}, "
                f"mutations={mutation_count}"
            )

    def test_shared_case_statuses_python(self):
        fixture_dir = Path(__file__).parent / "fixtures" / "gaming_state"
        rows = (fixture_dir / "cases.txt").read_text().splitlines()
        for row in rows:
            name, filename, expected = row.split()
            data = (fixture_dir / filename).read_bytes()
            try:
                gs._parse(data)
                actual = gs.OK
            except gs.GamingStateError as error:
                actual = error.status
            with self.subTest(case=name):
                self.assertEqual(actual, expected)
        self.assertEqual(len(rows), 45)

    def test_oversize_file_python(self):
        with self.assertRaises(gs.GamingStateError) as caught:
            gs._parse(b"x" * (gs.MAX_FILE_SIZE + 1))
        self.assertEqual(caught.exception.status, gs.CORRUPT)

    def test_overflow_is_nonmutating(self):
        state = gs.GamingState(next_seq=0xffffffff)
        revision = state.revision
        before = (state.next_seq, list(state.favorites), list(state.history))
        with self.assertRaises(gs.GamingStateError) as caught:
            state.record_play(A, "SUCCESS")
        self.assertEqual(caught.exception.status, gs.OVERFLOW)
        self.assertEqual(state.revision, revision)
        self.assertEqual((state.next_seq, state.favorites, state.history), before)

    def test_eviction_and_missing_ids_retained(self):
        state = gs.GamingState()
        for index in range(gs.MAX_HISTORY + 1):
            game_id = f"game:v1:main:7:synthetic/{index}.nes"
            before = state.revision
            state.record_play(game_id, "SUCCESS")
            self.assertNotEqual(state.revision, before)
        self.assertEqual(len(state.history), gs.MAX_HISTORY)
        self.assertEqual(state.history[-1].last_seq, 2)
        state.set_favorite(A, True)
        self.assertEqual(state.count_unmatched(lambda unused: False),
                         {"favorites": 1, "history": 100})
        with tempfile.TemporaryDirectory() as temporary:
            state.save(temporary)
            restored, status = gs.load(temporary)
            self.assertEqual(status, gs.OK)
            self.assertEqual(restored.favorites, [A])
            self.assertEqual(len(restored.history), gs.MAX_HISTORY)

    def test_favorite_capacity_is_exact(self):
        state = gs.GamingState()
        for index in range(gs.MAX_FAVORITES):
            game_id = f"game:v1:main:7:synthetic/{index:04}.nes"
            state.set_favorite(game_id, True)
        before = state.revision
        with self.assertRaises(gs.GamingStateError) as caught:
            state.set_favorite("game:v1:main:7:synthetic/extra.nes", True)
        self.assertEqual(caught.exception.status, gs.INVALID)
        self.assertEqual(state.revision, before)
        self.assertEqual(len(state.favorites), gs.MAX_FAVORITES)

    def test_play_count_saturates_like_c(self):
        api, State = _c_api()
        state = gs.GamingState(1, 3, [], [gs.HistoryEntry(0xffffffff, 2, A)])
        before = state.revision
        state.record_play(A, "SUCCESS")
        self.assertGreater(state.revision, before)
        self.assertEqual(state.history, [gs.HistoryEntry(0xffffffff, 3, A)])
        c_state = State()
        api.pf_gs_init(ctypes.byref(c_state))
        self.assertEqual(api.pf_gs_record_play(ctypes.byref(c_state), A.encode(), 0), 0)
        c_state.history[0].play_count = 0xffffffff
        before = c_state.revision
        self.assertEqual(api.pf_gs_record_play(ctypes.byref(c_state), A.encode(), 0), 0)
        self.assertGreater(c_state.revision, before)
        self.assertEqual(c_state.history[0].play_count, 0xffffffff)

    def test_record_rejects_invalid_next_seq(self):
        for value in (0, -1, 2 ** 32, True, 1.0):
            state = gs.GamingState(next_seq=value)
            with self.subTest(next_seq=value):
                self.assertEqual(_status(lambda: state.record_play(A, "SUCCESS")),
                                 gs.INVALID)
                self.assertEqual(state.history, [])
                self.assertEqual(state.next_seq, value)

    def test_enabled_must_be_bool(self):
        state = gs.GamingState()
        for value in (1, 0, None, "yes"):
            with self.subTest(enabled=value):
                self.assertEqual(_status(lambda: state.set_favorite(A, value)), gs.INVALID)
                self.assertEqual(state.favorites, [])

    def test_save_rejects_unencodable_state(self):
        bad_states = [
            gs.GamingState(0, 2, [], [gs.HistoryEntry(1.0, 1, A)]),
            gs.GamingState(0, 2, [], [gs.HistoryEntry(True, 1, A)]),
            gs.GamingState(0, 2, [], [gs.HistoryEntry(1, 0, A)]),
            gs.GamingState(0, 2, [], [(1, 1, A)]),
            gs.GamingState(0, 2, ["game:v1:main:7:a" + chr(13) + "b.nes"], []),
        ]
        for state in bad_states:
            with self.subTest(state=state), tempfile.TemporaryDirectory() as temporary:
                self.assertEqual(_status(lambda: state.save(temporary)), gs.INVALID)
                self.assertEqual(list(Path(temporary).iterdir()), [])

    def test_line_breaking_ids_rejected_in_both(self):
        api, State = _c_api()
        for char in ("\n", "\r", "\0"):
            game_id = "game:v1:main:7:a" + char + "b.nes"
            state = gs.GamingState()
            with self.subTest(char=repr(char)):
                self.assertEqual(_status(lambda: state.set_favorite(game_id, True)), gs.INVALID)
                self.assertEqual(_status(lambda: state.record_play(game_id, "SUCCESS")),
                                 gs.INVALID)
                if char != "\0":
                    c_state = State()
                    api.pf_gs_init(ctypes.byref(c_state))
                    self.assertEqual(_c_status(api, api.pf_gs_set_favorite(
                        ctypes.byref(c_state), game_id.encode(), 1)), gs.INVALID)

    def test_number_fields_reject_long_digit_runs(self):
        for line in ("generation " + "9" * 5000, "next_seq " + "9" * 5000):
            lines = ["PFGS 1", "generation 1", "next_seq 1"]
            lines[1 if line.startswith("generation") else 2] = line
            data = _crc_file(("\n".join(lines) + "\n").encode())
            self.assertEqual(_status(lambda: gs._parse(data)), gs.CORRUPT)
        self.assertEqual(_status(lambda: gs._parse(b"PFGS " + b"9" * 5000 + b"\n")),
                         gs.UNSUPPORTED)
        history = _crc_file(f"PFGS 1\ngeneration 1\nnext_seq 2\nH {'9' * 5000} 1 {A}\n"
                            .encode())
        self.assertEqual(_status(lambda: gs._parse(history)), gs.CORRUPT)

    def test_future_header_wins_over_size_bound(self):
        data = b"PFGS 2\n" + b"x" * gs.MAX_FILE_SIZE
        self.assertEqual(_status(lambda: gs._parse(data)), gs.UNSUPPORTED)
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "gaming-state.a"
            path.write_bytes(data)
            self.assertEqual(_status(lambda: gs.GamingState().save(temporary)),
                             gs.UNSUPPORTED)
            self.assertEqual(path.read_bytes(), data)

    def test_exact_max_file_size_matches_c(self):
        api, State = _c_api()
        favorites = [_max_id(index) for index in range(gs.MAX_FAVORITES)]
        history = [gs.HistoryEntry(0xffffffff, 0xfffffffe - index, _max_id(1000 + index))
                   for index in range(gs.MAX_HISTORY)]
        state = gs.GamingState(0, 0xffffffff, favorites, history)
        seed = _crc_file(b"PFGS 1\ngeneration 4294967294\nnext_seq 1\n")
        with tempfile.TemporaryDirectory() as temporary:
            py_root, c_root = Path(temporary) / "py", Path(temporary) / "c"
            for directory in (py_root, c_root):
                directory.mkdir()
                (directory / "gaming-state.a").write_bytes(seed)
            state.save(py_root)
            c_state = State()
            api.pf_gs_init(ctypes.byref(c_state))
            c_state.next_seq = 0xffffffff
            for index, game_id in enumerate(favorites):
                c_state.favorites[index].game_id = game_id.encode()
            c_state.favorite_count = len(favorites)
            for index, entry in enumerate(history):
                c_state.history[index].play_count = entry.play_count
                c_state.history[index].last_seq = entry.last_seq
                c_state.history[index].game_id = entry.game_id.encode()
            c_state.history_count = len(history)
            self.assertEqual(_c_status(api, api.pf_gs_save(
                ctypes.byref(c_state), os.fsencode(c_root))), gs.OK)
            py_bytes = (py_root / "gaming-state.b").read_bytes()
            self.assertEqual(len(py_bytes), gs.MAX_FILE_SIZE)
            self.assertEqual((c_root / "gaming-state.b").read_bytes(), py_bytes)
            loaded, status = gs.load(py_root)
            self.assertEqual((status, loaded.generation), (gs.OK, 0xffffffff))
            # One byte past the bound (a valid prefix plus LF) is rejected by both readers.
            over_root = Path(temporary) / "over"
            over_root.mkdir()
            (over_root / "gaming-state.a").write_bytes(py_bytes + b"\n")
            self.assertEqual(_status(lambda: gs.load(over_root)), gs.CORRUPT)
            api.pf_gs_init(ctypes.byref(c_state))
            self.assertEqual(_c_status(api, api.pf_gs_load(
                ctypes.byref(c_state), os.fsencode(over_root))), gs.CORRUPT)

    def test_slot_selection_edges_match_c(self):
        api, State = _c_api()

        def slot(favorite, generation=6):
            return _crc_file(f"PFGS 1\ngeneration {generation}\nnext_seq 1\nF {favorite}\n"
                             .encode())

        unreadable = hasattr(os, "geteuid") and os.geteuid() != 0
        layouts = [("equal", slot(A), slot(B)), ("future", slot(A), b"PFGS 2\n")]
        if unreadable:
            layouts.append(("unreadable", slot(A), slot(B, 9)))
            layouts.append(("unreadable_a", slot(A, 9), slot(B)))
        expected = {
            "equal": (gs.OK, A, gs.OK, "gaming-state.b"),
            "future": (gs.UNSUPPORTED, None, gs.UNSUPPORTED, None),
            "unreadable": (gs.FALLBACK, A, gs.READ_ONLY, None),
            "unreadable_a": (gs.FALLBACK, B, gs.READ_ONLY, None),
        }
        for name, slot_a, slot_b in layouts:
            for language in ("python", "c"):
                with self.subTest(layout=name, language=language), \
                        tempfile.TemporaryDirectory() as temporary:
                    root = Path(temporary)
                    (root / "gaming-state.a").write_bytes(slot_a)
                    (root / "gaming-state.b").write_bytes(slot_b)
                    unreadable_slot = {"unreadable": "gaming-state.b",
                                       "unreadable_a": "gaming-state.a"}.get(name)
                    if unreadable_slot:
                        (root / unreadable_slot).chmod(0)
                    before = {p.name: _identity(p) for p in root.iterdir()}
                    if language == "python":
                        try:
                            state, load_status = gs.load(root)
                            favorite = state.favorites[0]
                            if name == "equal":
                                peer, status = gs.load(root)
                                self.assertEqual(status, gs.OK)
                                self.assertNotEqual(state.revision, peer.revision)
                        except gs.GamingStateError as error:
                            state, load_status, favorite = gs.GamingState(), error.status, None
                        save_status = _status(lambda: state.save(root))
                    else:
                        c_state = State()
                        api.pf_gs_init(ctypes.byref(c_state))
                        load_status = _c_status(api, api.pf_gs_load(
                            ctypes.byref(c_state), os.fsencode(root)))
                        favorite = (c_state.favorites[0].game_id.decode()
                                    if c_state.favorite_count else None)
                        if name == "equal":
                            peer = State()
                            code = api.pf_gs_load(ctypes.byref(peer), os.fsencode(root))
                            self.assertEqual(_c_status(api, code), gs.OK)
                            self.assertNotEqual(c_state.revision, peer.revision)
                        save_status = _c_status(api, api.pf_gs_save(
                            ctypes.byref(c_state), os.fsencode(root)))
                    after = {p.name: _identity(p) for p in root.iterdir()}
                    for path in root.iterdir():
                        path.chmod(0o600)
                    want_load, want_favorite, want_save, written = expected[name]
                    self.assertEqual((load_status, favorite, save_status),
                                     (want_load, want_favorite, want_save))
                    changed = [key for key in after if before.get(key) != after[key]]
                    self.assertEqual(changed, [written] if written else [])

    def test_long_future_header_preserved_in_both(self):
        api, State = _c_api()
        valid = _crc_file(f"PFGS 1\ngeneration 6\nnext_seq 1\nF {A}\n".encode())
        future = b"PFGS 2" + b"7" * gs.MAX_FILE_SIZE + b"\n"
        for language in ("python", "c"):
            with self.subTest(language=language), tempfile.TemporaryDirectory() as temporary:
                root = Path(temporary)
                (root / "gaming-state.a").write_bytes(valid)
                (root / "gaming-state.b").write_bytes(future)
                before = {p.name: _identity(p) for p in root.iterdir()}
                if language == "python":
                    load_status = _status(lambda: gs.load(root))
                    save_status = _status(lambda: gs.GamingState().save(root))
                else:
                    c_state = State()
                    api.pf_gs_init(ctypes.byref(c_state))
                    load_status = _c_status(api, api.pf_gs_load(
                        ctypes.byref(c_state), os.fsencode(root)))
                    save_status = _c_status(api, api.pf_gs_save(
                        ctypes.byref(c_state), os.fsencode(root)))
                self.assertEqual((load_status, save_status), (gs.UNSUPPORTED, gs.UNSUPPORTED))
                self.assertEqual({p.name: _identity(p) for p in root.iterdir()}, before)

    def test_unavailable_root_matches_c(self):
        api, State = _c_api()
        with tempfile.TemporaryDirectory() as temporary:
            plain_file = Path(temporary) / "plain"
            plain_file.write_bytes(b"x")
            for root in (Path(temporary) / "absent", plain_file):
                with self.subTest(root=root.name):
                    state = gs.GamingState(57, 1, [A], [])
                    self.assertEqual(_status(lambda: gs.load(root)), gs.IO)
                    self.assertEqual(_status(lambda: state.save(root)), gs.IO)
                    self.assertEqual(state, gs.GamingState(57, 1, [A], []))
                    c_state = State()
                    api.pf_gs_init(ctypes.byref(c_state))
                    c_state.favorites[0].game_id = A.encode()
                    c_state.favorite_count = 1
                    c_state.generation = 57
                    self.assertEqual(_c_status(api, api.pf_gs_load(
                        ctypes.byref(c_state), os.fsencode(root))), gs.IO)
                    self.assertEqual((c_state.generation, c_state.favorite_count), (57, 1))
                    self.assertEqual(_c_status(api, api.pf_gs_save(
                        ctypes.byref(c_state), os.fsencode(root))), gs.IO)
            self.assertFalse((Path(temporary) / "absent").exists())

    def test_oversized_favorites_read_as_not_favorite_like_c(self):
        state = gs.GamingState(0, 1, [A] * (gs.MAX_FAVORITES + 1), [])
        self.assertFalse(state.is_favorite(A))
        state.favorites = [A]
        self.assertTrue(state.is_favorite(A))

    def test_count_unmatched_ignores_callback_mutation(self):
        state = gs.GamingState(0, 1, [], [])
        state.set_favorite(A, True)
        state.record_play(A, "SUCCESS")
        calls = []

        def grow(game_id):
            calls.append(game_id)
            if len(calls) == 1:  # grow once, so a live scan fails instead of hanging
                state.favorites.append(B)
                state.history.append(state.history[0])
            return False

        self.assertEqual(state.count_unmatched(grow), {"favorites": 1, "history": 1})
        self.assertEqual(calls, [A, A])

    def test_root_stat_uses_the_shared_errno_table(self):
        expected = {errno.EACCES: gs.READ_ONLY, errno.EPERM: gs.READ_ONLY,
                    errno.EROFS: gs.READ_ONLY, errno.EIO: gs.IO, errno.ENOENT: gs.IO}
        for error, status in expected.items():
            def failing_stat(path, *args, error=error, **kwargs):
                raise OSError(error, os.strerror(error))

            with self.subTest(errno=errno.errorcode[error]), \
                    tempfile.TemporaryDirectory() as temporary, \
                    mock.patch.object(gs.os, "stat", failing_stat):
                state = gs.GamingState(0, 1, [A], [])
                self.assertEqual(_status(lambda: gs.load(temporary)), status)
                self.assertEqual(_status(lambda: state.save(temporary)), status)
                self.assertEqual(list(Path(temporary).iterdir()), [])

    def test_invalid_existing_state_is_never_mutated(self):
        cases = [
            gs.GamingState(0, 2, [1], []),
            gs.GamingState(0, 2, [[]], []),
            gs.GamingState(0, 2, [A, B], []),
            gs.GamingState(0, 2, [], [gs.HistoryEntry(True, 1, A)]),
            gs.GamingState(0, 2, [], [gs.HistoryEntry(1.0, 1, A)]),
            gs.GamingState(0, 2, [], [gs.HistoryEntry(0, 1, A)]),
            gs.GamingState(0, 1, [], [gs.HistoryEntry(1, 1, A)]),
            gs.GamingState(0, 2, [], ["not an entry"]),
            gs.GamingState(0, 2, [A, A], []),
        ]
        for state in cases:
            snapshot = copy.deepcopy(state)
            with self.subTest(state=snapshot):
                self.assertEqual(_status(lambda: state.set_favorite(A, True)), gs.INVALID)
                self.assertEqual(state, snapshot)
                self.assertEqual(state.revision, snapshot.revision)
                self.assertEqual(_status(lambda: state.record_play(A, "SUCCESS")), gs.INVALID)
                self.assertEqual(state, snapshot)
                self.assertEqual(state.revision, snapshot.revision)
                calls = []
                self.assertEqual(
                    _status(lambda: state.count_unmatched(lambda game: calls.append(game))),
                    gs.INVALID)
                self.assertEqual(calls, [])
                with tempfile.TemporaryDirectory() as temporary:
                    self.assertEqual(_status(lambda: state.save(temporary)), gs.INVALID)
                    self.assertEqual(list(Path(temporary).iterdir()), [])

    def test_save_leaves_caller_state_unchanged_like_c(self):
        api, State = _c_api()
        state = gs.GamingState(0, 1, [A], [])
        c_state = State()
        api.pf_gs_init(ctypes.byref(c_state))
        api.pf_gs_set_favorite(ctypes.byref(c_state), A.encode(), 1)
        with tempfile.TemporaryDirectory() as py_root, tempfile.TemporaryDirectory() as c_root:
            state.save(py_root)
            api.pf_gs_save(ctypes.byref(c_state), os.fsencode(c_root))
            self.assertEqual(state, gs.GamingState(0, 1, [A], []))
            self.assertEqual(c_state.generation, state.generation)
            self.assertEqual((Path(py_root) / "gaming-state.a").read_bytes(),
                             (Path(c_root) / "gaming-state.a").read_bytes())

    def test_read_error_beside_valid_slot_blocks_save(self):
        valid = _crc_file(f"PFGS 1\ngeneration 6\nnext_seq 1\nF {A}\n".encode())
        real_open = open

        for error, blocked in ((errno.EIO, gs.IO), (errno.EACCES, gs.READ_ONLY)):

            def failing_open(file, *args, error=error, **kwargs):
                if os.fspath(file).endswith("gaming-state.b"):
                    raise OSError(error, "injected read error")
                return real_open(file, *args, **kwargs)

            with self.subTest(errno=error), tempfile.TemporaryDirectory() as temporary:
                root = Path(temporary)
                (root / "gaming-state.a").write_bytes(valid)
                (root / "gaming-state.b").write_bytes(valid)
                before = {p.name: _identity(p) for p in root.iterdir()}
                with mock.patch("builtins.open", failing_open):
                    state, status = gs.load(root)
                    self.assertEqual((status, state.favorites), (gs.FALLBACK, [A]))
                    self.assertEqual(_status(lambda: state.save(root)), blocked)
                self.assertEqual({p.name: _identity(p) for p in root.iterdir()}, before)


if __name__ == "__main__":
    unittest.main()
