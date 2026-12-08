import contextlib
import hashlib
from io import StringIO
import json
import os
from pathlib import Path
import shutil
import tempfile
import unittest
from unittest import mock

from transaction_fsync import atomic, exercise

from pocketforge import deploy
from pocketforge.cli import main as cli_main

FIXTURE = Path(__file__).parent / "fixtures" / "deploy"
TARGET_ID = "fixture-host-a"


def snapshot(root):
    """Full tree state, including modes and mtimes of every entry and of the root."""
    root = Path(root)
    result: dict[str, tuple] = {".": ("dir", os.lstat(root).st_mode, os.lstat(root).st_mtime_ns)}
    for path in sorted(root.rglob("*")):
        rel = path.relative_to(root).as_posix()
        info = os.lstat(path)
        if path.is_symlink():
            result[rel] = ("symlink", os.readlink(path))
        elif path.is_file():
            result[rel] = ("file", info.st_mode, info.st_mtime_ns, path.read_bytes())
        else:
            result[rel] = ("dir", info.st_mode, info.st_mtime_ns)
    return result


def write_marker(target, **fields):
    marker = {"format_version": 1, "kind": "host-directory", "target_id": TARGET_ID, "label": "Synthetic"}
    marker.update(fields)
    (target / deploy.MARKER).write_text(json.dumps(marker))


def write_manifest(source, files, **fields):
    manifest = {"format_version": 1, "target_id": TARGET_ID, "files": files}
    manifest.update(fields)
    (source / deploy.SOURCE_MANIFEST).write_text(json.dumps(manifest, sort_keys=True))


def spec(data):
    return {"sha256": hashlib.sha256(data).hexdigest(), "size": len(data)}


def add_payload(source, name, data):
    path = source / name
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)
    manifest = json.loads((source / deploy.SOURCE_MANIFEST).read_text())
    manifest["files"][name] = spec(data)
    write_manifest(source, manifest["files"])


def mutate_source(source, payload=b"replacement synthetic payload\n"):
    add_payload(source, "apps/demo.bin", payload)


def cli(*args):
    out = StringIO()
    with contextlib.redirect_stdout(out):
        code = cli_main(list(args))
    return code, json.loads(out.getvalue())


class DeployTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.base = Path(self.temp.name).resolve()
        self.source = self.base / "source"
        self.target = self.base / "target"
        shutil.copytree(FIXTURE / "source", self.source)
        shutil.copytree(FIXTURE / "target", self.target)

    def tearDown(self):
        self.temp.cleanup()

    def state(self, *parts):
        return self.target.joinpath(deploy.STATE_DIR, *parts)

    def gen_file(self, generation, name):
        return self.state(deploy.GENERATIONS, generation, deploy.PAYLOAD_DIR, name)

    def assert_code(self, code, call, *args, **kwargs):
        before = None if "hook" in kwargs else snapshot(self.base)
        with self.assertRaises(deploy.DeployError) as caught:
            call(*args, **kwargs)
        if before is not None:
            self.assertEqual(before, snapshot(self.base))
        self.assertEqual(code, caught.exception.status, str(caught.exception))
        return caught.exception

    def assert_refused_without_writes(self, code, target=None, source=None, target_id=TARGET_ID):
        target = target or self.target
        before = snapshot(target)
        self.assert_code(code, deploy.plan, target, target_id, source or self.source)
        self.assert_code(code, deploy.apply, target, target_id, source or self.source)
        self.assertEqual(before, snapshot(target))

    # --- target selection -------------------------------------------------

    def test_directory_publication_after_chmod(self):
        path = self.target / "packages"
        # Observe the shared creator before chmod, including the Q13 default path.
        for temporary in (None, ".packages.new"):
            def stop(created, mode):
                self.assertEqual(0, created.stat().st_mode & 0o777)
                self.assertEqual(temporary is None, path.exists())
                raise RuntimeError("before chmod")

            mask = os.umask(0o777)
            try:
                with mock.patch.object(os, "chmod", stop):
                    with self.assertRaisesRegex(RuntimeError, "before chmod"):
                        options = {"temporary": temporary} if temporary else {}
                        deploy._plain_dir(self.target, path.name, create=True, **options)
            finally:
                os.umask(mask)
            (self.target / (temporary or path.name)).rmdir()

    def test_wrong_targets_are_refused_without_writes(self):
        empty = self.base / "empty"
        empty.mkdir()
        self.assert_refused_without_writes("TARGET_MARKER", empty)
        for kind in ("stock", "STOCK", "original_sd", "nor", "device"):
            with self.subTest(kind=kind):
                write_marker(empty, kind=kind)
                self.assert_refused_without_writes("TARGET_PROTECTED", empty)
        for kind in ("sd-card", "Host-Directory", "host-directory "):
            with self.subTest(kind=kind):
                write_marker(empty, kind=kind)
                self.assert_refused_without_writes("TARGET_KIND", empty)
        for version in (True, 1.0, "1", 2):
            with self.subTest(version=version):
                write_marker(empty, format_version=version)
                self.assert_refused_without_writes("TARGET_MARKER", empty)
        write_marker(empty, target_id="other-target")
        self.assert_refused_without_writes("TARGET_MISMATCH", empty)
        self.assert_refused_without_writes("TARGET_MISMATCH", self.target, target_id="wrong-id")
        self.assert_refused_without_writes("TARGET_ID", self.target, target_id="../x")
        link = self.base / "target-link"
        link.symlink_to(self.target, target_is_directory=True)
        self.assert_code("TARGET_SYMLINK", deploy.plan, link, TARGET_ID, self.source)
        self.assert_code("TARGET_TYPE", deploy.plan, self.target / deploy.MARKER,
                         TARGET_ID, self.source)
        with mock.patch.object(deploy.os.path, "ismount", return_value=True):
            self.assert_refused_without_writes("TARGET_MOUNT")
        for root in ("/Volumes/x", "/media/usb/x", "/mnt/sd", "/run/media/u/x", "/"):
            with self.subTest(root=root):
                with mock.patch.object(deploy.Path, "resolve", return_value=Path(root)):
                    self.assert_code("TARGET_MOUNT", deploy.plan, self.target, TARGET_ID, self.source)

    def test_duplicate_key_marker_is_refused(self):
        (self.target / deploy.MARKER).write_text(
            '{"format_version":1,"kind":"stock","kind":"host-directory",'
            '"target_id":"fixture-host-a","label":"x"}')
        self.assert_refused_without_writes("TARGET_MARKER")

    def test_non_standard_json_constants_are_refused(self):
        # The marker ignores extra keys in v1, so only the strict parser can refuse these.
        for constant in ("NaN", "Infinity", "-Infinity"):
            with self.subTest(constant=constant):
                (self.target / deploy.MARKER).write_text(
                    '{"format_version":1,"kind":"host-directory","target_id":"fixture-host-a",'
                    '"label":"x","note":' + constant + "}")
                self.assert_refused_without_writes("TARGET_MARKER")

    def test_symlinked_marker_is_refused(self):
        real = self.base / "marker.json"
        shutil.move(self.target / deploy.MARKER, real)
        (self.target / deploy.MARKER).symlink_to(real)
        self.assert_refused_without_writes("TARGET_MARKER")

    def test_symlinked_state_tree_never_escapes_target(self):
        outside = self.base / "outside"
        for layout in ("state", "generations"):
            with self.subTest(layout=layout):
                state = self.target / deploy.STATE_DIR
                if state.is_symlink():
                    state.unlink()
                elif state.exists():
                    shutil.rmtree(state)
                if outside.exists():
                    shutil.rmtree(outside)
                outside.mkdir()
                if layout == "state":
                    (self.target / deploy.STATE_DIR).symlink_to(outside, target_is_directory=True)
                else:
                    self.state().mkdir()
                    self.state(deploy.GENERATIONS).symlink_to(outside, target_is_directory=True)
                with self.assertRaises(deploy.DeployError):
                    deploy.apply(self.target, TARGET_ID, self.source)
                self.assertEqual([], list(outside.iterdir()))

    # --- source manifest --------------------------------------------------

    def test_source_overlapping_target_is_refused(self):
        self.assert_refused_without_writes("SOURCE_INVALID", source=self.target)
        inner = self.target / "package"
        shutil.copytree(self.source, inner)
        self.assert_refused_without_writes("SOURCE_INVALID", source=inner)
        outer = self.base
        write_manifest(outer, json.loads((self.source / deploy.SOURCE_MANIFEST).read_text())["files"])
        self.assert_refused_without_writes("SOURCE_INVALID", source=outer)

    def test_source_manifest_target_and_payload_type_are_checked(self):
        files = json.loads((self.source / deploy.SOURCE_MANIFEST).read_text())["files"]
        write_manifest(self.source, files, target_id="other-target")
        self.assert_refused_without_writes("TARGET_MISMATCH")
        write_manifest(self.source, files)
        payload = self.source / "apps/demo.bin"
        payload.unlink()
        payload.mkdir()  # listed payload that is not a regular file
        self.assert_refused_without_writes("MANIFEST_INVALID")

    def test_additional_selection_refusals(self):
        write_marker(self.target, kind=1)
        self.assert_refused_without_writes("TARGET_MARKER")
        write_marker(self.target)
        self.assert_code("NOT_DEPLOYED", deploy.verify, self.target, TARGET_ID)
        apps = self.source / "apps"
        moved = self.base / "moved"
        apps.rename(moved)
        apps.symlink_to(moved)
        self.assert_refused_without_writes("MANIFEST_INVALID")

    def test_missing_and_unreadable_generation_files(self):
        gen = deploy.apply(self.target, TARGET_ID, self.source)["generation"]
        generation = self.state(deploy.GENERATIONS, gen)
        payload = generation / deploy.PAYLOAD_DIR
        moved = self.base / "moved"
        payload.rename(moved)
        self.assert_code("VERIFY_FAILED", deploy.verify, self.target, TARGET_ID)
        moved.rename(payload)
        leaf = self.gen_file(gen, "apps/demo.bin")
        read = Path.read_bytes

        def denied(path):
            if path == leaf:
                raise PermissionError("cannot read payload")
            return read(path)

        before = snapshot(self.target)
        with mock.patch.object(Path, "read_bytes", denied):
            with self.assertRaises(deploy.DeployError) as caught:
                deploy.verify(self.target, TARGET_ID)
        self.assertEqual("VERIFY_FAILED", caught.exception.status)
        self.assertEqual(before, snapshot(self.target))
        generation.rename(moved)
        self.assert_code("STATE_INVALID", deploy.verify, self.target, TARGET_ID)

    def test_exclusive_generation_collision(self):
        old = deploy.apply(self.target, TARGET_ID, self.source)["generation"]
        token = deploy.uuid.uuid4()
        collision = self.state(deploy.GENERATIONS, "g-" + token.hex)
        collision.mkdir()
        before = []

        def observe(event):
            if event == "journal_staging_durable":
                before.append(snapshot(self.base))

        with mock.patch.object(deploy.uuid, "uuid4", return_value=token):
            self.assert_code("STATE_INVALID", deploy.apply, self.target, TARGET_ID,
                             self.source, hook=observe)
        self.assertEqual([snapshot(self.base)], before)
        self.assertEqual(old, deploy.verify(self.target, TARGET_ID)["generation"])

    def test_self_consistent_staged_subset(self):
        before = []

        def subset(event):
            if event == "manifest_durable":
                journal = json.loads(self.state(deploy.JOURNAL).read_bytes())
                gen = journal["next"]
                manifest = self.state(deploy.GENERATIONS, gen, deploy.GENERATION_MANIFEST)
                record = json.loads(manifest.read_bytes())
                name = "config/demo.json"
                del record["files"][name]
                self.gen_file(gen, name).unlink()
                manifest.write_text(json.dumps(record))
                before.append(snapshot(self.base))

        self.assert_code("VERIFY_FAILED", deploy.apply, self.target, TARGET_ID,
                         self.source, hook=subset)
        self.assertEqual([snapshot(self.base)], before)

    def test_recovery_record_expansion_refusal(self):
        def stop(event):
            if event == "journal_staging_durable":
                raise RuntimeError("staging")

        with self.assertRaisesRegex(RuntimeError, "staging"):
            deploy.apply(self.target, TARGET_ID, self.source, hook=stop)
        journal = self.state(deploy.JOURNAL)
        with mock.patch.object(deploy, "MAX_JSON_BYTES", journal.stat().st_size):
            self.assert_code("STATE_INVALID", deploy.recover, self.target, TARGET_ID)

    def test_apply_fsync_by_caller(self):
        state = deploy.STATE_DIR
        gens = state + "/generations"
        gen = gens + "/generation"
        files = gen + "/files"
        total = 0
        boundaries = 0
        for previous in (None, "installed"):
            with self.subTest(previous=previous):
                if previous:
                    deploy.apply(self.target, TARGET_ID, self.source)
                    mutate_source(self.source)
                expected = [] if previous else [state, ".", gens, state]
                journal_visible = len(expected) + 1
                expected.extend([*atomic(state), gen, gens, files, gen])
                for subdir in ("apps", "config"):
                    parent = files + "/" + subdir
                    expected.extend([parent, files, *atomic(parent)])
                expected.extend([*atomic(gen), *atomic(state), *atomic(state), *atomic(state)])

                def run():
                    return deploy.apply(self.target, TARGET_ID, self.source)

                def retry(index):
                    if index < journal_visible:
                        status = "ALREADY_COMMITTED" if previous else "NOTHING_TO_RECOVER"
                    elif index == len(expected) - 1:
                        status = "ALREADY_COMMITTED"
                    else:
                        status = "ROLLED_BACK"
                    self.assertEqual(status, deploy.recover(self.target, TARGET_ID)["status"])
                    if previous or status == "ALREADY_COMMITTED":
                        verified = deploy.verify(self.target, TARGET_ID)
                        self.assertEqual("VERIFIED", verified["status"])
                        generation = verified["generation"]
                        if previous and index != len(expected) - 1:
                            self.assertEqual(original, self.gen_file(generation, name).read_bytes())
                    else:
                        self.assert_code("NOT_DEPLOYED", deploy.verify, self.target, TARGET_ID)

                name = "apps/demo.bin"
                original = (FIXTURE / "source" / name).read_bytes()
                syncs, changes = exercise(self, self.target, run, expected, retry)
                total += syncs
                boundaries += changes
                shutil.rmtree(self.target)
                shutil.copytree(FIXTURE / "target", self.target)
        print(f"Deploy apply fsync EIO: {total} rows across first and repeat apply")
        print(f"Rename/unlink EIO boundaries: {boundaries}")

    def test_recover_fsync_by_phase(self):
        state = deploy.STATE_DIR
        total = 0
        boundaries = 0
        for previous in (False, True):
            for event in ("journal_staging_durable", "journal_verified_durable", "activated",
                          "journal_committed_durable"):
                with self.subTest(previous=previous, event=event):
                    shutil.rmtree(self.target)
                    shutil.copytree(FIXTURE / "target", self.target)
                    old = None
                    if previous:
                        old = deploy.apply(self.target, TARGET_ID, self.source)["generation"]

                    def stop(name):
                        if name == event:
                            raise RuntimeError("interruption")

                    with self.assertRaisesRegex(RuntimeError, "interruption"):
                        deploy.apply(self.target, TARGET_ID, self.source, hook=stop)
                    expected = []
                    if event in ("activated", "journal_committed_durable"):
                        expected.extend(atomic(state) if old else [state])
                    expected.extend(atomic(state))

                    def run():
                        return deploy.recover(self.target, TARGET_ID, rollback_committed=True)

                    def retry(index):
                        self.assertEqual("ROLLED_BACK", run()["status"])
                        if old:
                            verified = deploy.verify(self.target, TARGET_ID)
                            self.assertEqual(old, verified["generation"])
                        else:
                            self.assert_code("NOT_DEPLOYED", deploy.verify, self.target, TARGET_ID)
                        before = snapshot(self.target)
                        self.assertEqual("ROLLED_BACK", run()["status"])
                        self.assertEqual(before, snapshot(self.target))

                    syncs, changes = exercise(self, self.target, run, expected, retry)
                    total += syncs
                    boundaries += changes
        print(f"Deploy recovery fsync EIO: {total} rows across eight interrupted layouts")
        print(f"Rename/unlink EIO boundaries: {boundaries}")

    def test_unknown_home_directory_is_a_json_error(self):
        nobody = "~pf_no_such_user_6284"
        base = ["--target-id", TARGET_ID]
        before = snapshot(self.target)
        for args, expected in ((["--target", nobody + "/t", "--source", str(self.source)], "TARGET_INVALID"),
                               (["--target", str(self.target), "--source", nobody + "/s"], "SOURCE_INVALID")):
            with self.subTest(expected=expected):
                code, out = cli("deploy", "plan", *base, *args)
                self.assertEqual((2, "ERROR", expected), (code, out["status"], out["code"]))
        self.assertEqual(before, snapshot(self.target))

    def test_symlinked_source_directory_is_refused(self):
        link = self.base / "source-link"
        link.symlink_to(self.source, target_is_directory=True)
        self.assert_refused_without_writes("SOURCE_INVALID", source=link)

    def alias_or_skip(self, alias):
        if not alias.exists():
            self.skipTest(f"file system distinguishes {alias.name!r}; no alias to test")
        return alias

    def test_source_overlap_is_detected_through_name_aliases(self):
        for outer_name, alias_name in (("Outer", "OUTER"), ("caf\u00e9", "cafe\u0301")):
            with self.subTest(alias=ascii(alias_name)):
                outer = self.base / outer_name
                target = outer / "tgt"
                shutil.copytree(FIXTURE / "target", target)
                (target / "pkg").mkdir()
                alias = self.alias_or_skip(self.base / alias_name)
                for label, source in (("equal", alias / "tgt"), ("contained", alias / "tgt" / "pkg"),
                                      ("containing", alias)):
                    with self.subTest(relation=label):
                        self.assert_refused_without_writes("SOURCE_INVALID", target=target, source=source)

    def test_protected_roots_are_matched_by_identity(self):
        protected = self.base / "Media"
        inside = protected / "card" / "t"
        shutil.copytree(FIXTURE / "target", inside)
        # A missing protected root (not every OS has all of them) must not end the search.
        with mock.patch.object(deploy, "REMOVABLE_ROOTS", (self.base / "absent", protected)):
            self.assert_refused_without_writes("TARGET_MOUNT", inside)
            for alias in (self.base / "media" / "card" / "t", self.base / "MEDIA" / "card" / "t"):
                with self.subTest(alias=alias.parts[-3]):
                    self.alias_or_skip(alias)
                    self.assertNotIn(protected, alias.resolve().parents)  # the lexical check misses it
                    self.assert_refused_without_writes("TARGET_MOUNT", alias)

    def test_checksum_and_size_are_each_enforced(self):
        payload = self.source / "apps/demo.bin"
        original = payload.read_bytes()
        payload.write_bytes(bytes([original[0] ^ 1]) + original[1:])  # same size, other hash
        self.assert_refused_without_writes("CHECKSUM_MISMATCH")
        payload.write_bytes(original)
        files = json.loads((self.source / deploy.SOURCE_MANIFEST).read_text())["files"]
        files["apps/demo.bin"]["size"] += 1  # right hash, wrong size
        write_manifest(self.source, files)
        self.assert_refused_without_writes("CHECKSUM_MISMATCH")

    def test_manifest_shape_and_names_are_validated(self):
        good = json.loads((self.source / deploy.SOURCE_MANIFEST).read_text())["files"]
        data = b"x"
        cases = {
            "uppercase hash": {"apps/demo.bin": {**good["apps/demo.bin"],
                                                 "sha256": good["apps/demo.bin"]["sha256"].upper()}},
            "bool size": {"apps/demo.bin": {**good["apps/demo.bin"], "size": True}},
            "negative size": {"apps/demo.bin": {**good["apps/demo.bin"], "size": -1}},
            "empty file map": {},
            "extra key": {"apps/demo.bin": {**good["apps/demo.bin"], "mode": 0o755}},
            "parent escape": {"../outside": spec(data)},
            "absolute": {"/etc/x": spec(data)},
            "reserved state": {".pocketforge/active.json": spec(data)},
            "reserved marker case": {".PocketForge-Target.json": spec(data)},
            "reserved manifest": {"DEPLOY.JSON": spec(data)},
            "case collision": {"a.bin": spec(data), "A.bin": spec(data)},
            "file and dir": {"a": spec(data), "a/b": spec(data)},
            "file and dir ignoring case": {"A": spec(data), "a/b": spec(data)},
            "directory case alias": {"Apps/a": spec(data), "apps/b": spec(data)},
            "deep directory case alias": {"x/Apps/a": spec(data), "x/apps/b": spec(data)},
            "decomposed name": {"e\u0301.bin": spec(data)},
            "composed and decomposed": {"\u00e9.bin": spec(data), "e\u0301.bin": spec(data)},
            # both NFC, different casefolds, equal once casefold is normalized again
            "casefold then normalize": {"\u0390.bin": spec(data), "\u03aa\u0301.bin": spec(data)},
            # both NFC; equal only under canonical caseless matching (NFD before casefold)
            "canonical caseless file": {"\u1fb7": spec(data), "\u1fbc\u0342": spec(data)},
            "canonical caseless directory": {"\u1fb7/a": spec(data), "\u1fbc\u0342/b": spec(data)},
            "canonical caseless file and dir": {"\u1fb7": spec(data), "\u1fbc\u0342/b": spec(data)},
        }
        for label, files in cases.items():
            with self.subTest(label=label):
                write_manifest(self.source, files)
                self.assert_refused_without_writes("MANIFEST_INVALID")
        write_manifest(self.source, good, format_version=True)
        self.assert_refused_without_writes("MANIFEST_INVALID")
        (self.source / deploy.SOURCE_MANIFEST).write_text(
            '{"format_version":1,"target_id":"fixture-host-a","files":{},"files":' + json.dumps(good) + "}")
        self.assert_refused_without_writes("MANIFEST_INVALID")

    def test_limits_and_marker_label_are_enforced(self):
        good = json.loads((self.source / deploy.SOURCE_MANIFEST).read_text())["files"]
        with mock.patch.object(deploy, "MAX_FILES", 1):
            self.assert_refused_without_writes("MANIFEST_INVALID")
        oversized = json.dumps({"format_version": 1, "target_id": TARGET_ID, "files": good})
        (self.source / deploy.SOURCE_MANIFEST).write_text(oversized + " " * deploy.MAX_JSON_BYTES)
        self.assert_refused_without_writes("MANIFEST_INVALID")
        write_manifest(self.source, good)
        marker = (self.target / deploy.MARKER).read_text()
        (self.target / deploy.MARKER).write_text(marker + " " * deploy.MAX_JSON_BYTES)
        self.assert_refused_without_writes("TARGET_MARKER")
        for label in ("", 5, None):
            with self.subTest(label=label):
                write_marker(self.target, label=label)
                self.assert_refused_without_writes("TARGET_MARKER")

    def test_state_records_always_fit_what_readers_accept(self):
        # A source manifest the reader accepts, whose journal (extra fields) would not fit:
        # refused by plan and apply before any write, instead of an unrecoverable deployment.
        size = len((self.source / deploy.SOURCE_MANIFEST).read_bytes())
        with mock.patch.object(deploy, "MAX_JSON_BYTES", size + 40):
            self.assert_refused_without_writes("MANIFEST_INVALID")
        # Non-ASCII names are stored as UTF-8, not \u escapes, and remain verifiable/recoverable.
        add_payload(self.source, "\u00e9t\u00e9/\u00fcber.bin", b"synthetic\n")
        applied = deploy.apply(self.target, TARGET_ID, self.source)
        journal = self.state(deploy.JOURNAL).read_bytes()
        self.assertIn("\u00fcber".encode(), journal)
        self.assertEqual("VERIFIED", deploy.verify(self.target, TARGET_ID)["status"])
        self.assertEqual("ROLLED_BACK", deploy.recover(self.target, TARGET_ID, rollback_committed=True)["status"])
        self.assertIsNotNone(applied["generation"])

    def test_payload_named_like_internal_manifest_round_trips(self):
        add_payload(self.source, "manifest.json", b'{"app":"synthetic"}\n')
        applied = deploy.apply(self.target, TARGET_ID, self.source)
        self.assertEqual("VERIFIED", deploy.verify(self.target, TARGET_ID)["status"])
        self.assertEqual(b'{"app":"synthetic"}\n',
                         self.gen_file(applied["generation"], "manifest.json").read_bytes())

    def test_unlisted_source_files_are_not_staged(self):
        (self.source / "notes.txt").write_bytes(b"not in manifest")
        applied = deploy.apply(self.target, TARGET_ID, self.source)
        self.assertFalse(self.gen_file(applied["generation"], "notes.txt").exists())

    # --- dry run ----------------------------------------------------------

    def test_dry_run_writes_nothing_and_reports_payload(self):
        before = snapshot(self.target)
        report = deploy.plan(self.target, TARGET_ID, self.source)
        self.assertEqual("DRY_RUN", report["status"])
        self.assertEqual(0, report["writes"])
        self.assertEqual(2, len(report["files"]))
        self.assertEqual(before, snapshot(self.target))
        deploy.apply(self.target, TARGET_ID, self.source)
        mutate_source(self.source)
        before = snapshot(self.target)
        report = deploy.plan(self.target, TARGET_ID, self.source)
        self.assertEqual({"apps/demo.bin": "write", "config/demo.json": "unchanged"},
                         {f["path"]: f["change"] for f in report["files"]})
        self.assertEqual([], report["removed"])
        self.assertEqual(before, snapshot(self.target))
        manifest = json.loads((self.source / deploy.SOURCE_MANIFEST).read_text())
        manifest["files"].pop("config/demo.json")
        write_manifest(self.source, manifest["files"])
        self.assertEqual(["config/demo.json"], deploy.plan(self.target, TARGET_ID, self.source)["removed"])

    def test_plan_id_binds_apply_to_the_reviewed_plan(self):
        reviewed = deploy.plan(self.target, TARGET_ID, self.source)
        mutate_source(self.source)
        before = snapshot(self.target)
        self.assert_code("PLAN_STALE", deploy.apply, self.target, TARGET_ID, self.source,
                         plan_id=reviewed["plan_id"])
        self.assertEqual(before, snapshot(self.target))
        fresh = deploy.plan(self.target, TARGET_ID, self.source)
        self.assertEqual("APPLIED", deploy.apply(self.target, TARGET_ID, self.source,
                                                 plan_id=fresh["plan_id"])["status"])
        # The active generation is part of the plan: a plan made before this apply is stale too.
        self.assert_code("PLAN_STALE", deploy.apply, self.target, TARGET_ID, self.source,
                         plan_id=fresh["plan_id"])

    # --- verification -----------------------------------------------------

    def test_active_generation_is_verified_exactly(self):
        applied = deploy.apply(self.target, TARGET_ID, self.source)
        gen = applied["generation"]
        payload = self.gen_file(gen, "apps/demo.bin")
        original = payload.read_bytes()
        payload.write_bytes(bytes([original[0] ^ 1]) + original[1:])
        self.assert_code("VERIFY_FAILED", deploy.verify, self.target, TARGET_ID)
        self.assert_code("VERIFY_FAILED", deploy.plan, self.target, TARGET_ID, self.source)
        payload.write_bytes(original)
        extra = self.gen_file(gen, "extra.bin")
        extra.write_bytes(b"extra")
        self.assert_code("VERIFY_FAILED", deploy.verify, self.target, TARGET_ID)
        extra.unlink()
        extra.symlink_to(payload)
        self.assert_code("VERIFY_FAILED", deploy.verify, self.target, TARGET_ID)
        extra.unlink()
        root_extra = self.state(deploy.GENERATIONS, gen, "notes.txt")
        root_extra.write_bytes(b"beside the manifest")
        self.assert_code("VERIFY_FAILED", deploy.verify, self.target, TARGET_ID)
        root_extra.unlink()
        root_extra.symlink_to(self.base)
        self.assert_code("VERIFY_FAILED", deploy.verify, self.target, TARGET_ID)
        root_extra.unlink()
        self.assertEqual("VERIFIED", deploy.verify(self.target, TARGET_ID)["status"])

    def test_unsafe_names_in_a_generation_manifest_are_state_errors(self):
        gen = deploy.apply(self.target, TARGET_ID, self.source)["generation"]
        path = self.state(deploy.GENERATIONS, gen, deploy.GENERATION_MANIFEST)
        manifest = json.loads(path.read_text())
        manifest["files"]["../unsafe"] = manifest["files"].pop("apps/demo.bin")
        path.write_text(json.dumps(manifest))
        self.assert_code("STATE_INVALID", deploy.verify, self.target, TARGET_ID)
        code, out = cli("deploy", "verify", "--target", str(self.target), "--target-id", TARGET_ID)
        self.assertEqual((2, "STATE_INVALID"), (code, out["code"]))

    def test_verification_fails_on_unreadable_subtrees(self):
        gen = deploy.apply(self.target, TARGET_ID, self.source)["generation"]
        hidden = self.gen_file(gen, "hidden")
        hidden.mkdir()
        (hidden / "unlisted").write_bytes(b"extra")
        real_scandir = os.scandir

        def failing(path="."):
            if os.fspath(path) == os.fspath(hidden):
                raise PermissionError(13, "synthetic listing failure", os.fspath(path))
            return real_scandir(path)
        with mock.patch.object(os, "scandir", failing):
            self.assert_code("VERIFY_FAILED", deploy.verify, self.target, TARGET_ID)
            self.assert_code("VERIFY_FAILED", deploy.recover, self.target, TARGET_ID)
        os.chmod(hidden, 0)
        try:
            if os.access(hidden, os.R_OK):
                self.skipTest("running with privileges that ignore directory permissions")
            self.assert_code("VERIFY_FAILED", deploy.verify, self.target, TARGET_ID)
            self.assert_code("VERIFY_FAILED", deploy.recover, self.target, TARGET_ID)
        finally:
            os.chmod(hidden, 0o700)

    def test_activation_and_generation_records_are_strict(self):
        gen = deploy.apply(self.target, TARGET_ID, self.source)["generation"]
        active = self.state(deploy.ACTIVE)
        good_active = active.read_text()
        manifest = self.state(deploy.GENERATIONS, gen, deploy.GENERATION_MANIFEST)
        good_manifest = json.loads(manifest.read_text())
        for version in (True, 1.0, 2):
            with self.subTest(record="active", version=version):
                active.write_text(json.dumps({"format_version": version, "generation": gen}))
                self.assert_code("STATE_INVALID", deploy.verify, self.target, TARGET_ID)
        for bad in ("../" + gen, gen.upper(), "g-123", 5, None, ""):
            with self.subTest(record="active", generation=bad):
                active.write_text(json.dumps({"format_version": 1, "generation": bad}))
                self.assert_code("STATE_INVALID", deploy.verify, self.target, TARGET_ID)
        active.write_text(good_active)
        for label, edit in {"bool version": {"format_version": True},
                            "float version": {"format_version": 1.0},
                            "extra key": {"note": "x"}}.items():
            with self.subTest(record="generation", label=label):
                manifest.write_text(json.dumps({**good_manifest, **edit}))
                self.assert_code("STATE_INVALID", deploy.verify, self.target, TARGET_ID)
        manifest.write_text(json.dumps(good_manifest))  # isolate the activation-record check
        self.assertEqual("VERIFIED", deploy.verify(self.target, TARGET_ID)["status"])
        active.write_text(json.dumps({**json.loads(good_active), "note": "x"}))
        self.assert_code("STATE_INVALID", deploy.verify, self.target, TARGET_ID)
        active.write_text(good_active)
        manifest.write_text(json.dumps({**good_manifest, "target_id": "other-target"}))
        self.assert_code("TARGET_MISMATCH", deploy.verify, self.target, TARGET_ID)
        # right digest, wrong size: the size comparison is checked on its own
        files = {name: dict(item) for name, item in good_manifest["files"].items()}
        files["apps/demo.bin"]["size"] += 1
        manifest.write_text(json.dumps({**good_manifest, "files": files}))
        self.assert_code("VERIFY_FAILED", deploy.verify, self.target, TARGET_ID)
        manifest.write_text(json.dumps(good_manifest))
        with mock.patch.object(deploy, "MAX_FILES", 1):
            self.assert_code("STATE_INVALID", deploy.verify, self.target, TARGET_ID)
        journal = self.state(deploy.JOURNAL)
        good_journal = journal.read_text()
        journal.write_text(json.dumps({**json.loads(good_journal), "target_id": "other-target"}))
        before = snapshot(self.target)
        self.assert_code("TARGET_MISMATCH", deploy.recover, self.target, TARGET_ID)
        self.assertEqual(before, snapshot(self.target))
        journal.write_text(good_journal)
        self.assertEqual("VERIFIED", deploy.verify(self.target, TARGET_ID)["status"])

    def test_staged_checksum_mismatch_aborts_before_activation(self):
        old = deploy.apply(self.target, TARGET_ID, self.source)["generation"]
        mutate_source(self.source)

        def corrupt(name):
            if name == "file_staged:apps/demo.bin":
                journal = json.loads(self.state(deploy.JOURNAL).read_text())
                self.gen_file(journal["next"], "apps/demo.bin").write_bytes(b"corrupt after stage")
        self.assert_code("VERIFY_FAILED", deploy.apply, self.target, TARGET_ID, self.source, hook=corrupt)
        self.assertEqual(old, deploy.verify(self.target, TARGET_ID)["generation"])

    # --- transaction, rollback and recovery -------------------------------

    def test_backup_retained_and_rollback_restores_old_bytes(self):
        old_active = deploy.apply(self.target, TARGET_ID, self.source)["generation"]
        old_bytes = self.gen_file(old_active, "apps/demo.bin").read_bytes()
        (self.target / "saves").mkdir()
        (self.target / "saves/game.sav").write_bytes(b"user save")
        mutate_source(self.source)
        events = []
        result = deploy.apply(self.target, TARGET_ID, self.source, hook=events.append)
        self.assertEqual(old_active, result["backup_generation"])
        self.assertEqual(old_bytes, self.gen_file(old_active, "apps/demo.bin").read_bytes())
        rolled = deploy.recover(self.target, TARGET_ID, rollback_committed=True)
        self.assertEqual(old_active, rolled["generation"])
        self.assertEqual(old_active, deploy.verify(self.target, TARGET_ID)["generation"])
        self.assertEqual(b"user save", (self.target / "saves/game.sav").read_bytes())
        self.assertEqual("ROLLED_BACK", deploy.recover(self.target, TARGET_ID, rollback_committed=True)["status"])

    def test_rollback_refuses_a_damaged_backup(self):
        old = deploy.apply(self.target, TARGET_ID, self.source)["generation"]
        mutate_source(self.source)
        new = deploy.apply(self.target, TARGET_ID, self.source)["generation"]
        self.gen_file(old, "apps/demo.bin").write_bytes(b"damaged backup")
        before = snapshot(self.target)
        self.assert_code("VERIFY_FAILED", deploy.recover, self.target, TARGET_ID, rollback_committed=True)
        self.assertEqual(before, snapshot(self.target))
        self.assertEqual(new, deploy.verify(self.target, TARGET_ID)["generation"])

    def test_inconsistent_state_fails_closed(self):
        first = deploy.apply(self.target, TARGET_ID, self.source)["generation"]
        mutate_source(self.source)
        second = deploy.apply(self.target, TARGET_ID, self.source)["generation"]
        journal = json.loads(self.state(deploy.JOURNAL).read_text())
        for label, edit in {
            "rolled back but new active": {"state": "rolled_back"},
            "foreign active": {"previous": first, "next": "g-" + "1" * 32, "transaction": "g-" + "1" * 32},
            "transaction mismatch": {"transaction": first},
            "bool version": {"format_version": True},
        }.items():
            with self.subTest(label=label):
                self.state(deploy.JOURNAL).write_text(json.dumps({**journal, **edit}))
                before = snapshot(self.target)
                self.assert_code("STATE_INVALID", deploy.recover, self.target, TARGET_ID)
                self.assertEqual(before, snapshot(self.target))
        self.state(deploy.JOURNAL).write_text(json.dumps(journal))
        self.assertEqual(second, deploy.verify(self.target, TARGET_ID)["generation"])

    def test_journal_schema_is_complete_for_apply_and_recover(self):
        deploy.apply(self.target, TARGET_ID, self.source)
        journal = json.loads(self.state(deploy.JOURNAL).read_text())
        broken = {
            "missing previous": {k: v for k, v in journal.items() if k != "previous"},
            "missing files": {k: v for k, v in journal.items() if k != "files"},
            "empty files": {**journal, "files": {}},
            "bad file spec": {**journal, "files": {"a.bin": {"sha256": "0", "size": 1}}},
            "unsupported version": {**journal, "format_version": 2},
            "unknown key": {**journal, "note": "x"},
            "unknown state": {**journal, "state": "done"},
            "previous equals next": {**journal, "previous": journal["next"]},
            "unsafe file name": {**journal, "files": {"../unsafe": next(iter(journal["files"].values()))}},
        }
        mutate_source(self.source)
        for label, record in broken.items():
            with self.subTest(label=label):
                self.state(deploy.JOURNAL).write_text(json.dumps(record))
                before = snapshot(self.target)
                self.assert_code("STATE_INVALID", deploy.recover, self.target, TARGET_ID)
                self.assert_code("STATE_INVALID", deploy.apply, self.target, TARGET_ID, self.source)
                code, out = cli("deploy", "recover", "--target", str(self.target), "--target-id", TARGET_ID)
                self.assertEqual((2, "ERROR", "STATE_INVALID"), (code, out["status"], out["code"]))
                self.assertEqual(before, snapshot(self.target))
        self.state(deploy.JOURNAL).write_text(json.dumps(journal))
        with mock.patch.object(deploy, "MAX_FILES", 1):
            self.assert_code("STATE_INVALID", deploy.recover, self.target, TARGET_ID)
        # First deploy interrupted (no previous generation to load): the journal schema
        # alone must still reject an over-limit file map.
        fresh = self.base / "fresh"
        shutil.copytree(FIXTURE / "target", fresh)

        def crash(name):
            if name == "generation_created":
                raise RuntimeError("synthetic power loss")
        with self.assertRaises(RuntimeError):
            deploy.apply(fresh, TARGET_ID, FIXTURE / "source", hook=crash)
        with mock.patch.object(deploy, "MAX_FILES", 1):
            self.assert_code("STATE_INVALID", deploy.recover, fresh, TARGET_ID)
        self.assertEqual("ROLLED_BACK", deploy.recover(fresh, TARGET_ID)["status"])

    def test_apply_rereads_the_generation_manifest_before_activation(self):
        old = deploy.apply(self.target, TARGET_ID, self.source)["generation"]
        mutate_source(self.source)

        def rewrite(name):
            if name == "manifest_durable":
                journal = json.loads(self.state(deploy.JOURNAL).read_text())
                path = self.state(deploy.GENERATIONS, journal["next"], deploy.GENERATION_MANIFEST)
                manifest = json.loads(path.read_text())
                manifest["files"].pop("config/demo.json")
                path.write_text(json.dumps(manifest))
        with self.assertRaises(deploy.DeployError):
            deploy.apply(self.target, TARGET_ID, self.source, hook=rewrite)
        self.assertEqual(old, deploy.verify(self.target, TARGET_ID)["generation"])

    def test_recovery_never_reports_success_on_a_damaged_selected_generation(self):
        first = deploy.apply(self.target, TARGET_ID, self.source)["generation"]
        mutate_source(self.source)
        second = deploy.apply(self.target, TARGET_ID, self.source)["generation"]
        good = self.gen_file(second, "apps/demo.bin").read_bytes()
        # Committed and active, but the active generation is damaged: not ALREADY_COMMITTED.
        self.gen_file(second, "apps/demo.bin").write_bytes(b"damaged active")
        before = snapshot(self.target)
        self.assert_code("VERIFY_FAILED", deploy.recover, self.target, TARGET_ID)
        self.assertEqual(before, snapshot(self.target))
        self.gen_file(second, "apps/demo.bin").write_bytes(good)
        # Pending journal while activation already names `previous`: verify it before finalizing.
        journal = json.loads(self.state(deploy.JOURNAL).read_text())
        self.state(deploy.JOURNAL).write_text(json.dumps({**journal, "state": "verified"}))
        self.state(deploy.ACTIVE).write_text(json.dumps({"format_version": 1, "generation": first}))
        self.gen_file(first, "apps/demo.bin").write_bytes(b"damaged previous")
        before = snapshot(self.target)
        self.assert_code("VERIFY_FAILED", deploy.recover, self.target, TARGET_ID)
        self.assertEqual(before, snapshot(self.target))
        # Already rolled back onto a damaged generation: not ROLLED_BACK either.
        self.state(deploy.JOURNAL).write_text(json.dumps({**journal, "state": "rolled_back"}))
        self.assert_code("VERIFY_FAILED", deploy.recover, self.target, TARGET_ID)

    def test_apply_refuses_to_overwrite_an_unrecovered_journal(self):
        deploy.apply(self.target, TARGET_ID, self.source)
        mutate_source(self.source)

        def crash(name):
            if name == "verified":
                raise RuntimeError("synthetic power loss")
        with self.assertRaises(RuntimeError):
            deploy.apply(self.target, TARGET_ID, self.source, hook=crash)
        journal = self.state(deploy.JOURNAL).read_bytes()
        self.assert_code("RECOVERY_REQUIRED", deploy.apply, self.target, TARGET_ID, self.source)
        self.assertEqual(journal, self.state(deploy.JOURNAL).read_bytes())
        self.assertEqual("ROLLED_BACK", deploy.recover(self.target, TARGET_ID)["status"])
        self.assertEqual("APPLIED", deploy.apply(self.target, TARGET_ID, self.source)["status"])

    def test_interrupted_rollback_is_completed_by_recover(self):
        old = deploy.apply(self.target, TARGET_ID, self.source)["generation"]
        mutate_source(self.source)
        deploy.apply(self.target, TARGET_ID, self.source)

        def crash(name):
            if name == "activation_restored":
                raise RuntimeError("crash after rollback activation")
        with self.assertRaisesRegex(RuntimeError, "after rollback"):
            deploy.recover(self.target, TARGET_ID, hook=crash, rollback_committed=True)
        result = deploy.recover(self.target, TARGET_ID)
        self.assertEqual("ROLLED_BACK", result["status"])
        self.assertEqual(old, deploy.verify(self.target, TARGET_ID)["generation"])

    def _fault_matrix(self, operation_events, run, recover_kwargs):
        for index, fault in enumerate(operation_events):
            with self.subTest(fault=fault):
                target = self.base / f"fault-{run}-{index}"
                source = self.base / f"source-{run}-{index}"
                shutil.copytree(FIXTURE / "target", target)
                shutil.copytree(FIXTURE / "source", source)
                old_generation = deploy.apply(target, TARGET_ID, source)["generation"]
                mutate_source(source)
                new_generation = deploy.apply(target, TARGET_ID, source)["generation"] if run == "rollback" else None
                (target / "saves").mkdir()
                (target / "saves/save.bin").write_bytes(b"keep")

                def crash(name):
                    if name == fault:
                        raise RuntimeError("synthetic power loss at " + name)
                with self.assertRaisesRegex(RuntimeError, "power loss"):
                    if run == "apply":
                        deploy.apply(target, TARGET_ID, source, hook=crash)
                    else:
                        deploy.recover(target, TARGET_ID, hook=crash, rollback_committed=True)
                deploy.recover(target, TARGET_ID, **recover_kwargs)
                self.assertEqual(deploy.recover(target, TARGET_ID, **recover_kwargs)["status"] in
                                 ("ROLLED_BACK", "ALREADY_COMMITTED", "NOTHING_TO_RECOVER"), True)
                active = deploy.verify(target, TARGET_ID)["generation"]  # whole generation, bytes verified
                journal = json.loads((target / deploy.STATE_DIR / deploy.JOURNAL).read_text())
                self.assertEqual(b"keep", (target / "saves/save.bin").read_bytes())
                if run == "apply":
                    self.assertIn(journal["state"], ("rolled_back", "committed"))
                    self.assertEqual(old_generation if journal["state"] == "rolled_back" else journal["next"], active)
                else:
                    self.assertEqual("rolled_back", journal["state"])
                    self.assertEqual(old_generation, active)
                    self.assertNotEqual(new_generation, active)

    def test_step_order_and_fault_recovery_at_every_apply_seam(self):
        deploy.apply(self.target, TARGET_ID, self.source)
        mutate_source(self.source)
        events = []

        def observe(name):
            events.append(name)
            if name in ("journal_staging_durable", "generation_created"):
                self.assertEqual("staging", json.loads(self.state(deploy.JOURNAL).read_text())["state"])
            if name == "activation_durable":
                journal = json.loads(self.state(deploy.JOURNAL).read_text())
                self.assertEqual("verified", journal["state"])
                self.assertEqual(json.loads(self.state(deploy.ACTIVE).read_text())["generation"], journal["next"])
        deploy.apply(self.target, TARGET_ID, self.source, hook=observe)
        required = ["journal_staging_durable", "generation_created", "file_staged:apps/demo.bin",
                    "manifest_durable", "verified", "journal_verified_durable", "activation_durable",
                    "journal_committed_durable"]
        positions = [events.index(x) for x in required]
        self.assertEqual(sorted(positions), positions)
        self._fault_matrix(events, "apply", {})

    def test_fault_recovery_at_every_rollback_seam(self):
        deploy.apply(self.target, TARGET_ID, self.source)
        mutate_source(self.source)
        deploy.apply(self.target, TARGET_ID, self.source)
        events = []
        deploy.recover(self.target, TARGET_ID, hook=events.append, rollback_committed=True)
        self.assertEqual(["recovery_started", "activation_restored:before", "activation_restored",
                          "journal_rollback_durable:before", "journal_rollback_durable", "recovered"], events)
        self._fault_matrix(events, "rollback", {"rollback_committed": True})

    # --- CLI ----------------------------------------------------------------

    def test_cli_requires_confirmation_and_reviewed_plan(self):
        args = ["deploy", "plan", "--target", str(self.target), "--target-id", TARGET_ID, "--source", str(self.source)]
        code, report = cli(*args)
        self.assertEqual((0, "DRY_RUN"), (code, report["status"]))
        apply_args = ["deploy", "apply"] + args[2:]
        code, out = cli(*apply_args)
        self.assertEqual((2, "CONFIRM_REQUIRED"), (code, out["code"]))
        code, out = cli(*apply_args, "--confirm")
        self.assertEqual((2, "PLAN_REQUIRED"), (code, out["code"]))
        code, applied = cli(*apply_args, "--confirm", "--plan-id", report["plan_id"])
        self.assertEqual((0, "APPLIED"), (code, applied["status"]))
        self.assertEqual("VERIFIED", cli("deploy", "verify", "--target", str(self.target),
                                         "--target-id", TARGET_ID)[1]["status"])

    def test_cli_rollback_switches_back_to_the_previous_generation(self):
        first = deploy.apply(self.target, TARGET_ID, self.source)["generation"]
        mutate_source(self.source)
        second = deploy.apply(self.target, TARGET_ID, self.source)["generation"]
        base = ["--target", str(self.target), "--target-id", TARGET_ID]
        code, out = cli("deploy", "recover", *base)
        self.assertEqual((0, "ALREADY_COMMITTED", second), (code, out["status"], out["generation"]))
        code, out = cli("deploy", "rollback", *base)
        self.assertEqual((0, "ROLLED_BACK", first, second),
                         (code, out["status"], out["generation"], out["discarded_generation"]))
        self.assertEqual(first, deploy.verify(self.target, TARGET_ID)["generation"])

    def test_cli_empty_paths_never_mean_the_current_directory(self):
        # An empty or unset shell variable must not select the marked directory we stand in.
        previous = os.getcwd()
        os.chdir(self.target)
        try:
            plan_id = deploy.plan(self.target, TARGET_ID, self.source)["plan_id"]  # valid for the cwd
            before = snapshot(self.target)
            for verb, extra in (("plan", ["--source", str(self.source)]),
                                ("apply", ["--source", str(self.source), "--confirm", "--plan-id", plan_id])):
                with self.subTest(verb=verb):
                    code, out = cli("deploy", verb, "--target", "", "--target-id", TARGET_ID, *extra)
                    self.assertEqual((2, "TARGET_INVALID"), (code, out["code"]))
            os.chdir(self.source)
            code, out = cli("deploy", "plan", "--target", str(self.target), "--target-id", TARGET_ID, "--source", "")
            self.assertEqual((2, "SOURCE_INVALID"), (code, out["code"]))
            self.assertEqual(before, snapshot(self.target))
        finally:
            os.chdir(previous)

    def test_recover_on_a_fresh_target_reports_nothing_to_recover(self):
        before = snapshot(self.target)
        self.assertEqual("NOTHING_TO_RECOVER", deploy.recover(self.target, TARGET_ID)["status"])
        code, out = cli("deploy", "recover", "--target", str(self.target), "--target-id", TARGET_ID)
        self.assertEqual((0, "NOTHING_TO_RECOVER"), (code, out["status"]))
        self.assertEqual(before, snapshot(self.target))

    def test_every_protected_kind_is_refused_as_protected(self):
        for kind in sorted(deploy.PROTECTED_KINDS | {"original", "stock", "original_sd", "stock_media", "nor", "device"}):
            for spelling in (kind, kind.upper()):
                with self.subTest(kind=spelling):
                    write_marker(self.target, kind=spelling)
                    self.assert_refused_without_writes("TARGET_PROTECTED")

    def test_cli_argument_errors_are_json(self):
        for args in (["deploy", "plan", "--target-id", TARGET_ID],
                     ["deploy", "launch", "--target", str(self.target), "--target-id", TARGET_ID],
                     ["deploy", "verify", "--target", str(self.target), "--target-id", TARGET_ID, "--bogus"]):
            with self.subTest(args=args[1:3]):
                err = StringIO()
                with contextlib.redirect_stderr(err):
                    code, out = cli(*args)
                self.assertEqual((2, "ERROR", "USAGE_INVALID"), (code, out["status"], out["code"]))
                self.assertEqual("", err.getvalue())

    def test_cli_reports_documented_codes_for_storage_failures(self):
        deploy.apply(self.target, TARGET_ID, self.source)
        with mock.patch.object(deploy.storage, "atomic_write",
                               side_effect=deploy.storage.StorageError("read_only", "synthetic")):
            mutate_source(self.source)
            plan_id = deploy.plan(self.target, TARGET_ID, self.source)["plan_id"]
            before = snapshot(self.base)
            code, out = cli("deploy", "apply", "--target", str(self.target), "--target-id", TARGET_ID,
                            "--source", str(self.source), "--confirm", "--plan-id", plan_id)
            self.assertEqual(before, snapshot(self.base))
        self.assertEqual((2, "ERROR", "IO_ERROR"), (code, out["status"], out["code"]))


if __name__ == "__main__":
    unittest.main()
