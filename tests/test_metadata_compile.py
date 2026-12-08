import contextlib
import hashlib
import io
import json
import os
from pathlib import Path
import struct
import tempfile
import unittest

from pocketforge import catalog, metadata
from pocketforge.cli import main


class CompileTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.cat = self.root / "games"
        self.side = self.root / "side"
        self.out = self.root / "index"
        self.provider = self.root / "provider"
        self.spec = json.loads(
            (Path(__file__).parent / "fixtures/metadata/valid_full.json").read_bytes()
        )
        self.games = [
            dict(system="arcade", title=name, path=name + ".zip")
            for name in ("pxrun", "pxbase", "stray", "child")
        ]
        self.spec["entries"].extend([
            dict(mame_short_name="child", parent_short_name="pxrun"),
            dict(mame_short_name="stray", parent_short_name="absent"),
        ])
        self.build()

    def build(self):
        self.cat.write_bytes(catalog.compile_catalog(self.games))
        self.provider.write_text(json.dumps(self.spec))
        metadata.build_sidecar(self.cat, "main", [self.provider], str(self.side))

    def compile(self, *args):
        buf = io.StringIO()
        with contextlib.redirect_stdout(buf):
            status = main(["metadata", "compile", "--catalog", str(self.cat),
                           "--sidecar", str(self.side), "-o", str(self.out), *args])
        return status, json.loads(buf.getvalue())

    def error(self, code, *args):
        status, result = self.compile(*args)
        self.assertEqual(status, 2)
        self.assertEqual(result["errors"][0]["code"], code)

    def test_exact_bytes(self):
        digest = hashlib.sha256(self.cat.read_bytes()).digest()
        self.assertEqual(json.loads(self.side.read_bytes())["catalog_sha256"], digest.hex())
        self.assertEqual(self.compile()[0], 0)
        header = b"PFM1\n" + struct.pack("<I", 4) + digest
        def row(flags, regions, languages, parent, depth):
            return struct.pack("<BB23sHH", flags, regions, languages.to_bytes(23, "little"),
                               parent, depth)
        expected = header + b"".join([
            row(7, 0, 0, 2, 2), row(2, 8, 0, 65535, 0),
            row(4, 16, 1 << 37, 1, 1), row(15, 0, 0, 65535, 0),
        ])
        self.assertEqual(self.out.read_bytes(), expected)
        self.assertEqual(self.compile()[0], 0)
        self.assertEqual(self.out.read_bytes(), expected)

    def test_binding_and_legacy(self):
        original = self.cat.read_bytes()
        # A rank edit preserves all Q07 IDs, titles and ordering (last group only).
        changed = bytearray(original)
        struct.pack_into("<I", changed, 16 + 3 * 16 + 4, 3)
        catalog.read_catalog(changed)
        self.cat.write_bytes(changed)
        self.error("CATALOG_MISMATCH")
        self.cat.write_bytes(original)
        side = json.loads(self.side.read_bytes())
        del side["catalog_sha256"]
        self.side.write_text(json.dumps(side))
        self.error("SIDECAR_UNBOUND")

    def test_invalid_second_and_cycle(self):
        side = json.loads(self.side.read_bytes())
        field = side["games"][1]["metadata"]["languages"]
        field.append(dict(value="zzz", confidence="declared", provenance={"provider_index": 0}))
        self.side.write_text(json.dumps(side))
        self.error("SIDECAR_INVALID")
        self.spec["entries"][1]["parent_short_name"] = "child"
        self.build()
        self.error("PARENT_CYCLE")

    def test_output_safety(self):
        self.out.write_bytes(b"old")
        for path in (self.cat, self.side):
            alias = self.root / "alias"
            os.link(path, alias)
            self.error("OUTPUT_INVALID", "-o", str(alias))
            alias.unlink()
            self.error("OUTPUT_INVALID", "-o", str(path))
        self.error("OUTPUT_INVALID", "-o", str(self.root / "absent/index"))
        self.error("OUTPUT_INVALID", "-o", "")
        self.out.unlink()
        self.out.symlink_to(self.root / "missing")
        self.error("OUTPUT_INVALID")

    def test_regular_inputs(self):
        fifo = self.root / "pipe"
        os.mkfifo(fifo)
        for option in ("--sidecar", "--catalog"):
            for path in (self.root, fifo):
                self.error("IO_ERROR", option, str(path))

    def test_empty(self):
        self.games.clear()
        self.build()
        self.assertEqual(self.compile()[0], 0)
        self.assertEqual(len(self.out.read_bytes()), 41)
