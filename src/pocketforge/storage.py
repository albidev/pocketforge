"""Portable storage primitives shared by PocketForge host tooling."""
import os
from pathlib import Path
import tempfile

SYSTEM_COUNT = 14
MAX_RELATIVE_BYTES = 1023
DEFAULT_ROOTS = {
    "roms": "roms",
    "catalog": "catalog/games.pfc",
    "app_data": "data/apps",
    "settings": "data/settings",
    "favorites_history": "data/gaming",
    "logs": "data/logs",
    "cache": "cache",
    "staging": "staging",
}


def _relative_path(relative):
    if not isinstance(relative, str) or not relative:
        raise ValueError("relative path must be a non-empty string")
    try:
        encoded = relative.encode("utf-8", "strict")
    except UnicodeEncodeError:
        raise ValueError("relative path must be valid UTF-8") from None
    if len(encoded) > MAX_RELATIVE_BYTES:
        raise ValueError("relative path is too long")
    if relative.startswith("/") or any(c in relative for c in ("\\", ":", "\0")):
        raise ValueError("unsafe relative path")
    if any(segment in ("", ".", "..") for segment in relative.split("/")):
        raise ValueError("unsafe relative path")
    return relative.split("/")


def _system_id(system_id):
    if isinstance(system_id, bool) or not isinstance(system_id, int) or not 0 <= system_id < SYSTEM_COUNT:
        raise ValueError("unknown PFC1 system ID")
    return system_id


def game_id(system_id, relative_rom_path):
    """Return a collision-free, path-based stable ID: game:v1:<system>:<path>."""
    system = _system_id(system_id)
    _relative_path(relative_rom_path)
    return f"game:v1:{system}:{relative_rom_path}"


def safe_join(root, relative):
    """Resolve a validated relative path beneath an existing root; reject symlinks."""
    parts = _relative_path(relative)
    canonical_root = Path(root).resolve(strict=True)
    if not canonical_root.is_dir():
        raise NotADirectoryError(str(root))
    current = canonical_root
    for part in parts:
        current = current / part
        try:
            current.lstat()
        except FileNotFoundError:
            # Once an ancestor is absent, no later component can be an existing link.
            break
        if current.is_symlink():
            raise ValueError("symlink in storage path")
        if not current.resolve(strict=True).is_relative_to(canonical_root):
            raise ValueError("storage path escapes root")
        if not (current.is_dir() or current.is_file()):
            raise ValueError("storage path contains a non-file entry")
    return canonical_root.joinpath(*parts)


def atomic_write(root, relative, data, *, fault=None):
    """Atomically replace a file under a caller-authorized writable root.

    ``fault`` is a deterministic test-only interruption point. An interrupted
    write intentionally leaves a hidden temporary generation, never selected
    as the target by readers.
    """
    target = safe_join(root, relative)
    if fault not in (None, "after_temp_write", "before_rename"):
        raise ValueError("unknown atomic-write fault point")
    if not isinstance(data, (bytes, bytearray, memoryview)):
        raise TypeError("data must be bytes-like")
    parent = target.parent
    mode = parent.stat().st_mode
    if not mode & 0o222:
        raise PermissionError(f"storage directory is read-only: {parent}")
    fd, temporary = tempfile.mkstemp(prefix=f".{target.name}.pf-tmp-", dir=parent)
    interrupted = False
    try:
        with os.fdopen(fd, "wb") as stream:
            stream.write(data)
            stream.flush()
            if fault == "after_temp_write":
                interrupted = True
                raise InterruptedError(f"injected interruption: {fault}")
            os.fsync(stream.fileno())
        if fault == "before_rename":
            interrupted = True
            raise InterruptedError(f"injected interruption: {fault}")
        os.replace(temporary, target)
        directory_fd = os.open(parent, os.O_RDONLY)
        try:
            os.fsync(directory_fd)
        finally:
            os.close(directory_fd)
    except BaseException:
        if not interrupted:
            try:
                os.unlink(temporary)
            except FileNotFoundError:
                pass
        raise
    return target
