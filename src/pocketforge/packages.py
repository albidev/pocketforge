"""Offline v1 app packages for an explicitly marked host target."""
from contextlib import contextmanager
import ctypes
from dataclasses import dataclass
import errno
import hashlib
import json
import os
from pathlib import Path
import shutil
import stat
import sys
import uuid

from . import deploy, manifest, registry, storage
from .registry import MAX_APPS, _directory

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
    identities: set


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


def _contents(fd, directory, entries, package, installed):
    """Match the actual directory to the declared tree, refusing unexpected directories early."""
    expected = set(entries)
    with os.scandir(fd) as listing:
        for entry in listing:
            name = entry.name
            path = directory / name
            if name not in expected:
                _invalid(f"unexpected entry: {path}")
            expected.remove(name)
            node = entries[name]
            if node is None:  # previously opened package descriptor
                continue
            if os.path.ismount(path):
                _invalid(f"unexpected mount: {path}")
            if isinstance(node, dict):
                with _directory(name, parent=fd) as child:
                    _contents(child, path, node, package, installed)
                continue
            row = node[0]
            mode = int(row["mode"], 8) if installed else None
            data = deploy._read_regular(name, row["size"], parent=fd, mode=mode,
                                        identities=package.identities)
            if len(data) != row["size"] or hashlib.sha256(data).hexdigest() != row["sha256"]:
                deploy._fail("CHECKSUM_MISMATCH", f"size or SHA-256 differs: {row['path']}")
            package.payload[row["path"]] = data
    if expected:
        _invalid(f"missing entry: {directory / min(expected)}")


def _load(path, *, installed=False):
    """Verify once and retain these exact bounded bytes for staging."""
    try:
        identities = set()
        with _directory(path) as fd:
            raw = deploy._read_regular(DESCRIPTOR, deploy.MAX_JSON_BYTES, parent=fd,
                                       mode=0o644 if installed else None, identities=identities)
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
            package = Package(raw, record, {}, identities)
            _contents(fd, Path(path), entries, package, installed)
        payload = package.payload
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
        return package
    except (OSError, ValueError, RecursionError) as exc:
        _invalid(str(exc))


JOURNAL = ".package-journal.json"
PHASES = ("staging", "ready", "committed")


def _bad_state(message):
    deploy._fail("STATE_INVALID", message)


def _check_id(app_id, code):
    try:
        manifest._app_id(app_id)
    except manifest._ManifestError as exc:
        deploy._fail(code, exc.message)


@contextmanager
def _locked(target, target_id):
    try:
        import fcntl
    except ImportError:
        deploy._fail("HOST_UNSUPPORTED", "package commands require fcntl directory locking")
    root, _ = deploy._target(target, target_id)
    with _directory(root) as fd:
        try:
            fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            deploy._fail("TARGET_BUSY", "another package command holds this target")
        yield root


def _dir(parent, name, **options):
    path = deploy._plain_dir(parent, name, **options)
    if path:
        if os.path.ismount(path):
            _bad_state(f"unexpected mount: {name}")
        with os.scandir(parent) as entries:
            if not any(entry.name == name for entry in entries):
                _bad_state(f"unexpected directory spelling: {name}")
    return path


def _available_slot(directory, app_id):
    if directory is None:
        return
    others = []
    with _directory(directory) as fd:
        with os.scandir(fd) as entries:
            for entry in entries:
                if entry.name == app_id:
                    continue
                if deploy._fold(entry.name) == app_id:
                    _bad_state(f"conflicting package directory: {entry.name}")
                if entry.name.startswith(".") or not entry.is_dir(follow_symlinks=False):
                    continue
                others.append(entry.name)
                if len(others) >= MAX_APPS:
                    deploy._fail("REGISTRY_FULL", "install would exceed the PFA1 directory limit")
        protected = registry._InputIdentities()
        for name in sorted(others, key=os.fsencode):
            if os.path.ismount(directory / name):
                _bad_state(f"unexpected mount: {name}")
            if registry._entry(fd, name, protected)["id"] == app_id:
                deploy._fail("APP_ID_CLAIMED", f"{name} already claims {app_id}")


