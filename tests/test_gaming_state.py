import ctypes
import os
import random
import subprocess
import tempfile
import unittest
from pathlib import Path

from pocketforge import gaming_state as gs


A = "game:v1:main:7:synthetic/alpha.nes"
B = "game:v1:main:4:synthetic/beta.gba"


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

    def test_ctypes_serialization_matches_python(self):
        class Favorite(ctypes.Structure):
            _fields_ = [("game_id", ctypes.c_char * (gs.MAX_GAME_ID + 1))]

        class History(ctypes.Structure):
            _fields_ = [
                ("play_count", ctypes.c_uint32),
                ("last_seq", ctypes.c_uint32),
                ("game_id", ctypes.c_char * (gs.MAX_GAME_ID + 1)),
            ]

        class State(ctypes.Structure):
            _fields_ = [
                ("generation", ctypes.c_uint32),
                ("next_seq", ctypes.c_uint32),
                ("favorite_count", ctypes.c_size_t),
                ("history_count", ctypes.c_size_t),
                ("favorites", Favorite * gs.MAX_FAVORITES),
                ("history", History * gs.MAX_HISTORY),
            ]

        with tempfile.TemporaryDirectory() as temporary:
            base = Path(__file__).resolve().parents[1]
            library = Path(temporary) / "gaming_state.so"
            command = [os.environ.get("CC", "cc"), "-std=c11", "-fPIC"]
            command += ["-dynamiclib"] if os.uname().sysname == "Darwin" else ["-shared"]
            command += ["-Isdk/include", "sdk/src/storage.c", "sdk/src/gaming_state.c"]
            command += ["-o", str(library)]
            subprocess.run(command, cwd=base, check=True, capture_output=True)
            api = ctypes.CDLL(str(library))
            api.pf_gs_init.argtypes = [ctypes.POINTER(State)]
            api.pf_gs_set_favorite.argtypes = [
                ctypes.POINTER(State), ctypes.c_char_p, ctypes.c_int
            ]
            api.pf_gs_record_play.argtypes = [
                ctypes.POINTER(State), ctypes.c_char_p, ctypes.c_int
            ]
            api.pf_gs_save.argtypes = [ctypes.POINTER(State), ctypes.c_char_p]
            api.pf_gs_load.argtypes = [ctypes.POINTER(State), ctypes.c_char_p]
            api.pf_gs_status_name.argtypes = [ctypes.c_int]
            api.pf_gs_status_name.restype = ctypes.c_char_p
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
            self.assertEqual(vector_count, 34)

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
        self.assertEqual(len(rows), 34)

    def test_oversize_file_python(self):
        with self.assertRaises(gs.GamingStateError) as caught:
            gs._parse(b"x" * (gs.MAX_FILE_SIZE + 1))
        self.assertEqual(caught.exception.status, gs.CORRUPT)

    def test_overflow_is_nonmutating(self):
        state = gs.GamingState(next_seq=0xffffffff)
        before = (state.next_seq, list(state.favorites), list(state.history))
        with self.assertRaises(gs.GamingStateError) as caught:
            state.record_play(A, "SUCCESS")
        self.assertEqual(caught.exception.status, gs.OVERFLOW)
        self.assertEqual((state.next_seq, state.favorites, state.history), before)

    def test_eviction_and_missing_ids_retained(self):
        state = gs.GamingState()
        for index in range(gs.MAX_HISTORY + 1):
            game_id = f"game:v1:main:7:synthetic/{index}.nes"
            state.record_play(game_id, "SUCCESS")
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
        with self.assertRaises(gs.GamingStateError) as caught:
            state.set_favorite("game:v1:main:7:synthetic/extra.nes", True)
        self.assertEqual(caught.exception.status, gs.INVALID)
        self.assertEqual(len(state.favorites), gs.MAX_FAVORITES)


if __name__ == "__main__":
    unittest.main()
