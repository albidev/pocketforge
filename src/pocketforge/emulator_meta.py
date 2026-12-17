"""Strict PFER v1 parser and PFEM cross-check."""
from dataclasses import dataclass
import os
import re
import stat
from pathlib import Path
from .catalog import SYSTEM_IDS
from .emulator import EmulatorError, Status, MAX_FILE

MAX_ID = 32
MAX_EXTENSIONS = 8
MAX_EXTENSION = 15

@dataclass(frozen=True)
class MetaRow:
    system: str
    id: str
    abi: str
    source: str
    verified: bool
    resources: tuple[str, ...]
    priority: int
    extensions: tuple[str, ...]


def parse_meta(data: bytes) -> tuple[MetaRow, ...]:
    if not isinstance(data, bytes):
        raise EmulatorError(Status.INVALID)
    if len(data) > MAX_FILE:
        raise EmulatorError(Status.LIMIT)
    if not data:
        raise EmulatorError(Status.CORRUPT)
    first, sep, _ = data.partition(b"\n")
    if not sep:
        raise EmulatorError(Status.CORRUPT)
    m = re.fullmatch(rb"PFER ([1-9][0-9]*)", first)
    if m and m.group(1) != b"1":
        raise EmulatorError(Status.UNSUPPORTED)
    if first != b"PFER 1":
        raise EmulatorError(Status.CORRUPT)
    if any(c >= 128 or c == 0 or c == 13 or (c < 32 and c not in (9, 10)) for c in data):
        raise EmulatorError(Status.CORRUPT)
    if not data.endswith(b"\n"):
        raise EmulatorError(Status.CORRUPT)
    lines = data[7:-1].split(b"\n")
    if any(not line for line in lines):
        raise EmulatorError(Status.CORRUPT)
    rows = []
    systems = set()
    ids = set()
    for raw in lines:
        if len(rows) == len(SYSTEM_IDS):
            raise EmulatorError(Status.LIMIT)
        try:
            fields = raw.decode("ascii").split("\t")
        except UnicodeDecodeError:
            raise EmulatorError(Status.CORRUPT) from None
        if len(fields) != 8:
            raise EmulatorError(Status.CORRUPT)
        system, ident, abi, source, verified, resources, priority, extensions = fields
        if system not in SYSTEM_IDS:
            raise EmulatorError(Status.UNKNOWN_SYSTEM)
        if system in systems:
            raise EmulatorError(Status.DUPLICATE)
        if len(ident) > MAX_ID:
            raise EmulatorError(Status.LIMIT)
        if not re.fullmatch(r"[a-z0-9][a-z0-9._-]*", ident):
            raise EmulatorError(Status.CORRUPT)
        if ident in ids:
            raise EmulatorError(Status.DUPLICATE)
        if abi not in ("host", "mipsel-o32-hf", "unknown"):
            raise EmulatorError(Status.CORRUPT)
        if source not in ("configured", "stock"):
            raise EmulatorError(Status.CORRUPT)
        if verified not in ("0", "1") or (verified == "1" and source != "stock"):
            raise EmulatorError(Status.CORRUPT)
        resource_list = resources.split(",")
        if not resources or any(r not in ("display", "input", "audio") for r in resource_list):
            raise EmulatorError(Status.CORRUPT)
        if len(set(resource_list)) != len(resource_list):
            raise EmulatorError(Status.CORRUPT)
        if not re.fullmatch(r"(?:0|[1-9][0-9]*)", priority):
            raise EmulatorError(Status.CORRUPT)
        priority_value = int(priority)
        if priority_value > 255:
            raise EmulatorError(Status.LIMIT)
        if extensions == "*":
            extension_list = []
        else:
            extension_list = extensions.split(",")
            if not 1 <= len(extension_list) <= MAX_EXTENSIONS:
                raise EmulatorError(
                    Status.LIMIT if len(extension_list) > MAX_EXTENSIONS else Status.CORRUPT
                )
            if any(not re.fullmatch(r"[a-z0-9]{1,15}", e) for e in extension_list):
                if any(len(e) > MAX_EXTENSION for e in extension_list):
                    raise EmulatorError(Status.LIMIT)
                raise EmulatorError(Status.CORRUPT)
            if len(set(extension_list)) != len(extension_list):
                raise EmulatorError(Status.CORRUPT)
        rows.append(MetaRow(system, ident, abi, source, verified == "1",
                            tuple(resource_list), priority_value, tuple(extension_list)))
        systems.add(system)
        ids.add(ident)
    if len(rows) > len(SYSTEM_IDS):
        raise EmulatorError(Status.LIMIT)
    return tuple(rows)


def read_meta(path: Path) -> tuple[MetaRow, ...]:
    try:
        with open(path, "rb", opener=lambda p, flags: os.open(p, flags | os.O_NONBLOCK)) as stream:
            if not stat.S_ISREG(os.fstat(stream.fileno()).st_mode):
                raise EmulatorError(Status.IO)
            os.set_blocking(stream.fileno(), True)
            data = stream.read(MAX_FILE + 1)
    except OSError:
        raise EmulatorError(Status.IO) from None
    return parse_meta(data)


def cross_check(map_entries, rows):
    meta_systems = {row.system for row in rows}
    if any(row.system not in map_entries for row in rows):
        return "NO_ADAPTER"
    if set(map_entries) != meta_systems:
        return "MISSING_METADATA"
    return "OK"
