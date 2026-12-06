import json
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from pocketforge import catalog
from pocketforge.catalog import SYSTEM_IDS, compile_catalog, write_catalog
from pocketforge.gaming import SYSTEMS

FIXTURES = Path(__file__).resolve().parent / "fixtures" / "catalog"
FROZEN_IDS = ("arcade", "atari", "gamegear", "gb", "gba", "gbc", "megadrive",
              "nes", "ngpc", "pce", "ps1", "sms", "snes", "wonderswan")


def decode(data):
    """Minimal test-only decoder mirroring the C reader layout."""
    magic, count, pool_offset, pool_size = struct.unpack_from("<4sIII", data)
    pool = data[pool_offset:pool_offset + pool_size]

    def string(offset):
        return pool[offset:pool.index(b"\0", offset)].decode("utf-8")
    records = [struct.unpack_from("<IIII", data, 16 + 16 * i) for i in range(count)]
    return magic, count, pool_offset, pool_size, [
        (s, r, string(t), string(p)) for s, r, t, p in records]


def game(system="gba", title="Example (USA)", path="GBA/Example (USA).gba"):
    return {"system": system, "title": title, "path": path}


class FrozenContractTests(unittest.TestCase):
    def test_system_ids_frozen(self):
        self.assertEqual(SYSTEM_IDS, FROZEN_IDS)
        self.assertEqual(set(SYSTEM_IDS), {v[0] for v in SYSTEMS.values()})

    def test_constants(self):
        self.assertEqual((catalog.MAGIC, catalog.HEADER_SIZE, catalog.RECORD_SIZE), (b"PFC1", 16, 16))
        self.assertEqual(catalog.MAX_CATALOG_BYTES, 2**31 - 1)
        self.assertEqual(catalog.RANK_COUNT, 4)

    def test_golden_fixtures_bytes(self):
        games = json.loads((FIXTURES / "golden.json").read_text(encoding="utf-8"))
        self.assertEqual(compile_catalog(games), (FIXTURES / "golden.pfc").read_bytes())
        self.assertEqual(compile_catalog([]), (FIXTURES / "empty.pfc").read_bytes())

    def test_empty_layout(self):
        self.assertEqual(compile_catalog([]), b"PFC1" + struct.pack("<III", 0, 16, 0))

    def test_golden_layout_and_order(self):
        data = (FIXTURES / "golden.pfc").read_bytes()
        magic, count, pool_offset, pool_size, records = decode(data)
        self.assertEqual(magic, b"PFC1")
        self.assertEqual(count, 20)
        self.assertEqual(pool_offset, 16 + 16 * count)
        self.assertEqual(len(data), pool_offset + pool_size)
        self.assertEqual({r[0] for r in records}, set(range(len(SYSTEM_IDS))))
        keys = [(s, r, t.casefold(), p) for s, r, t, p in records]
        self.assertEqual(keys, sorted(keys))
        titles = [t for _, _, t, _ in records]
        self.assertIn("星の庭", titles)
        self.assertIn("Crème Brûlée Quest (France)", titles)
        # Casefold order differs from byte order within one (system, rank) group.
        self.assertLess(titles.index("anchor Bay"), titles.index("Canal Story"))
        # Same display title is ordered by path.
        self.assertEqual([p for s, _, t, p in records if t == "pixelrun"],
                         ["MAME/pixelrun.zip", "roms/MAME/pixelrun.zip"])

    def test_generator_check(self):
        result = subprocess.run([sys.executable, str(FIXTURES / "generate.py"), "--check"],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_deterministic_input_order(self):
        games = json.loads((FIXTURES / "golden.json").read_text(encoding="utf-8"))
        self.assertEqual(compile_catalog(list(reversed(games))), compile_catalog(games))


class CompilerRejectionTests(unittest.TestCase):
    def assertRejected(self, games):
        with self.assertRaises(ValueError):
            compile_catalog(games)

    def test_container_and_fields(self):
        self.assertRejected({"games": []})
        self.assertRejected(["not a dict"])
        self.assertRejected([{"system": "gba", "title": "x"}])
        self.assertRejected([{"system": "gba", "title": 1, "path": "GBA/x.gba"}])

    def test_unknown_system(self):
        self.assertRejected([game(system="n64")])
        self.assertRejected([game(system="GBA")])

    def test_unsafe_paths(self):
        for path in ("", ".", "..", "/GBA/x.gba", "GBA/../x.gba", "GBA/./x.gba", "GBA//x.gba",
                     "GBA/x.gba/", "GBA\\x.gba", "C:/x.gba", "GBA/x\0.gba"):
            with self.subTest(path=path):
                self.assertRejected([game(path=path)])

    def test_duplicate_path(self):
        self.assertRejected([game(), game(title="Other")])

    def test_nul_and_empty_title(self):
        self.assertRejected([game(title="Bad\0Title")])
        self.assertRejected([game(title="")])

    def test_unencodable_title(self):
        self.assertRejected([game(title="Lone \udcff surrogate")])

    def test_size_limit(self):
        with mock.patch.object(catalog, "MAX_CATALOG_BYTES", 16 + 16 + 10):
            self.assertRejected([game()])
            self.assertEqual(len(compile_catalog([])), 16)

    def test_write_catalog_never_overwrites(self):
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / "games.pfc"
            summary = write_catalog([game()], out)
            self.assertEqual(summary["records"], 1)
            self.assertEqual(out.read_bytes(), compile_catalog([game()]))
            with self.assertRaises(FileExistsError):
                write_catalog([], out)
            self.assertEqual(out.read_bytes(), compile_catalog([game()]))


if __name__ == "__main__":
    unittest.main()
