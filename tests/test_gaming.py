import tempfile
import unittest
from pathlib import Path
from pocketforge.gaming import scan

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
