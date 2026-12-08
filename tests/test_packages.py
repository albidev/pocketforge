"""Generate disposable package directories and exercise the real host entry points."""
from contextlib import redirect_stdout
import errno
import hashlib
import io
from itertools import product
import json
import os
from pathlib import Path
import shlex
import shutil
import stat
import subprocess
import sys
import tempfile
import unittest

from unittest import mock

from pocketforge import cli, deploy, packages
from transaction_fsync import atomic, exercise


ID = "org.pocketforge.demo"
MANIFEST = Path(__file__).parent / "fixtures/manifest/valid_minimal.json"


def encoded(value):
    return json.dumps(value, separators=(",", ":")).encode()


def package(path, version="1.0.0", extra=None, edit_manifest=None, *, app_id=ID,
            include_demo=True):
    path.mkdir()
    app = json.loads(MANIFEST.read_bytes())
    app["id"] = app_id
    app["version"] = version
    if edit_manifest:
        app.update(edit_manifest)
    payload = {"manifest.json": encoded(app)}
    if include_demo:
        payload["bin/demo.pfapp"] = b"inert:" + version.encode()
    payload.update(extra or {})
    files = []
    for name, content in sorted(payload.items()):
        leaf = path / name
        leaf.parent.mkdir(parents=True, exist_ok=True)
        leaf.write_bytes(content)
        files.append({"path": name, "size": len(content),
                      "sha256": hashlib.sha256(content).hexdigest(),
                      "mode": "0755" if name == app["entrypoint"] else "0644"})
    record = {"format_version": 1, "id": app_id, "version": version, "files": files}
    (path / "package.json").write_bytes(encoded(record))
    return record