def _state_package(directory, name, app_id):
    path = _dir(directory, name) if directory else None
    if path is None:
        return None
    try:
        package = _load(path, installed=True)
    except deploy.DeployError as exc:
        _bad_state(f"{name}: {exc}")
    if package.record["id"] != app_id:
        _bad_state(f"wrong installed package: {name}")
    return package


def _digest(package):
    return hashlib.sha256(package.descriptor).hexdigest() if package else None


def _version_key(version):
    match = manifest._SEMVER.fullmatch(version)
    prerelease = match[4]
    identifiers = [(0, int(part)) if part.isdigit() else (1, part)
                   for part in prerelease.split(".")] if prerelease else []
    return (int(match[1]), int(match[2]), int(match[3]), prerelease is None, identifiers)


def _journal(directory, target_id):
    if directory is None:
        return None
    try:
        os.lstat(directory / JOURNAL)
    except FileNotFoundError:
        return None
    value = deploy._read_json(directory / JOURNAL, "STATE_INVALID")
    keys = {"format_version", "target_id", "transaction", "state", "id", "old", "new",
            "prior", "purge"}
    if not isinstance(value, dict) or set(value) != keys:
        _bad_state("invalid package journal fields")
    if (not deploy._is_v1(value["format_version"]) or value["target_id"] != target_id
            or not deploy._generation_id(value["transaction"]) or value["state"] not in PHASES):
        _bad_state("invalid package journal envelope")
    _check_id(value["id"], "STATE_INVALID")
    for field in ("old", "new", "prior"):
        digest = value[field]
        if digest is None:
            continue
        if not isinstance(digest, str) or not deploy.SHA256_RE.fullmatch(digest):
            _bad_state("invalid package digest in journal")
    if (value["old"] == value["new"] or type(value["purge"]) is not bool
            or (value["purge"] and value["new"] is not None)):
        _bad_state("inconsistent package transaction")
    return value


def _idle(root, target_id):
    directory = _dir(root, "packages")
    if _journal(directory, target_id):
        deploy._fail("RECOVERY_REQUIRED", "run apps-recover before starting a transaction")
    return directory


def _phase(directory, journal, phase, hook):
    journal["state"] = phase
    deploy._atomic_json(directory, JOURNAL, journal, hook, phase)


def _exchange(left, right):
    """Atomically exchange two populated directories. POSIX rename alone cannot do this."""
    libc = ctypes.CDLL(None, use_errno=True)
    a, b = os.fsencode(left), os.fsencode(right)
    if sys.platform == "darwin" and hasattr(libc, "renamex_np"):
        rc = libc.renamex_np(a, b, 2)  # RENAME_SWAP
    elif sys.platform.startswith("linux") and hasattr(libc, "renameat2"):
        rc = libc.renameat2(-100, a, -100, b, 2)  # AT_FDCWD, RENAME_EXCHANGE
    else:
        raise OSError(errno.ENOSYS, "host lacks atomic directory exchange")
    if rc:
        error = ctypes.get_errno()
        raise OSError(error, os.strerror(error))


def _stage(directory, name, package, hook):
    stage = _dir(directory, name, create=True, exclusive=True)
    for row in package.record["files"]:
        path = row["path"]
        parent = stage
        for part in path.split("/")[:-1]:
            parent = _dir(parent, part, create=True)
        _write_file(stage, path, package.payload[path], int(row["mode"], 8))
        deploy._event(hook, "file:" + path)
    _write_file(stage, DESCRIPTOR, package.descriptor, 0o644)
    if _digest(_state_package(directory, name, package.record["id"])) != _digest(package):
        _bad_state("staged generation differs from verified input")


