"""Host discovery and compiled PFA v1 app listings (contracts/APP_REGISTRY.md)."""
from collections import Counter, deque
from contextlib import contextmanager
from dataclasses import dataclass, field
import errno
import os
from pathlib import Path
import stat
import struct

from . import manifest, storage

MAX_APPS = 128
HEADER = struct.Struct("<3sBI")
RECORD = struct.Struct("<BBH256s129s129s65s257s")
MAX_BYTES = HEADER.size + RECORD.size * MAX_APPS
STATES = ("OK", "DISABLED", "INCOMPATIBLE", "INVALID", "ID_MISMATCH", "DUPLICATE")
REASONS = (
    "NONE", "MARKER", "ABI_INCOMPATIBLE", "RUNTIME_INCOMPATIBLE", "FILE_READ", "FILE_TOO_LARGE",
    "JSON_UTF8_INVALID", "JSON_DUPLICATE_KEY", "JSON_INVALID", "TYPE_INVALID", "FIELD_MISSING",
    "FIELD_UNKNOWN", "FORMAT_VERSION_UNSUPPORTED", "APP_ID_INVALID", "VERSION_INVALID",
    "LIMIT_EXCEEDED", "PATH_UNSAFE", "CAPABILITY_UNKNOWN_REQUIRED", "ID_MISMATCH", "DUPLICATE",
)
CAPS = ("display", "input", "audio", "storage.app_data", "storage.readonly", "power.battery",
        "power.backlight", "usb.host", "network.client")
FIELDS = ("directory", "id", "name", "version", "entrypoint")


class RegistryError(ValueError):
    def __init__(self, code, message):
        super().__init__(message)
        self.code = code


def _invalid(message):
    raise RegistryError("INVALID", message)


def _identity(info):
    return info.st_dev, info.st_ino


@dataclass
class _InputIdentities:
    known: set = field(default_factory=set)
    complete: bool = True


def _search_access():
    return getattr(os, "O_SEARCH", 0) or getattr(os, "O_PATH", 0) or os.O_RDONLY


@contextmanager
def _directory(path, *, parent=None, access=os.O_RDONLY):
    fd = os.open(path, access | os.O_DIRECTORY | os.O_NOFOLLOW, dir_fd=parent)
    try:
        yield fd
    finally:
        os.close(fd)


def _read_regular(name, info, limit, *, directory=None):
    if not stat.S_ISREG(info.st_mode) or not info.st_mode & 0o444:
        raise OSError("expected a readable regular file")
    flags = os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK
    with os.fdopen(os.open(name, flags, dir_fd=directory), "rb") as stream:
        if not os.path.samestat(info, os.fstat(stream.fileno())):
            raise OSError("input changed")
        return stream.read(limit + 1)


def _entry(root, name, protected):
    row = dict.fromkeys(FIELDS, "")
    row.update(directory=name, required=[], state="INVALID", reason="FILE_READ")
    identified = False
    try:
        with _directory(name, parent=root, access=_search_access()) as app:
            inputs = {}
            for leaf in ("manifest.json", ".disabled"):
                try:
                    info = os.stat(leaf, dir_fd=app, follow_symlinks=False)
                except FileNotFoundError:
                    continue
                inputs[leaf] = info
                protected.known.add(_identity(info))
            identified = True
            if "manifest.json" not in inputs:
                return row
            disabled = ".disabled" in inputs
            if disabled and not stat.S_ISREG(inputs[".disabled"].st_mode):
                return row
            # Metadata needs only search permission. Listing a valid app also requires read access.
            with _directory(".", parent=app) as readable:
                data = _read_regular("manifest.json", inputs["manifest.json"],
                                     manifest.MAX_FILE_BYTES, directory=readable)
    except OSError:
        if not identified:
            protected.complete = False
        return row

    result = manifest.validate_bytes(data)
    reason = "NONE"
    state = "OK"
    if not result["valid"]:
        reason = result["errors"][0]["code"]
        if reason in ("ABI_INCOMPATIBLE", "RUNTIME_INCOMPATIBLE"):
            state = "INCOMPATIBLE"
            result = manifest._validate_bytes(data, check_compatibility=False)
        if not result["valid"]:
            row["reason"] = result["errors"][0]["code"]
            return row
    value = result["manifest"]
    if value["id"] != name:
        state, reason = "ID_MISMATCH", "ID_MISMATCH"
    elif state == "OK" and disabled:
        state, reason = "DISABLED", "MARKER"
    row.update((field, value[field]) for field in FIELDS[1:])
    row.update(state=state, reason=reason, required=value["capabilities"]["required"])
    return row


def _encode(rows):
    data = bytearray(HEADER.pack(b"PFA", 1, len(rows)))
    counts = Counter(row["id"] for row in rows if row["id"])
    for row in rows:
        if counts[row["id"]] > 1:
            row.update(state="DUPLICATE", reason="DUPLICATE")
        mask = sum(1 << CAPS.index(cap) for cap in row["required"])
        data.extend(RECORD.pack(STATES.index(row["state"]), REASONS.index(row["reason"]), mask,
                                os.fsencode(row["directory"]),
                                *(row[key].encode() for key in FIELDS[1:])))
    return bytes(data)


def _check_output_identity(info, forbidden):
    if _identity(info) in forbidden:
        raise RegistryError("OUTPUT_INVALID", "output path passes through an input")


