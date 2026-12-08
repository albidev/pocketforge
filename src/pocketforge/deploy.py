"""Host-only, journaled directory deployment. No device discovery or raw media I/O."""
import functools
import hashlib
import json
import os
from pathlib import Path
import re
import stat
from typing import NoReturn
import unicodedata
import uuid

from . import storage

MARKER = ".pocketforge-target.json"
SOURCE_MANIFEST = "deploy.json"
STATE_DIR = ".pocketforge"
ACTIVE = "active.json"
JOURNAL = "journal.json"
GENERATIONS = "generations"
PAYLOAD_DIR = "files"
GENERATION_MANIFEST = "manifest.json"
FORMAT_VERSION = 1
MAX_JSON_BYTES = 1 << 20
MAX_FILES = 4096
PROTECTED_KINDS = frozenset(("original", "stock", "original_sd", "stock_media", "nor", "device"))
# Automatic media-mount locations (macOS and common Linux automounters).
REMOVABLE_ROOTS = (Path("/Volumes"), Path("/media"), Path("/mnt"), Path("/run/media"))
RESERVED_FIRST_SEGMENTS = frozenset(name.casefold() for name in (SOURCE_MANIFEST, MARKER, STATE_DIR))
TARGET_ID_RE = re.compile(r"[A-Za-z0-9][A-Za-z0-9._-]{0,63}\Z")
SHA256_RE = re.compile(r"[0-9a-f]{64}\Z")
JOURNAL_STATES = ("staging", "verified", "committed", "rolled_back")


class DeployError(Exception):
    def __init__(self, status, message):
        super().__init__(message)
        self.status = status


def _fail(status, message) -> NoReturn:
    raise DeployError(status, message)


def _public(function):
    """Map storage/OS failures to the documented IO_ERROR code; never leak raw types."""
    @functools.wraps(function)
    def wrapper(*args, **kwargs):
        try:
            return function(*args, **kwargs)
        except storage.StorageError as exc:
            raise DeployError("IO_ERROR", f"storage {exc.status}: {exc}") from exc
        except OSError as exc:
            raise DeployError("IO_ERROR", str(exc)) from exc
    return wrapper


def _event(hook, name):
    if hook:
        hook(name)


def _is_v1(value):
    return type(value) is int and value == FORMAT_VERSION


