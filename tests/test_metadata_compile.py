import contextlib
import ctypes
import hashlib
import io
import json
import os
from pathlib import Path
import shlex
import struct
import subprocess
import tempfile
import unittest
from unittest import mock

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
        def check(destination_args):
            status, result = self.compile(*destination_args)
            self.assertEqual(status, 2)
            self.assertEqual(result["errors"][0]["code"], code)
            return result["errors"][0]["message"]

        if code == "OUTPUT_INVALID":
            return check(args)
        output = Path(args[args.index("-o") + 1]) if "-o" in args else self.out
        if output.is_file():
            previous = output.read_bytes()
            check(args)
            self.assertEqual(output.read_bytes(), previous)
            output = self.root / "rejected.pfm"
            args = (*args, "-o", str(output))
        message = check(args)
        self.assertFalse(os.path.lexists(output), output)
        return message

    def compiled_rows(self):
        status, result = self.compile()
        self.assertEqual(status, 0, result)
        rows = struct.iter_unpack("<BB23sHH", self.out.read_bytes()[41:])
        return [(flags, regions, int.from_bytes(languages, "little"), parent, depth)
                for flags, regions, languages, parent, depth in rows]

    def assert_conflict(self, side, title, field, winner, loser, indices):
        # PFM1 carries the selected masks and parent. The sidecar carries provider indices.
        selected, kept, rejected = indices

        def claim(value, index):
            item = dict(value=value, confidence="declared", provenance={"provider_index": index})
            return [item] if field in ("languages", "regions") else item

        game = next(g for g in side["games"] if g["title"] == title)
        self.assertEqual(game["metadata"][field], claim(winner, selected))
        conflicts = [c for c in side["conflicts"] if c["field"] == field]
        expected = dict(game_id=game["game_id"], field=field,
                        kept=claim(winner, kept), rejected=claim(loser, rejected))
        self.assertEqual(conflicts, [expected])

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

    def test_sidecar_catalog_digest(self):
        side = json.loads(self.side.read_bytes())
        digest = hashlib.sha256(self.cat.read_bytes()).hexdigest()
        cases = [
            ("short", digest[:-1], "SIDECAR_INVALID"),
            ("long", digest + "0", "SIDECAR_INVALID"),
            ("uppercase", digest.upper(), "SIDECAR_INVALID"),
            ("non-hex", digest[:-1] + "g", "SIDECAR_INVALID"),
            ("non-string", None, "SIDECAR_INVALID"),
        ]
        for label, pos in (("first", 0), ("middle", 32), ("last", 63)):
            digit = "1" if digest[pos] == "0" else "0"
            cases.append((label, digest[:pos] + digit + digest[pos + 1:], "CATALOG_MISMATCH"))
        for label, stored, code in cases:
            with self.subTest(case=label):
                side["catalog_sha256"] = stored
                self.side.write_text(json.dumps(side))
                self.error(code)
                self.assertFalse(self.out.exists())

    def test_invalid_second_and_cycle(self):
        side = json.loads(self.side.read_bytes())
        field = side["games"][1]["metadata"]["languages"]
        invalid = dict(value="zzz", confidence="declared", provenance={"provider_index": 0})
        field.append(invalid)
        self.side.write_text(json.dumps(side))
        self.error("SIDECAR_INVALID")
        valid = dict(invalid, value="en")
        for items in ([invalid, valid], [valid, invalid]):
            field[:] = items
            self.side.write_text(json.dumps(side))
            self.assertEqual(self.error("SIDECAR_INVALID"), "invalid set value")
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

    def test_conflict_and_ambiguous_parent(self):
        self.games.append(dict(system="arcade", title="other base", path="sub/pxbase.zip"))
        self.games.append(dict(system="nes", title="pxbase", path="FC/pxbase.nes"))
        self.build()
        other = self.root / "other.json"
        self.spec["entries"][0]["regions"][0]["value"] = "Europe"
        other.write_text(json.dumps(self.spec))
        metadata.build_sidecar(self.cat, "main", [self.provider, other], str(self.side))
        side = json.loads(self.side.read_bytes())
        self.assert_conflict(side, "pxrun", "regions", "USA", "Europe", (0, 0, 0))
        self.assertEqual(self.compiled_rows(), [
            (7, 0, 0, 3, 1), (2, 8, 0, 65535, 0), (2, 8, 0, 65535, 0),
            (28, 16, 1 << 37, 65535, 0), (15, 0, 0, 65535, 0), (3, 0, 0, 65535, 0),
        ])

    def test_catalog_parent_without_provider_entry(self):
        self.spec["entries"].pop(1)
        self.build()
        self.assertEqual(self.compiled_rows()[2], (4, 16, 1 << 37, 1, 1))

    def test_compiled_parent_resolution(self):
        child = ("arcade", "child.zip")
        base = ("arcade", "dir/base.zip")
        nes = ("nes", "base.nes")
        root = (3, 0, 0, 65535, 0)
        dangling = (15, 0, 0, 65535, 0)
        resolved = (7, 0, 0, 1, 1)
        link = ("child", "base")
        # Games are in catalog order. Links are exact provider declarations.
        cases = (
            ("no parent declaration", [child], [], [root]),
            ("absent stem", [child], [link], [dangling]),
            ("only a non-arcade stem matches", [child, nes], [link], [dangling, root]),
            ("undeclared parent found by stem", [child, base], [link], [resolved, root]),
            ("exact extensionless name", [child, ("arcade", "base")], [link], [resolved, root]),
            ("declared parent found by stem", [child, base], [link, ("base", None)],
             [resolved, root]),
            ("basename with extension is not the stem", [child, base], [("child", "base.zip")],
             [dangling, root]),
            ("case mismatch", [child, base], [("child", "Base")], [dangling, root]),
            ("two arcade candidates", [child, base, ("arcade", "other/base.rom")], [link],
             [dangling, root, root]),
            ("non-arcade duplicate ignored", [child, base, nes], [link], [resolved, root, root]),
            ("self-parent", [child], [("child", "child")], "PARENT_CYCLE"),
            ("two-node cycle", [child, base], [link, ("base", "child")], "PARENT_CYCLE"),
            ("trail ends at dangling parent", [child, base], [link, ("base", "missing")],
             [resolved, dangling]),
            ("trail joins memoized depth", [base, child, ("arcade", "leaf.zip")],
             [link, ("leaf", "child")], [root, (7, 0, 0, 0, 1), (7, 0, 0, 1, 2)]),
        )
        for branch, games, links, expected in cases:
            with self.subTest(branch=branch):
                self.games = [dict(system=system, path=path, title=f"Game {i}")
                              for i, (system, path) in enumerate(games)]
                self.spec["entries"] = []
                for name, parent in links:
                    entry = dict(mame_short_name=name)
                    if parent is not None:
                        entry["parent_short_name"] = parent
                    self.spec["entries"].append(entry)
                self.build()
                if isinstance(expected, str):
                    self.error(expected)
                else:
                    self.assertEqual(self.compiled_rows(), expected)

    def test_builder_parent_cycles(self):
        # Titles put a first in PFC1 order, so its leading edges are traversed first.
        cases = (
            ("self-loop", {"a": "a"}),
            ("two-node cycle", {"a": "b", "b": "a"}),
            ("three-node cycle", {"a": "b", "b": "c", "c": "a"}),
            ("one leading edge", {"a": "b", "b": "c", "c": "b"}),
            ("two leading edges", {"a": "b", "b": "c", "c": "d", "d": "c"}),
            ("two trails join before cycle", {"a": "c", "b": "c", "c": "d", "d": "e", "e": "d"}),
        )
        for shape, parents in cases:
            with self.subTest(shape=shape):
                self.games = [dict(system="arcade", title=name, path=name + ".zip")
                              for name in parents]
                self.spec["entries"] = [dict(mame_short_name=name, parent_short_name=parent)
                                        for name, parent in parents.items()]
                self.build()
                output = self.root / (shape + ".pfm")
                self.error("PARENT_CYCLE", "-o", str(output))
                self.assertFalse(output.exists())

    def test_provider_and_catalog_cycles(self):
        a = dict(mame_short_name="a", parent_short_name="b")
        b = dict(mame_short_name="b", parent_short_name="a")
        self.games = [dict(system="arcade", title="A", path="a.zip")]
        self.spec["entries"] = [a, b]
        self.build()
        warnings = json.loads(self.side.read_bytes())["warnings"]
        self.assertCountEqual([(w["code"], w["mame_short_name"]) for w in warnings],
                              [("PARENT_CYCLE", "a"), ("PARENT_CYCLE", "b")])
        self.assertEqual(self.compiled_rows(), [(15, 0, 0, 65535, 0)])

        self.games.append(dict(system="arcade", title="B", path="b.zip"))
        self.cat.write_bytes(catalog.compile_catalog(self.games))
        providers = [self.write_provider("A", a), self.write_provider("B", b)]
        metadata.build_sidecar(self.cat, "main", providers, str(self.side))
        warnings = json.loads(self.side.read_bytes())["warnings"]
        self.assertCountEqual([(w["code"], w["mame_short_name"]) for w in warnings],
                              [("PARENT_DANGLING", "a"), ("PARENT_DANGLING", "b")])
        output = self.root / "split.pfm"
        self.error("PARENT_CYCLE", "-o", str(output))
        self.assertFalse(output.exists())

    def test_parent_candidates_by_child_multiplicity(self):
        for children in (1, 2):
            for candidates in (0, 1, 2, 3):
                with self.subTest(children=children, candidates=candidates):
                    paths = [f"child{i}/child.zip" for i in range(children)]
                    paths.extend(f"parent{i}/base.zip" for i in range(candidates))
                    self.games = [dict(system="arcade", title=f"Game {i}", path=path)
                                  for i, path in enumerate(paths)]
                    self.spec["entries"] = [dict(mame_short_name="child", parent_short_name="base")]
                    self.build()
                    # Children sort first, so the sole candidate has index 'children'.
                    child = (7, 0, 0, children, 1) if candidates == 1 else (15, 0, 0, 65535, 0)
                    root = (3, 0, 0, 65535, 0)
                    self.assertEqual(self.compiled_rows(), [child] * children + [root] * candidates)

    def test_invalid_parent_declarations(self):
        cases = (
            ("non-arcade child", "nes", "child"),
            ("declared name differs from stem", "arcade", "other"),
            ("parent without child name", "arcade", None),
        )
        for label, system, name in cases:
            with self.subTest(case=label):
                self.games = [dict(system=system, title="Child", path="child.zip")]
                self.spec["entries"] = []
                self.build()
                side = json.loads(self.side.read_bytes())
                fields = side["games"][0]["metadata"]
                claim = dict(value="base", confidence="declared", provenance={"provider_index": 0})
                fields["parent_short_name"] = claim
                if name is not None:
                    fields["mame_short_name"] = dict(claim, value=name)
                self.side.write_text(json.dumps(side))
                self.error("SIDECAR_INVALID")

    def test_output_path_traversal(self):
        nested = self.root / "deep" / "inside"
        nested.mkdir(parents=True)
        link = self.root / "link"
        link.symlink_to(nested)
        target = self.root / "deep" / "index"
        target.hardlink_to(self.cat)
        self.error("OUTPUT_INVALID", "-o", str(link / ".." / "index"))
        self.assertFalse(self.out.exists())

    def test_sidecar_structures(self):
        baseline = json.loads(self.side.read_bytes())
        edits = [
            (lambda s: s.update(format_version=True), "SIDECAR_INVALID"),
            (lambda s: s.update(format_version=2), "SIDECAR_VERSION"),
            (lambda s: s.update(extra=True), "SIDECAR_INVALID"),
            (lambda s: s.update(rom_root_id="Main"), "SIDECAR_INVALID"),
            (lambda s: s["games"].pop(), "CATALOG_MISMATCH"),
            (lambda s: s["games"].append(dict(s["games"][0], game_id="extra")), "CATALOG_MISMATCH"),
            (lambda s: s["games"][1].update(title="different"), "CATALOG_MISMATCH"),
            (lambda s: s["providers"][0].update(date="bad"), "SIDECAR_INVALID"),
            (lambda s: s.update(conflicts=[{}]), "SIDECAR_INVALID"),
            (lambda s: s.update(warnings=[dict(code="OTHER", mame_short_name="child",
                                              provider_index=0)]), "SIDECAR_INVALID"),
            (lambda s: s["warnings"][0].update(provider_index=False), "SIDECAR_INVALID"),
            (lambda s: s["warnings"][0].update(provider_index=True), "SIDECAR_INVALID"),
            (lambda s: s["games"][1]["metadata"].update(sha1=[]), "SIDECAR_INVALID"),
            (lambda s: s.update(catalog_sha256="\ud800"), "SIDECAR_INVALID"),
        ]
        for change, code in edits:
            side = json.loads(json.dumps(baseline))
            change(side)
            self.side.write_text(json.dumps(side))
            self.error(code)

    def test_json_envelope(self):
        baseline = self.side.read_text()
        # Insert a second member without allowing a Python dict to collapse the pair.
        duplicate = baseline.replace("{", '{"format_version":1,', 1)
        for label, raw, message in (
            ("duplicate member", duplicate, "duplicate key: format_version"),
            ("non-object envelope", "[]", "expected sidecar object"),
        ):
            with self.subTest(case=label):
                self.side.write_text(raw)
                self.assertEqual(self.error("SIDECAR_INVALID"), message)
                self.assertFalse(self.out.exists())

    def test_strict_sidecar_json(self):
        for raw in (b"[", b'{"a":"\xff"}', b'{"a":NaN}', br'{"a":"\ud800"}'):
            with self.subTest(raw=raw):
                self.side.write_bytes(raw)
                self.error("SIDECAR_INVALID")

    def test_record_fields(self):
        baseline = json.loads(self.side.read_bytes())
        claims = [dict(value=v, confidence="declared", provenance={"provider_index": 0})
                  for v in ("Asia", "USA")]
        baseline["games"][0]["metadata"]["regions"] = claims
        warning = baseline["warnings"][0]
        baseline["warnings"] = [dict(warning), dict(warning)]
        for position in (0, 1):
            paths = (
                ("game", ("games", position), "title"),
                ("declared provenance", ("games", 0, "metadata", "regions", position,
                                         "provenance"), "provider_index"),
                ("warning", ("warnings", position), "mame_short_name"),
            )
            for label, path, key in paths:
                for edit in ("missing", "extra", "non-object"):
                    with self.subTest(record=label, position=position, edit=edit):
                        side = json.loads(json.dumps(baseline))
                        parent = side
                        for step in path[:-1]:
                            parent = parent[step]
                        record = parent[path[-1]]
                        if edit == "missing":
                            del record[key]
                        elif edit == "extra":
                            record["extra"] = 1
                        else:
                            parent[path[-1]] = []
                        self.side.write_text(json.dumps(side))
                        message = "invalid sidecar object fields"
                        if label == "warning" and edit == "non-object":
                            message = "invalid warning"
                        self.assertEqual(self.error("SIDECAR_INVALID"), message)
                        self.assertFalse(self.out.exists())

    def test_foreign_conflict_id(self):
        side = json.loads(self.side.read_bytes())
        game = next(g for g in side["games"] if g["metadata"]["regions"][0]["value"] == "USA")
        kept = game["metadata"]["regions"]
        conflict = dict(game_id=game["game_id"], field="regions", kept=kept,
                        rejected=[dict(kept[0], value="Asia")])
        for pos in (0, 1):
            for foreign in ("game:v1:main:0:missing.zip", 42):
                with self.subTest(position=pos, foreign=foreign):
                    side["conflicts"] = [dict(conflict), dict(conflict)]
                    side["conflicts"][pos]["game_id"] = foreign
                    self.side.write_text(json.dumps(side))
                    self.assertEqual(self.error("SIDECAR_INVALID"), "unknown conflict game")
                    self.assertFalse(self.out.exists())

    def test_sidecar_array_types(self):
        self.cat.write_bytes(catalog.compile_catalog([]))
        metadata.build_sidecar(self.cat, "main", [], str(self.side))
        baseline = json.loads(self.side.read_bytes())
        for field in ("providers", "games", "conflicts", "warnings"):
            with self.subTest(field=field):
                self.side.write_text(json.dumps(dict(baseline, **{field: {}})))
                self.error("SIDECAR_INVALID")

    def test_compiler_inputs(self):
        original = self.cat.read_bytes()
        with mock.patch.object(catalog, "MAX_CATALOG_BYTES", len(original)):
            self.assertEqual(self.compile()[0], 0)
            self.cat.write_bytes(original + b"x")
            self.error("LIMIT_EXCEEDED")
        self.cat.write_bytes(b"bad magic")
        self.error("CATALOG_INVALID")

        self.cat.write_bytes(original)
        self.error("IO_ERROR", "--sidecar", str(self.root / "missing"))
        target = self.root / "missing" / "out"
        self.error("OUTPUT_INVALID", "-o", str(target))
        self.assertFalse(target.exists())

    def test_metadata_field_keys(self):
        baseline = self.side.read_bytes()
        for pos in (0, 1):
            for edit in ("missing", "extra", "type"):
                with self.subTest(position=pos, edit=edit):
                    side = json.loads(baseline)
                    game = side["games"][pos]
                    if edit == "missing":
                        del game["metadata"]["crc32"]
                    elif edit == "extra":
                        game["metadata"]["extra"] = game["metadata"]["crc32"]
                    else:
                        game["metadata"] = []
                    self.side.write_text(json.dumps(side))
                    self.assertEqual(self.error("SIDECAR_INVALID"), "invalid sidecar object fields")

    def test_evidence_member_types(self):
        baseline = self.side.read_bytes()
        for pos in (0, 1):
            for edit in ("missing", "extra", "type", "empty value", "non-string"):
                with self.subTest(position=pos, edit=edit):
                    side = json.loads(baseline)
                    claims = [dict(value=v, confidence="declared", provenance={"provider_index": 0})
                              for v in ("Asia", "USA")]
                    message = "invalid sidecar object fields"
                    if edit == "missing":
                        del claims[pos]["value"]
                    elif edit == "extra":
                        claims[pos]["extra"] = 1
                    elif edit == "type":
                        claims[pos] = []
                    else:
                        claims[pos]["value"] = "" if edit == "empty value" else 4
                        message = "regions must be a non-empty string"
                    side["games"][0]["metadata"]["regions"] = claims
                    self.side.write_text(json.dumps(side))
                    self.assertEqual(self.error("SIDECAR_INVALID"), message)

    def test_conflict_claims(self):
        baseline = json.loads(self.side.read_bytes())
        game = next(g for g in baseline["games"] if g["metadata"]["regions"][0]["value"] == "USA")
        kept = game["metadata"]["regions"]
        conflict = dict(game_id=game["game_id"], field="regions", kept=kept,
                        rejected=[dict(kept[0], value="Asia")])
        for pos in (0, 1):
            for key in ("kept", "rejected"):
                with self.subTest(position=pos, claim=key):
                    baseline["conflicts"] = [dict(conflict), dict(conflict)]
                    row = baseline["conflicts"][pos]
                    row[key] = [dict(row[key][0], confidence="filename",
                                     provenance={"source": "filename"})]
                    self.side.write_text(json.dumps(baseline))
                    self.assertEqual(self.error("SIDECAR_INVALID"), "invalid evidence")

    def test_warning_names(self):
        baseline = self.side.read_bytes()
        for pos in (0, 1):
            for code in ("PARENT_DANGLING", "PARENT_CYCLE"):
                keys = ["mame_short_name"]
                if code == "PARENT_DANGLING":
                    keys.append("parent_short_name")
                for key in keys:
                    with self.subTest(position=pos, code=code, key=key):
                        side = json.loads(baseline)
                        warning = dict(code=code, mame_short_name="child", provider_index=0)
                        if code == "PARENT_DANGLING":
                            warning["parent_short_name"] = "missing"
                        side["warnings"] = [dict(warning), dict(warning)]
                        side["warnings"][pos][key] = 4
                        self.side.write_text(json.dumps(side))
                        message = key + " must be a non-empty string"
                        self.assertEqual(self.error("SIDECAR_INVALID"), message)

    def test_sidecar_string_limits(self):
        from pocketforge import storage

        side = json.loads(self.side.read_bytes())
        limit = storage.MAX_RELATIVE_BYTES + 64
        for size, code in ((limit, "CATALOG_MISMATCH"), (limit + 1, "LIMIT_EXCEEDED")):
            with self.subTest(bytes=size):
                side["games"][0]["game_id"] = "x" * size
                self.side.write_text(json.dumps(side))
                self.error(code)

    def test_game_identity_fields(self):
        baseline = self.side.read_bytes()
        for pos in (0, 1):
            for field, value, code in (("game_id", 7, "SIDECAR_INVALID"),
                                       ("system", [], "CATALOG_MISMATCH"),
                                       ("title", {}, "CATALOG_MISMATCH")):
                with self.subTest(position=pos, field=field):
                    side = json.loads(baseline)
                    side["games"][pos][field] = value
                    self.side.write_text(json.dumps(side))
                    self.error(code)

    def test_conflict_record_fields(self):
        side = json.loads(self.side.read_bytes())
        game = next(g for g in side["games"] if g["metadata"]["regions"][0]["value"] == "USA")
        kept = game["metadata"]["regions"]
        valid = dict(game_id=game["game_id"], field="regions", kept=kept,
                     rejected=[dict(kept[0], value="Asia")])
        cases = (
            (dict(valid, extra=True), "invalid sidecar object fields"),
            ({k: v for k, v in valid.items() if k != "kept"}, "invalid sidecar object fields"),
            ([], "invalid sidecar object fields"),
            (dict(valid, game_id=[]), "unknown conflict game"),
            (dict(valid, field=[]), "invalid conflict field"),
            (dict(valid, field="other"), "invalid conflict field"),
        )
        for pos in (0, 1):
            for malformed, message in cases:
                with self.subTest(position=pos, record=malformed):
                    side["conflicts"] = [valid, valid]
                    side["conflicts"][pos] = malformed
                    self.side.write_text(json.dumps(side))
                    self.assertEqual(self.error("SIDECAR_INVALID"), message)

    def test_scalar_reference_bounds(self):
        baseline = self.side.read_bytes()
        for index in (-1, len(json.loads(baseline)["providers"])):
            with self.subTest(index=index):
                side = json.loads(baseline)
                side["games"][0]["metadata"]["crc32"] = dict(
                    confidence="declared", value="a" * 8, provenance={"provider_index": index})
                self.side.write_text(json.dumps(side))
                self.assertEqual(self.error("SIDECAR_INVALID"), "invalid provider reference")

    def test_unknown_confidence(self):
        baseline = self.side.read_bytes()
        for field in ("regions", "crc32"):
            with self.subTest(field=field):
                side = json.loads(baseline)
                claim = dict(value="unknown", confidence="guess", provenance={"source": "none"})
                side["games"][0]["metadata"][field] = [claim] if field == "regions" else claim
                self.side.write_text(json.dumps(side))
                self.assertEqual(self.error("SIDECAR_INVALID"), "invalid evidence")

    def test_sidecar_text_limits(self):
        baseline = self.side.read_bytes()
        for site in ("claim", "child", "parent", "registry"):
            for size in (metadata.MAX_STRING_BYTES, metadata.MAX_STRING_BYTES + 1):
                with self.subTest(site=site, size=size):
                    side = json.loads(baseline)
                    value = "x" * size
                    warning = dict(code="PARENT_DANGLING", provider_index=0,
                                   mame_short_name="child", parent_short_name="missing")
                    side["warnings"] = [warning]
                    if site == "claim":
                        fields = side["games"][0]["metadata"]
                        fields["parent_short_name"] = dict(confidence="declared", value=value,
                                                           provenance={"provider_index": 0})
                    elif site == "registry":
                        side["providers"][0]["provider_name"] = value
                    else:
                        key = "mame_short_name" if site == "child" else "parent_short_name"
                        warning[key] = value
                    self.side.write_text(json.dumps(side))
                    if size == metadata.MAX_STRING_BYTES:
                        self.assertEqual(self.compile()[0], 0)
                    else:
                        self.error("LIMIT_EXCEEDED")

    def test_metadata_root_limit(self):
        root = "r" * 32
        metadata.build_sidecar(self.cat, root, [self.provider], str(self.side))
        self.assertEqual(self.compile()[0], 0)
        side = json.loads(self.side.read_bytes())
        side["rom_root_id"] = root + "r"
        self.side.write_text(json.dumps(side))
        self.assertEqual(self.error("SIDECAR_INVALID"), "invalid root ID")

    def test_input_byte_limits(self):
        from pocketforge.metadata_index import MAX_SIDECAR_BYTES

        original = self.side.read_bytes()
        with self.side.open("ab") as stream:
            block = b" " * 65536
            remaining = MAX_SIDECAR_BYTES - len(original)
            for _ in range(remaining // len(block)):
                stream.write(block)
            stream.write(block[:remaining % len(block)])
        self.assertEqual(self.compile()[0], 0)
        # Fill the over-limit input through EOF with non-NUL bytes.
        with self.side.open("ab") as stream:
            stream.write(b"x")
        self.error("LIMIT_EXCEEDED")

    def test_all_vocabulary_bits(self):
        import string

        # ISO codes are a closed 184-bit table. Independent wire order is frozen below.
        codes = (
            "aa ab ae af ak am an ar as av ay az ba be bg bh bi bm bn bo br bs ca ce ch co cr cs "
            "cu cv cy da de dv dz ee el en eo es et eu fa ff fi fj fo fr fy ga gd gl gn gu gv ha "
            "he hi ho hr ht hu hy hz ia id ie ig ii ik io is it iu ja jv ka kg ki kj kk kl km kn "
            "ko kr ks ku kv kw ky la lb lg li ln lo lt lu lv mg mh mi mk ml mn mr ms mt my na nb "
            "nd ne ng nl nn no nr nv ny oc oj om or os pa pi pl ps pt qu rm rn ro ru rw sa sc sd "
            "se sg si sk sl sm sn so sq sr ss st su sv sw ta te tg th ti tk tl tn to tr ts tt tw "
            "ty ug uk ur uz ve vi vo wa wo xh yi yo za zh zu"
        ).split()
        regions = ["Asia", "China", "Europe", "Japan", "USA", "World"]
        self.spec["entries"] = []
        self.games = []
        for i, code in enumerate(codes):
            name = string.ascii_lowercase[i // 26] + string.ascii_lowercase[i % 26]
            self.games.append(dict(system="arcade", title=name, path=name + ".zip"))
            self.spec["entries"].append(dict(
                mame_short_name=name, languages=[dict(value=code, confidence="declared")],
                regions=[dict(value=regions[i % 6], confidence="declared")],
            ))
        self.build()
        self.assertEqual(self.compile()[0], 0)
        rows = struct.iter_unpack("<BB23sHH", self.out.read_bytes()[41:])
        for i, (flags, mask, langs, parent, depth) in enumerate(rows):
            self.assertEqual((flags, mask, parent, depth), (0, 1 << (i % 6), 65535, 0))
            self.assertEqual(int.from_bytes(langs, "little"), 1 << i)

    def test_compiled_region_masks(self):
        # Flags, region mask, language mask, parent index and depth in PFM1 order.
        cases = (
            ("no evidence", "game.zip", (), (3, 0, 0, 65535, 0)),
            ("Asia only", "game.zip", ("Asia",), (2, 1, 0, 65535, 0)),
            ("China only", "game.zip", ("China",), (2, 2, 0, 65535, 0)),
            ("Europe only", "game.zip", ("Europe",), (2, 4, 0, 65535, 0)),
            ("Japan only", "game.zip", ("Japan",), (2, 8, 0, 65535, 0)),
            ("USA only", "game.zip", ("USA",), (2, 16, 0, 65535, 0)),
            ("World only", "game.zip", ("World",), (2, 32, 0, 65535, 0)),
            ("Japan and USA", "game.zip", ("Japan", "USA"), (2, 24, 0, 65535, 0)),
            ("all regions", "game.zip", ("Asia", "China", "Europe", "Japan", "USA", "World"),
             (2, 63, 0, 65535, 0)),
            ("filename evidence", "game (Europe).zip", (), (2, 4, 0, 65535, 0)),
            ("declaration overrides filename", "game (Europe).zip", ("Asia",), (2, 1, 0, 65535, 0)),
        )
        for branch, path, regions, expected in cases:
            with self.subTest(branch=branch):
                self.games = [dict(system="arcade", title="Game", path=path)]
                self.spec["entries"] = [dict(system="arcade", rom_path=path, regions=[
                    dict(value=region, confidence="declared") for region in regions
                ])]
                self.build()
                self.assertEqual(self.compiled_rows(), [expected])

    def test_region_source_by_cardinality(self):
        # Count selected regions. A Prototype tag supplies no region. For both sources,
        # competing filename tags make the declaration observable even for all six bits.
        cases = (
            ((), ("Prototype",), (3, 0, 0, 65535, 0)),
            (("Asia",), ("Europe",), (2, 1, 0, 65535, 0)),
            (("Japan", "USA"), ("China", "World"), (2, 24, 0, 65535, 0)),
            (("Asia", "China", "Europe", "Japan", "USA", "World"), ("World",),
             (2, 63, 0, 65535, 0)),
        )
        for source in ("declared", "filename", "both"):
            for regions, competing, expected in cases:
                with self.subTest(source=source, count=len(regions)):
                    tags = (regions or ("Prototype",)) if source == "filename" else competing
                    path = "game.zip" if source == "declared" else f"game ({', '.join(tags)}).zip"
                    self.games = [dict(system="arcade", title="Game", path=path)]
                    self.spec["entries"] = []
                    if source != "filename":
                        claims = [dict(value=region, confidence="declared") for region in regions]
                        self.spec["entries"].append(dict(system="arcade", rom_path=path,
                                                         regions=claims))
                    self.build()
                    self.assertEqual(self.compiled_rows(), [expected])

    def test_bad_output_encoding(self):
        self.error("OUTPUT_INVALID", "-o", str(self.root / "\ud800"))

    def test_declared_set_rejections(self):
        side = json.loads(self.side.read_bytes())
        fields = side["games"][0]["metadata"]
        cases = (
            ("regions", "Asia", ("Atlantis", "US", "asia", "unknown")),
            ("languages", "en", ("zz", "eng", "EN", "unknown")),
        )
        for field, valid, invalid in cases:
            original = fields[field]
            rows = [("empty", []), ("duplicate", [valid, valid])]
            for value in invalid:
                rows.extend([(value, [value]), (value, [valid, value])])
            for label, values in rows:
                with self.subTest(field=field, case=label, values=values):
                    fields[field] = [dict(value=v, confidence="declared",
                                          provenance={"provider_index": 0}) for v in values]
                    self.side.write_text(json.dumps(side))
                    self.error("SIDECAR_INVALID")
            fields[field] = original

    def test_set_evidence_shapes(self):
        self.games = [dict(system="nes", title="Game", path="game.nes"),
                      dict(system="nes", title="Tagged", path="tagged (USA) (Ja).nes")]
        self.build()
        baseline = self.side.read_bytes()
        for field, first, second in (("regions", "Asia", "USA"), ("languages", "en", "ja")):
            declared = dict(value=first, confidence="declared", provenance={"provider_index": 0})
            filename = dict(value=second, confidence="filename", provenance={"source": "filename"})
            unknown = dict(value="unknown", confidence="unknown", provenance={"source": "none"})
            cases = (
                ("object instead of array", "Game", declared),
                ("mixed confidence", "Game", [declared, filename]),
                ("foreign filename source", "Tagged", [dict(filename, provenance={"source": "x"})]),
                ("unknown has a value", "Game", [dict(unknown, value=first)]),
                ("unknown has a source", "Game", [dict(unknown, provenance={"source": "x"})]),
                ("unknown alongside a declaration", "Game", [unknown, declared]),
            )
            for label, title, claims in cases:
                with self.subTest(field=field, case=label):
                    side = json.loads(baseline)
                    game = next(g for g in side["games"] if g["title"] == title)
                    game["metadata"][field] = claims
                    self.side.write_text(json.dumps(side))
                    message = self.error("SIDECAR_INVALID")
                    if label == "object instead of array":
                        self.assertEqual(message, "expected sidecar array")

    def test_maximum_declared_sets(self):
        self.games = [dict(system="arcade", title="Game", path="game.zip")]
        regions = ("Asia", "China", "Europe", "Japan", "USA", "World")
        languages = metadata.LANGUAGES[:32]
        self.spec["entries"] = [dict(
            mame_short_name="game",
            regions=[dict(value=v, confidence="declared") for v in regions],
            languages=[dict(value=v, confidence="declared") for v in languages],
        )]
        self.build()
        self.assertEqual(self.compiled_rows(), [(0, 63, (1 << 32) - 1, 65535, 0)])
        side = json.loads(self.side.read_bytes())
        claims = side["games"][0]["metadata"]["regions"]
        claims.append(claims[0])
        self.side.write_text(json.dumps(side))
        self.error("SIDECAR_INVALID")

    def test_evidence_count_limit(self):
        side = json.loads(self.side.read_bytes())
        values = [dict(value=code, confidence="declared", provenance={"provider_index": 0})
                  for code in metadata.LANGUAGES[:33]]
        field = side["games"][1]["metadata"]
        field["languages"] = values[:32]
        self.side.write_text(json.dumps(side))
        self.assertEqual(self.compile()[0], 0)
        field["languages"] = values
        self.side.write_text(json.dumps(side))
        self.error("SIDECAR_INVALID")

    def test_output_case_alias_and_missing_provenance(self):
        for path in (self.cat, self.side):
            alias = path.with_name(path.name.upper())
            if alias.exists() and alias.samefile(path):
                self.error("OUTPUT_INVALID", "-o", str(alias))
        side = json.loads(self.side.read_bytes())
        del side["providers"][0]["license"]
        self.side.write_text(json.dumps(side))
        self.error("SIDECAR_INVALID")

    def test_inconsistent_conflict(self):
        side = json.loads(self.side.read_bytes())
        game = next(g for g in side["games"] if g["metadata"]["regions"][0]["value"] == "USA")
        def claim(region):
            return [dict(value=region, confidence="declared", provenance={"provider_index": 0})]
        side["conflicts"].append(dict(game_id=game["game_id"], field="regions",
                                      kept=claim("Europe"), rejected=claim("Japan")))
        self.side.write_text(json.dumps(side))
        self.error("SIDECAR_INVALID")

    def test_existing_host_output_names(self):
        # Q08b accepts a host filename containing punctuation outside Q07 game-ID grammar.
        side = self.root / "host:metadata.json"
        metadata.build_sidecar(self.cat, "main", [self.provider], str(side))
        self.assertEqual(self.compile("--sidecar", str(side), "-o", str(self.root / "a:b"))[0], 0)

    def test_compiler_count_boundary(self):
        # Both catalogs pass strict PFC1 decoding. Only the first may proceed to the sidecar.
        self.side.unlink()
        for count, expected in ((65535, "IO_ERROR"), (65536, "LIMIT_EXCEEDED")):
            table = bytearray()
            pool = bytearray()
            for i in range(count):
                table.extend(struct.pack("<IIII", 0, 2, len(pool), len(pool) + 2))
                pool.extend(f"X\0{i:05}\0".encode())
            header = struct.pack("<4sIII", b"PFC1", count, 16 + len(table), len(pool))
            self.cat.write_bytes(header + table + pool)
            self.error(expected)

    def test_compiled_clone_depth_299(self):
        names = [f"p{i:03}" for i in range(300)]
        self.games = [dict(system="arcade", title=name, path=name + ".zip") for name in names]
        self.spec["entries"] = [dict(mame_short_name=child, parent_short_name=parent)
                                for child, parent in zip(names, names[1:])]
        self.build()
        self.assertEqual(self.compile()[0], 0)
        blob = self.out.read_bytes()
        pfc = self.cat.read_bytes()
        self.assertEqual(struct.unpack_from("<HH", blob, 41 + 25), (1, 299))

        class View(ctypes.Structure):
            _fields_ = [("data", ctypes.c_void_p), ("count", ctypes.c_uint32)]

        # Depth is a wire proof. The public C reader checks it on every edge during open.
        lib = self.root / "metadata.so"
        compiler = shlex.split(os.environ.get("HOST_CC") or os.environ.get("CC") or "cc")
        subprocess.run([*compiler, "-std=c11", "-Wall", "-Wextra", "-Werror", "-fPIC", "-shared",
                        "-Isdk/include", "sdk/src/metadata.c", "-o", str(lib)],
                       cwd=Path(__file__).resolve().parents[1], check=True)
        reader = ctypes.CDLL(str(lib)).pf_metadata_open
        reader.argtypes = [ctypes.POINTER(View), ctypes.c_void_p, ctypes.c_size_t,
                           ctypes.c_void_p, ctypes.c_size_t]
        reader.restype = ctypes.c_int
        view = View()
        self.assertEqual(reader(ctypes.byref(view), blob, len(blob), pfc, len(pfc)), 0)
        self.assertEqual(view.count, 300)
        shallow = bytearray(blob)
        struct.pack_into("<H", shallow, 41 + 27, 43)
        self.assertEqual(reader(ctypes.byref(view), bytes(shallow), len(blob), pfc, len(pfc)), 1)

    def test_compiled_parent_depth_limit(self):
        # Generate the boundary sidecar from two real builder rows. Matching a provider
        # against every node of the full chain in the builder would take quadratic time.
        self.games = [dict(system="arcade", title=name, path=name) for name in ("Child", "Parent")]
        self.spec["entries"] = [dict(mame_short_name="Child", parent_short_name="Parent"),
                                dict(mame_short_name="Parent")]
        self.build()
        side = json.loads(self.side.read_bytes())
        child, root = sorted(side.pop("games"), key=lambda row: row["title"])
        # These builder rows contain Child and Parent only in their synthetic names and IDs.
        child_row = json.dumps(child, separators=(",", ":"))
        root_row = json.dumps(root, separators=(",", ":"))

        def write_chain(depth):
            names = [f"n{i:05}" for i in range(depth + 1)]
            pfc = catalog.compile_catalog([
                dict(system="arcade", title=name, path=name) for name in names
            ])
            self.cat.write_bytes(pfc)
            side["catalog_sha256"] = hashlib.sha256(pfc).hexdigest()
            with self.side.open("w", encoding="utf-8") as stream:
                header = json.dumps(side, separators=(",", ":"))
                stream.write(header.removesuffix("}") + ',"games":[')
                for name, parent in zip(names, names[1:]):
                    stream.write(child_row.replace("Child", name).replace("Parent", parent))
                    stream.write(",")
                stream.write(root_row.replace("Parent", names[-1]) + "]}")

        cases = (
            ("maximum depth", 65534, (7, 0, 0, 1, 65534)),
            ("one edge over the game limit", 65535, "LIMIT_EXCEEDED"),
        )
        for branch, depth, expected in cases:
            with self.subTest(branch=branch):
                write_chain(depth)
                if isinstance(expected, str):
                    self.error(expected)
                else:
                    records = self.compiled_rows()
                    self.assertEqual(len(records), depth + 1)
                    self.assertEqual(records[0], expected)
                    for i in range(1, depth):
                        self.assertEqual(records[i], (7, 0, 0, i + 1, depth - i))
                    self.assertEqual(records[-1], (3, 0, 0, 65535, 0))

    def test_checksum_only_conflict_flag(self):
        self.games = [dict(system="arcade", title="A", path="a.zip")]
        for field, width in (("sha1", 40), ("crc32", 8)):
            with self.subTest(field=field):
                entry = dict(mame_short_name="a")
                self.spec["entries"] = [entry]
                providers = []
                for name in ("a", "b"):
                    self.spec["provenance"]["provider_name"] = name
                    entry[field] = name * width
                    path = self.root / name
                    path.write_text(json.dumps(self.spec))
                    providers.append(path)
                self.cat.write_bytes(catalog.compile_catalog(self.games))
                metadata.build_sidecar(self.cat, "main", providers, str(self.side))
                side = json.loads(self.side.read_bytes())
                self.assertEqual([c["field"] for c in side["conflicts"]], [field])
                self.assert_conflict(side, "A", field, "a" * width, "b" * width, (0, 0, 1))
                self.assertEqual(self.compiled_rows(), [(19, 0, 0, 65535, 0)])

    def write_provider(self, name, entry):
        provider = self.root / name
        provenance = dict(self.spec["provenance"], provider_name=name)
        provider.write_text(json.dumps(dict(self.spec, provenance=provenance, entries=[entry])))
        return provider

    def test_mame_provenance_tie_in_both_orders(self):
        entry = dict(mame_short_name="child")
        a = self.write_provider("A", entry)
        b = self.write_provider("B", entry)
        for providers in ((a, b), (b, a)):
            with self.subTest(first=providers[0].name):
                metadata.build_sidecar(self.cat, "main", providers, str(self.side))
                side = json.loads(self.side.read_bytes())
                game = next(g for g in side["games"] if g["title"] == "child")
                index = game["metadata"]["mame_short_name"]["provenance"]["provider_index"]
                self.assertEqual(index, 0)
                self.assertEqual(side["providers"][index]["provider_name"], "A")
                self.assertEqual(side["conflicts"], [])
                self.assertEqual(self.compiled_rows()[0], (3, 0, 0, 65535, 0))

    def test_parent_and_language_only_conflict_flags(self):
        # "child" is the first catalog row. Both proposed parents exist in the catalog.
        cases = (
            ("parent_short_name", "pxbase", "pxrun", (23, 0, 0, 1, 1)),
            ("languages", "en", "ja", (17, 0, 1 << 37, 65535, 0)),
        )
        for field, kept, rejected, expected in cases:
            with self.subTest(field=field):
                providers = []
                for name, value in (("A", kept), ("B", rejected)):
                    entry = {"mame_short_name": "child", field: value}
                    if field == "languages":
                        entry[field] = [dict(value=value, confidence="declared")]
                    providers.append(self.write_provider(name, entry))
                metadata.build_sidecar(self.cat, "main", providers, str(self.side))
                side = json.loads(self.side.read_bytes())
                self.assertEqual([c["field"] for c in side["conflicts"]], [field])
                self.assert_conflict(side, "child", field, kept, rejected, (0, 0, 1))
                self.assertEqual(self.compiled_rows()[0], expected)

    def test_sidecar_read_limit_before_json(self):
        data = self.side.read_bytes()
        with mock.patch("pocketforge.metadata_index.MAX_SIDECAR_BYTES", len(data)):
            self.assertEqual(self.compile()[0], 0)
            self.side.write_bytes(data + b" ")
            with mock.patch.object(metadata, "_read_json", wraps=metadata._read_json) as decoder:
                self.error("LIMIT_EXCEEDED")
                decoder.assert_not_called()

    def test_pfc_filename_stems(self):
        for filename, stem in (("parent.", "parent."), ("base.v2.ZIP", "base.v2"),
                               (".hidden", ".hidden"), (".hidden.zip", ".hidden"),
                               ("plain", "plain"), ("Base.zip", "Base")):
            with self.subTest(filename=filename):
                self.games = [dict(system="arcade", title="A", path="nested/" + filename),
                              dict(system="arcade", title="B", path="kid.zip")]
                self.spec["entries"] = [dict(mame_short_name=stem),
                                        dict(mame_short_name="kid", parent_short_name=stem)]
                self.build()
                games = json.loads(self.side.read_bytes())["games"]
                base = next(g for g in games if g["title"] == "A")
                self.assertEqual(base["metadata"]["mame_short_name"]["value"], stem)
                self.assertEqual(self.compile()[0], 0)
                rows = list(struct.iter_unpack("<BB23sHH", self.out.read_bytes()[41:]))
                self.assertEqual((rows[1][0], *rows[1][3:]), (7, 0, 1))

    def test_filename_evidence_matches_catalog(self):
        for path, field, values in (("no-tags.zip", "regions", ["Japan"]),
                                    ("Tags (En,Fr).zip", "languages", ["en"]),
                                    ("Tags (Japan).zip", "regions", ["unknown"])):
            with self.subTest(path=path):
                self.games = [dict(system="nes", path=path, title="Untagged display title")]
                self.build()
                self.assertEqual(self.compile()[0], 0)
                side = json.loads(self.side.read_bytes())
                kind = "unknown" if values == ["unknown"] else "filename"
                source = "none" if kind == "unknown" else "filename"
                side["games"][0]["metadata"][field] = [
                    dict(value=v, confidence=kind, provenance={"source": source}) for v in values
                ]
                self.side.write_text(json.dumps(side))
                self.error("SIDECAR_INVALID")

    def test_mame_short_name_cannot_conflict(self):
        self.games = [dict(system="arcade", title="A", path="a.zip")]
        self.spec["entries"] = [dict(mame_short_name="a")]
        providers = []
        for name in ("B", "A"):
            self.spec["provenance"]["provider_name"] = name
            provider = self.root / name
            provider.write_text(json.dumps(self.spec))
            providers.append(provider)
        self.cat.write_bytes(catalog.compile_catalog(self.games))
        metadata.build_sidecar(self.cat, "main", providers, str(self.side))
        side = json.loads(self.side.read_bytes())
        self.assertEqual(side["conflicts"], [])
        self.assertEqual(self.compiled_rows(), [(3, 0, 0, 65535, 0)])
        game = side["games"][0]
        kept = game["metadata"]["mame_short_name"]
        self.assertEqual(kept, dict(value="a", confidence="declared",
                                    provenance={"provider_index": 0}))
        rejected = dict(kept, value="b", provenance={"provider_index": 1})
        side["conflicts"].append(dict(game_id=game["game_id"], field="mame_short_name",
                                      kept=kept, rejected=rejected))
        self.side.write_text(json.dumps(side))
        status, result = self.compile()
        self.assertEqual(status, 2)
        self.assertEqual(result["errors"][0]["code"], "SIDECAR_INVALID")

        impossible = side["conflicts"].pop()
        checksum = dict(kept, value="a" * 8)
        game["metadata"]["crc32"] = checksum
        side["conflicts"].append(dict(game_id=game["game_id"], field="crc32", kept=checksum,
                                      rejected=dict(rejected, value="b" * 8)))
        self.side.write_text(json.dumps(side))
        self.assert_conflict(side, "A", "crc32", "a" * 8, "b" * 8, (0, 0, 1))
        self.assertEqual(self.compiled_rows(), [(19, 0, 0, 65535, 0)])
        side["conflicts"].append(impossible)
        self.side.write_text(json.dumps(side))
        self.error("SIDECAR_INVALID")

    def test_conflict_requires_selected_declaration(self):
        self.games = [dict(system="nes", path="Title (Japan).nes", title="Title")]
        self.build()
        side = json.loads(self.side.read_bytes())
        game = side["games"][0]
        def claim(value):
            return [dict(value=value, confidence="declared", provenance={"provider_index": 0})]
        side["conflicts"] = [dict(game_id=game["game_id"], field="regions",
                                  kept=claim("Japan"), rejected=claim("USA"))]
        self.side.write_text(json.dumps(side))
        self.error("SIDECAR_INVALID")

    def test_conflict_provenance_after_tie(self):
        providers = []
        for name, region, checksum in (("B", "USA", "a"), ("C", "Japan", "b"), ("A", "USA", "a")):
            self.spec["provenance"]["provider_name"] = name
            self.spec["entries"] = [dict(mame_short_name="pxrun", sha1=checksum * 40,
                                         regions=[dict(value=region, confidence="declared")])]
            path = self.root / name
            path.write_text(json.dumps(self.spec))
            providers.append(path)
        metadata.build_sidecar(self.cat, "main", providers, str(self.side))
        self.assertEqual(self.compiled_rows()[2], (18, 16, 0, 65535, 0))
        baseline = self.side.read_bytes()
        for field, winner, loser in (("sha1", "a" * 40, "b" * 40), ("regions", "USA", "Japan")):
            with self.subTest(field=field):
                side = json.loads(baseline)
                self.assert_conflict(side, "pxrun", field, winner, loser, (0, 1, 2))
                conflict = next(c for c in side["conflicts"] if c["field"] == field)
                game = next(g for g in side["games"] if g["game_id"] == conflict["game_id"])
                selected = game["metadata"][field]
                if field == "regions":
                    selected = selected[0]
                selected["provenance"]["provider_index"] = 2
                self.side.write_text(json.dumps(side))
                self.error("SIDECAR_INVALID")

    def test_build_reports_pinned_destination(self):
        inside = self.root / "destination" / "inside"
        inside.mkdir(parents=True)
        (self.root / "jump").symlink_to(inside)
        buf = io.StringIO()
        with contextlib.chdir(self.root), contextlib.redirect_stdout(buf):
            status = main(["metadata", "build", "--catalog", str(self.cat),
                           "--output", "jump/../report.json"])
            self.assertEqual(status, 0)
            target = inside.parent.resolve() / "report.json"
            self.assertTrue(target.is_file())
            self.assertFalse(Path("report.json").exists())
            self.assertEqual(json.loads(buf.getvalue())["output"], str(target))

    def test_build_can_exceed_compile_budget(self):
        title = "X" * 1023
        prefix = ("a" * 249 + "/") * 4 + "b" * 18
        games = [dict(system="arcade", title=title, path=prefix + f"{i:05}") for i in range(30000)]
        self.cat.write_bytes(catalog.compile_catalog(games))
        result = metadata.build_sidecar(self.cat, "main", [], str(self.side))
        self.assertEqual(result["games"], 30000)
        self.assertEqual(self.side.stat().st_size, 79_230_180)
        self.error("LIMIT_EXCEEDED")
        self.assertFalse(self.out.exists())

    def test_duplicate_game_id(self):
        side = json.loads(self.side.read_bytes())
        side["games"].append(side["games"][0])
        self.side.write_text(json.dumps(side))
        self.error("SIDECAR_INVALID")

    def test_checksum_hex_syntax(self):
        baseline = self.side.read_bytes()
        for field, width in (("sha1", 40), ("crc32", 8)):
            for position in (0, 1):
                with self.subTest(field=field, game=position):
                    side = json.loads(baseline)
                    side["games"][position]["metadata"][field] = dict(
                        value="a" * (width - 1) + "g", confidence="declared",
                        provenance={"provider_index": 0},
                    )
                    self.side.write_text(json.dumps(side))
                    self.error("SIDECAR_INVALID")

    def test_identical_conflict_values(self):
        side = json.loads(self.side.read_bytes())
        game = next(g for g in side["games"] if g["metadata"]["regions"][0]["value"] == "USA")
        selected = game["metadata"]["regions"]
        side["conflicts"] = [dict(game_id=game["game_id"], field="regions",
                                  kept=selected, rejected=selected)]
        self.side.write_text(json.dumps(side))
        self.error("SIDECAR_INVALID")

    def test_declared_set_has_one_provider(self):
        side = json.loads(self.side.read_bytes())
        side["providers"].append(dict(side["providers"][0], version="2"))
        field = side["games"][1]["metadata"]
        field["languages"] = [
            dict(confidence="declared", value=value, provenance={"provider_index": 0})
            for value in ("en", "ja")
        ]
        self.side.write_text(json.dumps(side))
        self.assertEqual(self.compiled_rows()[1], (0, 8, (1 << 37) | (1 << 74), 65535, 0))
        field["languages"][1]["provenance"]["provider_index"] = 1
        self.side.write_text(json.dumps(side))
        self.error("SIDECAR_INVALID")

    def test_region_set_has_one_provider(self):
        side = json.loads(self.side.read_bytes())
        side["providers"].append(dict(side["providers"][0], version="2"))
        regions = [dict(confidence="declared", value=value, provenance={"provider_index": 0})
                   for value in ("Asia", "USA")]
        side["games"][1]["metadata"]["regions"] = regions
        self.side.write_text(json.dumps(side))
        self.assertEqual(self.compiled_rows()[1], (2, 17, 0, 65535, 0))
        regions[1]["provenance"]["provider_index"] = 1
        self.side.write_text(json.dumps(side))
        output = self.root / "mixed.pfm"
        self.error("SIDECAR_INVALID", "-o", str(output))
        self.assertFalse(output.exists())

    def test_provider_reference_bounds(self):
        baseline = self.side.read_bytes()
        count = len(json.loads(baseline)["providers"])
        for site in ("warning", "declared"):
            for pos in (0, 1):
                for index in (-1, count, True, False, 0.0, "0"):
                    with self.subTest(site=site, position=pos, index=repr(index)):
                        side = json.loads(baseline)
                        if site == "warning":
                            warning = side["warnings"][0]
                            side["warnings"] = [dict(warning), dict(warning)]
                            side["warnings"][pos]["provider_index"] = index
                        else:
                            claims = [dict(value=v, confidence="declared",
                                           provenance={"provider_index": 0}) for v in ("en", "ja")]
                            claims[pos]["provenance"]["provider_index"] = index
                            side["games"][0]["metadata"]["languages"] = claims
                        self.side.write_text(json.dumps(side))
                        message = self.error("SIDECAR_INVALID")
                        self.assertEqual(message, "invalid provider reference")
                        self.assertFalse(self.out.exists())

    def test_empty_rejected_region_set(self):
        side = json.loads(self.side.read_bytes())
        game = next(g for g in side["games"] if g["title"] == "pxrun")
        kept = game["metadata"]["regions"]
        valid = dict(game_id=game["game_id"], field="regions", kept=kept,
                     rejected=[dict(kept[0], value="Asia")])
        side["conflicts"] = [valid, valid]
        self.side.write_text(json.dumps(side))
        self.assertEqual(self.compile()[0], 0)
        for pos in (0, 1):
            with self.subTest(position=pos):
                side["conflicts"] = [valid, valid]
                side["conflicts"][pos] = dict(valid, rejected=[])
                self.side.write_text(json.dumps(side))
                self.error("SIDECAR_INVALID", "-o", str(self.root / "invalid"))

    def test_extra_declared_scalar_provenance(self):
        side = json.loads(self.side.read_bytes())
        game = next(g for g in side["games"] if g["title"] == "pxrun")
        source = game["metadata"]["mame_short_name"]["provenance"]
        self.assertEqual(self.compile()[0], 0)
        source["extra"] = 1
        self.side.write_text(json.dumps(side))
        self.error("SIDECAR_INVALID", "-o", str(self.root / "invalid"))

    def test_filename_checksum_source(self):
        side = json.loads(self.side.read_bytes())
        game = side["games"][0]
        claim = dict(value="12345678", confidence="declared", provenance={"provider_index": 0})
        game["metadata"]["crc32"] = claim
        self.side.write_text(json.dumps(side))
        self.assertEqual(self.compile()[0], 0)
        claim.update(confidence="filename", provenance={"source": "filename"})
        self.side.write_text(json.dumps(side))
        self.error("SIDECAR_INVALID", "-o", str(self.root / "invalid"))

    def test_empty_catalog_root_grammar(self):
        self.games.clear()
        self.build()
        side = json.loads(self.side.read_bytes())
        self.assertEqual(self.compile()[0], 0)
        side["rom_root_id"] = "Main"
        self.side.write_text(json.dumps(side))
        self.error("SIDECAR_INVALID", "-o", str(self.root / "invalid"))

    def test_conflict_evidence_conditions(self):
        # A rejected alternative reaches the same evidence validator but is never packed into PFM1.
        # This isolates a relaxed validator from subsequent mask and parent lookups.
        baseline = self.side.read_bytes()
        for field, kept, rejected in (("regions", "USA", "Asia"), ("languages", "en", "ja"),
                                      ("crc32", "1" * 8, "2" * 8), ("sha1", "1" * 40, "2" * 40),
                                      ("parent_short_name", "pxbase", "stray")):
            is_set = field in ("regions", "languages")

            def claim(value):
                return dict(value=value, confidence="declared", provenance={"provider_index": 0})

            winner = claim(kept)
            loser = claim(rejected)
            unknown = dict(value="unknown", confidence="unknown", provenance={"source": "none"})
            cases = [
                ("non-object claim", 4),
                ("extra claim key", dict(loser, extra=1)),
                ("non-object provenance", dict(loser, provenance=[])),
                ("extra provenance key", dict(loser, provenance={"provider_index": 0, "x": 1})),
                ("boolean index", dict(loser, provenance={"provider_index": False})),
                ("negative index", dict(loser, provenance={"provider_index": -1})),
                ("index at registry length", dict(loser, provenance={"provider_index": 1})),
                ("unknown alternative", unknown),
                ("filename alternative", dict(loser, confidence="filename",
                                              provenance={"source": "filename"})),
            ]
            if is_set:
                cases.append(("out of vocabulary", dict(loser, value="bogus")))
            if field in ("sha1", "crc32"):
                cases.append(("nonhex", dict(loser, value="g" + rejected[1:])))
            for slot in ("kept", "rejected"):
                side = json.loads(baseline)
                game = next(g for g in side["games"] if g["title"] == "pxrun")
                game["metadata"][field] = [winner] if is_set else winner
                conflict = dict(game_id=game["game_id"], field=field,
                                kept=[winner] if is_set else winner,
                                rejected=[loser] if is_set else loser)
                side["conflicts"] = [dict(conflict)]
                self.side.write_text(json.dumps(side))
                with self.subTest(field=field, slot=slot, case="valid"):
                    self.assertEqual(self.compile()[0], 0)
                for label, malformed in cases:
                    with self.subTest(field=field, slot=slot, case=label):
                        side["conflicts"][0][slot] = [malformed] if is_set else malformed
                        self.side.write_text(json.dumps(side))
                        self.error("SIDECAR_INVALID", "-o", str(self.root / "invalid"))

    def test_filename_confidence_conditions(self):
        self.games = [dict(system="nes", title="Tagged", path="tag (USA) (En).nes")]
        self.build()
        baseline = self.side.read_bytes()
        self.assertEqual(self.compile()[0], 0)
        for field in ("languages", "regions"):
            with self.subTest(field=field):
                side = json.loads(baseline)
                claim = side["games"][0]["metadata"][field][0]
                self.assertEqual(claim["confidence"], "filename")
                claim["confidence"] = "guess"
                self.side.write_text(json.dumps(side))
                self.error("SIDECAR_INVALID", "-o", str(self.root / "invalid"))

    def test_text_guard_conditions(self):
        baseline = self.side.read_bytes()
        self.assertEqual(self.compile()[0], 0)
        for site in ("scalar", "set", "warning parent", "warning child", "provider"):
            for value in (7, ["text"], "", "a\0b"):
                with self.subTest(site=site, value=value):
                    side = json.loads(baseline)
                    game = next(g for g in side["games"] if g["title"] == "pxrun")
                    warning = dict(code="PARENT_DANGLING", provider_index=0,
                                   mame_short_name="child", parent_short_name="absent")
                    side["warnings"] = [warning]
                    if site == "provider":
                        side["providers"][0]["provider_name"] = value
                    elif site == "warning parent":
                        warning["parent_short_name"] = value
                    elif site == "warning child":
                        warning["mame_short_name"] = value
                    elif site == "set":
                        game["metadata"]["regions"][0]["value"] = value
                    else:
                        game["metadata"]["parent_short_name"]["value"] = value
                    self.side.write_text(json.dumps(side))
                    self.error("SIDECAR_INVALID")

    def test_bound_envelope_types(self):
        self.games.clear()
        self.build()
        baseline = self.side.read_bytes()
        self.assertEqual(self.compile()[0], 0)
        for key in ("catalog_sha256", "rom_root_id"):
            for value in (False, [], 4):
                with self.subTest(key=key, value=value):
                    side = json.loads(baseline)
                    side[key] = value
                    self.side.write_text(json.dumps(side))
                    self.error("SIDECAR_INVALID", "-o", str(self.root / "invalid"))

    def test_conflict_reference_conditions(self):
        side = json.loads(self.side.read_bytes())
        game = next(g for g in side["games"] if g["title"] == "pxrun")
        kept = game["metadata"]["regions"]
        valid = dict(game_id=game["game_id"], field="regions", kept=kept,
                     rejected=[dict(kept[0], value="Asia")])
        side["conflicts"] = [valid]
        self.side.write_text(json.dumps(side))
        self.assertEqual(self.compile()[0], 0)
        for key in ("field", "game_id"):
            for value in (4, [], "foreign"):
                with self.subTest(key=key, value=value):
                    side["conflicts"] = [dict(valid, **{key: value})]
                    self.side.write_text(json.dumps(side))
                    self.error("SIDECAR_INVALID", "-o", str(self.root / "invalid"))

    def test_unknown_evidence_conditions(self):
        self.games = [dict(system="nes", title="Plain", path="plain.nes")]
        self.build()
        baseline = self.side.read_bytes()
        self.assertEqual(self.compile()[0], 0)
        for field in ("regions", "languages", "crc32", "sha1",
                      "mame_short_name", "parent_short_name"):
            is_set = field in ("regions", "languages")
            unknown = dict(value="unknown", confidence="unknown", provenance={"source": "none"})
            cases = [
                ("kind", dict(unknown, confidence="guess")),
                ("value", dict(unknown, value="other")),
                ("source", dict(unknown, provenance={"source": "other"})),
            ]
            for name, claim in cases:
                with self.subTest(field=field, condition=name):
                    side = json.loads(baseline)
                    side["games"][0]["metadata"][field] = [claim] if is_set else claim
                    self.side.write_text(json.dumps(side))
                    self.error("SIDECAR_INVALID", "-o", str(self.root / "invalid"))
            if is_set:
                with self.subTest(field=field, condition="count"):
                    side = json.loads(baseline)
                    side["games"][0]["metadata"][field] = [unknown, unknown]
                    self.side.write_text(json.dumps(side))
                    self.error("SIDECAR_INVALID", "-o", str(self.root / "invalid"))

    def test_catalog_row_conditions(self):
        baseline = self.side.read_bytes()
        self.assertEqual(self.compile()[0], 0)
        for key in ("game_id", "title", "system"):
            with self.subTest(key=key):
                side = json.loads(baseline)
                side["games"][0][key] = "foreign"
                self.side.write_text(json.dumps(side))
                self.error("CATALOG_MISMATCH", "-o", str(self.root / "invalid"))

    def test_confidence_agreement_conditions(self):
        side = json.loads(self.side.read_bytes())
        claims = [dict(value=v, confidence="declared", provenance={"provider_index": 0})
                  for v in ("Asia", "USA")]
        field = side["games"][0]["metadata"]
        for length in (1, 2):
            with self.subTest(length=length):
                field["regions"] = claims[:length]
                self.side.write_text(json.dumps(side))
                self.assertEqual(self.compile()[0], 0)
        field["regions"][1] = dict(claims[1], confidence="filename",
                                   provenance={"source": "filename"})
        self.side.write_text(json.dumps(side))
        self.error("SIDECAR_INVALID", "-o", str(self.root / "invalid"))

    def test_selected_conflict_kind(self):
        # The game claim passes ordinary evidence validation, then fails the declaration rule
        # when this game is named as the winner of a conflict.
        self.games = [dict(system="arcade", title="Game", path="game (USA) (En).zip")]
        self.build()
        baseline = self.side.read_bytes()
        for field, kept, rejected in (("regions", "USA", "Asia"), ("languages", "en", "ja"),
                                      ("sha1", "1" * 40, "2" * 40), ("crc32", "1" * 8, "2" * 8),
                                      ("parent_short_name", "parent", "other")):
            with self.subTest(field=field):
                side = json.loads(baseline)
                game = side["games"][0]
                self.side.write_text(json.dumps(side))
                self.assertEqual(self.compile()[0], 0)
                winner = dict(value=kept, confidence="declared", provenance={"provider_index": 0})
                loser = dict(winner, value=rejected)
                is_set = field in ("regions", "languages")
                side["conflicts"] = [dict(game_id=game["game_id"], field=field,
                                          kept=[winner] if is_set else winner,
                                          rejected=[loser] if is_set else loser)]
                self.side.write_text(json.dumps(side))
                self.error("SIDECAR_INVALID", "-o", str(self.root / "invalid"))

    def test_parent_name_conditions(self):
        game = dict(system="arcade", title="Child", path="child.zip")
        self.games = [game]
        self.spec["entries"] = []
        claim = dict(value="child", confidence="declared", provenance={"provider_index": 0})
        for system, name, parent, valid in (
            ("arcade", "child", "base", True),
            ("nes", "child", "base", False),
            ("arcade", "other", "base", False),
            ("arcade", None, "base", False),
            ("arcade", None, None, True),
        ):
            with self.subTest(system=system, name=name, parent=parent):
                game["system"] = system
                self.build()
                side = json.loads(self.side.read_bytes())
                fields = side["games"][0]["metadata"]
                if name is not None:
                    fields["mame_short_name"] = dict(claim, value=name)
                if parent is not None:
                    fields["parent_short_name"] = dict(claim, value=parent)
                self.side.write_text(json.dumps(side))
                if valid:
                    self.assertEqual(self.compile()[0], 0)
                else:
                    self.error("SIDECAR_INVALID", "-o", str(self.root / "invalid"))

    def test_schema_object_conditions(self):
        side = json.loads(self.side.read_bytes())
        game = next(g for g in side["games"] if g["title"] == "pxrun")
        kept = game["metadata"]["regions"]
        side["conflicts"] = [dict(game_id=game["game_id"], field="regions", kept=kept,
                                  rejected=[dict(kept[0], value="Asia")])]
        baseline = json.dumps(side)
        self.side.write_text(baseline)
        self.assertEqual(self.compile()[0], 0)
        index = side["games"].index(game)
        paths = ((), ("games", index), ("games", index, "metadata"),
                 ("games", index, "metadata", "mame_short_name"),
                 ("games", index, "metadata", "mame_short_name", "provenance"),
                 ("games", index, "metadata", "regions", 0),
                 ("games", index, "metadata", "regions", 0, "provenance"),
                 ("conflicts", 0), ("warnings", 0))
        for path in paths:
            for edit in ("type", "extra"):
                with self.subTest(path=path, edit=edit):
                    side = json.loads(baseline)
                    obj = side
                    for part in path:
                        parent = obj
                        obj = obj[part]
                    if edit == "extra":
                        obj["extra"] = dict(value="unknown", confidence="unknown",
                                            provenance={"source": "none"})
                    elif path:
                        parent[path[-1]] = []
                    else:
                        side = []
                    self.side.write_text(json.dumps(side))
                    self.error("SIDECAR_INVALID", "-o", str(self.root / "invalid"))

    def test_set_conflict_collections(self):
        baseline = self.side.read_bytes()
        for field, names in (("regions", ("Asia", "USA", "Europe", "Japan")),
                             ("languages", ("de", "en", "ja", "zh"))):
            side = json.loads(baseline)
            game = next(g for g in side["games"] if g["title"] == "pxrun")
            claims = [dict(value=v, confidence="declared", provenance={"provider_index": 0})
                      for v in names]
            game["metadata"][field] = claims[:2]
            valid = dict(game_id=game["game_id"], field=field,
                         kept=claims[:2], rejected=claims[2:])
            for slot in ("kept", "rejected"):
                side["conflicts"] = [dict(valid)]
                self.side.write_text(json.dumps(side))
                self.assertEqual(self.compile()[0], 0)
                changes = [("empty", []), ("non-list", {}), ("duplicate", [valid[slot][0]] * 2)]
                for pos in (0, 1):
                    for key, value in (("value", "bogus"), ("confidence", "guess"),
                                       ("provenance", {"provider_index": -1})):
                        items = list(valid[slot])
                        items[pos] = dict(items[pos], **{key: value})
                        changes.append(((pos, key), items))
                for label, malformed in changes:
                    with self.subTest(field=field, slot=slot, case=label):
                        side["conflicts"] = [dict(valid, **{slot: malformed})]
                        self.side.write_text(json.dumps(side))
                        self.error("SIDECAR_INVALID", "-o", str(self.root / "invalid"))

    def test_conflict_validation_order(self):
        side = json.loads(self.side.read_bytes())
        game = next(g for g in side["games"] if g["title"] == "pxrun")
        kept = game["metadata"]["regions"]
        oversized = dict(kept[0], value="x" * (metadata.MAX_STRING_BYTES + 1))
        conflict = dict(game_id=game["game_id"], field="regions", kept=kept, rejected=[oversized])
        side["conflicts"] = [conflict]
        self.side.write_text(json.dumps(side))
        self.error("LIMIT_EXCEEDED")
        conflict["kept"] = [dict(kept[0], confidence="filename", provenance={"source": "filename"})]
        self.side.write_text(json.dumps(side))
        self.error("SIDECAR_INVALID")
