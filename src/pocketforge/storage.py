"""Portable storage primitives shared by PocketForge host tooling.

Mirror of sdk/src/storage.c (contract: docs/contracts/STORAGE.md). Every failure
raises StorageError whose ``status`` equals the C status name, so that both
implementations make the same decisions for the same inputs
(tests/test_storage_parity.py checks this through ctypes)."""
from contextlib import suppress
import errno
import os
from pathlib import Path
import re
import stat
import secrets
import tempfile

from .catalog import SYSTEM_IDS

SYSTEM_COUNT = len(SYSTEM_IDS)  # frozen PFC1 system IDs; never redefined here
MAX_RELATIVE_BYTES = 1023
MAX_ROOT_ID_BYTES = 32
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
FAULTS = ("after_temp_write", "before_rename")
TEMP_PREFIX = ".pf-tmp-"
OK, INVALID, IO, READ_ONLY, INTERRUPTED = "ok", "invalid", "io", "read_only", "interrupted"
_ROOT_ID = re.compile(r"[a-z0-9][a-z0-9._-]{0,31}", re.ASCII)


class StorageError(Exception):
    """A storage failure; ``status`` is one of invalid, io, read_only, interrupted."""

    def __init__(self, status, message):
        super().__init__(message)
        self.status = status


def _from_os_error(error):
    status = READ_ONLY if error.errno in (errno.EROFS, errno.EACCES, errno.EPERM) else IO
    return StorageError(status, str(error))


def _relative_path(relative):
    if not isinstance(relative, str) or not relative:
        raise StorageError(INVALID, "relative path must be a non-empty string")
    try:
        encoded = relative.encode("utf-8", "strict")
    except UnicodeEncodeError:
        raise StorageError(INVALID, "relative path must be valid UTF-8") from None
    if len(encoded) > MAX_RELATIVE_BYTES:
        raise StorageError(INVALID, "relative path is too long")
    if relative.startswith("/") or any(c in relative for c in ("\\", ":", "\0")):
        raise StorageError(INVALID, "unsafe relative path")
    parts = relative.split("/")
    if any(segment in ("", ".", "..") for segment in parts):
        raise StorageError(INVALID, "unsafe relative path")
    return parts


def game_id(rom_root_id, system_id, relative_rom_path):
    """Path-based stable ID: game:v1:<rom-root-id>:<system-id>:<relative-path>."""
    if not isinstance(rom_root_id, str) or not _ROOT_ID.fullmatch(rom_root_id):
        raise StorageError(INVALID, "invalid ROM root ID")
    if isinstance(system_id, bool) or not isinstance(system_id, int) or not 0 <= system_id < SYSTEM_COUNT:
        raise StorageError(INVALID, "unknown PFC1 system ID")
    _relative_path(relative_rom_path)
    return f"game:v1:{rom_root_id}:{system_id}:{relative_rom_path}"


def safe_join(root, relative):
    """Join a validated relative path beneath an existing, canonicalized root.

    Existing components must not be symlinks, intermediate components must be
    directories, and an existing final component must be a regular file or a
    directory. An empty root is invalid (never the working directory)."""
    parts = _relative_path(relative)
    if not isinstance(root, (str, os.PathLike)) or not os.fspath(root):
        raise StorageError(INVALID, "storage root must be a non-empty path")
    try:
        canonical_root = Path(os.path.realpath(os.fspath(root), strict=True))
        is_dir = canonical_root.is_dir()
    except (OSError, RuntimeError) as error:
        raise StorageError(IO, f"storage root unavailable: {error}") from None
    if not is_dir:
        raise StorageError(IO, f"storage root is not a directory: {root}")
    current = canonical_root
    for index, part in enumerate(parts):
        current = current / part
        try:
            mode = os.lstat(current).st_mode
        except FileNotFoundError:
            break  # descendants of a missing component cannot exist yet
        except OSError as error:
            raise StorageError(IO, str(error)) from None
        last = index == len(parts) - 1
        if stat.S_ISLNK(mode):
            raise StorageError(INVALID, "symlink in storage path")
        if not (stat.S_ISREG(mode) or stat.S_ISDIR(mode)) if last else not stat.S_ISDIR(mode):
            raise StorageError(INVALID, "storage path contains a wrong entry type")
    return canonical_root.joinpath(*parts)


def _byte_view(data):
    if not isinstance(data, (bytes, bytearray, memoryview)):
        raise StorageError(INVALID, "data must be bytes-like")
    try:
        return memoryview(data).cast("B")
    except (TypeError, ValueError) as error:
        raise StorageError(INVALID, "data must expose a contiguous byte buffer") from error


