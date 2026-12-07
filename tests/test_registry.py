"""Synthetic package discovery and PFA1 CLI tests."""
import io
import json
import os
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest import mock

from pocketforge.cli import main
from pocketforge import registry

FIXTURE = Path(__file__).parent / "fixtures/manifest/valid_full.json"


class Discovery(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.base = Path(tmp.name)
        self.apps = self.base / "Packages"
        self.apps.mkdir()
        self.output = self.base / "index"

    def app(self, directory, **fields):
        value = json.loads(FIXTURE.read_bytes())
        value.update(id=directory)
        value.update(fields)
        folder = self.apps / directory
        folder.mkdir()
        path = folder / "manifest.json"
        path.write_text(json.dumps(value))
        return path

    def cli(self, *args, status=0):
        out = io.StringIO()
        with redirect_stdout(out):
            result = main([str(arg) for arg in args])
        self.assertEqual(result, status, out.getvalue())
        return json.loads(out.getvalue())

    def build(self, target=None, status=0):
        return self.cli("apps-index", self.apps, "-o", target or self.output, status=status)

    def test_states_order_and_bytes(self):
        self.app("org.z", name="é🎮")
        self.app("org.a").with_name(".disabled").touch()
        self.app("Zcopy", id="org.dupe")
        self.app("org.dupe")
        self.app("Å", id="org.other")
        self.app("org.abi", abi={"id": "future", "version": "1.0.0"})
        self.app("org.new", min_runtime="2.0.0")
        self.app("org.bad", entrypoint="../escape")
        self.app(".staging")
        (self.apps / "link").symlink_to(self.apps / "org.z", target_is_directory=True)
        (self.apps / "README").touch()
        self.assertEqual(self.build()["count"], 8)
        first = self.output.read_bytes()
        entries = self.cli("apps-list", self.output)["entries"]
        names = [row["directory"] for row in entries]
        self.assertEqual(names, sorted(names, key=os.fsencode))
        states = {row["directory"]: (row["state"], row["reason"]) for row in entries}
        self.assertEqual(states, {
            "org.z": ("OK", "NONE"), "org.a": ("DISABLED", "MARKER"),
            "Zcopy": ("DUPLICATE", "DUPLICATE"), "org.dupe": ("DUPLICATE", "DUPLICATE"),
            "Å": ("ID_MISMATCH", "ID_MISMATCH"), "org.bad": ("INVALID", "PATH_UNSAFE"),
            "org.abi": ("INCOMPATIBLE", "ABI_INCOMPATIBLE"),
            "org.new": ("INCOMPATIBLE", "RUNTIME_INCOMPATIBLE"),
        })
        for row in entries:
            if row["state"] != "INVALID":
                self.assertEqual(row["required"], ["display", "input"])
                self.assertEqual(row["version"], "1.2.3")
                self.assertEqual(row["entrypoint"], "bin/demo.pfapp")
        self.build()
        self.assertEqual(self.output.read_bytes(), first)

    def test_unavailable_and_empty(self):
        self.assertEqual(self.build()["count"], 0)
        self.apps.rmdir()
        self.assertEqual(self.build(status=2)["code"], "IO")
        self.assertEqual(self.cli("apps-list", self.base / "\ud800", status=2)["code"], "IO")
        self.assertEqual(self.cli("apps-index", "\ud800", status=2)["code"], "USAGE_INVALID")

    def test_unreadable_symlink_special_and_missing(self):
        source = self.app("org.ok")
        for name in ("missing", "link", "fifo", "mode"):
            (self.apps / name).mkdir()
        (self.apps / "link/manifest.json").symlink_to(source)
        os.mkfifo(self.apps / "fifo/manifest.json")
        path = self.apps / "mode/manifest.json"
        path.write_bytes(source.read_bytes())
        path.chmod(0)
        self.build()
        for row in self.cli("apps-list", self.output)["entries"]:
            if row["directory"] != "org.ok":
                self.assertEqual((row["state"], row["reason"]), ("INVALID", "FILE_READ"))

    def test_protect_inputs(self):
        source = self.app("org.a")
        marker = source.with_name(".disabled")
        marker.touch()
        linked = self.base / "outside"
        linked.hardlink_to(source)
        linked_marker = self.base / "marker"
        linked_marker.hardlink_to(marker)
        alias = self.base / "alias"
        alias.symlink_to(source.parent, target_is_directory=True)
        targets = [linked, linked_marker, self.apps / "new", alias / "new", source]
        if (self.base / "PACKAGES").exists():
            targets.append(self.base / "PACKAGES/new")
        original = source.read_bytes()
        for target in targets:
            with self.subTest(target=target):
                self.assertEqual(self.build(target, status=2)["code"], "OUTPUT_INVALID")
        self.assertEqual(source.read_bytes(), original)
        self.assertFalse((source.parent / "new").exists())

    def test_atomic_failure(self):
        self.output.write_bytes(b"old")
        with mock.patch("os.replace", side_effect=OSError("interrupted")):
            self.build(status=2)
        self.assertEqual(self.output.read_bytes(), b"old")
        self.assertEqual(list(self.base.glob(".pf-tmp-*")), [])

    def test_count_bound(self):
        for i in range(128):
            (self.apps / f"org.{i:03d}").mkdir()
        self.assertEqual(self.build()["count"], 128)
        original = self.output.read_bytes()
        self.assertEqual(len(original), 107528)
        (self.apps / "org.extra").mkdir()
        self.assertEqual(self.build(status=2)["code"], "LIMIT_EXCEEDED")
        self.assertEqual(self.output.read_bytes(), original)

    def test_future_before_v1(self):
        self.output.write_bytes(b"PFA\x02")
        self.assertEqual(self.cli("apps-list", self.output, status=1)["code"], "VERSION")
        path = self.app("org.future")
        path.write_bytes(b'{"format_version":2,"future_field":true}')
        self.build()
        entry, = self.cli("apps-list", self.output)["entries"]
        self.assertEqual(entry["reason"], "FORMAT_VERSION_UNSUPPORTED")