def _write_file(stage, path, data, mode):
    leaf = storage.atomic_write(stage, path, data)
    fd = os.open(leaf, os.O_RDONLY | os.O_NONBLOCK | os.O_NOFOLLOW)
    try:
        if not stat.S_ISREG(os.fstat(fd).st_mode):
            _bad_state("staged output must be a regular file")
        os.fchmod(fd, mode)
        os.fsync(fd)
    finally:
        os.close(fd)


def _data_parent(root):
    parent = root
    for name in ("data", "apps"):
        parent = _dir(parent, name)
        if parent is None:
            break
    return parent


# The fixed 256-byte Linux statx UAPI record. Only these two 64-bit fields are needed.
class _Statx(ctypes.Structure):
    _fields_ = [("_header", ctypes.c_uint32 * 2), ("attributes", ctypes.c_uint64),
                ("_basic", ctypes.c_byte * 40), ("attributes_mask", ctypes.c_uint64),
                ("_rest", ctypes.c_byte * 192)]


_statx = (getattr(ctypes.CDLL(None, use_errno=True), "statx", None)
          if sys.platform.startswith("linux") else None)
_BSD_DELETE_FLAGS = sum(getattr(stat, name, 0) for name in
                        ("UF_IMMUTABLE", "SF_IMMUTABLE", "UF_APPEND", "SF_APPEND"))


def _check_removal_flags(path):
    if _statx is not None:
        info = _Statx()
        # AT_FDCWD, AT_SYMLINK_NOFOLLOW, STATX_BASIC_STATS.
        if _statx(-100, os.fsencode(path), 0x100, 0x7ff, ctypes.byref(info)):
            error = ctypes.get_errno()
            if error in (errno.ENOSYS, errno.EOPNOTSUPP):
                return
            raise OSError(error, os.strerror(error), path)
        blocked = info.attributes & info.attributes_mask & (0x10 | 0x20)
    else:
        blocked = getattr(os.lstat(path), "st_flags", 0) & _BSD_DELETE_FLAGS
    if blocked:
        raise PermissionError(f"immutable or append-only: {path}")


def _require_removal_access(directory):
    _check_removal_flags(directory)
    if not os.stat(directory).st_mode & 0o222 or not os.access(directory, os.W_OK | os.X_OK):
        raise PermissionError(f"cannot remove entries in {directory}")


def _inspect_removal(path, *, aborted_stage=False, preflight=False):
    pending = [path]
    while pending:
        directory = pending.pop()
        if os.path.ismount(directory):
            _bad_state("refusing to traverse a mounted directory")
        if preflight:
            _require_removal_access(directory)
        if aborted_stage and stat.S_IMODE(os.lstat(directory).st_mode) == 0:
            # mkdir under umask 0777 can stop before the staging chmod.
            os.chmod(directory, 0o700)
        with os.scandir(directory) as entries:
            for entry in entries:
                if entry.is_dir(follow_symlinks=False):
                    pending.append(entry.path)
                elif preflight:
                    _check_removal_flags(entry.path)


def _discard(path, *, aborted_stage=False, sync_dir=deploy._fsync_dir):
    if path is not None:
        _inspect_removal(path, aborted_stage=aborted_stage)
        try:
            shutil.rmtree(path)
        except RecursionError as exc:
            raise OSError("directory exceeds the host removal depth") from exc
        sync_dir(path.parent)


def _forget(directory, hook, sync_dir):
    (directory / JOURNAL).unlink()
    sync_dir(directory)
    deploy._event(hook, "finished")


