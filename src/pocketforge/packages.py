"""Offline v1 app packages for an explicitly marked host target."""
from dataclasses import dataclass
import hashlib
import json
import os
from pathlib import Path
import stat

from . import deploy, manifest
from .registry import _directory

MAX_FILES = 128
MAX_PATH = 256
MAX_FILE = 8 << 20
MAX_TOTAL = 32 << 20
DESCRIPTOR = "package.json"
RESERVED = {DESCRIPTOR, ".disabled"}


@dataclass
class Package:
    descriptor: bytes
    record: dict
    payload: dict


def _invalid(message):
    deploy._fail("PACKAGE_INVALID", message)


def _integer(token):
    # A sentinel outside every v1 numeric range also classifies arbitrarily wide headers.
    if len(token.lstrip("-")) > 10:
        return -10**10 if token.startswith("-") else 10**10
    return int(token)


def _descriptor(raw):
    record = json.loads(raw.decode("utf-8"), object_pairs_hook=deploy._unique_pairs,
                        parse_int=_integer, parse_constant=deploy._reject_constant)
    if not isinstance(record, dict):
        _invalid("expected a package object")
    version = record.get("format_version")
    if type(version) is int and version > 1:
        deploy._fail("FORMAT_VERSION_UNSUPPORTED", "unsupported package format")
    if not deploy._is_v1(version) or set(record) != {"format_version", "id", "version", "files"}:
        _invalid("invalid package v1 envelope")
    rows = record["files"]
    if not isinstance(rows, list) or not 1 <= len(rows) <= MAX_FILES:
        _invalid("invalid file count")
    names = []
    total = 0
    for row in rows:
        if not isinstance(row, dict) or set(row) != {"path", "size", "sha256", "mode"}:
            _invalid("invalid file fields")
        name, size, digest = row["path"], row["size"], row["sha256"]
        if not isinstance(name, str) or len(name.encode()) > MAX_PATH:
            _invalid("invalid path length")
        if type(size) is not int or not 0 <= size <= MAX_FILE:
            _invalid("invalid file size")
        if not isinstance(digest, str) or not deploy.SHA256_RE.fullmatch(digest):
            _invalid("invalid SHA-256")
        if row["mode"] not in ("0644", "0755"):
            _invalid("invalid file mode")
        names.append(name)
        total += size
    if names != sorted(names) or "manifest.json" not in names or total > MAX_TOTAL:
        _invalid("invalid file list, manifest or total size")
    deploy._check_names(names, "PACKAGE_INVALID", RESERVED)
    return record


def _contents(fd, entries, payload, installed, prefix=""):
    """Match the actual directory to the declared tree, refusing unexpected directories early."""
    expected = set(entries)
    with os.scandir(fd) as listing:
        for entry in listing:
            name = entry.name
            if name not in expected:
                _invalid(f"unexpected entry: {prefix}{name}")
            expected.remove(name)
            node = entries[name]
            if node is None:  # previously opened package descriptor
                continue
            if isinstance(node, dict):
                with _directory(name, parent=fd) as child:
                    _contents(child, node, payload, installed, prefix + name + "/")
                continue
            row = node[0]
            mode = int(row["mode"], 8) if installed else None
            data = deploy._read_regular(name, row["size"], parent=fd, mode=mode)
            if len(data) != row["size"] or hashlib.sha256(data).hexdigest() != row["sha256"]:
                deploy._fail("CHECKSUM_MISMATCH", f"size or SHA-256 differs: {row['path']}")
            payload[row["path"]] = data
    if expected:
        _invalid(f"missing entry: {prefix}{min(expected)}")


def _load(path, *, installed=False):
    """Verify once and retain these exact bounded bytes for staging."""
    try:
        with _directory(path) as fd:
            raw = deploy._read_regular(DESCRIPTOR, deploy.MAX_JSON_BYTES, parent=fd,
                                       mode=0o644 if installed else None)
            if len(raw) > deploy.MAX_JSON_BYTES:
                _invalid("package descriptor exceeds JSON envelope limit")
            record = _descriptor(raw)
            entries = {DESCRIPTOR: None}
            for row in record["files"]:
                parts = row["path"].split("/")
                parent = entries
                for part in parts[:-1]:
                    parent = parent.setdefault(part, {})
                parent[parts[-1]] = (row,)
            payload = {}
            _contents(fd, entries, payload, installed)
        result = manifest.validate_bytes(payload["manifest.json"])
        if not result["valid"]:
            _invalid(result["errors"][0]["code"])
        app = result["manifest"]
        if record["id"] != app["id"] or record["version"] != app["version"]:
            _invalid("package identity or version differs from manifest")
        assets = app.get("assets", {})
        references = [app["entrypoint"], *assets.get("screenshots", [])]
        references.extend(assets[key] for key in ("icon", "splash") if key in assets)
        if any(name not in payload for name in references):
            _invalid("manifest references an unlisted file")
        return Package(raw, record, payload)
    except (OSError, ValueError, RecursionError) as exc:
        _invalid(str(exc))