def _check_parent_ancestry(fd, flags, forbidden):
    current = os.dup(fd)
    try:
        while True:
            info = os.fstat(current)
            _check_output_identity(info, forbidden)
            parent = os.open("..", flags, dir_fd=current)
            os.close(current)
            current = parent
            if os.path.samestat(info, os.fstat(current)):
                return
    finally:
        os.close(current)


@contextmanager
def _output_parent(path, forbidden):
    # Keep '..' and expand each link relative to its containing directory.
    path = path.absolute()
    parts = deque(path.parts[1:])
    access = _search_access()
    flags = access | os.O_DIRECTORY | os.O_NOFOLLOW
    fd = os.open(path.anchor, flags)
    links = 0
    try:
        _check_output_identity(os.fstat(fd), forbidden)
        while parts:
            part = parts.popleft()
            info = os.stat(part, dir_fd=fd, follow_symlinks=False)
            _check_output_identity(info, forbidden)
            if stat.S_ISLNK(info.st_mode):
                links += 1
                if links > 40:
                    raise OSError(errno.ELOOP, "too many output parent symlinks")
                target = Path(os.readlink(part, dir_fd=fd))
                parts.extendleft(reversed(target.parts))
                continue
            child = os.open(part, flags, dir_fd=fd)
            os.close(fd)
            fd = child
            _check_output_identity(os.fstat(fd), forbidden)
        _check_parent_ancestry(fd, flags, forbidden)
        with _directory(".", parent=fd) as publish_fd:
            yield publish_fd
    finally:
        os.close(fd)


def _output(root_info, output, data, protected, *, require_single_link=False):
    if os.path.basename(output) in ("", ".", ".."):
        raise RegistryError("OUTPUT_INVALID", "output requires a filename")
    path = Path(output)
    try:
        forbidden = protected | {_identity(root_info)}
        with _output_parent(path.parent, forbidden) as fd:
            storage.atomic_write_at(fd, path.name, data, protected,
                                    require_single_link=require_single_link)
    except storage.StorageError as exc:
        code = "OUTPUT_INVALID" if exc.status == storage.INVALID else "IO"
        raise RegistryError(code, str(exc)) from exc


def build_index(root, output):
    if not os.fspath(root):
        raise RegistryError("IO", "empty apps root")
    protected = _InputIdentities()
    with _directory(Path(root)) as fd:
        names = []
        with os.scandir(fd) as inputs:
            for entry in inputs:
                if entry.name.startswith(".") or not entry.is_dir(follow_symlinks=False):
                    continue
                if len(names) == MAX_APPS or len(os.fsencode(entry.name)) > 255:
                    raise RegistryError("LIMIT_EXCEEDED", "apps root exceeds PFA1 bounds")
                names.append(entry.name)
        rows = [_entry(fd, name, protected) for name in sorted(names, key=os.fsencode)]
        data = _encode(rows)
        _output(os.fstat(fd), output, data, protected.known,
                require_single_link=not protected.complete)
    return {"count": len(rows), "bytes": len(data)}


def _field(field):
    value, end, padding = field.partition(b"\0")
    if not end or any(padding):
        _invalid("unterminated field or nonzero padding")
    return value


def decode(data):
    if len(data) < 4 or data[:3] != b"PFA":
        _invalid("invalid registry envelope")
    if data[3] != 1:
        raise RegistryError("VERSION", "unsupported registry version")
    if len(data) < HEADER.size:
        _invalid("invalid registry size")
    _, _, count = HEADER.unpack_from(data)
    if count > MAX_APPS or len(data) != HEADER.size + count * RECORD.size:
        _invalid("invalid registry layout")
    rows = []
    previous = b""
    for state, reason, mask, *fields in RECORD.iter_unpack(memoryview(data)[HEADER.size:]):
        directory, *values = map(_field, fields)
        if directory <= previous or directory.startswith(b".") or b"/" in directory:
            _invalid("invalid directory or order")
        previous = directory
        pairs = ((0,), (1,), (2, 3), range(4, 18), (18,), (19,))
        if state >= len(pairs) or reason not in pairs[state] or mask >= 1 << len(CAPS):
            _invalid("invalid state, reason or capabilities")
        try:
            row = dict(zip(FIELDS[1:], (value.decode() for value in values), strict=True))
            if state == 3:
                if any(values) or mask:
                    _invalid("invalid entry carries metadata")
            else:
                manifest._listing_fields(row)
                matches = row["id"].encode() == directory
                if state != 5 and matches == (state == 4):
                    _invalid("inconsistent directory and ID")
        except (UnicodeError, manifest._ManifestError) as exc:
            raise RegistryError("INVALID", "invalid listing fields") from exc
        row.update(directory=os.fsdecode(directory), state=STATES[state], reason=REASONS[reason],
                   required=[name for bit, name in enumerate(CAPS) if mask & (1 << bit)])
        rows.append(row)
    ids = Counter(row["id"] for row in rows if row["id"])
    for row in rows:
        if (row["state"] == "DUPLICATE") != (ids[row["id"]] > 1):
            _invalid("inconsistent duplicate label")
    return rows


def list_index(path):
    if not os.fspath(path):
        raise RegistryError("IO", "empty index path")
    info = os.stat(path, follow_symlinks=False)
    entries = decode(_read_regular(path, info, MAX_BYTES))
    return {"count": len(entries), "entries": entries}