class Fixture(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(dir=os.environ.get("PF_PACKAGE_FIXTURE_DIR"))
        self.addCleanup(temp.cleanup)
        self.base = Path(temp.name).resolve()
        self.src = self.base / "source"
        self.record = package(self.src)

    def rejected(self, code, function, *args, **kwargs):
        with self.assertRaises(deploy.DeployError) as caught:
            function(*args, **kwargs)
        self.assertEqual(code, caught.exception.status)


class PackageFormat(Fixture):
    def setUp(self):
        super().setUp()
        self.target = self.base / "marked"
        self.target.mkdir()
        (self.target / deploy.MARKER).write_bytes(encoded({
            "format_version": 1, "kind": "host-directory", "target_id": "host", "label": "Test",
        }))

    def rejected(self, code, function, source):
        super().rejected(code, function, source)
        before = snapshot(self.base)
        super().rejected(code, packages.install, self.target, "host", source)
        self.assertEqual(before, snapshot(self.base))

    def write(self, record):
        (self.src / "package.json").write_bytes(encoded(record))

    def test_exact_package(self):
        result = packages._load(self.src)
        self.assertEqual(result.record, self.record)
        self.assertEqual(result.payload["bin/demo.pfapp"], b"inert:1.0.0")

    def test_size_and_digest_both_positions(self):
        for index in (0, 1):
            for field, value in (("size", self.record["files"][index]["size"] + 1),
                                 ("sha256", "0" * 64)):
                with self.subTest(index=index, field=field):
                    row = self.record["files"][index]
                    original = row[field]
                    row[field] = value
                    self.write(self.record)
                    self.rejected("CHECKSUM_MISMATCH", packages._load, self.src)
                    row[field] = original

    def test_row_grammar_both_positions(self):
        for index in (0, 1):
            for field, value in (("path", ""), ("path", "../bad"), ("path", "\ud800"),
                                 ("mode", "0777"), ("sha256", "a" * 63), ("sha256", "a" * 65),
                                 ("mode", 493), ("sha256", "x" * 64), ("size", True),
                                 ("size", -1), ("extra", None)):
                with self.subTest(index=index, field=field):
                    copy = json.loads(encoded(self.record))
                    copy["files"][index][field] = value
                    self.write(copy)
                    self.rejected("PACKAGE_INVALID", packages._load, self.src)

    def test_v1_required_fields(self):
        for row in (None, 0, 1):
            for change in ("missing", "extra"):
                with self.subTest(row=row, change=change):
                    record = json.loads(encoded(self.record))
                    obj = record if row is None else record["files"][row]
                    if change == "missing":
                        del obj["id" if row is None else "size"]
                    else:
                        obj["extra"] = 1
                    self.write(record)
                    self.rejected("PACKAGE_INVALID", packages._load, self.src)

    def test_inventory(self):
        for name in ("extra", "dir", "link", "fifo"):
            leaf = self.src / name
            if name == "dir":
                leaf.mkdir()
            elif name == "link":
                leaf.symlink_to(self.src)
            elif name == "fifo":
                os.mkfifo(leaf)
            else:
                leaf.write_bytes(b"extra")
            self.rejected("PACKAGE_INVALID", packages._load, self.src)
            if name == "dir":
                leaf.rmdir()
            else:
                leaf.unlink()
        (self.src / "bin/demo.pfapp").unlink()
        self.rejected("PACKAGE_INVALID", packages._load, self.src)
        os.mkfifo(self.src / "bin/demo.pfapp")
        self.rejected("PACKAGE_INVALID", packages._load, self.src)

    def test_reserved_alias_and_order(self):
        for name in ("../escape", "/abs", "PACKAGE.JSON", ".Disabled", "Manifest.JSON",
                     "manifest.json/sub", "e\u0301"):
            copy = json.loads(encoded(self.record))
            copy["files"][0]["path"] = name
            self.write(copy)
            self.rejected("PACKAGE_INVALID", packages._load, self.src)
        self.record["files"].reverse()
        self.write(self.record)
        self.rejected("PACKAGE_INVALID", packages._load, self.src)

    def test_manifest_binding_and_references(self):
        for edit in ({"id": "other.app"}, {"version": "2.0.0"}, {"id": "../bad"},
                     {"entrypoint": "absent"}, {"assets": {"icon": "absent"}}):
            with self.subTest(edit=edit):
                folder = self.base / str(len(list(self.base.iterdir())))
                package(folder, edit_manifest=edit)
                self.rejected("PACKAGE_INVALID", packages._load, folder)

    def test_descriptor_envelope(self):
        leaf = self.src / "package.json"
        for raw in (b'{"format_version":2}', b'{"bad":[],"format_version":' + b"9" * 5000 + b'}'):
            leaf.write_bytes(raw)
            self.rejected("FORMAT_VERSION_UNSUPPORTED", packages._load, self.src)
        for raw in (b'', b'{"format_version":}', encoded(self.record | {"format_version": 0}),
                    b'{"format_version":true}', b'{"format_version":1,"format_version":1}',
                    b'{"x":NaN}', b'\xff', b'[]', b'{"n":12345678901}'):
            leaf.write_bytes(raw)
            self.rejected("PACKAGE_INVALID", packages._load, self.src)
        blob = encoded(self.record).ljust(deploy.MAX_JSON_BYTES, b" ")
        leaf.write_bytes(blob)
        packages._load(self.src)
        leaf.write_bytes(blob + b" ")
        self.rejected("PACKAGE_INVALID", packages._load, self.src)

    def test_count_bound(self):
        self.write(self.record | {"files": []})
        self.rejected("PACKAGE_INVALID", packages._load, self.src)
        for count in (128, 129):
            root = self.base / str(count)
            package(root, extra={str(i): b"x" for i in range(count - 2)})
            if count == 128:
                packages._load(root)
            else:
                self.rejected("PACKAGE_INVALID", packages._load, root)

    def test_utf8_path_bound(self):
        for length in (256, 257):
            root = self.base / str(length)
            name = "dir/" + "é" * 120 + "x" * (length - 244)
            package(root, extra={name: b"x"})
            if length == 256:
                packages._load(root)
            else:
                self.rejected("PACKAGE_INVALID", packages._load, root)

    def test_file_bound(self):
        for size in (8 << 20, (8 << 20) + 1):
            root = self.base / str(size)
            package(root, extra={"file": b"x" * size})
            if size == 8 << 20:
                packages._load(root)
            else:
                self.rejected("PACKAGE_INVALID", packages._load, root)

    def test_total_bound(self):
        existing = sum(row["size"] for row in self.record["files"])
        for over in (0, 1):
            root = self.base / str(over)
            chunk = b"x" * (8 << 20)
            package(root, extra={"a": chunk, "b": chunk, "c": chunk,
                                 "d": chunk[:len(chunk) - existing + over]})
            if over:
                self.rejected("PACKAGE_INVALID", packages._load, root)
            else:
                packages._load(root)


def snapshot(root):
    tree = {}
    for path in [root, *root.rglob("*")]:
        info = path.lstat()
        tree[str(path.relative_to(root))] = (
            info.st_ino, info.st_mtime_ns, info.st_mode,
            path.read_bytes() if stat.S_ISREG(info.st_mode) else None)
    return tree


def command(*args):
    with redirect_stdout(io.StringIO()) as output:
        status = cli.main(list(map(str, args)))
    return status, json.loads(output.getvalue())


class Transactions(Fixture):
    def setUp(self):
        super().setUp()
        self.select_target("target")
        self.update = self.base / "update"
        package(self.update, "2.0.0")

    def select_target(self, name):
        self.target = self.base / name
        self.target.mkdir()
        self.marker = self.target / deploy.MARKER
        self.marker.write_bytes(encoded({"format_version": 1, "kind": "host-directory",
                                         "target_id": "host", "label": "Synthetic"}))
        self.save = self.target / "data/apps" / ID / "save"
        self.save.parent.mkdir(parents=True)
        self.save.write_bytes(b"persist")
        self.opts = ["--target", self.target, "--target-id", "host"]
        self.live = self.target / "packages" / ID

    def do(self, verb, *args):
        return command("apps-" + verb, *self.opts, *args)

    def success(self, verb, *args):
        status, result = self.do(verb, *args)
        self.assertEqual(0, status, result)
        return result["status"]

    def indexed(self):
        output = self.base / "index"
        status, report = command("apps-index", self.live.parent, "-o", output)
        self.assertEqual(0, status, report)
        return [(row["id"], row["version"], row["state"])
                for row in command("apps-list", output)[1]["entries"]]

    def error(self, code, verb, *args, preflight=True):
        before = snapshot(self.base) if preflight else None
        status, result = self.do(verb, *args)
        self.assertEqual(2, status, result)
        self.assertEqual(code, result["code"])
        if preflight:
            self.assertEqual(before, snapshot(self.base))

    def test_explicit_target_all_commands(self):
        for verb, arguments in (("install", [self.src]), ("remove", [ID]),
                                ("rollback", [ID]), ("recover", [])):
            with self.subTest(verb=verb):
                self.assertEqual(command("apps-" + verb)[1]["code"], "USAGE_INVALID")
                self.error("TARGET_MISMATCH", verb, *arguments, "--target-id", "other")
                with mock.patch.object(deploy, "REMOVABLE_ROOTS", (self.base,)):
                    self.error("TARGET_MOUNT", verb, *arguments)
                with mock.patch.object(deploy, "_protected_identities",
                                       return_value={deploy._identity(self.base)}):
                    self.error("TARGET_MOUNT", verb, *arguments)
                self.marker.rename(self.base / "marker")
                self.error("TARGET_MARKER", verb, *arguments)
                (self.base / "marker").rename(self.marker)

    def test_target_kinds_and_types(self):
        for code, args in (("TARGET_INVALID", ["--target", ""]),
                           ("TARGET_TYPE", ["--target", self.marker]),
                           ("TARGET_ID", ["--target-id", "/"])):
            self.error(code, "recover", *args)
        link = self.base / "link"
        link.symlink_to(self.target)
        self.error("TARGET_SYMLINK", "recover", "--target", link)
        marker = json.loads(self.marker.read_bytes())
        for kind, code in (("stock", "TARGET_PROTECTED"), ("unknown", "TARGET_KIND")):
            marker["kind"] = kind
            self.marker.write_bytes(encoded(marker))
            self.error(code, "recover")

    def test_target_and_source_are_disjoint(self):
        for path in (self.base, self.target, self.save.parent, "", self.base / "absent"):
            self.error("SOURCE_INVALID", "install", path)
        self.src.rename(self.base / "real")
        self.src.symlink_to(self.base / "real")
        self.error("SOURCE_INVALID", "install", self.src)

    def test_dry_runs_and_invalid_bytes_write_nothing(self):
        tree = snapshot(self.target)
        self.assertEqual("DRY_RUN", self.success("install", self.src, "--dry-run"))
        self.assertEqual(tree, snapshot(self.target))
        (self.src / "manifest.json").write_bytes(b"broken")
        self.error("CHECKSUM_MISMATCH", "install", self.src)
        self.assertEqual(tree, snapshot(self.target))
        self.success("install", self.update)
        tree = snapshot(self.target)
        self.assertEqual("DRY_RUN", self.success("remove", ID, "--purge-data", "--dry-run"))
        self.assertEqual(tree, snapshot(self.target))

    def test_install_single_record(self):
        source = self.base / "one"
        record = package(source, "0.0.0", app_id="a.b", include_demo=False,
                         edit_manifest={"name": "x", "entrypoint": "manifest.json"})
        self.assertEqual(["manifest.json"], [row["path"] for row in record["files"]])
        descriptor = source / "package.json"
        raw = descriptor.read_bytes()
        self.assertEqual(185, len(raw))
        descriptor.write_bytes(raw[:-1])
        self.error("PACKAGE_INVALID", "install", source)
        descriptor.write_bytes(raw)
        self.assertEqual("INSTALLED", self.success("install", source))
        live = self.live.parent / "a.b"
        self.assertEqual({"manifest.json", "package.json"}, {p.name for p in live.iterdir()})
        for name, mode in (("manifest.json", 0o755), ("package.json", 0o644)):
            self.assertEqual((source / name).read_bytes(), (live / name).read_bytes())
            self.assertEqual(mode, stat.S_IMODE((live / name).stat().st_mode))
        self.assertEqual([("a.b", "0.0.0", "OK")], self.indexed())

    def test_install_empty_payload(self):
        # The shortest legal manifest names a one-byte entrypoint and has no optional fields.
        for name, total in (("", 192), ("x", 193)):
            source = self.base / str(total)
            record = package(source, "0.0.0", {"x": b""}, app_id="a.b", include_demo=False,
                             edit_manifest={"name": name, "entrypoint": "x"})
            self.assertEqual(total, sum(row["size"] for row in record["files"]))
            if not name:
                self.error("PACKAGE_INVALID", "install", source)
                continue
            self.assertEqual("INSTALLED", self.success("install", source))
            leaf = self.live.parent / "a.b" / "x"
            self.assertEqual(b"", leaf.read_bytes())
            self.assertEqual(0o755, stat.S_IMODE(leaf.stat().st_mode))
            self.assertEqual([("a.b", "0.0.0", "OK")], self.indexed())

    def test_update_rollback_remove_and_purge(self):
        self.assertEqual("INSTALLED", self.success("install", self.src))
        self.assertEqual(0o755, stat.S_IMODE((self.live / "bin/demo.pfapp").stat().st_mode))
        self.assertEqual(0o644, stat.S_IMODE((self.live / "manifest.json").stat().st_mode))
        self.assertEqual("UPDATED", self.success("install", self.update))
        self.assertEqual("ROLLED_BACK", self.success("rollback", ID))
        self.assertEqual([(ID, "1.0.0", "OK")], self.indexed())
        self.assertEqual(b"inert:1.0.0", (self.live / "bin/demo.pfapp").read_bytes())
        self.assertEqual("REMOVED", self.success("remove", ID))
        self.assertEqual([], self.indexed())
        self.assertTrue(self.save.is_file())
        self.assertEqual(b"persist", self.save.read_bytes())
        self.success("rollback", ID)
        self.assertEqual([(ID, "1.0.0", "OK")], self.indexed())
        neighbor = self.save.parent.parent / "other.app"
        neighbor.mkdir()
        self.success("remove", ID, "--purge-data")
        self.assertFalse(self.save.parent.exists())
        self.assertTrue(neighbor.is_dir())

    def test_semver_order_and_noop(self):
        versions = ["1.0.0-alpha", "1.0.0-alpha.2", "1.0.0-alpha.10", "1.0.0-alpha.a",
                    "1.0.0-beta", "1.0.0", "1.0.10", "1.10.0", "10.0.0"]
        for version in versions:
            folder = self.base / version
            package(folder, version)
            self.success("install", folder)
        tree = snapshot(self.target)
        folder = self.base / "build"
        package(folder, "10.0.0+build")
        self.assertEqual("ALREADY_INSTALLED", self.success("install", folder))
        self.error("DOWNGRADE_REFUSED", "install", self.src)
        self.assertEqual(tree, snapshot(self.target))
        self.success("install", self.src, "--allow-downgrade")
        self.assertEqual([(ID, "1.0.0", "OK")], self.indexed())

    def test_invalid_state_and_ids(self):
        for verb in ("remove", "rollback"):
            for name in ("../escape", "con.app", "a" * 64 + ".demo", "\ud800"):
                self.error("APP_ID_INVALID", verb, name)
        self.error("NOT_INSTALLED", "remove", ID)
        self.error("NO_BACKUP", "rollback", ID)
        self.assertEqual("NOTHING_TO_RECOVER", self.success("recover"))
        self.live.parent.symlink_to(self.base)
        self.error("STATE_INVALID", "install", self.src)
        self.live.parent.unlink()
        self.success("install", self.src)
        (self.live / "bin/demo.pfapp").chmod(0o644)
        self.error("STATE_INVALID", "install", self.update)

    def test_purge_refuses_data_symlink(self):
        self.success("install", self.src)
        original = self.base / "saved"
        self.save.parent.rename(original)
        self.save.parent.symlink_to(original)
        self.error("STATE_INVALID", "remove", ID, "--purge-data")
        self.assertTrue(self.live.is_dir())
        self.assertEqual(b"persist", (original / "save").read_bytes())

    def assert_generation(self, path, version, files=None):
        if version is None:
            self.assertFalse(os.path.lexists(path), path)
            return
        source = {"1.0.0": self.src, "2.0.0": self.update}[version]
        modes = {"package.json": 0o644, "manifest.json": 0o644, "bin/demo.pfapp": 0o755}
        names = set(modes) if files is None else set(files)
        entries = names | {"bin"} if "bin/demo.pfapp" in names else names
        self.assertEqual(entries, {p.relative_to(path).as_posix() for p in path.rglob("*")})
        self.assertEqual(0o700, stat.S_IMODE(path.stat().st_mode))
        for name in entries:
            leaf = path / name
            if name == "bin":
                self.assertEqual(0o700, stat.S_IMODE(leaf.stat().st_mode))
            else:
                self.assertEqual((source / name).read_bytes(), leaf.read_bytes(), leaf)
                self.assertEqual(modes[name], stat.S_IMODE(leaf.stat().st_mode), leaf)

    def assert_package_state(self, live, backup, *, purged=False, hidden=()):
        previous = "." + ID + ".previous"
        self.assert_generation(self.live, live)
        self.assert_generation(self.live.parent / previous, backup)
        expected = set(hidden)
        if backup:
            expected.add(previous)
        actual = {p.name for p in self.live.parent.iterdir() if p.name.startswith(".")}
        self.assertEqual(expected, actual)
        self.assertEqual([(ID, live, "OK")] if live else [], self.indexed())
        if purged:
            self.assertFalse(self.save.parent.exists())
        else:
            self.assertEqual(b"persist", self.save.read_bytes())

    def test_all_crash_seams(self):
        self.success("install", self.src)
        saved = self.base / "baseline"
        shutil.copytree(self.target, saved)
        total = 0
        one, two = "1.0.0", "2.0.0"
        cases = (("update", one, None, two), ("rollback", two, one, one),
                 ("remove", one, None, None), ("purge", two, one, None),
                 ("first", None, None, two), ("restore", None, two, two))
        for verb, old, prior, new in cases:
            if verb in ("rollback", "purge", "restore"):
                self.success("install", self.update)
            if verb in ("first", "restore"):
                self.success("remove", ID)
            if verb == "first":
                shutil.rmtree(self.live.parent)
            baseline = self.base / ("base-" + verb)
            shutil.copytree(self.target, baseline)

            def run(hook):
                events_seen = []

                def observe(label):
                    events_seen.append(label)
                    hook(label)

                def sync(path):
                    if path == self.save.parent.parent:
                        observe("sync:purge")
                    else:
                        self.assertEqual(self.live.parent, path)
                        if (path / packages.JOURNAL).exists():
                            observe("sync:" + events_seen[-1])
                        else:
                            observe("sync:forgotten")
                    deploy._fsync_dir(path)

                options = {"hook": observe, "sync_dir": sync}
                args = (self.target, "host")
                if verb in ("first", "update"):
                    return packages.install(*args, self.update, **options)
                if verb in ("rollback", "restore"):
                    return packages.rollback(*args, ID, **options)
                return packages.remove(*args, ID, purge_data=verb == "purge", **options)

            events = []
            run(events.append)
            expected = ["staging:before", "staging"]
            if verb in ("update", "first", "restore", "rollback"):
                expected.extend(("file:bin/demo.pfapp", "file:manifest.json"))
            expected.extend(("ready:before", "ready", "sync:ready", "activated",
                             "committed:before", "committed"))
            if verb in ("rollback", "purge", "restore"):
                expected.extend(("sync:committed", "prior_retired"))
            if verb not in ("first", "restore"):
                expected.extend(("sync:" + expected[-1], "backup_saved"))
            if verb == "purge":
                expected.extend(("sync:purge", "purged"))
            expected.extend(("sync:forgotten", "finished"))
            self.assertEqual(expected, events)
            total += len(events)
            faults = [(event, RuntimeError) for event in events]
            faults.extend((event, OSError) for event in events if event.startswith("sync:"))
            for event, fault in faults:
                with self.subTest(verb=verb, event=event, fault=fault.__name__):
                    shutil.rmtree(self.target)
                    shutil.copytree(baseline, self.target)

                    def crash(name):
                        if name == event:
                            if fault is OSError:
                                raise OSError(errno.EIO, event)
                            raise RuntimeError("interruption")

                    if fault is OSError:
                        self.rejected("IO_ERROR", run, crash)
                    else:
                        with self.assertRaisesRegex(RuntimeError, "interruption"):
                            run(crash)
                    reached = set(expected[:expected.index(event) + 1])
                    active = "sync:ready" in reached
                    retired = prior and "sync:committed" in reached
                    save_point = "sync:prior_retired" if prior else "sync:committed"
                    saved_old = old is not None and save_point in reached
                    previous = None if retired else prior
                    if saved_old:
                        previous = old
                    live = new if active else old
                    hidden = set()
                    if event not in ("staging:before", "sync:forgotten", "finished"):
                        hidden.add(packages.JOURNAL)
                        journal = json.loads((self.live.parent / packages.JOURNAL).read_bytes())
                        stage = "." + journal["transaction"]
                        if active and old and not saved_old:
                            hidden.add(stage)
                            self.assert_generation(self.live.parent / stage, old)
                        elif not active and "file:bin/demo.pfapp" in reached:
                            hidden.add(stage)
                            files = [e[5:] for e in reached if e.startswith("file:")]
                            if "ready:before" in reached:
                                files.append("package.json")
                            self.assert_generation(self.live.parent / stage, new, files)
                        if retired and "sync:purge" not in reached:
                            name = ".retired-" + journal["transaction"]
                            hidden.add(name)
                            self.assert_generation(self.live.parent / name, prior)
                        self.error("RECOVERY_REQUIRED", "install", self.update, "--dry-run")
                    self.assert_package_state(live, previous, hidden=hidden,
                                              purged="sync:purge" in reached)
                    self.success("recover")
                    self.assertEqual("NOTHING_TO_RECOVER", self.success("recover"))
                    self.assert_package_state(live, old if active else prior,
                                              purged=verb == "purge" and active)
            shutil.rmtree(self.target)
            shutil.copytree(saved, self.target)
        print(f"Package interruptions: {total} transaction seams across six operations")

    def test_refused_exchange_and_busy_target(self):
        self.success("install", self.src)
        with mock.patch.object(packages, "_exchange", side_effect=OSError("unsupported")):
            self.error("IO_ERROR", "install", self.update, preflight=False)
        self.success("recover")
        self.assertEqual([(ID, "1.0.0", "OK")], self.indexed())
        with packages._locked(self.target, "host"):
            self.error("TARGET_BUSY", "remove", ID)

    def test_corrupt_journal(self):
        self.success("install", self.src)

        def stop(phase):
            if phase == "ready":
                raise RuntimeError("stop")

        with self.assertRaises(RuntimeError):
            packages.install(self.target, "host", self.update, hook=stop)
        for verb, args in (("install", [self.src]), ("remove", [ID]), ("rollback", [ID])):
            self.error("RECOVERY_REQUIRED", verb, *args)
        journal = self.live.parent / packages.JOURNAL
        original = json.loads(journal.read_bytes())
        tx = original["transaction"]
        self.assertEqual(32, len(tx.removeprefix("g-")))
        self.assertEqual(original, packages._journal(self.live.parent, "host"))
        for changes in ({"transaction": tx[:-1]}, {"transaction": tx + "0"},
                        {"id": "../escape"}, {"target_id": "wrong"}, {"state": ["ready"]},
                        {"transaction": "../bad"}, {"old": True}, {"extra": 1},
                        {"purge": True}, {"format_version": True}):
            journal.write_bytes(encoded(original | changes))
            tree = snapshot(self.target)
            self.error("STATE_INVALID", "recover")
            self.assertEqual(tree, snapshot(self.target))
        missing = dict(original)
        del missing["prior"]
        journal.write_bytes(encoded(missing))
        self.rejected("STATE_INVALID", packages._journal, self.live.parent, "host")
        for key in ("old", "new", "prior"):
            for width in (63, 65):
                journal.write_bytes(encoded(original | {key: "a" * width}))
                self.rejected("STATE_INVALID", packages._journal, self.live.parent, "host")
        journal.write_bytes(encoded(original))
        self.success("recover")

    def test_recover_preserves_unexpected_backup(self):
        third = self.base / "new"
        package(third, "3.0.0")
        phases = (("ready", "activated"), ("committed", "committed"))
        for (phase, event), role, damage in product(
                phases, ("displaced", "retained"), ("extra-file", "descriptor-mode")):
            with self.subTest(phase=phase, role=role, damage=damage):
                self.select_target(f"{phase}-{role}-{damage}")
                self.success("install", self.src)
                self.success("install", self.update)

                def crash(name):
                    if name == event:
                        raise RuntimeError("interruption")

                with self.assertRaisesRegex(RuntimeError, "interruption"):
                    packages.install(self.target, "host", third, hook=crash)
                root = self.live.parent
                journal = json.loads((root / packages.JOURNAL).read_bytes())
                self.assertEqual(phase, journal["state"])
                displaced = root / ("." + journal["transaction"])
                retained = root / ("." + ID + ".previous")
                self.assert_generation(displaced, "2.0.0")
                self.assert_generation(retained, "1.0.0")
                generation = displaced if role == "displaced" else retained
                if damage == "extra-file":
                    protected = generation / "unexpected"
                    protected.write_bytes(b"keep")
                else:
                    (generation / "package.json").chmod(0o600)

                active = [(ID, "3.0.0", "OK")]
                self.assertEqual(active, self.indexed())
                # error() snapshots the journal, all three generations, index and save.
                self.error("STATE_INVALID", "recover")
                self.assertEqual(active, self.indexed())
                self.assertEqual(b"persist", self.save.read_bytes())

                if damage == "extra-file":
                    self.assertTrue(protected.is_file())
                    self.assertEqual(b"keep", protected.read_bytes())
                    protected.unlink()
                else:
                    (generation / "package.json").chmod(0o644)
                self.assertEqual("RECOVERED", self.success("recover"))
                self.assertEqual("ROLLED_BACK", self.success("rollback", ID))
                self.assertEqual([(ID, "2.0.0", "OK")], self.indexed())

    def test_interrupted_recovery(self):
        self.success("install", self.src)

        def stop(label):
            def crash(event):
                if event == label:
                    raise RuntimeError("stop")
            return crash

        with self.assertRaises(RuntimeError):
            packages.install(self.target, "host", self.update, hook=stop("activated"))
        saved = self.base / "saved"
        shutil.copytree(self.target, saved)
        events = []
        def recover(hook):
            def sync(path):
                self.assertEqual(self.live.parent, path)
                hook("backup:before-sync" if (path / packages.JOURNAL).exists() else "forgotten")
                deploy._fsync_dir(path)
            packages.recover(self.target, "host", hook=hook, sync_dir=sync)

        recover(events.append)
        self.assertEqual(["committed:before", "committed", "backup:before-sync", "backup_saved",
                          "forgotten", "finished"], events)
        print(f"Package interruptions: {len(events)} additional recovery seams")
        for event in events:
            with self.subTest(event=event):
                shutil.rmtree(self.target)
                shutil.copytree(saved, self.target)
                with self.assertRaises(RuntimeError):
                    recover(stop(event))
                hidden = set()
                if event not in ("forgotten", "finished"):
                    hidden.add(packages.JOURNAL)
                previous = "1.0.0"
                if event in ("committed:before", "committed"):
                    journal = json.loads((self.live.parent / packages.JOURNAL).read_bytes())
                    name = "." + journal["transaction"]
                    hidden.add(name)
                    self.assert_generation(self.live.parent / name, "1.0.0")
                    previous = None
                self.assert_package_state("2.0.0", previous, hidden=hidden)
                self.success("recover")
                self.assert_package_state("2.0.0", "1.0.0")
                self.assertEqual([(ID, "2.0.0", "OK")], self.indexed())
                self.success("rollback", ID)
                self.assert_package_state("1.0.0", "2.0.0")
                self.assertEqual([(ID, "1.0.0", "OK")], self.indexed())
                self.assertEqual(b"persist", self.save.read_bytes())

    def test_live_digest_by_journal_phase(self):
        self.success("install", self.src)

        def stop(event):
            if event == "ready":
                raise RuntimeError("stop")

        with self.assertRaises(RuntimeError):
            packages.install(self.target, "host", self.update, hook=stop)
        saved = self.base / "saved"
        shutil.copytree(self.target, saved)
        other = self.base / "third"
        package(other, "3.0.0")
        cases = 0
        for phase in ("staging", "ready", "committed"):
            for live in ("old", "new", "foreign"):
                with self.subTest(phase=phase, live=live):
                    shutil.rmtree(self.target)
                    shutil.copytree(saved, self.target)
                    journal = self.live.parent / packages.JOURNAL
                    record = json.loads(journal.read_bytes())
                    journal.write_bytes(encoded(record | {"state": phase}))
                    stage = self.live.parent / ("." + record["transaction"])
                    if live == "new":
                        packages._exchange(self.live, stage)
                    elif live == "foreign":
                        shutil.rmtree(self.live)
                        shutil.copytree(other, self.live)
                        (self.live / "bin/demo.pfapp").chmod(0o755)
                    accepted = ((phase in ("staging", "ready") and live == "old")
                                or (phase in ("ready", "committed") and live == "new"))
                    if accepted:
                        self.success("recover")
                        version = "1.0.0" if live == "old" else "2.0.0"
                        self.assertEqual([(ID, version, "OK")], self.indexed())
                    else:
                        tree = snapshot(self.target)
                        self.error("STATE_INVALID", "recover")
                        self.assertEqual(tree, snapshot(self.target))
                    cases += 1
        self.assertEqual(9, cases)
        print(f"Package recovery: {cases}/9 journal phase x visible generation pairs")

    def test_all_entry_points_under_lock(self):
        calls = (("install", [self.src]), ("install", [self.src, "--dry-run"]),
                 ("remove", [ID]), ("remove", [ID, "--dry-run"]), ("rollback", [ID]),
                 ("recover", []))
        with packages._locked(self.target, "host"):
            for verb, args in calls:
                with self.subTest(verb=verb, args=args):
                    self.error("TARGET_BUSY", verb, *args)

    def test_full_snapshot_precedes_staging(self):
        def change_source(event):
            if event == "staging":
                (self.src / "bin/demo.pfapp").write_bytes(b"changed")
        packages.install(self.target, "host", self.src, hook=change_source)
        self.assertEqual(b"inert:1.0.0", (self.live / "bin/demo.pfapp").read_bytes())

    def test_reverify_staged_generation(self):
        self.success("install", self.src)

        def corrupt(event):
            if event == "file:manifest.json":
                self.assertEqual(1, len(list(self.live.parent.glob(".g-*"))))
                stage = next(self.live.parent.glob(".g-*"))
                (stage / "bin/demo.pfapp").write_bytes(b"corrupt")
        self.rejected("STATE_INVALID", packages.install, self.target, "host", self.update,
                      hook=corrupt)
        self.success("recover")
        self.assertEqual([(ID, "1.0.0", "OK")], self.indexed())

    def test_installed_input_alias(self):
        self.success("install", self.src)
        for dry in ([], ["--dry-run"]):
            leaf = self.update / "bin/demo.pfapp"
            leaf.unlink()
            os.link(self.live / "bin/demo.pfapp", leaf)
            descriptor = self.update / "package.json"
            record = json.loads(descriptor.read_bytes())
            digest = hashlib.sha256(leaf.read_bytes()).hexdigest()
            record["files"][0].update(size=leaf.stat().st_size, sha256=digest)
            descriptor.write_bytes(encoded(record))
            tree = snapshot(self.target)
            self.error("SOURCE_INVALID", "install", self.update, *dry)
            self.assertEqual(tree, snapshot(self.target))

    def test_index_capacity_and_spelling(self):
        self.live.parent.mkdir()
        alias = self.live.parent / ID.upper()
        alias.mkdir()
        self.error("STATE_INVALID", "install", self.src)
        alias.rmdir()
        for index in range(127):
            (self.live.parent / f"slot.{index}").mkdir()
        self.success("install", self.src)
        self.success("install", self.update)
        second = self.base / "second"
        record = package(second, edit_manifest={"id": "second.app"})
        record["id"] = "second.app"
        (second / "package.json").write_bytes(encoded(record))
        self.error("REGISTRY_FULL", "install", second)
        self.assertFalse((self.live.parent / "second.app").exists())

    def test_only_literal_purge_authorizes_data_removal(self):
        self.success("install", self.src)
        for flag in (1, "false", None):
            before = snapshot(self.target)
            self.rejected("USAGE_INVALID", packages.remove, self.target, "host", ID,
                          purge_data=flag)
            self.assertEqual(before, snapshot(self.target))
            self.assertTrue(self.live.is_dir())
            self.assertEqual(b"persist", self.save.read_bytes())

    def test_notification_returns_are_ignored(self):
        for version, value in enumerate((None, False, True, 0, 1, -999, object())):
            folder = self.base / str(version)
            package(folder, f"{version}.0.0")
            def sync(path):
                deploy._fsync_dir(path)
                return value

            result = packages.install(self.target, "host", folder,
                                      hook=lambda event: value, sync_dir=sync)
            self.assertEqual("UPDATED" if version else "INSTALLED", result["status"])
        self.assertEqual(sorted([ID, "." + ID + ".previous"]),
                         sorted(path.name for path in self.live.parent.iterdir()))

    def test_restrictive_umask(self):
        mask = os.umask(0o777)
        try:
            self.success("install", self.src)
        finally:
            os.umask(mask)
            # Restore traversal even when testing a broken directory creator.
            for parent, directories, _ in os.walk(self.target):
                for name in directories:
                    (Path(parent) / name).chmod(0o700)
        self.assertEqual([(ID, "1.0.0", "OK")], self.indexed())

    def test_metadata_special_files_and_linked_subtree(self):
        for name in ("package.json", "manifest.json", "bin/demo.pfapp"):
            leaf = self.src / name
            original = self.base / "original"
            leaf.rename(original)
            for fifo in (False, True):
                if fifo:
                    os.mkfifo(leaf)
                else:
                    leaf.symlink_to(original)
                self.error("PACKAGE_INVALID", "install", self.src)
                leaf.unlink()
            original.rename(leaf)
        (self.src / "bin").rename(self.base / "external")
        (self.src / "bin").symlink_to(self.base / "external")
        self.error("PACKAGE_INVALID", "install", self.src)
        self.assertFalse(self.live.parent.exists())

    def test_disabled_marker_and_manifest_required(self):
        folder = self.base / "disabled"
        package(folder, extra={".disabled": b""})
        self.error("PACKAGE_INVALID", "install", folder)
        (self.src / "manifest.json").unlink()
        self.record["files"] = self.record["files"][:1]
        (self.src / "package.json").write_bytes(encoded(self.record))
        self.error("PACKAGE_INVALID", "install", self.src)

    def test_inert_payload_and_ascii_json(self):
        folder = self.base / "scripts"
        sentinel = self.base / "executed"
        script = ("#!/bin/sh\ntouch " + shlex.quote(str(sentinel)) + "\n").encode()
        record = package(folder, extra={"install.sh": script, "bin/demo.pfapp": script})
        for row in record["files"]:
            if row["path"] == "install.sh":
                row["mode"] = "0755"
        (folder / "package.json").write_bytes(encoded(record))
        self.success("install", folder)
        self.success("remove", ID)
        self.success("rollback", ID)
        self.assertFalse(sentinel.exists())
        with redirect_stdout(io.StringIO()) as output:
            rc = cli.main(["apps-install", "--target", str(self.target), "--target-id", "host",
                           str(self.base / "\udcff")])
        self.assertEqual(rc, 2)
        self.assertTrue(output.getvalue().isascii())
        self.assertEqual(json.loads(output.getvalue())["code"], "SOURCE_INVALID")

    def test_public_directory_at_every_rename(self):
        self.success("install", self.src)
        observed = set()
        old_inode = self.live.stat().st_ino

        def observe(function):
            def rename(*args, **kwargs):
                result = function(*args, **kwargs)
                self.assertTrue(self.live.is_dir(), "public package absent after a rename")
                version = json.loads((self.live / "manifest.json").read_bytes())["version"]
                self.assertEqual(b"inert:" + version.encode(),
                                 (self.live / "bin/demo.pfapp").read_bytes())
                observed.add(version)
                return result
            return rename

        with (mock.patch.object(os, "rename", observe(os.rename)),
              mock.patch.object(os, "replace", observe(os.replace)),
              mock.patch.object(packages, "_exchange", observe(packages._exchange))):
            self.success("install", self.update)
        self.assertEqual({"1.0.0", "2.0.0"}, observed)
        self.assertEqual(old_inode, (self.live.parent / ("." + ID + ".previous")).stat().st_ino)

    def test_first_install_directory_sync_order(self):
        root = self.live.parent
        events = []
        fsync = os.fsync

        def observe(fd):
            fsync(fd)
            info = os.fstat(fd)
            if os.path.samestat(info, self.target.stat()):
                events.append("target")
            elif root.exists() and os.path.samestat(info, root.stat()):
                events.append("packages")

        def journal(event):
            if event == "staging:before":
                self.assertEqual(["packages", "target"], events)
                events.append("journal")

        with mock.patch.object(os, "fsync", observe):
            packages.install(self.target, "host", self.src, hook=journal)
        self.assertIn("journal", events)

    def test_retry_syncs_published_root_before_journal(self):
        root = self.live.parent
        fsync = os.fsync
        events = []

        def fail_target(fd):
            if os.path.samestat(os.fstat(fd), self.target.stat()):
                self.assertTrue(root.is_dir())
                raise OSError(errno.EIO, "target sync failed")
            fsync(fd)

        with mock.patch.object(os, "fsync", fail_target):
            self.error("IO_ERROR", "install", self.src, preflight=False)
            self.assertEqual([], list(root.iterdir()))
            self.error("IO_ERROR", "install", self.src, preflight=False)
            self.assertEqual([], list(root.iterdir()))
            self.assertEqual(b"persist", self.save.read_bytes())

        def observe(fd):
            fsync(fd)
            if os.path.samestat(os.fstat(fd), self.target.stat()):
                events.append("synced target")

        def journal(event):
            if event == "staging:before":
                events.append("journal")

        with mock.patch.object(os, "fsync", observe):
            result = packages.install(self.target, "host", self.src, hook=journal)
        self.assertEqual(["synced target", "journal"], events)
        self.assertEqual("INSTALLED", result["status"])
        self.assert_package_state("1.0.0", None)

    def test_staged_file_mode_sync_failure(self):
        files = ["bin/demo.pfapp", "manifest.json", "package.json"]
        for index, name in enumerate(files):
            with self.subTest(path=name):
                self.select_target("mode-" + str(index))
                root = self.live.parent
                fsync = os.fsync

                def fail_mode_sync(fd):
                    info = os.fstat(fd)
                    if stat.S_ISREG(info.st_mode):
                        for stage in root.glob(".g-*"):
                            leaf = stage / name
                            if leaf.exists() and os.path.samestat(info, leaf.stat()):
                                raise OSError(errno.EIO, "staged file sync failed")
                    fsync(fd)

                with mock.patch.object(os, "fsync", fail_mode_sync):
                    self.error("IO_ERROR", "install", self.src, preflight=False)
                journal = json.loads((root / packages.JOURNAL).read_bytes())
                self.assertEqual("staging", journal["state"])
                stage = "." + journal["transaction"]
                self.assert_generation(root / stage, "1.0.0", files=files[:index + 1])
                self.assert_package_state(None, None, hidden=(packages.JOURNAL, stage))
                self.assertEqual("RECOVERED", self.success("recover"))
                self.assert_package_state(None, None)
                self.assertEqual("INSTALLED", self.success("install", self.src))
                self.assert_package_state("1.0.0", None)

    def test_discard_parent_sync_failure(self):
        for caller in ("purge", "retired", "aborted"):
            with self.subTest(caller=caller):
                self.select_target(caller)
                neighbor = self.save.parent.parent / "other.app"
                neighbor.mkdir()
                (neighbor / "save").write_bytes(b"other save")
                self.success("install", self.src)
                self.success("install", self.update)
                root = self.live.parent
                aborted = caller == "aborted"
                purge = caller == "purge"

                def stop(event):
                    if event == ("ready" if aborted else "backup_saved"):
                        raise RuntimeError("before discard")

                with self.assertRaisesRegex(RuntimeError, "before discard"):
                    if aborted:
                        packages.rollback(self.target, "host", ID, hook=stop)
                    else:
                        packages.remove(self.target, "host", ID, purge_data=purge, hook=stop)

                journal = root / packages.JOURNAL
                before = journal.read_bytes()
                record = json.loads(before)
                self.assertEqual("ready" if aborted else "committed", record["state"])
                self.assertEqual(purge, record["purge"])
                tx = record["transaction"]
                tree = root / (("." if aborted else ".retired-") + tx)
                self.assert_generation(tree, "1.0.0")
                victim = self.save.parent if purge else tree
                fsync = os.fsync
                failures = []

                def fail_deleted_parent(fd):
                    if (not failures and not victim.exists() and journal.exists()
                            and os.path.samestat(os.fstat(fd), victim.parent.stat())):
                        failures.append(victim)
                        raise OSError(errno.EIO, "discarded tree parent sync failed")
                    fsync(fd)

                with mock.patch.object(os, "fsync", fail_deleted_parent):
                    self.error("IO_ERROR", "recover", preflight=False)
                self.assertEqual([victim], failures)
                self.assertEqual(before, journal.read_bytes())
                live, backup = ("2.0.0", "1.0.0") if aborted else (None, "2.0.0")
                self.assert_package_state(live, backup, purged=purge, hidden=(packages.JOURNAL,))
                self.assertEqual(b"other save", (neighbor / "save").read_bytes())
                self.assertEqual("RECOVERED", self.success("recover"))
                self.assert_package_state(live, backup, purged=purge)
                self.assertEqual(b"other save", (neighbor / "save").read_bytes())

    def test_first_install_mkdir_interruptions(self):
        source = self.base / "nested"
        package(source, extra={"a/b/c": b"nested"})
        # packages, transaction stage, a, a/b and bin, in creation order.
        for seam in range(5):
            with self.subTest(seam=seam):
                created = []
                mkdir = os.mkdir

                def interrupt(path, mode):
                    mkdir(path, mode)
                    created.append(path)
                    if len(created) == seam + 1:
                        raise RuntimeError("after mkdir")

                mask = os.umask(0o777)
                try:
                    with mock.patch.object(os, "mkdir", interrupt):
                        with self.assertRaisesRegex(RuntimeError, "after mkdir"):
                            packages.install(self.target, "host", source)
                finally:
                    os.umask(mask)
                root = self.live.parent
                if root.exists():
                    self.assertEqual(0o700, stat.S_IMODE(root.stat().st_mode))
                status = "RECOVERED" if seam else "NOTHING_TO_RECOVER"
                self.assertEqual(status, self.success("recover"))
                self.assertEqual("INSTALLED", self.success("install", source))
                self.assertEqual({ID}, {path.name for path in root.iterdir()})
                expected = {root, self.marker, self.save.parents[2]}
                self.assertEqual(expected, set(self.target.iterdir()))
                self.assertEqual(b"nested", (self.live / "a/b/c").read_bytes())
                self.assertEqual(b"persist", self.save.read_bytes())
                shutil.rmtree(root)

    def test_legacy_root_repair(self):
        root = self.live.parent
        root.mkdir()
        root.chmod(0)
        self.addCleanup(root.chmod, 0o700)
        if not os.access(root, os.X_OK):
            self.error("IO_ERROR", "install", self.src, preflight=False)
        root.chmod(0o700)
        self.assertEqual("NOTHING_TO_RECOVER", self.success("recover"))
        self.assertEqual("INSTALLED", self.success("install", self.src))
        self.assertEqual([(ID, "1.0.0", "OK")], self.indexed())
        self.assertEqual(b"persist", self.save.read_bytes())

    def test_inaccessible_journal(self):
        self.live.parent.mkdir()
        journal = self.live.parent / packages.JOURNAL
        lstat = os.lstat

        def denied(path, *args, **kwargs):
            if path == journal:
                raise PermissionError(errno.EACCES, "inaccessible journal")
            return lstat(path, *args, **kwargs)

        with mock.patch.object(os, "lstat", denied):
            self.error("IO_ERROR", "recover", preflight=False)
        self.assertEqual("NOTHING_TO_RECOVER", self.success("recover"))

    def test_mode_zero_stage_recovery(self):
        self.success("install", self.src)
        neighbor = self.live.parent / ".unowned"
        neighbor.mkdir()
        neighbor.chmod(0)
        self.addCleanup(neighbor.chmod, 0o700)
        source = self.base / "nested"
        package(source, "3.0.0", extra={"a/b/c": b"nested"})
        for depth in (0, 1, 2):
            chmod = os.chmod

            def interrupt(path, mode):
                parts = Path(path).relative_to(self.live.parent).parts
                if parts[0].startswith(".g-") and len(parts) == depth + 1:
                    self.assertEqual(0, stat.S_IMODE(path.stat().st_mode))
                    raise RuntimeError("after mkdir")
                chmod(path, mode)

            mask = os.umask(0o777)
            try:
                with mock.patch.object(os, "chmod", interrupt):
                    with self.assertRaisesRegex(RuntimeError, "after mkdir"):
                        packages.install(self.target, "host", source)
            finally:
                os.umask(mask)
            self.assertEqual("RECOVERED", self.success("recover"))
            self.assertEqual("DRY_RUN", self.success("install", source, "--dry-run"))
            self.assertEqual([(ID, "1.0.0", "OK")], self.indexed())
            self.assertEqual({ID, ".unowned"}, {p.name for p in self.live.parent.iterdir()})
            self.assertEqual(0, stat.S_IMODE(neighbor.stat().st_mode))
            self.assertEqual(b"persist", self.save.read_bytes())

    @unittest.skipUnless(hasattr(os, "chflags"), "host lacks BSD chflags")
    def test_purge_bsd_flags(self):
        self.success("install", self.src)
        for path in (self.save, self.save.parent, self.save.parent.parent):
            for flag in (stat.UF_IMMUTABLE, stat.UF_APPEND):
                with self.subTest(path=path, flag=flag):
                    original = path.lstat().st_flags
                    try:
                        os.chflags(path, original | flag)
                    except OSError as exc:
                        if exc.errno in (errno.ENOTSUP, errno.EPERM, errno.EACCES):
                            self.skipTest(f"fixture cannot set flag {flag}: {exc}")
                        raise
                    try:
                        tree = snapshot(self.target)
                        for dry in (["--dry-run"], []):
                            self.error("IO_ERROR", "remove", ID, "--purge-data", *dry)
                            self.assertEqual(tree, snapshot(self.target))
                    finally:
                        os.chflags(path, original)

    def linux_flags_unavailable(self, reason):
        if os.environ.get("PF_REQUIRE_LINUX_FLAGS") == "1":
            self.fail(reason)
        self.skipTest(reason)

    def test_linux_statx_export_on_module_load(self):
        import runpy
        from types import SimpleNamespace

        symbol = object()
        libc = SimpleNamespace(statx=symbol)
        with (mock.patch.object(sys, "platform", "linux"),
              mock.patch.object(packages.ctypes, "CDLL", return_value=libc)):
            loaded = runpy.run_path(packages.__file__, run_name="pocketforge.statx_probe")
        self.assertIs(symbol, loaded["_statx"])

    def test_native_statx_loader(self):
        import ctypes

        if not sys.platform.startswith("linux"):
            self.linux_flags_unavailable("native statx requires Linux")
        native = getattr(ctypes.CDLL(None), "statx", None)
        if native is None:
            self.linux_flags_unavailable("libc does not export statx")
        self.assertEqual(ctypes.cast(native, ctypes.c_void_p).value,
                         ctypes.cast(packages._statx, ctypes.c_void_p).value)

    def test_purge_linux_flagged_inode(self):
        if not sys.platform.startswith("linux"):
            self.linux_flags_unavailable("Linux inode flags require Linux")
        if packages._statx is None:
            self.linux_flags_unavailable("native statx unavailable")
        chattr = shlex.split(os.environ.get("PF_CHATTR", "chattr"))
        if not chattr or shutil.which(chattr[0]) is None:
            self.linux_flags_unavailable("chattr is unavailable")
        self.success("install", self.src)
        for flag in ("a", "i"):
            with self.subTest(flag=flag):
                self.assertEqual("DRY_RUN", self.success("remove", ID, "--purge-data", "--dry-run"))
                result = subprocess.run([*chattr, "+" + flag, self.save], capture_output=True,
                                        text=True, env=os.environ | {"LC_ALL": "C"})
                if result.returncode:
                    reason = result.stderr.strip()
                    if any(s in reason.lower() for s in ("not permitted", "permission denied",
                                                         "not supported")):
                        self.linux_flags_unavailable(reason)
                    self.fail(f"chattr +{flag} failed: {reason}")
                try:
                    before = snapshot(self.target)
                    for dry in (["--dry-run"], []):
                        self.error("IO_ERROR", "remove", ID, "--purge-data", *dry)
                        self.assertEqual(before, snapshot(self.target))
                finally:
                    subprocess.run([*chattr, "-a", "-i", self.save], check=True)

    def test_purge_linux_attributes(self):
        self.success("install", self.src)
        import ctypes
        import struct

        self.assertEqual(256, ctypes.sizeof(packages._Statx))
        # Linux statx UAPI offsets. Simulate filesystem support independently of host privilege.
        for flag, supported in ((0x10, 0x10), (0x20, 0x20), (0x10, 0)):
            def statx(dirfd, path, flags, mask, result):
                self.assertEqual((-100, 0x100), (dirfd, flags))
                attributes = flag if path == os.fsencode(self.save) else 0
                address = ctypes.cast(result, ctypes.c_void_p).value
                ctypes.memmove(address + 8, struct.pack("=Q", attributes), 8)
                ctypes.memmove(address + 56, struct.pack("=Q", supported), 8)
                return 0

            with mock.patch.object(packages, "_statx", statx):
                if supported:
                    self.error("IO_ERROR", "remove", ID, "--purge-data", "--dry-run")
                else:
                    self.assertEqual("DRY_RUN", self.success("remove", ID, "--purge-data",
                                                            "--dry-run"))
            self.assertTrue(self.live.is_dir())
            self.assertEqual(b"persist", self.save.read_bytes())

    def test_purge_linux_statx_errors(self):
        import ctypes

        self.success("install", self.src)
        before = snapshot(self.target)
        for rc, error, allowed in ((-1, errno.ENOSYS, True), (-1, errno.EOPNOTSUPP, True),
                                   (-1, errno.EACCES, False), (1, errno.EIO, False)):
            def statx(*args):
                ctypes.set_errno(error)
                return rc

            with self.subTest(rc=rc, error=error), mock.patch.object(packages, "_statx", statx):
                if allowed:
                    self.assertEqual("DRY_RUN", self.success("remove", ID, "--purge-data",
                                                            "--dry-run"))
                else:
                    self.error("IO_ERROR", "remove", ID, "--purge-data")
                self.assertEqual(before, snapshot(self.target))

    def test_purge_permission_preflight(self):
        self.success("install", self.src)
        nested = self.save.parent / "nested"
        nested.mkdir()
        (nested / "data").write_bytes(b"keep")
        for blocked in (self.save.parent.parent, self.save.parent, nested):
            blocked.chmod(0o500)
            try:
                tree = snapshot(self.target)
                for dry in (["--dry-run"], []):
                    with self.subTest(blocked=blocked.name, dry=dry):
                        self.error("IO_ERROR", "remove", ID, "--purge-data", *dry)
                        self.assertEqual(tree, snapshot(self.target))
            finally:
                blocked.chmod(0o700)

    def test_rollback_after_failed_purge(self):
        self.success("install", self.src)
        self.success("install", self.update)

        self.addCleanup(self.save.parent.chmod, 0o700)
        real_remove = shutil.rmtree
        partly_removed = self.save.with_name("older-save")
        partly_removed.write_bytes(b"old")

        def reclaim(path):
            if path == self.save.parent:
                if partly_removed.exists():
                    partly_removed.unlink()
                    path.chmod(0o500)
                raise PermissionError("busy data")
            real_remove(path)

        with mock.patch.object(shutil, "rmtree", side_effect=reclaim):
            self.rejected("IO_ERROR", packages.remove, self.target, "host", ID,
                          purge_data=True)
            self.error("IO_ERROR", "recover", preflight=False)
            self.error("RECOVERY_REQUIRED", "rollback", "other.app")
            self.assertEqual("ROLLED_BACK", self.success("rollback", ID))
        self.assertEqual([(ID, "2.0.0", "OK")], self.indexed())
        self.assertFalse(partly_removed.exists())
        self.assertEqual(b"persist", self.save.read_bytes())
        self.assertEqual("NOTHING_TO_RECOVER", self.success("recover"))

    def test_reader_generation_limit(self):
        self.success("install", self.src)
        third = self.base / "third"
        package(third, "3.0.0")
        with packages._directory(self.live) as first:
            def read_generation():
                data = deploy._read_regular("manifest.json", deploy.MAX_JSON_BYTES, parent=first)
                return json.loads(data)["version"]

            self.success("install", self.update)
            self.assertEqual("1.0.0", read_generation())
            self.success("install", third)
            with self.assertRaises(FileNotFoundError):
                read_generation()

    def test_exact_duplicate_descriptor_rows(self):
        for index in (0, 1):
            record = json.loads(encoded(self.record))
            record["files"].insert(index, record["files"][index])
            (self.src / "package.json").write_bytes(encoded(record))
            self.error("PACKAGE_INVALID", "install", self.src)

    def test_backup_only_input_alias(self):
        self.success("install", self.src)
        self.success("install", self.update)
        previous = self.live.parent / ("." + ID + ".previous")
        third = self.base / "third"
        package(third, "3.0.0", extra={"shared": b"inert:1.0.0"})
        (third / "shared").unlink()
        os.link(previous / "bin/demo.pfapp", third / "shared")
        tree = snapshot(self.target)
        for dry in (["--dry-run"], []):
            self.error("SOURCE_INVALID", "install", third, *dry)
            self.assertEqual(tree, snapshot(self.target))

    def test_claimed_active_rollback(self):
        self.success("install", self.src)
        self.success("install", self.update)
        package(self.live.parent / "alternate.app")
        before = snapshot(self.target)
        self.error("APP_ID_CLAIMED", "rollback", ID)
        self.assertEqual(before, snapshot(self.target))

    def test_claimed_pending_purge(self):
        self.success("install", self.src)
        self.success("install", self.update)

        def stop(event):
            if event == "committed":
                raise RuntimeError("before retirement")

        with self.assertRaisesRegex(RuntimeError, "before retirement"):
            packages.remove(self.target, "host", ID, purge_data=True, hook=stop)
        alternate = self.live.parent / "alternate.app"
        package(alternate)
        before = snapshot(self.target)
        self.error("APP_ID_CLAIMED", "rollback", ID)
        self.assertEqual(before, snapshot(self.target))
        self.assertEqual("RECOVERED", self.success("recover"))
        self.assertFalse(self.save.parent.exists())
        self.assert_generation(self.live, None)
        self.assert_generation(self.live.parent / ("." + ID + ".previous"), "2.0.0")
        self.assertEqual({alternate.name, "." + ID + ".previous"},
                         {path.name for path in self.live.parent.iterdir()})

    def test_existing_registry_id_claim(self):
        self.live.parent.mkdir()
        alternate = self.live.parent / "alternate.app"
        for state in ("fresh", "active", "removed"):
            if state == "active":
                self.success("install", self.src)
            if state == "removed":
                self.success("remove", ID)
            package(alternate)
            self.assertIn((ID, "1.0.0", "DUPLICATE" if state == "active" else "ID_MISMATCH"),
                          self.indexed())
            tree = snapshot(self.target)
            for dry in (["--dry-run"], []):
                self.error("APP_ID_CLAIMED", "install", self.update, *dry)
                self.assertEqual(tree, snapshot(self.target))
            if state == "removed":
                self.error("APP_ID_CLAIMED", "rollback", ID)
                self.assertEqual(tree, snapshot(self.target))
            shutil.rmtree(alternate)

    def test_cli_without_fcntl(self):
        fixtures = MANIFEST.parents[1]
        games = self.base / "games.json"
        games.write_bytes(b"[]")
        catalog = self.base / "empty.pfc"
        index = self.base / "empty.pfa"
        self.live.parent.mkdir()
        image = self.base / "cubegm"
        image.mkdir()
        (self.base / "empty").touch()
        (image / "AcXtrnal").write_bytes(bytes(b ^ 0x5A for b in b"empty: 0xFFFFFFFF"))
        commands = [
            ("inspect", self.src), ("fingerprint", self.src), ("compare", self.src, self.update),
            ("doctor",), ("verify", self.base), ("games", self.src), ("catalog", games, catalog),
            ("catalog-info", catalog), ("emulator-check", fixtures / "emulator/example.pfem"),
            ("manifest-check", MANIFEST), ("apps-index", self.live.parent, "-o", index),
            ("apps-list", index), ("metadata", "check", fixtures / "metadata/valid_minimal.json"),
            ("deploy", "recover", *self.opts),
        ]
        runner = (
            'import sys\n'
            'sys.modules["fcntl"] = None\n'
            'from pocketforge import cli\n'
            'sys.exit(cli.main(sys.argv[1:]))\n'
        )

        def run(args):
            return subprocess.run([sys.executable, "-c", runner, *map(str, args)],
                                  text=True, capture_output=True)

        for args in commands:
            with self.subTest(command=args[0]):
                result = run(args)
                self.assertEqual(0, result.returncode, result.stderr + result.stdout)
        for verb, args in (("install", [self.src]), ("recover", []), ("remove", [ID]),
                           ("rollback", [ID])):
            with self.subTest(verb=verb):
                before = snapshot(self.base)
                result = run(["apps-" + verb, *self.opts, *args])
                self.assertEqual(2, result.returncode, result.stderr)
                reply = json.loads(result.stdout)
                self.assertEqual(("ERROR", "HOST_UNSUPPORTED"), (reply["status"], reply["code"]))
                self.assertEqual(before, snapshot(self.base))

    def test_recovery_syncs_backup_before_retired_unlink(self):
        self.success("install", self.src)
        self.success("install", self.update)
        root = self.live.parent
        backup = root / ("." + ID + ".previous")

        def stop(path):
            if backup.exists() and not self.live.exists():
                if json.loads((backup / "manifest.json").read_bytes())["version"] == "2.0.0":
                    raise RuntimeError("before backup sync")
            deploy._fsync_dir(path)

        with self.assertRaisesRegex(RuntimeError, "before backup sync"):
            packages.remove(self.target, "host", ID, sync_dir=stop)
        self.assert_generation(backup, "2.0.0")
        retired, = root.glob(".retired-*")
        self.assert_generation(retired, "1.0.0")
        self.assert_recovery_syncs_before_retired_unlink()
        self.assert_package_state(None, "2.0.0")

    def test_recovery_syncs_retirement_without_displaced_active(self):
        self.success("install", self.src)
        self.success("remove", ID)
        root = self.live.parent

        def stop(path):
            if path == root and any(root.glob(".retired-*")):
                raise RuntimeError("before retirement sync")
            deploy._fsync_dir(path)

        with self.assertRaisesRegex(RuntimeError, "before retirement sync"):
            packages.install(self.target, "host", self.update, sync_dir=stop)
        retired, = root.glob(".retired-*")
        self.assert_generation(retired, "1.0.0")
        self.assert_recovery_syncs_before_retired_unlink()
        self.assert_package_state("2.0.0", None)

    def assert_recovery_syncs_before_retired_unlink(self):
        root = self.live.parent
        retired, = root.glob(".retired-*")
        before = snapshot(self.target)

        def fail_retirement_parent(path):
            if path == root and retired.exists():
                raise OSError(errno.EIO, "retired generation parent sync failed")
            deploy._fsync_dir(path)

        self.rejected("IO_ERROR", packages.recover, self.target, "host",
                      sync_dir=fail_retirement_parent)
        self.assertEqual(before, snapshot(self.target))
        self.assertEqual("committed", json.loads((root / packages.JOURNAL).read_bytes())["state"])
        self.assert_generation(retired, "1.0.0")
        self.assertEqual(b"persist", self.save.read_bytes())
        events = []
        fsync, unlink = os.fsync, os.unlink

        def record_sync(fd):
            fsync(fd)
            if os.path.samestat(root.stat(), os.fstat(fd)):
                events.append("synced packages")

        def record_unlink(path, *args, **kwargs):
            unlink(path, *args, **kwargs)
            events.append("unlink " + os.path.basename(path))

        with (mock.patch.object(os, "fsync", record_sync),
              mock.patch.object(os, "unlink", record_unlink)):
            self.assertEqual("RECOVERED", self.success("recover"))
        self.assertIn("unlink demo.pfapp", events)
        self.assertEqual("synced packages", events[0], events)

    def test_committed_purge_syncs_absent_data_before_forget(self):
        self.success("install", self.src)
        journal = self.live.parent / packages.JOURNAL
        parent = self.save.parent.parent

        def stop(event):
            if event == "backup_saved":
                raise RuntimeError("before purge")

        with self.assertRaisesRegex(RuntimeError, "before purge"):
            packages.remove(self.target, "host", ID, purge_data=True, hook=stop)
        shutil.rmtree(self.save.parent)
        before = snapshot(self.target)

        def fail_purge_parent(path):
            if path == parent:
                raise OSError(errno.EIO, "purge parent sync failed")
            deploy._fsync_dir(path)

        self.rejected("IO_ERROR", packages.recover, self.target, "host", sync_dir=fail_purge_parent)
        self.assertEqual(before, snapshot(self.target))
        syncs = []

        def observe(path):
            syncs.append((path, journal.exists()))
            deploy._fsync_dir(path)

        packages.recover(self.target, "host", sync_dir=observe)
        self.assertEqual([(self.live.parent, True), (parent, True), (self.live.parent, False)],
                         syncs)
        self.assert_package_state(None, "1.0.0", purged=True)

    def test_exchange_errors_preserve_ready_state(self):
        self.success("install", self.src)
        self.success("install", self.update)
        for number, code in ((errno.ENOTSUP, "EXCHANGE_UNSUPPORTED"),
                             (errno.EOPNOTSUPP, "EXCHANGE_UNSUPPORTED"),
                             (errno.EINVAL, "EXCHANGE_UNSUPPORTED"),
                             (errno.ENOSYS, "EXCHANGE_UNSUPPORTED"), (errno.EIO, "IO_ERROR")):
            for verb, args in (("install", (self.src, "--allow-downgrade")), ("rollback", (ID,))):
                with self.subTest(number=number, verb=verb):
                    error = OSError(number, os.strerror(number))
                    with mock.patch.object(packages, "_exchange", side_effect=error):
                        self.error(code, verb, *args, preflight=False)
                    journal = json.loads((self.live.parent / packages.JOURNAL).read_bytes())
                    self.assertEqual("ready", journal["state"])
                    stage = "." + journal["transaction"]
                    self.assert_generation(self.live.parent / stage, "1.0.0")
                    self.assert_package_state("2.0.0", "1.0.0", hidden=(packages.JOURNAL, stage))
                    self.error("RECOVERY_REQUIRED", "install", self.src, "--dry-run")
                    self.assertEqual("RECOVERED", self.success("recover"))
                    self.assert_package_state("2.0.0", "1.0.0")

    def test_aborted_journal_unlink_sync(self):
        for phase in ("staging", "ready"):
            with self.subTest(phase=phase):
                self.select_target(phase)
                self.success("install", self.src)
                self.success("install", self.update)

                def stop(event):
                    if event == phase:
                        raise RuntimeError("interrupt rollback")

                with self.assertRaisesRegex(RuntimeError, "interrupt rollback"):
                    packages.rollback(self.target, "host", ID, hook=stop)
                root = self.live.parent
                journal = root / packages.JOURNAL
                self.assertEqual(phase, json.loads(journal.read_bytes())["state"])

                def after_unlink(path):
                    self.assertEqual(root, path)
                    self.assertFalse(journal.exists())
                    raise OSError(errno.EIO, "journal parent sync")

                with self.assertRaises(deploy.DeployError) as caught:
                    packages.recover(self.target, "host", sync_dir=after_unlink)
                self.assertEqual("IO_ERROR", caught.exception.status)
                self.assert_package_state("2.0.0", "1.0.0")
                self.assertEqual("NOTHING_TO_RECOVER", self.success("recover"))
                self.assert_package_state("2.0.0", "1.0.0")

    def test_incompatible_package_refused_before_writes(self):
        for field in ({"abi": {"id": "pocketforge.c11", "version": "2.0.0"}},
                      {"min_runtime": "0.1.1"}):
            source = self.base / next(iter(field))
            package(source, edit_manifest=field)
            for options in (["--dry-run"], []):
                with self.subTest(field=field, options=options):
                    action = "plan" if options else "apply"
                    self.select_target(source.name + "-" + action)
                    before = snapshot(self.base)
                    status, reply = self.do("install", source, *options)
                    self.assertEqual((2, "PACKAGE_INVALID"), (status, reply.get("code")), reply)
                    self.assertEqual(before, snapshot(self.base))

    def test_retained_descriptor_mode_refuses_rollback(self):
        self.success("install", self.src)
        self.success("install", self.update)
        self.assert_package_state("2.0.0", "1.0.0")
        descriptor = self.live.parent / ("." + ID + ".previous") / "package.json"
        descriptor.chmod(0o600)
        before = snapshot(self.base)
        status, reply = self.do("rollback", ID)
        self.assertEqual((2, "STATE_INVALID"), (status, reply.get("code")), reply)
        self.assertEqual(before, snapshot(self.base))
        self.assertEqual([(ID, "2.0.0", "OK")], self.indexed())

    def test_mount_refusals(self):
        self.success("install", self.src)
        neighbor = self.live.parent / "other.app"
        neighbor.mkdir()
        nested = self.save.parent / "subdirectory"
        nested.mkdir()
        cases = ((self.update, "SOURCE_INVALID", "install", self.update),
                 (self.update / "bin", "PACKAGE_INVALID", "install", self.update),
                 (self.live, "STATE_INVALID", "remove", ID),
                 (neighbor, "STATE_INVALID", "install", self.update),
                 (nested, "STATE_INVALID", "remove", ID))
        for mounted, code, verb, arg in cases:
            with self.subTest(mounted=mounted):
                with mock.patch.object(os.path, "ismount", lambda p: Path(p) == mounted):
                    options = ["--purge-data"] if mounted == nested else []
                    self.error(code, verb, arg, *options)

    def test_directory_spelling_on_both_filesystem_types(self):
        self.live.parent.mkdir()
        alias = self.live.with_name(ID.upper())
        alias.mkdir()
        plain = deploy._plain_dir
        for resolves in (False, True):
            with self.subTest(resolves=resolves):
                def lookup(parent, name, **options):
                    if parent == self.live.parent and name == ID:
                        return alias if resolves else None
                    return plain(parent, name, **options)

                with mock.patch.object(deploy, "_plain_dir", lookup):
                    self.error("STATE_INVALID", "install", self.src)

    def test_generation_identity_refusals(self):
        self.success("install", self.src)
        previous = self.live.parent / ("." + ID + ".previous")
        shutil.copytree(self.live, previous)
        self.error("STATE_INVALID", "rollback", ID)
        self.live.rename(self.live.with_name("another.app"))
        self.error("STATE_INVALID", "remove", "another.app")

    def test_stage_name_collision(self):
        self.success("install", self.src)
        token = packages.uuid.uuid4()
        for prefix in (".g-", ".retired-g-"):
            collision = self.live.parent / (prefix + token.hex)
            collision.mkdir()
            with mock.patch.object(packages.uuid, "uuid4", return_value=token):
                self.error("STATE_INVALID", "install", self.update)
            collision.rmdir()

    def test_recovery_layout_refusals(self):
        for fault in ("displaced", "prior", "already retired", "missing backup", "active purge"):
            with self.subTest(fault=fault):
                self.select_target(fault)
                self.success("install", self.src)
                self.success("install", self.update)
                event = "backup_saved" if fault == "missing backup" else "committed"

                def stop(name):
                    if name == event:
                        raise RuntimeError("interrupt removal")

                with self.assertRaisesRegex(RuntimeError, "interrupt removal"):
                    packages.remove(self.target, "host", ID, purge_data=True, hook=stop)
                root = self.live.parent
                journal = json.loads((root / packages.JOURNAL).read_bytes())
                stage = root / ("." + journal["transaction"])
                previous = root / ("." + ID + ".previous")
                if fault == "displaced":
                    packages._exchange(stage, previous)
                elif fault == "prior":
                    previous.rename(self.base / "unused")
                elif fault == "already retired":
                    (root / (".retired-" + journal["transaction"])).mkdir()
                elif fault == "missing backup":
                    previous.rename(self.base / "saved")
                else:
                    stage.rename(self.live)
                verb = "rollback" if fault == "active purge" else "recover"
                self.error("STATE_INVALID", verb, *([ID] if verb == "rollback" else []))

    def test_post_staging_refusals(self):
        self.success("install", self.src)
        for fault in ("digest", "file type"):
            with self.subTest(fault=fault):
                before = []
                write = packages.storage.atomic_write
                read = packages._state_package

                def stage(root, name, content):
                    if name == packages.DESCRIPTOR and fault == "digest":
                        content += b" "
                    leaf = write(root, name, content)
                    if fault == "file type" and name == "manifest.json":
                        before.append(snapshot(self.target))
                        return root
                    return leaf

                def recheck(directory, name, app_id):
                    if fault == "digest" and name.startswith(".g-"):
                        before.append(snapshot(self.target))
                    return read(directory, name, app_id)

                with (mock.patch.object(packages.storage, "atomic_write", stage),
                      mock.patch.object(packages, "_state_package", recheck)):
                    self.rejected("STATE_INVALID", packages.install, self.target, "host",
                                  self.update)
                self.assertEqual([snapshot(self.target)], before)
                self.assertEqual("RECOVERED", self.success("recover"))
                self.assert_package_state("1.0.0", None)

    def test_removal_depth_error(self):
        self.success("install", self.src)

        def stop(event):
            if event == "backup_saved":
                raise RuntimeError("before purge")

        with self.assertRaisesRegex(RuntimeError, "before purge"):
            packages.remove(self.target, "host", ID, purge_data=True, hook=stop)
        before = snapshot(self.target)
        with mock.patch.object(shutil, "rmtree", side_effect=RecursionError):
            self.error("IO_ERROR", "recover", preflight=False)
        self.assertEqual(before, snapshot(self.target))
        self.assertEqual("RECOVERED", self.success("recover"))
        self.assert_package_state(None, "1.0.0", purged=True)

    def test_native_exchange_refusals(self):
        from types import SimpleNamespace

        self.success("install", self.src)
        for symbol in ("missing", "renameat2", "renamex_np"):
            before = []
            platform = "linux" if symbol == "renameat2" else "darwin"
            libc = SimpleNamespace()
            if symbol != "missing":
                setattr(libc, symbol, lambda *args: -1)

            def observe(event):
                if event == "ready":
                    before.append(snapshot(self.target))

            with (self.subTest(symbol=symbol), mock.patch.object(sys, "platform", platform),
                  mock.patch.object(packages.ctypes, "get_errno", return_value=errno.EOPNOTSUPP),
                  mock.patch.object(packages.ctypes, "CDLL", return_value=libc)):
                self.rejected("EXCHANGE_UNSUPPORTED", packages.install, self.target, "host",
                              self.update, hook=observe)
            self.assertEqual([snapshot(self.target)], before)
            self.assertEqual("RECOVERED", self.success("recover"))
            self.assert_package_state("1.0.0", None)

    def test_transaction_fsync_by_caller(self):
        p = "packages"
        one, two = "1.0.0", "2.0.0"
        cases = (
            ("first", None, None, one), ("update", one, None, two),
            ("replace", two, one, one), ("rollback", two, one, one),
            ("restore", None, one, one), ("reinstall", None, one, two),
            ("remove", one, None, None), ("purge", two, one, None),
            ("absent data", two, one, None), ("cancel committed", None, two, two),
            ("cancel prior_retired", None, two, two), ("cancel backup_saved", None, two, two),
            ("cancel purged", None, two, two),
        )
        total = 0
        boundaries = 0
        for caller, old, prior, new in cases:
            with self.subTest(caller=caller):
                self.select_target("sync-" + caller)
                purge = caller in ("purge", "absent data")
                if caller != "first":
                    self.success("install", self.src)
                cancel = caller.startswith("cancel ")
                if old == two or cancel:
                    self.success("install", self.update)
                if caller in ("restore", "reinstall"):
                    self.success("remove", ID)
                if caller == "absent data":
                    shutil.rmtree(self.save.parent)
                cleanup = []
                if cancel:
                    event = caller.split()[1]
                    self.interrupt_purge(event)
                    remaining = {"committed": 4, "prior_retired": 3, "backup_saved": 3, "purged": 2}
                    cleanup = [p] * remaining[event]
                expected = list(cleanup)
                if caller == "first":
                    expected.extend((p, "."))
                elif new:
                    expected.append(".")
                journal_published = len(expected) + 1
                expected.extend(atomic(p))
                if new:
                    stage = p + "/stage"
                    binary = stage + "/bin"
                    expected.extend([stage, p, binary, stage, *atomic(binary),
                                     binary + "/demo.pfapp", *atomic(stage),
                                     stage + "/manifest.json", *atomic(stage),
                                     stage + "/package.json"])
                expected.extend(atomic(p))
                activation = len(expected)
                expected.extend([p, *atomic(p)])
                if prior:
                    expected.append(p)  # Previous -> retired.
                if old:
                    expected.append(p)  # Displaced -> previous.
                if prior:
                    expected.append(p)  # Retired tree removed.
                if purge:
                    expected.append("data/apps")
                expected.append(p)  # Journal unlinked.

                def run():
                    args = self.target, "host"
                    if caller in ("restore", "rollback") or cancel:
                        return packages.rollback(*args, ID)
                    if new:
                        source = self.src if new == one else self.update
                        return packages.install(*args, source, allow_downgrade=True)
                    return packages.remove(*args, ID, purge_data=purge)

                def retry(index):
                    pending_purge = index < len(cleanup) - 1
                    pending = journal_published <= index < len(expected) - 1
                    status = "RECOVERED" if pending or pending_purge else "NOTHING_TO_RECOVER"
                    self.assertEqual(status, self.success("recover"))
                    if caller == "first" and index < 0:
                        self.assertFalse(self.live.parent.exists())
                        self.assertEqual(b"persist", self.save.read_bytes())
                        self.assertEqual("INSTALLED", self.success("install", self.src))
                        self.assert_package_state(one, None)
                        return
                    activated = index >= activation
                    purged = (caller in ("absent data", "cancel purged")
                              or (purge and activated) or pending_purge)
                    self.assert_package_state(new if activated else old,
                                              old if activated else prior, purged=purged)
                    self.assertEqual("NOTHING_TO_RECOVER", self.success("recover"))

                syncs, changes = exercise(self, self.target, run, expected, retry)
                total += syncs
                boundaries += changes
        print(f"Package transaction fsync EIO: {total} rows across {len(cases)} callers")
        print(f"Rename/unlink EIO boundaries: {boundaries}")

    def interrupt_purge(self, event):
        def stop(name):
            if name == event:
                raise RuntimeError("interrupted purge")

        with self.assertRaisesRegex(RuntimeError, "interrupted purge"):
            packages.remove(self.target, "host", ID, purge_data=True, hook=stop)

    def test_recovery_fsync_by_phase(self):
        p = "packages"
        # Ordered fsyncs still due when recovery opens the journal.
        purge = ["data/apps", p]
        cases = (
            ("staging", "update", [p]),
            ("file:manifest.json", "update", [p, p]),
            ("ready", "update", [p, p]),
            ("ready", "remove", [p]),
            ("activated", "purge", [*atomic(p), p, p, p, *purge]),
            ("committed", "purge", [p, p, p, *purge]),
            ("prior_retired", "purge", [p, p, *purge]),
            ("backup_saved", "purge", [p, p, *purge]),
            ("purged", "purge", [p, *purge]),
            ("prior_retired", "reinstall", [p, p, p]),
            ("activated", "reinstall", [*atomic(p), p, p, p]),
            ("activated", "first", [*atomic(p), p]),
            ("activated", "update", [*atomic(p), p, p]),
            ("committed", "update", [p, p]),
            ("backup_saved", "update", [p, p]),
            ("ready", "restore", [p, p]),
            ("activated", "restore", [*atomic(p), p, p, p]),
            ("prior_retired", "restore", [p, p, p]),
            ("ready", "rollback", [p, p]),
            ("activated", "rollback", [*atomic(p), p, p, p, p]),
            ("prior_retired", "rollback", [p, p, p]),
            ("backup_saved", "rollback", [p, p, p]),
            ("committed", "rollback", [p, p, p, p]),
        )
        total = 0
        boundaries = 0
        for event, operation, expected in cases:
            with self.subTest(event=event, operation=operation):
                self.select_target(event + "-" + operation)
                if operation != "first":
                    self.success("install", self.src)
                if operation in ("purge", "rollback"):
                    self.success("install", self.update)
                if operation in ("reinstall", "restore"):
                    self.success("remove", ID)

                def stop(name):
                    if name == event:
                        raise RuntimeError("interruption")

                with self.assertRaisesRegex(RuntimeError, "interruption"):
                    if operation in ("remove", "purge"):
                        packages.remove(self.target, "host", ID, purge_data=True, hook=stop)
                    elif operation in ("rollback", "restore"):
                        packages.rollback(self.target, "host", ID, hook=stop)
                    else:
                        packages.install(self.target, "host", self.update, hook=stop)

                def recover():
                    return packages.recover(self.target, "host")

                def retry(index):
                    status = "NOTHING_TO_RECOVER" if index == len(expected) - 1 else "RECOVERED"
                    self.assertEqual(status, recover()["status"])
                    aborted = event in ("staging", "file:manifest.json", "ready")
                    if operation == "purge":
                        self.assert_package_state(None, "2.0.0", purged=True)
                    elif operation == "rollback":
                        versions = ("2.0.0", "1.0.0") if aborted else ("1.0.0", "2.0.0")
                        self.assert_package_state(*versions)
                    elif operation == "restore":
                        versions = (None, "1.0.0") if aborted else ("1.0.0", None)
                        self.assert_package_state(*versions)
                    elif operation == "update" and not aborted:
                        self.assert_package_state("2.0.0", "1.0.0")
                    else:
                        live = "2.0.0" if operation in ("first", "reinstall") else "1.0.0"
                        self.assert_package_state(live, None)
                    self.assertEqual("NOTHING_TO_RECOVER", recover()["status"])

                syncs, changes = exercise(self, self.target, recover, expected, retry)
                total += syncs
                boundaries += changes
        print(f"Package recovery fsync EIO: {total} rows across {len(cases)} interrupted layouts")
        print(f"Rename/unlink EIO boundaries: {boundaries}")

    def test_interrupted_bootstrap_removal_eio(self):
        for side in ("before", "after"):
            with self.subTest(side=side):
                self.select_target("bootstrap-" + side)
                unfinished = self.target / ".pocketforge-packages.new"
                unfinished.mkdir(mode=0o700)
                rmdir = os.rmdir
                checkpoint = []

                def fail(path):
                    self.assertEqual(unfinished, path)
                    if side == "after":
                        rmdir(path)
                    checkpoint.append(snapshot(self.base))
                    raise OSError(errno.EIO, "bootstrap cleanup")

                with mock.patch.object(os, "rmdir", fail):
                    self.error("IO_ERROR", "install", self.src, preflight=False)
                self.assertEqual([snapshot(self.base)], checkpoint)
                self.assertEqual(side == "before", unfinished.exists())
                self.assertEqual("NOTHING_TO_RECOVER", self.success("recover"))
                self.assertEqual("INSTALLED", self.success("install", self.src))
                self.assert_package_state("1.0.0", None)

    def test_wire_widths(self):
        descriptor = self.src / "package.json"
        # No ten-digit integer fits a v1 size. Check its parsed value before field validation.
        self.assertEqual(9_999_999_999, packages._integer("9999999999"))
        for digits in (1, 10, 11):
            descriptor.write_bytes(b'{"format_version":' + b"9" * digits + b"}")
            self.error("FORMAT_VERSION_UNSUPPORTED", "install", self.src)
        self.record["files"][1]["sha256"] += "a"
        descriptor.write_bytes(encoded(self.record))
        self.error("PACKAGE_INVALID", "install", self.src)
        marker = json.loads(self.marker.read_bytes())
        for size in (0, 1, 64, 65):
            target_id = "h" * size
            self.marker.write_bytes(encoded(marker | {"target_id": target_id}))
            if size in (1, 64):
                self.assertEqual("NOTHING_TO_RECOVER",
                                 self.success("recover", "--target-id", target_id))
            else:
                self.error("TARGET_ID", "recover", "--target-id", target_id)
