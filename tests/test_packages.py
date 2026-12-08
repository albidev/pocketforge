"""Generate disposable package directories and exercise the real host entry points."""
import hashlib
import json
import os
from pathlib import Path
import tempfile
import unittest

from pocketforge import deploy, packages


ID = "org.pocketforge.demo"
MANIFEST = Path(__file__).parent / "fixtures/manifest/valid_minimal.json"


def encoded(value):
    return json.dumps(value, separators=(",", ":")).encode()


def package(path, version="1.0.0", extra=None, edit_manifest=None):
    path.mkdir()
    app = json.loads(MANIFEST.read_bytes())
    app["version"] = version
    if edit_manifest:
        app.update(edit_manifest)
    payload = {"manifest.json": encoded(app), "bin/demo.pfapp": b"inert:" + version.encode()}
    payload.update(extra or {})
    files = []
    for name, content in sorted(payload.items()):
        leaf = path / name
        leaf.parent.mkdir(parents=True, exist_ok=True)
        leaf.write_bytes(content)
        files.append({"path": name, "size": len(content),
                      "sha256": hashlib.sha256(content).hexdigest(),
                      "mode": "0755" if name == app["entrypoint"] else "0644"})
    record = {"format_version": 1, "id": ID, "version": version, "files": files}
    (path / "package.json").write_bytes(encoded(record))
    return record


class Fixture(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.base = Path(temp.name).resolve()
        self.src = self.base / "source"
        self.record = package(self.src)

    def rejected(self, code, function, *args, **kwargs):
        with self.assertRaises(deploy.DeployError) as caught:
            function(*args, **kwargs)
        self.assertEqual(code, caught.exception.status)


class PackageFormat(Fixture):
    def write(self, record):
        (self.src / "package.json").write_bytes(encoded(record))

    def test_exact_package(self):
        result = packages._load(self.src)
        self.assertEqual(result.record, self.record)
        self.assertEqual(result.payload["bin/demo.pfapp"], b"inert:1.0.0")

    def test_size_and_digest_both_positions(self):
        for index in (0, 1):
            for field, value in (("size", 0), ("sha256", "0" * 64)):
                with self.subTest(index=index, field=field):
                    row = self.record["files"][index]
                    original = row[field]
                    row[field] = value
                    self.write(self.record)
                    self.rejected("CHECKSUM_MISMATCH", packages._load, self.src)
                    row[field] = original

    def test_row_grammar_both_positions(self):
        for index in (0, 1):
            for field, value in (("path", "../bad"), ("path", "\ud800"), ("mode", "0777"),
                                 ("mode", 493), ("sha256", "x" * 64), ("size", True),
                                 ("size", -1), ("extra", None)):
                with self.subTest(index=index, field=field):
                    copy = json.loads(encoded(self.record))
                    copy["files"][index][field] = value
                    self.write(copy)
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
            leaf.rmdir() if name == "dir" else leaf.unlink()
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
        for raw in (b'{"format_version":true}', b'{"format_version":1,"format_version":1}',
                    b'{"x":NaN}', b'\xff', b'[]', b'{"n":12345678901}'):
            leaf.write_bytes(raw)
            self.rejected("PACKAGE_INVALID", packages._load, self.src)
        blob = encoded(self.record).ljust(deploy.MAX_JSON_BYTES, b" ")
        leaf.write_bytes(blob)
        packages._load(self.src)
        leaf.write_bytes(blob + b" ")
        self.rejected("PACKAGE_INVALID", packages._load, self.src)

    def test_count_bound(self):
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
