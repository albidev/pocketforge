"""PFEM v1 map validation and lexical argv construction. See docs/contracts/EMULATOR.md."""
import os
import re
import stat
from dataclasses import dataclass
from enum import IntEnum
from pathlib import Path

from .catalog import SYSTEM_IDS
from .storage import MAX_RELATIVE_BYTES, StorageError, _relative_path

MAX_FILE = 4096
MAX_ARGC = 16
MAX_TOKEN = 255
ARGV_BYTES = 4096
_VERSION = rb"(?:\xef\xbb\xbf)?PFEM ([1-9][0-9]*)\r?"
_HEADER = re.compile(_VERSION + rb"\n")


class Status(IntEnum):
    OK = 0
    CORRUPT = 1
    UNSUPPORTED = 2
    NO_ADAPTER = 3
    INVALID = 4
    LIMIT = 5
    UNKNOWN_SYSTEM = 6
    DUPLICATE = 7
    IO = 8


class EmulatorError(ValueError):
    def __init__(self, status):
        super().__init__(status.name)
        self.status = status


@dataclass(frozen=True)
class Entry:
    executable: str
    core: str
    args: tuple[str, ...]


@dataclass(frozen=True)
class Plan:
    cwd: str
    argv: tuple[str, ...]


def _relative(value, status):
    try:
        _relative_path(value)
    except StorageError:
        raise EmulatorError(status) from None


def parse_map(data: bytes) -> dict[str, Entry]:
    if not isinstance(data, bytes):
        raise EmulatorError(Status.INVALID)
    header = _HEADER.match(data)
    if not header:
        raise EmulatorError(Status.CORRUPT)
    if header.end(1) - header.start(1) != 1 or data[header.start(1)] != ord("1"):
        raise EmulatorError(Status.UNSUPPORTED)
    if len(data) > MAX_FILE:
        raise EmulatorError(Status.LIMIT)
    if header.end() != 7:
        raise EmulatorError(Status.CORRUPT)
    if not data.endswith(b"\n") or b"\0" in data or b"\r" in data:
        raise EmulatorError(Status.CORRUPT)
    try:
        lines = data[header.end():].decode("utf-8").split("\n")
    except UnicodeDecodeError:
        raise EmulatorError(Status.CORRUPT) from None
    entries = {}
    for line in lines[:-1]:
        fields = line.split("\t")
        if len(fields) < 3:
            raise EmulatorError(Status.CORRUPT)
        key, executable, core, *args = fields
        if key not in SYSTEM_IDS:
            raise EmulatorError(Status.UNKNOWN_SYSTEM)
        if key in entries:
            raise EmulatorError(Status.DUPLICATE)
        _relative(executable, Status.CORRUPT)
        if core:
            _relative(core, Status.CORRUPT)
        for i, arg in enumerate(args, start=1):
            if i >= MAX_ARGC or len(arg.encode()) > MAX_TOKEN:
                raise EmulatorError(Status.LIMIT)
            if not arg:
                raise EmulatorError(Status.CORRUPT)
        if "{rom}" not in args or ("{core}" in args) != bool(core):
            raise EmulatorError(Status.CORRUPT)
        entries[key] = Entry(executable, core, tuple(args))
    return entries


def _root(path):
    if not isinstance(path, str) or not path.startswith("/"):
        raise EmulatorError(Status.INVALID)
    if path != "/":
        _relative(path[1:], Status.INVALID)
        if len(path.encode()) > MAX_RELATIVE_BYTES:
            raise EmulatorError(Status.INVALID)


def _join(root, relative):
    return root + ("" if root == "/" else "/") + relative


def build_argv(entries, system, emulator_root, rom_root, relative) -> Plan:
    if system not in SYSTEM_IDS:
        raise EmulatorError(Status.UNKNOWN_SYSTEM)
    if system not in entries:
        raise EmulatorError(Status.NO_ADAPTER)
    _root(emulator_root)
    _root(rom_root)
    _relative(relative, Status.INVALID)
    entry = entries[system]
    values = {"{rom}": _join(rom_root, relative), "{core}": _join(emulator_root, entry.core)}
    argv = (_join(emulator_root, entry.executable), *(values.get(arg, arg) for arg in entry.args))
    if sum(len(arg.encode()) + 1 for arg in argv) > ARGV_BYTES:
        raise EmulatorError(Status.LIMIT)
    return Plan(emulator_root, argv)


def read_map(path: Path) -> dict[str, Entry]:
    """Bound memory even for an oversized file with an arbitrarily long future version."""
    try:
        with open(path, "rb", opener=lambda p, flags: os.open(p, flags | os.O_NONBLOCK)) as stream:
            if not stat.S_ISREG(os.fstat(stream.fileno()).st_mode):
                raise EmulatorError(Status.IO)
            os.set_blocking(stream.fileno(), True)
            prefix = stream.read(MAX_FILE + 1)
            while len(prefix) > MAX_FILE and re.fullmatch(_VERSION, prefix):
                # The long decimal is certainly newer than v1. Keep only its pending CR.
                pending = b"\r" if prefix.endswith(b"\r") else b""
                chunk = stream.read(MAX_FILE)
                if not chunk:
                    raise EmulatorError(Status.CORRUPT)
                prefix = b"PFEM 99" + pending + chunk
            return parse_map(prefix)
    except OSError:
        raise EmulatorError(Status.IO) from None