def _finish(directory, journal, hook, sync_dir):
    """Finish an activated transaction. The old tree moves intact into the backup slot."""
    app_id = journal["id"]
    backup_name = "." + app_id + ".previous"
    stage_name = "." + journal["transaction"]
    retired_name = ".retired-" + journal["transaction"]
    stage = _dir(directory, stage_name)
    saving = stage is not None or journal["old"] is None
    if saving:
        if _digest(_state_package(directory, stage_name, app_id)) != journal["old"]:
            _bad_state("unexpected displaced generation")
        # Detach a verified backup before deleting. Recovery may resume a partial deletion.
        backup = _state_package(directory, backup_name, app_id)
        retired = _dir(directory, retired_name)
        if backup or (stage and not retired):
            if _digest(backup) != journal["prior"]:
                _bad_state("unexpected prior backup")
        if backup and retired:
            _bad_state("prior backup has already been detached")
    elif _digest(_state_package(directory, backup_name, app_id)) != journal["old"]:
        _bad_state("missing displaced generation")
    if journal["state"] == "ready":
        _phase(directory, journal, "committed", hook)
    if saving:
        if backup:
            (directory / backup_name).rename(directory / retired_name)
            sync_dir(directory)
            deploy._event(hook, "prior_retired")
        elif retired and not stage:
            # No displaced generation will rename and sync this parent before reclamation.
            sync_dir(directory)
        if stage:
            stage.rename(directory / backup_name)
            sync_dir(directory)
            deploy._event(hook, "backup_saved")
    else:
        # A visible backup rename can still be waiting for its parent sync.
        sync_dir(directory)
    _discard(_dir(directory, retired_name))
    if journal["purge"]:
        parent = _data_parent(directory.parent)
        if parent:
            data = _dir(parent, app_id)
            if data:
                _discard(data, sync_dir=sync_dir)
            else:
                sync_dir(parent)
        deploy._event(hook, "purged")
    _forget(directory, hook, sync_dir)


def _transact(root, target_id, app_id, old, new, prior, purge, hook, sync_dir):
    directory = _dir(root, "packages")
    if directory is None:
        temporary = ".pocketforge-packages.new"
        unfinished = _dir(root, temporary)
        if unfinished is not None:
            # Only an empty bootstrap directory can be left by interrupted publication.
            unfinished.rmdir()
        directory = _dir(root, "packages", create=True, temporary=temporary)
    elif new is not None:
        # A previous install may have published packages/ and failed to sync its parent.
        deploy._fsync_dir(root)
    txid = "g-" + uuid.uuid4().hex
    stage_name = "." + txid
    if any(os.path.lexists(directory / name) for name in (stage_name, ".retired-" + txid)):
        _bad_state("stage already exists")
    journal = {"format_version": 1, "target_id": target_id, "id": app_id, "transaction": txid,
               "old": _digest(old), "new": _digest(new), "prior": prior, "purge": purge}
    _phase(directory, journal, "staging", hook)
    if new:
        _stage(directory, stage_name, new, hook)
    _phase(directory, journal, "ready", hook)
    live, stage = directory / app_id, directory / stage_name
    if old and new:
        try:
            _exchange(live, stage)
        except OSError as exc:
            if exc.errno in (errno.ENOTSUP, errno.EOPNOTSUPP, errno.EINVAL, errno.ENOSYS):
                deploy._fail("EXCHANGE_UNSUPPORTED", "atomic directory exchange is unavailable")
            raise
    elif new:
        stage.rename(live)
    else:
        live.rename(stage)
    sync_dir(directory)
    deploy._event(hook, "activated")
    _phase(directory, journal, "committed", hook)
    _finish(directory, journal, hook, sync_dir)


def _report(status, target_id, app_id):
    return {"status": status, "target_id": target_id, "id": app_id}