def _write_all(fd, view):
    while view:
        written = os.write(fd, view)
        if written <= 0:
            raise OSError(errno.EIO, "short write")
        view = view[written:]


def _sync_temp(fd, data, fault=None):
    try:
        os.fchmod(fd, 0o600)
        _write_all(fd, data)
        if fault == "after_temp_write":
            raise StorageError(INTERRUPTED, f"injected interruption: {fault}")
        os.fsync(fd)
    finally:
        os.close(fd)


def atomic_write_at(parent_fd, name, data, protected, *, require_single_link=False):
    """Q07 replacement at a pinned directory, excluding observed input (device, inode) pairs."""
    if len(_relative_path(name)) != 1:
        raise StorageError(INVALID, "output must be a single filename")
    data = _byte_view(data)
    try:
        _replace_at(parent_fd, name, data, protected, require_single_link)
    except OSError as error:
        raise _from_os_error(error) from error


def _replace_at(parent_fd, name, data, protected, require_single_link):
    if type(parent_fd) is not int:
        raise StorageError(INVALID, "output parent must be an integer descriptor")
    try:
        parent_mode = os.fstat(parent_fd).st_mode
    except OverflowError as error:
        raise StorageError(INVALID, "output descriptor outside the host range") from error
    if not stat.S_ISDIR(parent_mode):
        raise StorageError(INVALID, "output parent is not a directory")
    if not parent_mode & 0o222:
        raise StorageError(READ_ONLY, "output parent is read-only")

    def check_target():
        try:
            info = os.stat(name, dir_fd=parent_fd, follow_symlinks=False)
        except FileNotFoundError:
            return
        if not stat.S_ISREG(info.st_mode) or (info.st_dev, info.st_ino) in protected:
            raise StorageError(INVALID, "output aliases an input or has the wrong type")
        if require_single_link and info.st_nlink > 1:
            raise StorageError(INVALID, "multiply linked output may alias an unobserved input")

    check_target()
    for _ in range(32):
        temporary = TEMP_PREFIX + secrets.token_hex(8)
        if temporary.casefold() == name.casefold():
            continue
        try:
            flags = os.O_CREAT | os.O_EXCL | os.O_WRONLY | getattr(os, "O_NOFOLLOW", 0)
            fd = os.open(temporary, flags, 0o600, dir_fd=parent_fd)
        except FileExistsError:
            continue
        break
    else:
        raise StorageError(IO, "unable to allocate a unique temporary file")
    try:
        _sync_temp(fd, data)
        check_target()
        os.replace(temporary, name, src_dir_fd=parent_fd, dst_dir_fd=parent_fd)
    except BaseException:
        with suppress(OSError):
            os.unlink(temporary, dir_fd=parent_fd)
        raise
    os.fsync(parent_fd)


def atomic_write(root, relative, data, *, fault=None):
    """Atomically replace root/relative: same-directory short temp file, write,
    fsync, rename, fsync directory. ``fault`` is a test-only interruption point
    that leaves the temp file behind like a crash would. A StorageError raised
    after the rename means the new content may already be visible."""
    if fault is not None and fault not in FAULTS:
        raise StorageError(INVALID, "unknown atomic-write fault point")
    data = _byte_view(data)
    target = safe_join(root, relative)
    try:
        if not stat.S_ISREG(os.lstat(target).st_mode):
            raise StorageError(INVALID, "atomic-write target is not a regular file")
    except FileNotFoundError:
        pass
    except OSError as error:
        raise _from_os_error(error) from None
    parent = target.parent
    try:
        parent_mode = os.stat(parent).st_mode
    except OSError as error:
        raise _from_os_error(error) from None
    if not stat.S_ISDIR(parent_mode):
        raise StorageError(INVALID, "atomic-write parent is not a directory")
    # Mode bits first: a read-only directory reads the same way when running as root.
    if not parent_mode & 0o222:
        raise StorageError(READ_ONLY, f"storage directory is read-only: {parent}")
    try:
        fd, temporary = tempfile.mkstemp(prefix=TEMP_PREFIX, dir=parent)
    except OSError as error:
        raise _from_os_error(error) from None
    try:
        _sync_temp(fd, data, fault)
        if fault == "before_rename":
            raise StorageError(INTERRUPTED, f"injected interruption: {fault}")
        os.replace(temporary, target)
    except StorageError:
        raise  # interrupted: the temp file stays, as after a crash
    except OSError as error:
        os.unlink(temporary)
        raise _from_os_error(error) from None
    # Committed from here on: errors report lost durability, not lost data.
    try:
        directory_fd = os.open(parent, os.O_RDONLY)
        try:
            os.fsync(directory_fd)
        finally:
            os.close(directory_fd)
    except OSError as error:
        raise _from_os_error(error) from None
    return target
