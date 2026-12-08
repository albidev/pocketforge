"""Synthetic package discovery and PFA1 CLI tests."""
import io
import json
import os
import stat
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest import mock

from pocketforge import registry
from pocketforge.cli import main
from test_registry_parity import ReaderParity, index, record

FIXTURE = Path(__file__).parent / "fixtures/manifest/valid_full.json"


class Discovery(ReaderParity, unittest.TestCase):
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
        target = target or self.output
        result = self.cli("apps-index", self.apps, "-o", target, status=status)
        if status == 0 and target.is_file():
            self.agree(target.read_bytes(), "OK")
        return result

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

    def test_unreadable_is_rejected_before_open(self):
        path = self.app("org.demo")
        with path.open("rb") as readable:
            # Model a privileged reader. The mode policy must still produce FILE_READ.
            path.chmod(0)
            original_open = os.open

            def privileged_open(name, *args, **kwargs):
                if name == "manifest.json":
                    return os.dup(readable.fileno())
                return original_open(name, *args, **kwargs)

            with mock.patch("os.open", side_effect=privileged_open):
                self.build()
        row, = self.cli("apps-list", self.output)["entries"]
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
        outward = self.apps / ".out"
        outward.symlink_to(self.base, target_is_directory=True)
        targets = [outward / "new", linked, linked_marker, self.apps / "new", alias / "new", source]
        if (self.base / "PACKAGES").exists():
            targets.append(self.base / "PACKAGES/new")
        original = source.read_bytes()
        for target in targets:
            with self.subTest(target=target):
                self.assertEqual(self.build(target, status=2)["code"], "OUTPUT_INVALID")
        self.assertEqual(source.read_bytes(), original)
        self.assertFalse((source.parent / "new").exists())

    def test_search_only_app_manifest_alias(self):
        source = self.app("a.b")
        original = source.read_bytes()
        self.output.hardlink_to(source)
        self.addCleanup(source.parent.chmod, source.parent.stat().st_mode & 0o7777)
        source.parent.chmod(0o111)
        self.assertEqual(self.build(status=2)["code"], "OUTPUT_INVALID")
        self.assertTrue(self.output.samefile(source))
        self.assertEqual(self.output.read_bytes(), original)
        if getattr(os, "O_SEARCH", 0) or getattr(os, "O_PATH", 0):
            unrelated = self.base / "other"
            unrelated.write_bytes(b"other")
            self.output.unlink()
            self.output.hardlink_to(unrelated)
            self.build()
            self.assertEqual(unrelated.read_bytes(), b"other")
            if not os.access(source.parent, os.R_OK):
                row, = self.cli("apps-list", self.output)["entries"]
                self.assertEqual((row["state"], row["reason"]), ("INVALID", "FILE_READ"))

    def assert_alias_refused(self, source):
        original = source.read_bytes()
        self.output.hardlink_to(source)
        self.assertEqual(self.build(status=2)["code"], "OUTPUT_INVALID")
        self.assertTrue(self.output.samefile(source))
        self.assertEqual(self.output.read_bytes(), original)
        self.assertEqual(list(self.base.glob(".pf-tmp-*")), [])

    def test_later_readable_app_preserves_unknown_identity(self):
        source = self.app("a.first")
        self.app("b.second")
        real_open = os.open

        def open_app(name, *args, **kwargs):
            if name == "a.first":
                raise PermissionError("cannot search first app")
            return real_open(name, *args, **kwargs)

        with mock.patch.object(os, "open", side_effect=open_app):
            self.assert_alias_refused(source)
            other = self.base / "listing"
            self.build(other)
            rows = self.cli("apps-list", other)["entries"]
            self.assertEqual([(row["directory"], row["state"]) for row in rows],
                             [("a.first", "INVALID"), ("b.second", "OK")])

    def test_read_open_failure_preserves_marker_identity(self):
        marker = self.app("org.demo").with_name(".disabled")
        marker.write_bytes(b"disabled")
        app = marker.parent.stat()
        real_open = os.open

        def open_app(name, flags, *args, dir_fd=None):
            if name == "." and dir_fd is not None and os.path.samestat(app, os.fstat(dir_fd)):
                raise PermissionError("cannot open app directory for reading")
            return real_open(name, flags, *args, dir_fd=dir_fd)

        with mock.patch.object(os, "open", side_effect=open_app):
            self.assert_alias_refused(marker)
            # All identities were observed. An unrelated hard-linked output is still writable.
            unrelated = self.base / "unrelated"
            unrelated.write_bytes(b"old")
            other = self.base / "listing"
            other.hardlink_to(unrelated)
            self.build(other)
            row, = self.cli("apps-list", other)["entries"]
            self.assertEqual((row["state"], row["reason"]), ("INVALID", "FILE_READ"))
            self.assertEqual(unrelated.read_bytes(), b"old")

    def test_marker_metadata_permission_denied(self):
        marker = self.app("org.demo").with_name(".disabled")
        marker.write_bytes(b"disabled")
        real_stat = os.stat

        def stat_input(name, *args, **kwargs):
            if name == ".disabled":
                raise PermissionError("marker metadata unavailable")
            return real_stat(name, *args, **kwargs)

        with mock.patch.object(os, "stat", side_effect=stat_input):
            self.assert_alias_refused(marker)
            other = self.base / "listing"
            self.build(other)
            row, = self.cli("apps-list", other)["entries"]
            self.assertEqual((row["state"], row["reason"]), ("INVALID", "FILE_READ"))

    def test_unknown_input_identity_rechecks_link_count(self):
        source = self.app("a.b")
        original = source.read_bytes()
        real_stat = os.stat
        real_sync = os.fsync

        def deny_metadata(path, *args, **kwargs):
            if path == "manifest.json":
                raise PermissionError("input metadata unavailable")
            return real_stat(path, *args, **kwargs)

        def link_after_write(fd):
            if not self.output.exists():
                self.output.hardlink_to(source)
            real_sync(fd)

        self.output.write_bytes(b"old index")
        with mock.patch.object(os, "stat", side_effect=deny_metadata):
            self.build()
            row, = self.cli("apps-list", self.output)["entries"]
            self.assertEqual((row["state"], row["reason"]), ("INVALID", "FILE_READ"))
            self.output.unlink()
            with mock.patch.object(os, "fsync", side_effect=link_after_write):
                self.assertEqual(self.build(status=2)["code"], "OUTPUT_INVALID")
            self.assertTrue(self.output.samefile(source))
            with mock.patch.object(registry.storage.secrets, "token_hex") as temp_name:
                self.assertEqual(self.build(status=2)["code"], "OUTPUT_INVALID")
                temp_name.assert_not_called()
        self.assertTrue(self.output.samefile(source))
        self.assertEqual(self.output.read_bytes(), original)
        self.assertEqual(list(self.base.glob(".pf-tmp-*")), [])

    def test_output_checks_each_visited_identity(self):
        # Exercise path validation with a recording publisher and synthetic protected identities.
        visited = self.base / "visited"
        visited.mkdir()
        (visited / "next").symlink_to(self.base)
        first = self.base / "first"
        first.symlink_to("visited")
        second = self.base / "second"
        second.symlink_to("visited/next")
        info = visited.stat()
        for target in (first / "index", second / "index", visited / ".." / "index"):
            for root, inputs in ((info, set()), (self.apps.stat(), {(info.st_dev, info.st_ino)})):
                with self.subTest(target=target, root=root.st_ino):
                    with mock.patch.object(registry.storage, "atomic_write_at") as publish:
                        with self.assertRaises(registry.RegistryError) as caught:
                            registry._output(root, target, b"", inputs)
                        self.assertEqual(caught.exception.code, "OUTPUT_INVALID")
                        publish.assert_not_called()

    def test_output_link_budget(self):
        base = self.base.resolve()
        link = base / "0"
        link.mkdir()
        for n in range(1, 42):
            link = base / str(n)
            link.symlink_to(str(n - 1))
        self.assertEqual(self.build(base / "40/index")["count"], 0)
        self.assertEqual((base / "0/index").read_bytes(), index())
        self.assertEqual(self.build(base / "41/index", status=2)["code"], "IO")

    def test_search_only_ancestor(self):
        outer = self.base / "outer"
        parent = outer / "writable"
        parent.mkdir(parents=True)
        self.addCleanup(outer.chmod, 0o700)
        outer.chmod(0o111)
        (parent / "plain").write_bytes(b"ok")
        search = getattr(os, "O_SEARCH", 0) or getattr(os, "O_PATH", 0)
        real_open = os.open

        def enforce_permissions(path, flags, *args, **kwargs):
            # Privileged test users must exercise the same search-only ancestor policy.
            if path == "outer" and (not search or flags & search != search):
                raise PermissionError("ancestor read denied")
            return real_open(path, flags, *args, **kwargs)

        with mock.patch.object(os, "open", side_effect=enforce_permissions):
            if search:
                self.assertEqual(self.build(parent / "index")["count"], 0)
            with mock.patch.object(os, "O_SEARCH", 0, create=True), \
                    mock.patch.object(os, "O_PATH", 0, create=True):
                self.assertEqual(self.build(parent / "other", status=2)["code"], "IO")
        self.assertFalse((parent / "other").exists())

    def test_private_index_under_umask_777(self):
        self.app("org.demo")
        previous = os.umask(0o777)
        try:
            self.cli("apps-index", self.apps, "-o", self.output)
        finally:
            os.umask(previous)
        self.assertEqual(stat.S_IMODE(self.output.stat().st_mode), 0o600)
        row, = self.cli("apps-list", self.output)["entries"]
        self.assertEqual((row["id"], row["state"]), ("org.demo", "OK"))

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

    def test_golden_compiler(self):
        for directory, name, caps in (("b.two", "B", ["input"]),
                                      ("a.one", "Démo🎮", ["network.client", "display"])):
            self.app(directory, name=name, capabilities={"required": caps, "optional": []},
                     version="1.2.3-beta.1+test", entrypoint="bin/é")
        (self.apps / "b.two/.disabled").touch()
        self.build()
        golden = FIXTURE.parents[1] / "registry/golden.pfa"
        self.assertEqual(self.output.read_bytes(), golden.read_bytes())

    def test_index_requires_a_regular_file(self):
        fifo = self.base / "pipe"
        os.mkfifo(fifo)
        # Fail promptly even if a regression tries to open the FIFO for a blocking read.
        with mock.patch("builtins.open", side_effect=AssertionError("opened FIFO")):
            self.assertEqual(self.cli("apps-list", fifo, status=2)["code"], "IO")

    def test_retargeted_parent(self):
        self.app("org.demo")
        safe = self.base / "safe"
        safe.mkdir()
        alias = self.base / "alias"
        alias.symlink_to(safe, target_is_directory=True)
        replace = os.replace

        def retarget(*args, **kwargs):
            alias.unlink()
            alias.symlink_to(self.apps / "org.demo", target_is_directory=True)
            return replace(*args, **kwargs)

        with mock.patch("os.replace", side_effect=retarget):
            self.build(alias / "index")
        self.assertFalse((alias / "index").exists())
        self.assertTrue((safe / "index").is_file())

    def test_alias_introduced_before_rename(self):
        source = self.app("org.demo")
        sync = os.fsync

        def link_after_write(fd):
            self.output.hardlink_to(source)
            sync(fd)

        with mock.patch("os.fsync", side_effect=link_after_write):
            self.assertEqual(self.build(status=2)["code"], "OUTPUT_INVALID")
        self.assertTrue(self.output.samefile(source))
        self.assertEqual(list(self.base.glob(".pf-tmp-*")), [])

    def test_manifest_corpus(self):
        (self.apps / "org.pocketforge.demo").mkdir()
        path = self.apps / "org.pocketforge.demo/manifest.json"
        for case in json.loads((FIXTURE.parent / "cases.json").read_bytes()):
            with self.subTest(case=case["name"]):
                path.write_bytes((FIXTURE.parent / "malformed" / case["name"]).read_bytes())
                self.build()
                row, = self.cli("apps-list", self.output)["entries"]
                code = case["code"]
                if code == "CAPABILITY_UNKNOWN_OPTIONAL":
                    self.assertEqual(row["state"], "OK")
                else:
                    self.assertEqual(row["reason"], code)
        value = json.loads(FIXTURE.read_bytes())
        value.update(min_runtime="9.0.0", capabilities={"required": ["bad"], "optional": []})
        path.write_text(json.dumps(value))
        self.build()
        row, = self.cli("apps-list", self.output)["entries"]
        self.assertEqual((row["state"], row["reason"]), ("INVALID", "CAPABILITY_UNKNOWN_REQUIRED"))

    def test_marker_directory(self):
        self.app("org.demo").with_name(".disabled").mkdir()
        self.build()
        row, = self.cli("apps-list", self.output)["entries"]
        self.assertEqual((row["state"], row["reason"]), ("INVALID", "FILE_READ"))

    def test_non_utf8_directory_listing(self):
        directory = b"org.\xff"
        data = index(record(directory=directory, app_id=b"org.demo", state=4, reason=18))
        self.output.write_bytes(data)
        row, = self.cli("apps-list", self.output)["entries"]
        self.assertEqual(os.fsencode(row["directory"]), directory)
        self.agree(data, "OK")

    def test_parent_component_visits_directory_before_leaving(self):
        outer = self.base / "outer"
        outer.mkdir()
        target = outer / ".." / "index"
        self.assertEqual(self.build(target)["count"], 0)
        with mock.patch.object(registry.storage, "atomic_write_at") as publish:
            with self.assertRaises(registry.RegistryError) as caught:
                registry._output(outer.stat(), target, b"", set())
            self.assertEqual(caught.exception.code, "OUTPUT_INVALID")
            publish.assert_not_called()

    def test_marker_symlink_and_root_symlink(self):
        source = self.app("org.demo")
        source.with_name(".disabled").symlink_to(source)
        self.build()
        row, = self.cli("apps-list", self.output)["entries"]
        self.assertEqual((row["state"], row["reason"]), ("INVALID", "FILE_READ"))
        link = self.base / "alias"
        link.symlink_to(self.apps, target_is_directory=True)
        self.assertEqual(self.cli("apps-index", link, "-o", self.output, status=2)["code"], "IO")

    def test_manifest_size_boundary(self):
        path = self.app("org.demo")
        exact = path.read_bytes().ljust(65536, b" ")
        for data, reason in ((exact, "NONE"), (exact + b"x", "FILE_TOO_LARGE")):
            path.write_bytes(data)
            self.build()
            row, = self.cli("apps-list", self.output)["entries"]
            self.assertEqual(row["reason"], reason)

    def test_output_requires_explicit_leaf(self):
        for suffix in ("/", "/."):
            output = str(self.output) + suffix
            self.assertEqual(self.cli("apps-index", self.apps, "-o", output, status=2)["code"],
                             "OUTPUT_INVALID")
            self.assertFalse(self.output.exists())

    def test_future_before_v1(self):
        self.output.write_bytes(b"PFA\x02")
        self.assertEqual(self.cli("apps-list", self.output, status=1)["code"], "VERSION")
        path = self.app("org.future")
        path.write_bytes(b'{"format_version":2,"future_field":true}')
        self.build()
        entry, = self.cli("apps-list", self.output)["entries"]
        self.assertEqual(entry["reason"], "FORMAT_VERSION_UNSUPPORTED")
