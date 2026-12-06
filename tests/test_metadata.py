import json
import os
import stat
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from pocketforge import catalog, metadata
from pocketforge.cli import main

FIX = Path(__file__).resolve().parent / "fixtures" / "metadata"
CAT = Path(__file__).resolve().parent / "fixtures" / "catalog" / "golden.pfc"


class MetadataProviderTests(unittest.TestCase):
    def test_valid_and_fresh(self):
        for n in ("valid_minimal.json", "valid_full.json"):
            self.assertTrue(metadata.validate_provider_bytes((FIX / n).read_bytes())["valid"])
        self.assertEqual(
            subprocess.run([sys.executable, str(FIX / "generate.py"), "--check"]).returncode, 0
        )

    def test_strict_json(self):
        for data, code in [
            (b'{"format_version":1,"format_version":1}', "KEY_DUPLICATE"),
            (b'{"x":NaN}', "PROVIDER_JSON_INVALID"),
            (b'{"x":Infinity}', "PROVIDER_JSON_INVALID"),
            (b'{"x":"\\ud800"}', "PROVIDER_JSON_INVALID"),
            (b"\xff", "PROVIDER_JSON_INVALID"),
            (b"{", "PROVIDER_JSON_INVALID"),
            (b"{}", "PROVIDER_SCHEMA_INVALID"),
        ]:
            self.assertEqual(metadata.validate_provider_bytes(data)["errors"][0]["code"], code)

    def test_required_provenance_vocabulary_schema_and_limits(self):
        base = json.loads((FIX / "valid_minimal.json").read_text())
        cases = [
            (lambda x: x.pop("provenance"), "PROVENANCE_MISSING"),
            (lambda x: x.update(extra=1), "PROVIDER_SCHEMA_INVALID"),
            (lambda x: x["provenance"].pop("license"), "PROVENANCE_MISSING"),
            (lambda x: x["provenance"].update(date="2026-02-31"), "PROVIDER_SCHEMA_INVALID"),
            (
                lambda x: x.update(
                    entries=[
                        {
                            "system": "nes",
                            "rom_name": "x",
                            "languages": [{"value": "xx", "confidence": "declared"}],
                        }
                    ]
                ),
                "VOCABULARY_UNKNOWN",
            ),
            (
                lambda x: x.update(
                    entries=[
                        {
                            "mame_short_name": "x",
                            "regions": [{"value": "USA", "confidence": "guess"}],
                        }
                    ]
                ),
                "VOCABULARY_UNKNOWN",
            ),
            (
                lambda x: x.update(entries=[{"system": "nes", "rom_name": "x", "bad": 1}]),
                "PROVIDER_SCHEMA_INVALID",
            ),
            (lambda x: x.update(entries=[{"system": "nes", "rom_name": "x"}] * 2), "KEY_DUPLICATE"),
            (
                lambda x: x.update(
                    entries=[
                        {
                            "system": "nes",
                            "rom_name": "x",
                            "regions": [
                                {"value": "USA", "confidence": "declared"},
                                {"value": "USA", "confidence": "declared"},
                            ],
                        }
                    ]
                ),
                "KEY_DUPLICATE",
            ),
        ]
        for mutate, code in cases:
            v = json.loads(json.dumps(base))
            mutate(v)
            self.assertEqual(
                metadata.validate_provider_bytes(json.dumps(v).encode())["errors"][0]["code"], code
            )
        self.assertEqual(
            metadata.validate_provider_bytes(b" " * (metadata.MAX_PROVIDER_BYTES + 1))["errors"][0][
                "code"
            ],
            "LIMIT_EXCEEDED",
        )
        exact = json.loads(json.dumps(base))
        exact["provenance"]["provider_name"] = "x" * metadata.MAX_STRING_BYTES
        raw = json.dumps(exact).encode()
        self.assertTrue(metadata.validate_provider_bytes(raw)["valid"])
        self.assertEqual(
            metadata.validate_provider_bytes(
                json.dumps(
                    {
                        **exact,
                        "provenance": {
                            **exact["provenance"],
                            "provider_name": "x" * (metadata.MAX_STRING_BYTES + 1),
                        },
                    }
                ).encode()
            )["errors"][0]["code"],
            "LIMIT_EXCEEDED",
        )
        listing = json.loads(json.dumps(base))
        codes = sorted(metadata.LANGUAGES)
        listing["entries"] = [
            {
                "system": "nes",
                "rom_name": "list.nes",
                "languages": [
                    {"value": code, "confidence": "declared"}
                    for code in codes[: metadata.MAX_LIST_ITEMS]
                ],
            }
        ]
        self.assertTrue(metadata.validate_provider_bytes(json.dumps(listing).encode())["valid"])
        listing["entries"][0]["languages"].append(
            {"value": codes[metadata.MAX_LIST_ITEMS], "confidence": "declared"}
        )
        self.assertEqual(
            metadata.validate_provider_bytes(json.dumps(listing).encode())["errors"][0]["code"],
            "LIMIT_EXCEEDED",
        )
        self.assertTrue(
            metadata.validate_provider_bytes(
                b" "
                * (metadata.MAX_PROVIDER_BYTES - len((FIX / "valid_minimal.json").read_bytes()))
                + (FIX / "valid_minimal.json").read_bytes()
            )["valid"]
        )
        v = json.loads(json.dumps(base))
        v["entries"] = [{"system": "nes", "rom_name": str(i)} for i in range(metadata.MAX_ENTRIES)]
        self.assertTrue(metadata.validate_provider_bytes(json.dumps(v).encode())["valid"])
        v["entries"].append({"system": "nes", "rom_name": "overflow"})
        self.assertEqual(
            metadata.validate_provider_bytes(json.dumps(v).encode())["errors"][0]["code"],
            "LIMIT_EXCEEDED",
        )
        v = json.loads(json.dumps(base))
        v["provenance"]["provider_name"] = "é" * (metadata.MAX_STRING_BYTES // 2 + 1)
        self.assertEqual(
            metadata.validate_provider_bytes(json.dumps(v, ensure_ascii=False).encode())["errors"][
                0
            ]["code"],
            "LIMIT_EXCEEDED",
        )

    def test_parent_warnings(self):
        v = json.loads((FIX / "valid_full.json").read_text())
        v["entries"][0]["parent_short_name"] = "missing"
        v["entries"][1]["parent_short_name"] = "pxrun"
        r = metadata.validate_provider_bytes(json.dumps(v).encode())
        self.assertIn("PARENT_DANGLING", [x["code"] for x in r["warnings"]])
        v["entries"][0]["parent_short_name"] = "pxbase"
        self.assertIn(
            "PARENT_CYCLE",
            [
                x["code"]
                for x in metadata.validate_provider_bytes(json.dumps(v).encode())["warnings"]
            ],
        )

    def test_build_keeps_all_and_rank_two_unknown(self):
        with tempfile.TemporaryDirectory() as td:
            out = str(Path(td) / "out.json")
            r = metadata.build_sidecar(str(CAT), "main", [], out)
            g = catalog.read_catalog(CAT.read_bytes())
            s = json.loads(Path(out).read_text())
            self.assertEqual(r["games"], len(g))
            self.assertEqual(len(s["games"]), len(g))
            self.assertEqual(len({x["game_id"] for x in s["games"]}), len(g))
            self.assertEqual(
                [x["game_id"] for x in s["games"]], sorted(x["game_id"] for x in s["games"])
            )
            byid = {x["game_id"]: x for x in s["games"]}
            for game in g:
                if game["english_rank"] == 2:
                    self.assertEqual(
                        byid[
                            metadata.storage.game_id(
                                "main", catalog.SYSTEM_IDS.index(game["system"]), game["path"]
                            )
                        ]["metadata"]["languages"][0]["value"],
                        "unknown",
                    )
            large = Path(td)
            large_catalog = large / "larger.pfc"
            large_catalog.write_bytes(
                catalog.compile_catalog(
                    [
                        {
                            "system": "nes",
                            "title": f"Pixel Run {i:03d}",
                            "path": f"FC/pixel-{i:03d}.nes",
                        }
                        for i in range(100)
                    ]
                )
            )
            large_out = large / "larger-metadata.json"
            large_result = metadata.build_sidecar(str(large_catalog), "main", [], str(large_out))
            self.assertEqual(large_result["games"], 100)
            self.assertEqual(len(json.loads(large_out.read_text())["games"]), 100)

    def test_conflict_precedence_and_stability(self):
        with tempfile.TemporaryDirectory() as td:
            td = Path(td)
            ps = []
            for i, lang in enumerate(("en", "fr")):
                v = json.loads((FIX / "valid_full.json").read_text())
                v["provenance"]["provider_name"] = "SameName"
                v["provenance"]["version"] = str(i + 1)
                v["provenance"]["license"] = "CC0-1.0" if i == 0 else "CC-BY-4.0"
                v["entries"] = [
                    {
                        "system": "nes",
                        "rom_path": "roms/FC/Brick Lane.nes",
                        "regions": [
                            {"value": "USA", "confidence": "declared"},
                            {"value": "Europe", "confidence": "declared"},
                        ],
                        "languages": [{"value": lang, "confidence": "declared"}],
                    }
                ]
                p = td / f"p{i}.json"
                p.write_text(json.dumps(v))
                ps.append(str(p))
            a, b = str(td / "a.json"), str(td / "b.json")
            r = metadata.build_sidecar(str(CAT), "main", ps, a)
            metadata.build_sidecar(str(CAT), "main", ps, b)
            self.assertEqual(Path(a).read_bytes(), Path(b).read_bytes())
            self.assertTrue(r["conflicts"])
            self.assertEqual(r["conflicts"][0]["kept"][0]["value"], "en")
            g = next(
                x for x in json.loads(Path(a).read_text())["games"] if x["title"] == "Brick Lane"
            )
            self.assertEqual(g["metadata"]["languages"][0]["value"], "en")
            self.assertEqual(len(g["metadata"]["languages"]), 1)
            self.assertEqual([x["value"] for x in g["metadata"]["regions"]], ["Europe", "USA"])
            side = json.loads(Path(a).read_text())
            lang_conflict = next(x for x in side["conflicts"] if x["field"] == "languages")
            kept = side["providers"][lang_conflict["kept"][0]["provenance"]["provider_index"]]
            rejected = side["providers"][
                lang_conflict["rejected"][0]["provenance"]["provider_index"]
            ]
            self.assertEqual(kept["provider_name"], "SameName")
            self.assertEqual(rejected["provider_name"], "SameName")
            self.assertNotEqual(kept["version"], rejected["version"])
            self.assertNotEqual(kept["license"], rejected["license"])
            self.assertEqual(
                {"provider_name", "version", "license", "source_description", "date"}, set(kept)
            )
            self.assertEqual(
                {"provider_name", "version", "license", "source_description", "date"}, set(rejected)
            )

    def test_build_records_mame_clone_provenance(self):
        with tempfile.TemporaryDirectory() as td:
            td = Path(td)
            cat = td / "arcade.pfc"
            cat.write_bytes(
                catalog.compile_catalog(
                    [{"system": "arcade", "title": "pxrun", "path": "MAME/pxrun.zip"}]
                )
            )
            out = td / "arcade.json"
            provider = FIX / "valid_full.json"
            metadata.build_sidecar(str(cat), "main", [str(provider)], str(out))
            game = json.loads(out.read_text())
            providers = game["providers"]
            record = game["games"][0]["metadata"]
            self.assertEqual(record["mame_short_name"]["value"], "pxrun")
            self.assertEqual(
                providers[record["mame_short_name"]["provenance"]["provider_index"]][
                    "provider_name"
                ],
                "Synthetic Gazetteer",
            )
            self.assertEqual(record["parent_short_name"]["value"], "pxbase")
            self.assertEqual(record["parent_short_name"]["confidence"], "declared")
            later = json.loads((FIX / "valid_minimal.json").read_text())
            later["provenance"]["provider_name"] = "Later Gazetteer"
            later["entries"] = [{"mame_short_name": "pxrun", "parent_short_name": "pxother"}]
            later_path = td / "later.json"
            later_path.write_text(json.dumps(later))
            metadata.build_sidecar(str(cat), "main", [str(provider), str(later_path)], str(out))
            result = json.loads(out.read_text())
            self.assertEqual(result["games"][0]["metadata"]["parent_short_name"]["value"], "pxbase")
            conflict = next(x for x in result["conflicts"] if x["field"] == "parent_short_name")
            self.assertEqual(
                result["providers"][conflict["kept"]["provenance"]["provider_index"]][
                    "provider_name"
                ],
                "Synthetic Gazetteer",
            )
            self.assertEqual(
                result["providers"][conflict["rejected"]["provenance"]["provider_index"]][
                    "provider_name"
                ],
                "Later Gazetteer",
            )

    def test_provider_order_without_conflicts_is_byte_stable(self):
        with tempfile.TemporaryDirectory() as td:
            td = Path(td)
            ps = []
            for i, (system, path, lang) in enumerate(
                (("nes", "roms/FC/Brick Lane.nes", "en"), ("gba", "GBA/Gamma Orchard.gba", "fr"))
            ):
                value = json.loads((FIX / "valid_minimal.json").read_text())
                value["provenance"]["provider_name"] = f"Provider {i}"
                value["entries"] = [
                    {
                        "system": system,
                        "rom_path": path,
                        "languages": [{"value": lang, "confidence": "declared"}],
                    }
                ]
                if i == 1:
                    value["entries"].append(
                        {
                            "system": "nes",
                            "rom_path": "roms/FC/Brick Lane.nes",
                            "languages": [{"value": "en", "confidence": "declared"}],
                        }
                    )
                p = td / f"p{i}.json"
                p.write_text(json.dumps(value))
                ps.append(str(p))
            a, b = str(td / "first.json"), str(td / "reverse.json")
            metadata.build_sidecar(str(CAT), "main", ps, a)
            metadata.build_sidecar(str(CAT), "main", list(reversed(ps)), b)
            self.assertEqual(Path(a).read_bytes(), Path(b).read_bytes())

    def test_output_refuses_hardlink_and_path_aliases(self):
        with tempfile.TemporaryDirectory() as td:
            td = Path(td)
            cat = td / "input.pfc"
            cat.write_bytes(CAT.read_bytes())
            provider = FIX / "valid_minimal.json"
            before = (cat.read_bytes(), provider.read_bytes())
            link = td / "hardlink.pfc"
            os.link(cat, link)
            provider_link = td / "provider-hardlink.json"
            os.link(provider, provider_link)
            parent_alias = td / "alias-dir"
            parent_alias.symlink_to(td, target_is_directory=True)
            outputs = (
                str(link),
                str(provider_link),
                str(cat),
                os.path.relpath(cat),
                "./" + os.path.relpath(cat),
                str(parent_alias / "input.pfc"),
            )
            for output in outputs:
                with self.subTest(output=output):
                    with self.assertRaises(metadata.MetadataError) as error:
                        metadata.build_sidecar(str(cat), "main", [str(provider)], output)
                    self.assertEqual(error.exception.code, "OUTPUT_INVALID")
            self.assertEqual((cat.read_bytes(), provider.read_bytes()), before)

    def test_case_variant_output_alias_when_filesystem_is_case_insensitive(self):
        with tempfile.TemporaryDirectory() as td:
            td = Path(td)
            cat = td / "Catalog.pfc"
            cat.write_bytes(CAT.read_bytes())
            alias = td / "CATALOG.PFC"
            if not alias.exists() or not os.path.samefile(cat, alias):
                self.skipTest("filesystem distinguishes case in names")
            before = cat.read_bytes()
            with self.assertRaises(metadata.MetadataError) as error:
                metadata.build_sidecar(str(cat), "main", [], str(alias))
            self.assertEqual(error.exception.code, "OUTPUT_INVALID")
            self.assertEqual(cat.read_bytes(), before)

    def test_filename_evidence_comes_from_catalog_path(self):
        with tempfile.TemporaryDirectory() as td:
            td = Path(td)
            cat = td / "tags.pfc"
            cat.write_bytes(
                catalog.compile_catalog(
                    [
                        {
                            "system": "nes",
                            "title": "Example (USA) (En,Fr)",
                            "path": "FC/Example (USA) (En,Fr).nes",
                        }
                    ]
                )
            )
            out = td / "tags.json"
            metadata.build_sidecar(str(cat), "main", [], str(out))
            fields = json.loads(out.read_text())["games"][0]["metadata"]
            self.assertEqual(
                fields["regions"],
                [{"value": "USA", "confidence": "filename", "provenance": {"source": "filename"}}],
            )
            self.assertEqual([x["value"] for x in fields["languages"]], ["en", "fr"])
            self.assertTrue(all(x["confidence"] == "filename" for x in fields["languages"]))
            rank_two = td / "rank-two.pfc"
            raw = bytearray(
                catalog.compile_catalog(
                    [{"system": "nes", "title": "Rank Test", "path": "FC/Untagged.nes"}]
                )
            )
            offset = struct.unpack_from("<I", raw, 8)[0]
            pool = b"Rank Test (En)\0FC/Untagged.nes\0"
            raw[offset:] = pool
            struct.pack_into("<I", raw, 12, len(pool))
            struct.pack_into("<I", raw, 20, 2)
            struct.pack_into("<I", raw, 28, len(b"Rank Test (En)\0"))
            rank_two.write_bytes(raw)
            rank_out = td / "rank-two.json"
            metadata.build_sidecar(str(rank_two), "main", [], str(rank_out))
            langs = json.loads(rank_out.read_text())["games"][0]["metadata"]["languages"]
            self.assertEqual(langs[0]["value"], "unknown")

    def test_arcade_file_match_key_is_supported(self):
        with tempfile.TemporaryDirectory() as td:
            td = Path(td)
            cat = td / "arcade-file-key.pfc"
            cat.write_bytes(
                catalog.compile_catalog(
                    [{"system": "arcade", "title": "q08synthetic", "path": "MAME/q08synthetic.zip"}]
                )
            )
            provider = json.loads((FIX / "valid_minimal.json").read_text())
            provider["provenance"]["provider_name"] = "Arcade File Provider"
            provider["entries"] = [
                {
                    "system": "arcade",
                    "rom_path": "MAME/q08synthetic.zip",
                    "languages": [{"value": "fr", "confidence": "declared"}],
                }
            ]
            p = td / "arcade-provider.json"
            p.write_text(json.dumps(provider))
            out = td / "arcade.json"
            metadata.build_sidecar(str(cat), "main", [str(p)], str(out))
            record = json.loads(out.read_text())["games"][0]["metadata"]
            self.assertEqual(record["languages"][0]["value"], "fr")

    def test_provider_validation_surviving_mutants(self):
        base = json.loads((FIX / "valid_minimal.json").read_text())
        for version in (True, 1.0):
            with self.subTest(version=version):
                value = json.loads(json.dumps(base))
                value["format_version"] = version
                self.assertEqual(
                    metadata.validate_provider_bytes(json.dumps(value).encode())["errors"][0][
                        "code"
                    ],
                    "PROVIDER_SCHEMA_INVALID",
                )
        cases = [
            ({"system": "nes", "rom_name": "x", "sha1": "x"}, "PROVIDER_SCHEMA_INVALID"),
            ({"system": "nes", "rom_name": "x", "crc32": "xyz"}, "PROVIDER_SCHEMA_INVALID"),
            (
                {
                    "system": "nes",
                    "rom_name": "x",
                    "languages": [
                        {"value": "en", "confidence": "declared", "evidence": "provider"}
                    ],
                },
                "PROVIDER_SCHEMA_INVALID",
            ),
            (
                {
                    "system": "nes",
                    "rom_name": "x",
                    "languages": [{"value": "en", "confidence": "filename"}],
                },
                "PROVIDER_SCHEMA_INVALID",
            ),
            (
                {
                    "system": "nes",
                    "rom_name": "x",
                    "regions": [{"value": "Atlantis", "confidence": "declared"}],
                },
                "VOCABULARY_UNKNOWN",
            ),
            (
                {
                    "system": "nes",
                    "rom_path": "dir/x.nes",
                    "rom_name": "wrong.nes",
                    "languages": [{"value": "fr", "confidence": "declared"}],
                },
                None,
            ),
            (
                {"system": "nes", "rom_name": "x", "parent_short_name": "base"},
                "PROVIDER_SCHEMA_INVALID",
            ),
        ]
        for entry, code in cases:
            value = json.loads(json.dumps(base))
            value["entries"] = [entry]
            result = metadata.validate_provider_bytes(json.dumps(value).encode())
            with self.subTest(entry=entry):
                self.assertTrue(result["valid"] if code is None else not result["valid"])
                self.assertEqual(None if code is None else result["errors"][0]["code"], code)
        self_parent = json.loads(json.dumps(base))
        self_parent["entries"] = [{"mame_short_name": "self", "parent_short_name": "self"}]
        warnings = metadata.validate_provider_bytes(json.dumps(self_parent).encode())["warnings"]
        self.assertIn("PARENT_CYCLE", [w["code"] for w in warnings])

    def test_rom_name_is_not_ignored_when_rom_path_is_present(self):
        with tempfile.TemporaryDirectory() as td:
            td = Path(td)
            cat = td / "path-and-name.pfc"
            cat.write_bytes(
                catalog.compile_catalog(
                    [{"system": "nes", "title": "Example", "path": "FC/Example.nes"}]
                )
            )
            provider = json.loads((FIX / "valid_minimal.json").read_text())
            provider["entries"] = [
                {
                    "system": "nes",
                    "rom_path": "FC/Example.nes",
                    "rom_name": "wrong.nes",
                    "languages": [{"value": "fr", "confidence": "declared"}],
                }
            ]
            p = td / "provider.json"
            p.write_text(json.dumps(provider))
            out = td / "out.json"
            metadata.build_sidecar(str(cat), "main", [str(p)], str(out))
            self.assertEqual(
                json.loads(out.read_text())["games"][0]["metadata"]["languages"][0]["value"],
                "unknown",
            )

    def test_rom_path_case_matching_is_exact(self):
        with tempfile.TemporaryDirectory() as td:
            td = Path(td)
            cat = td / "case.pfc"
            cat.write_bytes(
                catalog.compile_catalog(
                    [{"system": "nes", "title": "Example", "path": "FC/example.nes"}]
                )
            )
            provider = json.loads((FIX / "valid_minimal.json").read_text())
            provider["entries"] = [
                {
                    "system": "nes",
                    "rom_path": "FC/Example.nes",
                    "languages": [{"value": "fr", "confidence": "declared"}],
                }
            ]
            p = td / "provider.json"
            p.write_text(json.dumps(provider))
            out = td / "out.json"
            metadata.build_sidecar(str(cat), "main", [str(p)], str(out))
            self.assertEqual(
                json.loads(out.read_text())["games"][0]["metadata"]["languages"][0]["value"],
                "unknown",
            )

    def test_subset_declarations_conflict(self):
        with tempfile.TemporaryDirectory() as td:
            td = Path(td)
            cat = td / "subset.pfc"
            cat.write_bytes(
                catalog.compile_catalog(
                    [{"system": "nes", "title": "Example", "path": "FC/Example.nes"}]
                )
            )
            paths = []
            for name, langs in (("first", ("en",)), ("second", ("en", "fr"))):
                value = json.loads((FIX / "valid_minimal.json").read_text())
                value["provenance"]["provider_name"] = name
                value["entries"] = [
                    {
                        "system": "nes",
                        "rom_path": "FC/Example.nes",
                        "languages": [{"value": lang, "confidence": "declared"} for lang in langs],
                    }
                ]
                p = td / f"{name}.json"
                p.write_text(json.dumps(value))
                paths.append(str(p))
            out = td / "out.json"
            metadata.build_sidecar(str(cat), "main", paths, str(out))
            result = json.loads(out.read_text())
            self.assertEqual(len(result["conflicts"]), 1)
            self.assertEqual([x["value"] for x in result["conflicts"][0]["kept"]], ["en"])
            self.assertEqual([x["value"] for x in result["conflicts"][0]["rejected"]], ["en", "fr"])

    def test_sha1_metadata_is_retained_with_provenance(self):
        with tempfile.TemporaryDirectory() as td:
            td = Path(td)
            cat = td / "sha.pfc"
            cat.write_bytes(
                catalog.compile_catalog(
                    [{"system": "nes", "title": "Example", "path": "FC/Example.nes"}]
                )
            )
            value = json.loads((FIX / "valid_minimal.json").read_text())
            sha = "0123456789abcdef0123456789abcdef01234567"
            crc = "89abcdef"
            value["entries"] = [
                {"system": "nes", "rom_path": "FC/Example.nes", "sha1": sha, "crc32": crc}
            ]
            p = td / "provider.json"
            p.write_text(json.dumps(value))
            out = td / "out.json"
            metadata.build_sidecar(str(cat), "main", [str(p)], str(out))
            record = json.loads(out.read_text())["games"][0]["metadata"]
            for field, expected in (("sha1", sha), ("crc32", crc)):
                self.assertEqual(record[field]["value"], expected)
                self.assertEqual(
                    json.loads(out.read_text())["providers"][
                        record[field]["provenance"]["provider_index"]
                    ],
                    value["provenance"],
                )

    def test_mame_names_never_match_non_arcade(self):
        with tempfile.TemporaryDirectory() as td:
            td = Path(td)
            cat = td / "not-arcade.pfc"
            cat.write_bytes(
                catalog.compile_catalog(
                    [{"system": "nes", "title": "pxrun", "path": "FC/pxrun.nes"}]
                )
            )
            value = json.loads((FIX / "valid_minimal.json").read_text())
            value["entries"] = [
                {
                    "mame_short_name": "pxrun",
                    "languages": [{"value": "fr", "confidence": "declared"}],
                }
            ]
            p = td / "provider.json"
            p.write_text(json.dumps(value))
            out = td / "out.json"
            metadata.build_sidecar(str(cat), "main", [str(p)], str(out))
            record = json.loads(out.read_text())["games"][0]["metadata"]
            self.assertEqual(record["mame_short_name"]["value"], "unknown")
            self.assertEqual(record["languages"][0]["value"], "unknown")

    def test_interrupted_sidecar_write_preserves_old_target_and_cleans_temp(self):
        import errno
        from unittest.mock import patch

        with tempfile.TemporaryDirectory() as td:
            td = Path(td)
            out = td / "existing.json"
            real_write = os.write
            real_fsync = os.fsync
            real_replace = os.replace
            events = []

            def record_fsync(fd):
                is_directory = stat.S_ISDIR(os.fstat(fd).st_mode)
                events.append("directory_fsync" if is_directory else "file_fsync")
                return real_fsync(fd)

            def record_replace(*args, **kwargs):
                events.append("replace")
                return real_replace(*args, **kwargs)

            with patch("pocketforge.metadata.os.fsync", side_effect=record_fsync):
                with patch("pocketforge.metadata.os.replace", side_effect=record_replace):
                    metadata.build_sidecar(str(CAT), "main", [], str(out))
            self.assertEqual(events, ["file_fsync", "replace", "directory_fsync"])
            self.assertEqual(stat.S_IMODE(os.stat(out).st_mode), 0o600)
            previous = out.read_bytes()
            calls = 0

            def fail_after_partial(fd, data):
                nonlocal calls
                calls += 1
                if calls == 1:
                    return real_write(fd, memoryview(data)[: min(7, len(data))])
                raise OSError(errno.EIO, "injected partial write failure")

            with patch("pocketforge.storage.os.write", side_effect=fail_after_partial):
                with self.assertRaises(metadata.MetadataError) as error:
                    metadata.build_sidecar(str(CAT), "other", [], str(out))
            self.assertEqual(error.exception.code, "OUTPUT_INVALID")
            self.assertEqual(out.read_bytes(), previous)
            self.assertEqual(list(td.glob(".pf-tmp-*")), [])

    def test_parent_symlink_retarget_between_check_and_write_is_json_error(self):
        import io
        from contextlib import redirect_stdout
        from unittest.mock import patch

        with tempfile.TemporaryDirectory() as td:
            # Resolve symlinked temp roots (macOS /var -> /private/var) so the hooks
            # compare against the canonical paths the code under test uses.
            root = Path(os.path.realpath(td))
            protected = root / "input"
            safe = root / "output"
            protected.mkdir()
            safe.mkdir()
            catalog_path = protected / "games.pfc"
            original = catalog.compile_catalog([])
            catalog_path.write_bytes(original)
            selected = root / "selected"
            selected.symlink_to(safe, target_is_directory=True)
            real_stat = os.stat
            swapped = False

            def retarget_after_destination_check(path, *args, **kwargs):
                nonlocal swapped
                try:
                    result = real_stat(path, *args, **kwargs)
                except FileNotFoundError:
                    if not swapped and os.fspath(path) == str(safe / "games.pfc"):
                        selected.unlink()
                        selected.symlink_to(protected, target_is_directory=True)
                        swapped = True
                    raise
                return result

            stdout = io.StringIO()
            with patch(
                "pocketforge.metadata.os.stat", side_effect=retarget_after_destination_check
            ) as stat_mock:
                supported = set(os.supports_dir_fd)
                supported.add(stat_mock)
                with (
                    patch("pocketforge.metadata.os.supports_dir_fd", supported),
                    redirect_stdout(stdout),
                ):
                    code = main(
                        [
                            "metadata",
                            "build",
                            "--catalog",
                            str(catalog_path),
                            "--output",
                            str(selected / "games.pfc"),
                        ]
                    )
            result = json.loads(stdout.getvalue())
            self.assertTrue(swapped)
            self.assertEqual(catalog_path.read_bytes(), original)
            self.assertEqual(code, 2)
            self.assertEqual(result["errors"][0]["code"], "OUTPUT_INVALID")
            self.assertEqual(list(safe.glob(".pf-tmp-*")), [])

    def test_opened_parent_fd_must_match_checked_parent(self):
        import io
        from contextlib import redirect_stdout
        from unittest.mock import patch

        with tempfile.TemporaryDirectory() as td:
            # Resolve symlinked temp roots (macOS /var -> /private/var) so the hooks
            # compare against the canonical paths the code under test uses.
            root = Path(os.path.realpath(td))
            protected = root / "input"
            safe = root / "output"
            protected.mkdir()
            safe.mkdir()
            catalog_path = protected / "games.pfc"
            original = catalog.compile_catalog([])
            catalog_path.write_bytes(original)
            before = set(protected.iterdir())
            real_open = os.open
            canonical_safe = Path(os.path.realpath(safe, strict=True))

            def wrong_directory_fd(path, flags, *args, **kwargs):
                if (
                    kwargs.get("dir_fd") is None
                    and Path(os.path.realpath(os.fspath(path), strict=True)) == canonical_safe
                ):
                    return real_open(protected, flags, *args, **kwargs)
                return real_open(path, flags, *args, **kwargs)

            stdout = io.StringIO()
            with patch("pocketforge.metadata.os.open", side_effect=wrong_directory_fd) as open_mock:
                supported = set(os.supports_dir_fd)
                supported.add(open_mock)
                with (
                    patch("pocketforge.metadata.os.supports_dir_fd", supported),
                    redirect_stdout(stdout),
                ):
                    code = main(
                        [
                            "metadata",
                            "build",
                            "--catalog",
                            str(catalog_path),
                            "--output",
                            str(safe / "other.json"),
                        ]
                    )
            result = json.loads(stdout.getvalue())
            self.assertEqual(code, 2)
            self.assertEqual(result["errors"][0]["code"], "OUTPUT_INVALID")
            self.assertEqual(catalog_path.read_bytes(), original)
            self.assertEqual(set(protected.iterdir()), before)

    def test_temp_symlink_is_never_followed(self):
        import io
        from contextlib import redirect_stdout
        from unittest.mock import patch

        with tempfile.TemporaryDirectory() as td:
            # Resolve symlinked temp roots (macOS /var -> /private/var) so the hooks
            # compare against the canonical paths the code under test uses.
            root = Path(os.path.realpath(td))
            protected = root / "input"
            safe = root / "output"
            protected.mkdir()
            safe.mkdir()
            catalog_path = protected / "games.pfc"
            original = catalog.compile_catalog([])
            catalog_path.write_bytes(original)
            (safe / ".pf-tmp-fixed").symlink_to(catalog_path)
            stdout = io.StringIO()
            with (
                patch("pocketforge.metadata.secrets.token_hex", return_value="fixed"),
                redirect_stdout(stdout),
            ):
                code = main(
                    [
                        "metadata",
                        "build",
                        "--catalog",
                        str(catalog_path),
                        "--output",
                        str(safe / "sidecar.json"),
                    ]
                )
            result = json.loads(stdout.getvalue())
            self.assertEqual(code, 2)
            self.assertEqual(result["errors"][0]["code"], "OUTPUT_INVALID")
            self.assertEqual(catalog_path.read_bytes(), original)
            self.assertFalse((safe / "sidecar.json").exists())

    def test_mame_matching_is_case_sensitive(self):
        with tempfile.TemporaryDirectory() as td:
            td = Path(td)
            cat = td / "mame.pfc"
            cat.write_bytes(
                catalog.compile_catalog(
                    [{"system": "arcade", "title": "pxrun", "path": "MAME/pxrun.zip"}]
                )
            )
            provider = json.loads((FIX / "valid_minimal.json").read_text())
            provider["entries"] = [
                {
                    "mame_short_name": "PXRUN",
                    "languages": [{"value": "fr", "confidence": "declared"}],
                }
            ]
            p = td / "provider.json"
            p.write_text(json.dumps(provider))
            out = td / "out.json"
            metadata.build_sidecar(str(cat), "main", [str(p)], str(out))
            self.assertEqual(
                json.loads(out.read_text())["games"][0]["metadata"]["languages"][0]["value"],
                "unknown",
            )

    def test_empty_raw_input_paths_are_rejected(self):
        import io
        from contextlib import redirect_stdout

        with tempfile.TemporaryDirectory() as td:
            for args, expected in [
                (
                    ["metadata", "build", "--catalog", "", "--output", str(Path(td) / "o.json")],
                    "IO_ERROR",
                ),
                (
                    [
                        "metadata",
                        "build",
                        "--catalog",
                        str(CAT),
                        "--provider",
                        "",
                        "--output",
                        str(Path(td) / "o.json"),
                    ],
                    "IO_ERROR",
                ),
                (["metadata", "build", "--catalog", str(CAT), "--output", ""], "OUTPUT_INVALID"),
                (["metadata", "check", ""], "IO_ERROR"),
            ]:
                out = io.StringIO()
                with redirect_stdout(out):
                    code = main(args)
                self.assertEqual(code, 2)
                result = json.loads(out.getvalue())
                self.assertEqual(result["errors"][0]["code"], expected)
                if expected == "IO_ERROR":
                    self.assertIn("non-empty", result["errors"][0]["message"])

    def test_cli_surrogate_errors_are_utf8_json_subprocesses(self):
        with tempfile.TemporaryDirectory() as td:
            td = Path(td)
            root = Path(__file__).resolve().parents[1]
            env = os.environ.copy()
            env["PYTHONPATH"] = str(root / "src")
            fixtures = []
            for escape in (b"\\ud800", b"\\udcff"):
                fixtures.append(
                    (b'{"' + escape + b'":1,"' + escape + b'":2}', "KEY_DUPLICATE", "duplicate-key")
                )
                raw = (
                    (FIX / "valid_minimal.json")
                    .read_bytes()
                    .replace(b'"Synthetic Gazetteer"', b'"' + escape + b'"', 1)
                )
                fixtures.append((raw, "PROVIDER_JSON_INVALID", "surrogate-value"))
            for number, (raw, expected, suffix) in enumerate(fixtures):
                provider = td / f"p{number}.json"
                provider.write_bytes(raw)
                for action in ("check", "build"):
                    args = [
                        sys.executable,
                        "-c",
                        "from pocketforge.cli import main\nraise SystemExit(main())",
                        "metadata",
                        action,
                    ]
                    if action == "check":
                        args.append(str(provider))
                        expected_exit = 1
                    else:
                        args.extend(
                            [
                                "--catalog",
                                str(CAT),
                                "--provider",
                                str(provider),
                                "--output",
                                str(td / f"out-{number}.json"),
                            ]
                        )
                        expected_exit = 2
                    run = subprocess.run(
                        args,
                        cwd=root,
                        env=env,
                        stdout=subprocess.PIPE,
                        stderr=subprocess.PIPE,
                        check=False,
                    )
                    decoded = run.stdout.decode("utf-8", "strict")
                    result = json.loads(decoded)
                    with self.subTest(escape=raw, action=action):
                        self.assertEqual(run.returncode, expected_exit)
                        self.assertEqual(result["errors"][0]["code"], expected)

    def test_output_refusals_do_not_change_inputs(self):
        with tempfile.TemporaryDirectory() as td:
            p = str(FIX / "valid_minimal.json")
            before = (CAT.read_bytes(), Path(p).read_bytes())
            link = str(Path(td) / "link")
            Path(link).symlink_to(Path(td) / "target")
            input_link = Path(td) / "catalog-link"
            input_link.symlink_to(CAT)
            alias = Path(td) / "catalog-alias"
            alias.symlink_to(CAT.parent, target_is_directory=True)
            for out in (
                "",
                str(CAT),
                p,
                link,
                str(input_link),
                str(Path(td) / "absent/out"),
                str(alias / CAT.name),
            ):
                with self.assertRaises(metadata.MetadataError) as e:
                    metadata.build_sidecar(str(CAT), "main", [p], out)
                self.assertEqual(e.exception.code, "OUTPUT_INVALID")
            self.assertEqual(before, (CAT.read_bytes(), Path(p).read_bytes()))

    def test_cli_json_reports_stable_error_codes(self):
        import io
        from contextlib import redirect_stdout

        with tempfile.TemporaryDirectory() as td:
            td = Path(td)
            base = json.loads((FIX / "valid_minimal.json").read_text())
            cases = []
            cases.append(("json", b"{", "PROVIDER_JSON_INVALID"))
            bad = json.loads(json.dumps(base))
            bad.pop("provenance")
            cases.append(("provenance", json.dumps(bad).encode(), "PROVENANCE_MISSING"))
            bad = json.loads(json.dumps(base))
            bad["entries"] = [
                {
                    "system": "nes",
                    "rom_name": "x",
                    "languages": [{"value": "xx", "confidence": "declared"}],
                }
            ]
            cases.append(("vocab", json.dumps(bad).encode(), "VOCABULARY_UNKNOWN"))
            bad = json.loads(json.dumps(base))
            bad["entries"] = [{"system": "nes", "rom_name": "x"}] * 2
            cases.append(("duplicate", json.dumps(bad).encode(), "KEY_DUPLICATE"))
            bad = json.loads(json.dumps(base))
            bad["unknown"] = 1
            cases.append(("schema", json.dumps(bad).encode(), "PROVIDER_SCHEMA_INVALID"))
            cases.append(("limit", b" " * (metadata.MAX_PROVIDER_BYTES + 1), "LIMIT_EXCEEDED"))
            for name, data, expected in cases:
                path = td / f"{name}.json"
                path.write_bytes(data)
                out = io.StringIO()
                with redirect_stdout(out):
                    code = main(["metadata", "check", str(path)])
                result = json.loads(out.getvalue())
                self.assertEqual(code, 1)
                self.assertEqual(result["errors"][0]["code"], expected)
            malformed = td / "bad-provider.json"
            malformed.write_bytes(b"{")
            output = td / "sidecar.json"
            out = io.StringIO()
            with redirect_stdout(out):
                code = main(
                    [
                        "metadata",
                        "build",
                        "--catalog",
                        str(CAT),
                        "--provider",
                        str(malformed),
                        "--output",
                        str(output),
                    ]
                )
            self.assertEqual(code, 2)
            self.assertEqual(
                json.loads(out.getvalue())["errors"][0]["code"], "PROVIDER_JSON_INVALID"
            )
            out = io.StringIO()
            with redirect_stdout(out):
                code = main(["metadata", "check", str(td / "missing-provider.json")])
            self.assertEqual(code, 2)
            self.assertEqual(json.loads(out.getvalue())["errors"][0]["code"], "IO_ERROR")
            out = io.StringIO()
            with redirect_stdout(out):
                code = main(["metadata", "build", "--catalog", str(CAT), "--output", ""])
            self.assertEqual(code, 2)
            self.assertEqual(json.loads(out.getvalue())["errors"][0]["code"], "OUTPUT_INVALID")
            invalid_catalog = td / "invalid.pfc"
            invalid_catalog.write_bytes(b"bad")
            out = io.StringIO()
            with redirect_stdout(out):
                code = main(
                    [
                        "metadata",
                        "build",
                        "--catalog",
                        str(invalid_catalog),
                        "--output",
                        str(output),
                    ]
                )
            self.assertEqual(code, 2)
            self.assertEqual(json.loads(out.getvalue())["errors"][0]["code"], "CATALOG_INVALID")
            out = io.StringIO()
            with redirect_stdout(out):
                code = main(
                    [
                        "metadata",
                        "build",
                        "--catalog",
                        str(td / "missing.pfc"),
                        "--output",
                        str(output),
                    ]
                )
            self.assertEqual(code, 2)
            self.assertEqual(json.loads(out.getvalue())["errors"][0]["code"], "IO_ERROR")
        out = io.StringIO()
        with redirect_stdout(out):
            code = main(["metadata", "check"])
        self.assertEqual(code, 2)
        self.assertEqual(json.loads(out.getvalue())["code"], "USAGE_INVALID")

    def test_cli_json(self):
        import io
        from contextlib import redirect_stdout

        with tempfile.TemporaryDirectory() as td:
            output = str(Path(td) / "built.json")
            out = io.StringIO()
            with redirect_stdout(out):
                self.assertEqual(
                    main(
                        [
                            "metadata",
                            "build",
                            "--catalog",
                            str(CAT),
                            "--root-id",
                            "main",
                            "--output",
                            output,
                        ]
                    ),
                    0,
                )
            result = json.loads(out.getvalue())
            self.assertTrue(result["valid"])
            self.assertEqual(result["games"], len(catalog.read_catalog(CAT.read_bytes())))
        for args, code in [
            (["metadata", "check", str(FIX / "valid_minimal.json")], 0),
            (["metadata", "check", str(FIX / "valid_full.json")], 0),
            (["metadata", "check", str(FIX / "bad.json")], 2),
            (["metadata", "build", "--catalog", str(CAT), "--root-id", "main", "--output", ""], 2),
            (["metadata", "check"], 2),
        ]:
            out = io.StringIO()
            with redirect_stdout(out):
                self.assertEqual(main(args), code)
            self.assertIsInstance(json.loads(out.getvalue()), dict)


if __name__ == "__main__":
    unittest.main()