def _unique_pairs(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError(f"duplicate JSON key {key!r}")
        result[key] = value
    return result


def _reject_constant(name):
    raise ValueError(f"non-standard JSON constant {name}")


def _read_regular(path, limit, *, parent=None, mode=None, identities=None):
    """Read a bounded ordinary file without following its leaf or waiting on a FIFO."""
    info = os.stat(path, dir_fd=parent, follow_symlinks=False)
    if not stat.S_ISREG(info.st_mode):
        raise ValueError(f"{path} is not a regular file")
    flags = os.O_RDONLY | os.O_NONBLOCK | os.O_NOFOLLOW
    fd = os.open(path, flags, dir_fd=parent)
    try:
        opened = os.fstat(fd)
        actual = opened.st_mode
        if not stat.S_ISREG(actual) or (mode is not None and stat.S_IMODE(actual) != mode):
            raise ValueError(f"{path} has the wrong type or mode")
        if identities is not None:
            identities.add((opened.st_dev, opened.st_ino))
        with os.fdopen(fd, "rb", closefd=False) as handle:
            return handle.read(limit + 1)
    finally:
        os.close(fd)


def _read_json(path, code):
    """Strict bounded JSON shared by target selection and transaction recovery."""
    try:
        data = _read_regular(path, MAX_JSON_BYTES)
        if len(data) > MAX_JSON_BYTES:
            _fail(code, f"{path.name} exceeds {MAX_JSON_BYTES} bytes")
        return json.loads(data.decode("utf-8"), object_pairs_hook=_unique_pairs,
                          parse_constant=_reject_constant)
    except DeployError:
        raise
    except (OSError, UnicodeError, ValueError, RecursionError) as exc:
        _fail(code, f"cannot read {path.name}: {exc}")


def _fsync_dir(path):
    fd = os.open(path, os.O_RDONLY)
    try:
        os.fsync(fd)
    finally:
        os.close(fd)


def _plain_dir(parent, name, *, create=False, exclusive=False, temporary=None):
    """Return parent/name only if it is a real directory (never a symlink); optionally create it."""
    path = parent / name
    try:
        mode = os.lstat(path).st_mode
    except FileNotFoundError:
        if not create:
            return None
        created = parent / temporary if temporary is not None else path
        os.mkdir(created, 0o700)
        os.chmod(created, 0o700)
        if temporary is not None:
            created.rename(path)
        _fsync_dir(path)
        _fsync_dir(parent)
        return path
    if exclusive:
        _fail("STATE_INVALID", f"{name} already exists")
    if not stat.S_ISDIR(mode):
        _fail("STATE_INVALID", f"{name} is not a plain directory")
    return path


def _identity(path):
    info = os.stat(path)
    return (info.st_dev, info.st_ino)


def _chain_identities(path):
    """File-system identities of path and every ancestor (excluding /). Case-insensitive or
    normalizing file systems give one directory many spellings; identities do not differ."""
    return {_identity(p) for p in (path, *path.parents) if p != Path("/")}


def _protected_identities():
    identities = set()
    for root in REMOVABLE_ROOTS:
        try:
            identities.add(_identity(root))
        except (FileNotFoundError, NotADirectoryError):
            continue
    return identities


def _target(path, target_id):
    if not isinstance(path, (str, os.PathLike)) or not os.fspath(path):
        _fail("TARGET_INVALID", "an explicitly selected target directory is required")
    if not isinstance(target_id, str) or not TARGET_ID_RE.match(target_id):
        _fail("TARGET_ID", "an explicit target ID ([A-Za-z0-9][A-Za-z0-9._-], 1..64 characters) is required")
    try:
        raw = Path(path).expanduser()  # an unknown ~user raises RuntimeError
        if not raw.is_absolute():
            raw = Path.cwd() / raw
        if raw.is_symlink():
            _fail("TARGET_SYMLINK", "target directory must not be a symlink")
        resolved = raw.resolve(strict=True)
        # Never accept the root, automatic media-mount locations, or anything beneath them.
        if resolved == Path("/") or any(resolved == r or r in resolved.parents for r in REMOVABLE_ROOTS):
            _fail("TARGET_MOUNT", "root and removable-media mount locations are not eligible")
        # Same check by identity, so a case or normalization alias (/volumes) cannot bypass it.
        if _protected_identities() & _chain_identities(resolved):
            _fail("TARGET_MOUNT", "target is a removable-media mount location (or an alias of one)")
        mode = os.lstat(resolved).st_mode
    except DeployError:
        raise
    except (OSError, RuntimeError) as exc:
        _fail("TARGET_INVALID", f"target directory is unavailable: {exc}")
    if not stat.S_ISDIR(mode):
        _fail("TARGET_TYPE", "target must be a plain directory (not a device or file)")
    if os.path.ismount(resolved):
        _fail("TARGET_MOUNT", "target is a mount point; host-only targets must be ordinary directories")
    marker = _read_json(resolved / MARKER, "TARGET_MARKER")
    if not isinstance(marker, dict) or not _is_v1(marker.get("format_version")):
        _fail("TARGET_MARKER", "invalid target marker format")
    kind = marker.get("kind")
    if not isinstance(kind, str):
        _fail("TARGET_MARKER", "target marker kind must be text")
    if kind.casefold() in PROTECTED_KINDS:
        _fail("TARGET_PROTECTED", "original/stock media and device targets are prohibited")
    if kind != "host-directory":
        _fail("TARGET_KIND", "target marker kind must be host-directory")
    if marker.get("target_id") != target_id:
        _fail("TARGET_MISMATCH", "requested target ID does not match marker")
    if not isinstance(marker.get("label"), str) or not marker["label"]:
        _fail("TARGET_MARKER", "target marker requires a human-readable label")
    return resolved, marker


def _valid_spec(spec):
    return (isinstance(spec, dict) and set(spec) == {"sha256", "size"}
            and isinstance(spec["sha256"], str) and SHA256_RE.match(spec["sha256"]) is not None
            and type(spec["size"]) is int and spec["size"] >= 0)


def _fold(component):
    """Unicode canonical caseless matching, NFD(casefold(NFD(x))), then NFC for display.
    Casefolding an NFC string misses pairs such as U+1FB7 / U+1FBC U+0342, which APFS
    treats as one name."""
    nfd = unicodedata.normalize("NFD", component)
    return unicodedata.normalize("NFC", unicodedata.normalize("NFD", nfd.casefold()))


def _check_names(names, code="MANIFEST_INVALID", reserved=RESERVED_FIRST_SEGMENTS):
    """Reject reserved names and any two paths a case-insensitive or normalizing file
    system (FAT/exFAT, APFS) could treat as the same entry, component by component.
    `code` is MANIFEST_INVALID for a source manifest and STATE_INVALID for state records."""
    files, dirs = {}, {}
    for name in names:
        try:
            storage._relative_path(name)
        except storage.StorageError as exc:
            _fail(code, f"unsafe payload path {name!r}: {exc}")
        if unicodedata.normalize("NFC", name) != name:
            _fail(code, f"payload path must be Unicode NFC: {name!r}")
        parts = name.split("/")
        folded = [_fold(part) for part in parts]
        if folded[0] in reserved:
            _fail(code, f"reserved payload path: {name}")
        for depth in range(1, len(parts)):
            exact = "/".join(parts[:depth])
            seen = dirs.setdefault("/".join(folded[:depth]), exact)
            if seen != exact:
                _fail(code, f"directory spellings collide ignoring case: {seen} / {exact}")
        key = "/".join(folded)
        if key in files:
            _fail(code, f"payload paths collide ignoring case: {files[key]} / {name}")
        files[key] = name
    for key, name in files.items():
        if key in dirs:
            _fail(code, f"payload path {name} is also a directory of another path")


def _source_directory(source, root):
    if not isinstance(source, (str, os.PathLike)) or not os.fspath(source):
        _fail("SOURCE_INVALID", "an explicitly selected source directory is required")
    try:
        source = Path(source).expanduser()
        if not source.is_absolute():
            source = Path.cwd() / source
        if source.is_symlink() or not source.is_dir():
            _fail("SOURCE_INVALID", "source must be an explicitly selected plain directory")
        source = source.resolve(strict=True)
        # Compare directory identities, not spellings (case/normalization aliases).
        overlap = (_identity(source) in _chain_identities(root)
                   or _identity(root) in _chain_identities(source))
    except DeployError:
        raise
    except (OSError, RuntimeError) as exc:
        _fail("SOURCE_INVALID", f"source directory is unavailable: {exc}")
    if overlap:
        _fail("SOURCE_INVALID", "source and target directories must not overlap")
    return source


def _manifest(source, target_id, root):
    source = _source_directory(source, root)
    data = _read_json(source / SOURCE_MANIFEST, "MANIFEST_INVALID")
    if not isinstance(data, dict) or not _is_v1(data.get("format_version")):
        _fail("MANIFEST_INVALID", "deploy manifest format_version must be the integer 1")
    if data.get("target_id") != target_id:
        _fail("TARGET_MISMATCH", "deploy manifest target ID does not match")
    files = data.get("files")
    if not isinstance(files, dict) or not files or len(files) > MAX_FILES:
        _fail("MANIFEST_INVALID", f"manifest files must be a non-empty object of at most {MAX_FILES} paths")
    _check_names(files)
    normalized = {}
    for name in sorted(files):
        spec = files[name]
        if not _valid_spec(spec):
            _fail("MANIFEST_INVALID", f"manifest entry needs exactly sha256 (64 lowercase hex) and size: {name}")
        try:
            path = storage.safe_join(source, name)
            if not stat.S_ISREG(os.lstat(path).st_mode):
                _fail("MANIFEST_INVALID", f"payload is not a regular file: {name}")
            data = path.read_bytes()
        except storage.StorageError as exc:
            _fail("MANIFEST_INVALID", f"unsafe payload path {name!r}: {exc}")
        if len(data) != spec["size"]:
            _fail("CHECKSUM_MISMATCH", f"manifest size mismatch: {name}")
        if hashlib.sha256(data).hexdigest() != spec["sha256"]:
            _fail("CHECKSUM_MISMATCH", f"manifest checksum mismatch: {name}")
        normalized[name] = {"sha256": spec["sha256"], "size": spec["size"]}
    return source, normalized


def _generation_id(value):
    return isinstance(value, str) and re.fullmatch(r"g-[0-9a-f]{32}", value) is not None


def _state(root, *, create=False):
    return _plain_dir(root, STATE_DIR, create=create)


def _active(state):
    if state is None or not os.path.lexists(state / ACTIVE):
        return None
    value = _read_json(state / ACTIVE, "STATE_INVALID")
    if (not isinstance(value, dict) or set(value) != {"format_version", "generation"}
            or not _is_v1(value["format_version"]) or not _generation_id(value["generation"])):
        _fail("STATE_INVALID", "invalid activation record")
    return value["generation"]


def _unreadable(exc):
    _fail("VERIFY_FAILED", f"cannot list generation directory: {exc}")


def _verify_generation(generation, files):
    """Every listed file byte-identical, and nothing else (no extras, links or special files)."""
    for entry in os.listdir(generation):
        mode = os.lstat(generation / entry).st_mode
        if not ((entry == PAYLOAD_DIR and stat.S_ISDIR(mode))
                or (entry == GENERATION_MANIFEST and stat.S_ISREG(mode))):
            _fail("VERIFY_FAILED", f"generation root contains an unexpected entry: {entry}")
    payload = _plain_dir(generation, PAYLOAD_DIR)
    if payload is None:
        _fail("VERIFY_FAILED", "generation payload directory is missing")
    found = set()
    for directory, dirnames, filenames in os.walk(payload, onerror=_unreadable, followlinks=False):
        base = Path(directory)
        for name in dirnames + filenames:
            entry = base / name
            mode = os.lstat(entry).st_mode
            rel = entry.relative_to(payload).as_posix()
            if stat.S_ISDIR(mode):
                continue
            if not stat.S_ISREG(mode):
                _fail("VERIFY_FAILED", f"generation contains a non-regular entry: {rel}")
            found.add(rel)
    if found != set(files):
        extra, missing = sorted(found - set(files)), sorted(set(files) - found)
        _fail("VERIFY_FAILED", f"generation content differs from manifest (extra {extra}, missing {missing})")
    for name, spec in files.items():
        try:
            data = storage.safe_join(payload, name).read_bytes()
        except (OSError, storage.StorageError) as exc:
            _fail("VERIFY_FAILED", f"cannot verify {name}: {exc}")
        if len(data) != spec["size"] or hashlib.sha256(data).hexdigest() != spec["sha256"]:
            _fail("VERIFY_FAILED", f"staged checksum mismatch: {name}")


def _load_generation(state, generation_id, target_id):
    generations = _plain_dir(state, GENERATIONS)
    generation = _plain_dir(generations, generation_id) if generations is not None else None
    if generation is None:
        _fail("STATE_INVALID", f"generation {generation_id} is missing")
    manifest = _read_json(generation / GENERATION_MANIFEST, "STATE_INVALID")
    if (not isinstance(manifest, dict) or set(manifest) != {"files", "format_version", "target_id"}
            or not _is_v1(manifest["format_version"])
            or not isinstance(manifest["files"], dict) or not manifest["files"]
            or len(manifest["files"]) > MAX_FILES
            or not all(_valid_spec(spec) for spec in manifest["files"].values())):
        _fail("STATE_INVALID", f"generation {generation_id} manifest is invalid")
    if manifest.get("target_id") != target_id:
        _fail("TARGET_MISMATCH", "generation manifest target mismatch")
    _check_names(manifest["files"], "STATE_INVALID")
    _verify_generation(generation, manifest["files"])
    return manifest["files"]


def _plan_id(target_id, current, files):
    canonical = json.dumps({"current_generation": current, "files": files, "target_id": target_id},
                           sort_keys=True, separators=(",", ":"))
    return hashlib.sha256(canonical.encode()).hexdigest()


def _journal_record(txid, target_id, phase, current, files):
    return {"format_version": 1, "transaction": txid, "target_id": target_id,
            "state": phase, "previous": current, "next": txid, "files": files}


def _check_record_sizes(target_id, current, files):
    """Readers cap every record at MAX_JSON_BYTES, so refuse (in plan, before any write) a
    manifest whose journal or generation manifest would exceed it once serialized."""
    probe = "g-" + "0" * 32  # same length as a real generation ID
    for record in (_journal_record(probe, target_id, "rolled_back", current, files),
                   {"format_version": 1, "target_id": target_id, "files": files}):
        if len(_serialize(record)) > MAX_JSON_BYTES:
            _fail("MANIFEST_INVALID", f"state records for this manifest would exceed {MAX_JSON_BYTES} bytes")


def _plan(target, target_id, source):
    root, marker = _target(target, target_id)
    src, files = _manifest(source, target_id, root)
    state = _state(root)
    current = _active(state)
    _check_record_sizes(target_id, current, files)
    old_files = _load_generation(state, current, target_id) if current else {}
    report = {"status": "DRY_RUN", "target_id": target_id, "target_label": marker["label"],
              "source": str(src), "current_generation": current,
              "files": [{"path": name, "sha256": spec["sha256"], "size": spec["size"],
                         "change": "unchanged" if old_files.get(name) == spec else "write"}
                        for name, spec in files.items()],
              "removed": sorted(set(old_files) - set(files)), "writes": 0,
              "plan_id": _plan_id(target_id, current, files)}
    return report, root, src, files, current


@_public
def plan(target, target_id, source):
    """Validate all inputs and report changes; performs no filesystem writes."""
    return _plan(target, target_id, source)[0]


def _serialize(obj):
    return (json.dumps(obj, sort_keys=True, separators=(",", ":"), ensure_ascii=False) + "\n").encode("utf-8")


def _atomic_json(root, relative, obj, hook, event):
    payload = _serialize(obj)
    if len(payload) > MAX_JSON_BYTES:
        _fail("STATE_INVALID", f"{relative} would exceed {MAX_JSON_BYTES} bytes")
    _event(hook, event + ":before")
    storage.atomic_write(root, relative, payload)
    _event(hook, event)


JOURNAL_KEYS = frozenset(("files", "format_version", "next", "previous", "state", "target_id", "transaction"))


def _journal(state, target_id):
    """The one journal validator used by apply and recover: complete schema or STATE_INVALID."""
    if state is None or not os.path.lexists(state / JOURNAL):
        return None
    journal = _read_json(state / JOURNAL, "STATE_INVALID")
    if (not isinstance(journal, dict) or set(journal) != JOURNAL_KEYS
            or not _is_v1(journal["format_version"])
            or not _generation_id(journal["next"]) or journal["transaction"] != journal["next"]
            or (journal["previous"] is not None and not _generation_id(journal["previous"]))
            or journal["previous"] == journal["next"]
            or journal["state"] not in JOURNAL_STATES
            or not isinstance(journal["files"], dict) or not journal["files"]
            or len(journal["files"]) > MAX_FILES
            or not all(_valid_spec(spec) for spec in journal["files"].values())):
        _fail("STATE_INVALID", "journal is missing fields or has invalid values")
    if journal["target_id"] != target_id:
        _fail("TARGET_MISMATCH", "journal target ID does not match")
    _check_names(journal["files"], "STATE_INVALID")
    return journal


@_public
def apply(target, target_id, source, *, plan_id=None, hook=None):
    """Stage, checksum-verify, journal, then atomically switch active generation."""
    report, root, src, files, current = _plan(target, target_id, source)  # validation precedes mutation
    if plan_id is not None and plan_id != report["plan_id"]:
        _fail("PLAN_STALE", "target or source changed since the reviewed plan; run plan again")
    pending = _journal(_state(root), target_id)
    if pending is not None and pending["state"] not in ("committed", "rolled_back"):
        _fail("RECOVERY_REQUIRED", "an interrupted transaction exists; run recover first")
    state = _state(root, create=True)
    generations = _plain_dir(state, GENERATIONS, create=True)
    txid = "g-" + uuid.uuid4().hex
    journal = _journal_record(txid, target_id, "staging", current, files)
    generation_manifest = {"format_version": 1, "target_id": target_id, "files": files}
    _atomic_json(state, JOURNAL, journal, hook, "journal_staging_durable")
    generation = _plain_dir(generations, txid, create=True, exclusive=True)
    payload = _plain_dir(generation, PAYLOAD_DIR, create=True, exclusive=True)
    _event(hook, "generation_created")
    for name in files:
        parent = payload
        for part in name.split("/")[:-1]:
            parent = _plain_dir(parent, part, create=True)
        storage.atomic_write(payload, name, storage.safe_join(src, name).read_bytes())
        _event(hook, "file_staged:" + name)
    _atomic_json(generation, GENERATION_MANIFEST, generation_manifest, hook, "manifest_durable")
    _event(hook, "verify_started")
    if _load_generation(state, txid, target_id) != files:  # reread exactly as readers will
        _fail("VERIFY_FAILED", "generation manifest does not match the staged file map")
    _event(hook, "verified")
    journal["state"] = "verified"
    _atomic_json(state, JOURNAL, journal, hook, "journal_verified_durable")
    _atomic_json(state, ACTIVE, {"format_version": 1, "generation": txid}, hook, "activation_durable")
    _event(hook, "activated")
    journal["state"] = "committed"
    _atomic_json(state, JOURNAL, journal, hook, "journal_committed_durable")
    return {**report, "status": "APPLIED", "generation": txid, "backup_generation": current}


@_public
def verify(target, target_id):
    root, _ = _target(target, target_id)
    state = _state(root)
    generation = _active(state)
    if generation is None:
        _fail("NOT_DEPLOYED", "target has no active generation")
    files = _load_generation(state, generation, target_id)
    return {"status": "VERIFIED", "target_id": target_id, "generation": generation, "files": len(files)}


@_public
def recover(target, target_id, *, hook=None, rollback_committed=False):
    """Recover an interrupted transaction; optionally roll back a committed generation.

    Every decision is checked against the activation record; inconsistent state fails
    closed with STATE_INVALID instead of reporting success.
    """
    root, _ = _target(target, target_id)
    state = _state(root)
    if state is None or not os.path.lexists(state / JOURNAL):
        return {"status": "NOTHING_TO_RECOVER", "target_id": target_id}
    journal = _journal(state, target_id)
    previous, next_gen, phase = journal["previous"], journal["next"], journal["state"]
    active = _active(state)
    rolled = {"status": "ROLLED_BACK", "target_id": target_id, "generation": previous,
              "discarded_generation": next_gen}
    if phase == "rolled_back" and active != previous:
        _fail("STATE_INVALID", "journal is rolled back but activation names another generation")
    if active not in (previous, next_gen):
        _fail("STATE_INVALID", "activation names neither the previous nor the next generation")
    keep_next = phase == "committed" and active == next_gen and not rollback_committed
    selected = next_gen if keep_next else previous
    if selected is not None:
        # No success without a verified whole version: check the generation that ends up
        # active before any switch, finalization or "already done" answer.
        _load_generation(state, selected, target_id)
    if keep_next:
        return {"status": "ALREADY_COMMITTED", "target_id": target_id, "generation": next_gen}
    if phase == "rolled_back":
        return rolled
    if active != previous:
        _event(hook, "recovery_started")
        # Activation pointer is the sole commit point; restore old pointer atomically.
        if previous is None:
            os.unlink(state / ACTIVE)
            _fsync_dir(state)
            _event(hook, "activation_removed")
        else:
            _atomic_json(state, ACTIVE, {"format_version": 1, "generation": previous}, hook,
                         "activation_restored")
    journal["state"] = "rolled_back"
    _atomic_json(state, JOURNAL, journal, hook, "journal_rollback_durable")
    _event(hook, "recovered")
    return rolled