@deploy._public
def install(target, target_id, source, *, dry_run=False, allow_downgrade=False, hook=None,
            sync_dir=deploy._fsync_dir):
    with _locked(target, target_id) as root:
        directory = _idle(root, target_id)
        source = deploy._source_directory(source, root)
        if (source == Path("/") or os.path.ismount(source)
                or deploy._protected_identities() & deploy._chain_identities(source)):
            deploy._fail("SOURCE_INVALID", "source must be an ordinary host directory")
        new = _load(source)
        app_id = new.record["id"]
        old = _state_package(directory, app_id, app_id)
        backup = _state_package(directory, "." + app_id + ".previous", app_id)
        if any(pkg and new.identities & pkg.identities for pkg in (old, backup)):
            deploy._fail("SOURCE_INVALID", "source file aliases a managed target file")
        _available_slot(directory, app_id)
        if old:
            incoming = _version_key(new.record["version"])
            current = _version_key(old.record["version"])
            if incoming == current:
                return _report("ALREADY_INSTALLED", target_id, app_id)
            if incoming < current and not allow_downgrade:
                deploy._fail("DOWNGRADE_REFUSED", "use --allow-downgrade for an older version")
        prior = _digest(backup)
        if dry_run:
            return dict(_report("DRY_RUN", target_id, app_id), writes=0)
        _transact(root, target_id, app_id, old, new, prior, False, hook, sync_dir)
        return _report("UPDATED" if old else "INSTALLED", target_id, app_id)


@deploy._public
def remove(target, target_id, app_id, *, purge_data=False, dry_run=False, hook=None,
           sync_dir=deploy._fsync_dir):
    with _locked(target, target_id) as root:
        directory = _idle(root, target_id)
        if type(purge_data) is not bool:
            deploy._fail("USAGE_INVALID", "purge_data must be boolean")
        _check_id(app_id, "APP_ID_INVALID")
        old = _state_package(directory, app_id, app_id)
        if not old:
            deploy._fail("NOT_INSTALLED", "no active package for this ID")
        prior = _digest(_state_package(directory, "." + app_id + ".previous", app_id))
        if purge_data:
            parent = _data_parent(root)
            data = _dir(parent, app_id) if parent else None
            if data:
                _require_removal_access(data.parent)
                _inspect_removal(data, preflight=True)
        if dry_run:
            return dict(_report("DRY_RUN", target_id, app_id), writes=0)
        _transact(root, target_id, app_id, old, None, prior, purge_data, hook, sync_dir)
        return _report("REMOVED", target_id, app_id)


@deploy._public
def rollback(target, target_id, app_id, *, hook=None, sync_dir=deploy._fsync_dir):
    with _locked(target, target_id) as root:
        directory = _dir(root, "packages")
        journal = _journal(directory, target_id)
        if journal:
            if journal["id"] != app_id or journal["state"] != "committed" or not journal["purge"]:
                deploy._fail("RECOVERY_REQUIRED", "run apps-recover before rollback")
            if _dir(directory, app_id) is not None:
                _bad_state("committed removal still has an active package")
            _available_slot(directory, app_id)
            # Finish software cleanup while preserving whatever data remains.
            _finish(directory, journal | {"purge": False}, hook, sync_dir)
        _check_id(app_id, "APP_ID_INVALID")
        backup = _state_package(directory, "." + app_id + ".previous", app_id)
        if not backup:
            deploy._fail("NO_BACKUP", "no retained generation for this ID")
        old = _state_package(directory, app_id, app_id)
        if not journal:
            _available_slot(directory, app_id)
        if _digest(old) == _digest(backup):
            _bad_state("backup and active generations are identical")
        _transact(root, target_id, app_id, old, backup, _digest(backup), False, hook, sync_dir)
        return _report("ROLLED_BACK", target_id, app_id)


@deploy._public
def recover(target, target_id, *, hook=None, sync_dir=deploy._fsync_dir):
    with _locked(target, target_id) as root:
        directory = _dir(root, "packages")
        journal = _journal(directory, target_id)
        if journal is None:
            return {"status": "NOTHING_TO_RECOVER", "target_id": target_id}
        app_id = journal["id"]
        live = _digest(_state_package(directory, app_id, app_id))
        phase = journal["state"]
        if phase != "committed" and live == journal["old"]:
            _discard(_dir(directory, "." + journal["transaction"]), aborted_stage=True)
            _forget(directory, hook, sync_dir)
        elif phase != "staging" and live == journal["new"]:
            _finish(directory, journal, hook, sync_dir)
        else:
            _bad_state("active generation disagrees with journal")
        return _report("RECOVERED", target_id, app_id)
