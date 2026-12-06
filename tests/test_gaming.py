import tempfile
import unittest
from pathlib import Path
from pocketforge.gaming import scan, metadata, statistics

class GamingTests(unittest.TestCase):
    def test_scan(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp)
            for name in ("GBA","MD","PS","roms/FC"):
                (root/name).mkdir(parents=True)
            for name in ("GBA/Example.gba","MD/dummy.md","PS/Game.cue","PS/Game.bin","roms/FC/Test.zip","GBA/save.sav"):
                (root/name).touch()
            (root/"GBA/link.gba").symlink_to(root/"PS/Game.bin")
            self.assertEqual({g["path"] for g in scan(root)},{"GBA/Example.gba","PS/Game.cue","roms/FC/Test.zip"})

    def test_metadata(self):
        self.assertEqual(metadata("Game (USA)")["languages"],[])
        self.assertEqual(metadata("Game (Japan) (En,Ja)")["english_rank"],0)
        self.assertEqual(metadata("Game (USA) (Rev 1)")["display_title"],"Game (Rev 1)")
        self.assertEqual(metadata("Game (Zh)")["english_rank"],3)

    def test_hashes(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp)
            (root/"PCE").mkdir()
            (root/"PCE/A.pce").write_bytes(b"same")
            (root/"PCE/B.pce").write_bytes(b"same")
            games=scan(root,hashes=True)
            self.assertEqual(statistics(games)["identical_file_groups"],1)
            self.assertEqual(statistics(games)["total"],2)

    def test_hyphen_languages(self):
        self.assertEqual(metadata("Example (Europe) (En-Fr-De)")["english_rank"],0)
        self.assertEqual(metadata("Example (En-Fr-De)")["display_title"],"Example")
