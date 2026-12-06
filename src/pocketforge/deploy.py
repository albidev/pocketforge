"""Host-only, journaled directory deployment. No device discovery or raw media I/O."""
import hashlib
import json
import os
from pathlib import Path
import re
import stat
import uuid

from . import storage

MARKER = ".pocketforge-target.json"
SOURCE_MANIFEST = "deploy.json"
STATE_DIR = ".pocketforge"
ACTIVE = "active.json"
JOURNAL = "journal.json"
FORMAT_VERSION = 1


class DeployError(Exception):
    def __init__(self, status, message):
        super().__init__(message)
        self.status = status


def _fail(status, message):
    raise DeployError(status, message)


def _event(hook, name):
    if hook:
        hook(name)


def _read_json(path, code):
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, UnicodeError, json.JSONDecodeError) as exc:
        _fail(code, f"cannot read {path.name}: {exc}")


def _target(path, target_id):
    if not isinstance(path, (str, os.PathLike)) or not os.fspath(path):
        _fail("TARGET_INVALID", "an explicitly selected target directory is required")
    raw = Path(path).expanduser()
    if not raw.is_absolute():
        raw = Path.cwd() / raw
    try:
        if raw.is_symlink():
            _fail("TARGET_SYMLINK", "target directory must not be a symlink")
        resolved = raw.resolve(strict=True)
        mode = os.lstat(resolved).st_mode
    except DeployError:
        raise
    except (OSError, RuntimeError) as exc:
        _fail("TARGET_INVALID", f"target directory is unavailable: {exc}")
    if not stat.S_ISDIR(mode):
        _fail("TARGET_TYPE", "target must be a plain directory (not a device or file)")
    # Never accept volume mounts or locations used for automatic media discovery.
    if resolved == Path("/") or resolved == Path("/Volumes") or Path("/Volumes") in resolved.parents:
        _fail("TARGET_MOUNT", "mount roots and /Volumes targets are not eligible")
    if os.path.ismount(resolved):
        _fail("TARGET_MOUNT", "target is a mount point; host-only targets must be ordinary directories")
    if not isinstance(target_id, str) or not target_id or len(target_id) > 64:
        _fail("TARGET_ID", "an explicit target ID (1..64 characters) is required")
    try:
        marker_path = storage.safe_join(resolved, MARKER)
    except storage.StorageError as exc:
        _fail("TARGET_MARKER", f"target marker is missing or unsafe: {exc}")
    if not marker_path.is_file():
        _fail("TARGET_MARKER", "target marker file is missing")
    marker = _read_json(marker_path, "TARGET_MARKER")
    if not isinstance(marker, dict) or marker.get("format_version") != 1:
        _fail("TARGET_MARKER", "invalid target marker format")
    if marker.get("kind") in ("original", "stock", "original_sd", "stock_media", "nor", "device"):
        _fail("TARGET_PROTECTED", "original/stock media and device targets are prohibited")
    if marker.get("kind") != "host-directory":
        _fail("TARGET_KIND", "target marker kind must be host-directory")
    if marker.get("target_id") != target_id:
        _fail("TARGET_MISMATCH", "requested target ID does not match marker")
    if not isinstance(marker.get("label"), str) or not marker["label"]:
        _fail("TARGET_MARKER", "target marker requires a human-readable label")
    return resolved, marker


def _manifest(source, target_id):
    source = Path(source).expanduser()
    try:
        if source.is_symlink() or not source.is_dir():
            _fail("SOURCE_INVALID", "source must be an explicitly selected plain directory")
        source = source.resolve(strict=True)
        data = _read_json(storage.safe_join(source, SOURCE_MANIFEST), "MANIFEST_INVALID")
    except DeployError:
        raise
    if not isinstance(data, dict) or data.get("format_version") != 1 or data.get("target_id") != target_id:
        _fail("TARGET_MISMATCH", "deploy manifest version or target ID does not match")
    files = data.get("files")
    if not isinstance(files, dict) or not files or any(not isinstance(name, str) for name in files):
        _fail("MANIFEST_INVALID", "manifest files must be a non-empty object keyed by text paths")
    normalized = {}
    for name in sorted(files):
        spec = files[name]
        try:
            path = storage.safe_join(source, name)
            if not stat.S_ISREG(os.lstat(path).st_mode):
                _fail("MANIFEST_INVALID", f"payload is not a regular file: {name}")
        except storage.StorageError as exc:
            _fail("MANIFEST_INVALID", f"unsafe payload path {name!r}: {exc}")
        if name == SOURCE_MANIFEST or name == MARKER or name.startswith(STATE_DIR + "/"):
            _fail("MANIFEST_INVALID", f"reserved payload path: {name}")
        digest = hashlib.sha256(path.read_bytes()).hexdigest()
        if (not isinstance(spec, dict) or set(spec) != {"sha256", "size"}
                or not isinstance(spec.get("sha256"), str) or not re.fullmatch(r"[0-9a-f]{64}", spec["sha256"])
                or type(spec.get("size")) is not int or spec["size"] < 0
                or spec["sha256"] != digest or spec["size"] != path.stat().st_size):
            _fail("CHECKSUM_MISMATCH", f"manifest checksum/size mismatch: {name}")
        normalized[name] = {"sha256": digest, "size": path.stat().st_size}
    return source, normalized


def _state_root(target):
    try:
        path = storage.safe_join(target, STATE_DIR)
        if not stat.S_ISDIR(os.lstat(path).st_mode):
            _fail("STATE_INVALID", "transaction state is not a directory")
    except FileNotFoundError:
        path = target / STATE_DIR
        path.mkdir(mode=0o700)
    except storage.StorageError as exc:
        if "missing" not in str(exc):
            _fail("STATE_INVALID", str(exc))
        path = target / STATE_DIR
        path.mkdir(mode=0o700)
    return path


def _atomic_json(root, relative, obj, hook, event):
    payload = (json.dumps(obj, sort_keys=True, separators=(",", ":")) + "\n").encode()
    _event(hook, event + ":before")
    storage.atomic_write(root, relative, payload)
    _event(hook, event)


def _generation_id(value):
    return isinstance(value, str) and len(value) == 34 and value.startswith("g-") and all(c in "0123456789abcdef" for c in value[2:])


def _active(target):
    try:
        path = storage.safe_join(target, f"{STATE_DIR}/{ACTIVE}")
    except storage.StorageError as exc:
        if "missing" in str(exc):
            return None
        _fail("STATE_INVALID", str(exc))
    if not path.exists():
        return None
    value = _read_json(path, "STATE_INVALID")
    if (not isinstance(value, dict) or value.get("format_version") != 1
            or not _generation_id(value.get("generation"))):
        _fail("STATE_INVALID", "invalid activation record")
    return value["generation"]


def plan(target, target_id, source):
    """Validate all inputs and report changes; performs no filesystem writes."""
    root, marker = _target(target, target_id)
    src, files = _manifest(source, target_id)
    current = _active(root)
    old_files = {}
    if current:
        try:
            old = _read_json(storage.safe_join(root, f"{STATE_DIR}/generations/{current}/manifest.json"), "STATE_INVALID")
            if not isinstance(old, dict) or old.get("target_id") != target_id or not isinstance(old.get("files"), dict):
                _fail("STATE_INVALID", "active generation manifest is invalid")
            _verify_generation(root / STATE_DIR / "generations" / current, old["files"])
            old_files = old["files"]
        except storage.StorageError as exc:
            _fail("STATE_INVALID", str(exc))
    return {"status": "DRY_RUN", "target_id": target_id, "target_label": marker["label"],
            "source": str(src), "current_generation": current,
            "files": [{"path": name, "sha256": spec["sha256"], "size": spec["size"],
                       "change": "unchanged" if old_files.get(name) == spec else "write"} for name, spec in files.items()],
            "removed": sorted(set(old_files) - set(files)), "writes": 0}


def apply(target, target_id, source, *, hook=None):
    """Stage, checksum-verify, journal, then atomically switch active generation."""
    report = plan(target, target_id, source)  # all validation precedes mutation
    root = Path(target).expanduser().resolve(strict=True)
    src, files = _manifest(source, target_id)
    state = _state_root(root)
    current = _active(root)
    txid = "g-" + uuid.uuid4().hex
    generations = state / "generations"
    generations.mkdir(mode=0o700, exist_ok=True)
    generation = generations / txid
    journal = {"format_version": 1, "transaction": txid, "target_id": target_id,
               "state": "staging", "previous": current, "next": txid,
               "files": files}
    _atomic_json(state, JOURNAL, journal, hook, "journal_staging_durable")
    generation.mkdir(mode=0o700)
    _event(hook, "generation_created")
    for name, spec in files.items():
        path = storage.safe_join(src, name)
        dest = generation.joinpath(*name.split("/"))
        dest.parent.mkdir(parents=True, exist_ok=True, mode=0o700)
        storage.atomic_write(generation, name, path.read_bytes())
        _event(hook, "file_staged:" + name)
    _atomic_json(generation, "manifest.json", {"format_version": 1, "target_id": target_id, "files": files}, hook, "manifest_durable")
    _event(hook, "verify_started")
    _verify_generation(generation, files)
    _event(hook, "verified")
    journal["state"] = "verified"
    _atomic_json(state, JOURNAL, journal, hook, "journal_verified_durable")
    _atomic_json(state, ACTIVE, {"format_version": 1, "generation": txid}, hook, "activation_durable")
    _event(hook, "activated")
    journal["state"] = "committed"
    _atomic_json(state, JOURNAL, journal, hook, "journal_committed_durable")
    return {**report, "status": "APPLIED", "generation": txid, "backup_generation": current}


def _verify_generation(generation, files):
    for name, spec in files.items():
        try:
            path = storage.safe_join(generation, name)
            data = path.read_bytes()
        except (OSError, storage.StorageError) as exc:
            _fail("VERIFY_FAILED", f"cannot verify {name}: {exc}")
        if len(data) != spec["size"] or hashlib.sha256(data).hexdigest() != spec["sha256"]:
            _fail("VERIFY_FAILED", f"staged checksum mismatch: {name}")


def verify(target, target_id):
    root, _ = _target(target, target_id)
    generation = _active(root)
    if generation is None:
        _fail("NOT_DEPLOYED", "target has no active generation")
    try:
        manifest = _read_json(storage.safe_join(root, f"{STATE_DIR}/generations/{generation}/manifest.json"), "STATE_INVALID")
    except storage.StorageError as exc:
        _fail("STATE_INVALID", str(exc))
    if manifest.get("target_id") != target_id:
        _fail("TARGET_MISMATCH", "active manifest target mismatch")
    _verify_generation(root / STATE_DIR / "generations" / generation, manifest["files"])
    return {"status": "VERIFIED", "target_id": target_id, "generation": generation,
            "files": len(manifest["files"])}


def recover(target, target_id, *, hook=None, rollback_committed=False):
    """Recover an interrupted transaction; optionally roll back a committed generation."""
    root, _ = _target(target, target_id)
    state = root / STATE_DIR
    try:
        journal_path = storage.safe_join(root, f"{STATE_DIR}/{JOURNAL}")
    except storage.StorageError as exc:
        _fail("STATE_INVALID", str(exc))
    if not journal_path.exists():
        return {"status": "NOTHING_TO_RECOVER", "target_id": target_id}
    journal = _read_json(journal_path, "STATE_INVALID")
    if (not isinstance(journal, dict) or journal.get("target_id") != target_id
            or journal.get("format_version") != 1 or not _generation_id(journal.get("next"))
            or (journal.get("previous") is not None and not _generation_id(journal.get("previous")))
            or journal.get("state") not in ("staging", "verified", "committed", "rolled_back")):
        _fail("TARGET_MISMATCH", "journal target or transaction fields are invalid")
    previous, next_gen = journal.get("previous"), journal.get("next")
    if journal.get("state") == "rolled_back":
        return {"status": "ROLLED_BACK", "target_id": target_id, "generation": previous,
                "discarded_generation": next_gen}
    if journal.get("state") == "committed" and not rollback_committed:
        if _active(root) == previous:
            # A rollback may have switched activation before its journal update crashed.
            journal["state"] = "rolled_back"
            _atomic_json(state, JOURNAL, journal, hook, "journal_rollback_durable")
            return {"status": "ROLLED_BACK", "target_id": target_id, "generation": previous,
                    "discarded_generation": next_gen}
        return {"status": "ALREADY_COMMITTED", "target_id": target_id, "generation": next_gen}
    _event(hook, "recovery_started")
    # Activation pointer is the sole commit point; restore old pointer atomically.
    if previous is None:
        try:
            (state / ACTIVE).unlink()
            fd = os.open(state, os.O_RDONLY); os.fsync(fd); os.close(fd)
        except FileNotFoundError:
            pass
        _event(hook, "activation_removed")
    else:
        _atomic_json(state, ACTIVE, {"format_version": 1, "generation": previous}, hook, "activation_restored")
    journal["state"] = "rolled_back"
    _atomic_json(state, JOURNAL, journal, hook, "journal_rollback_durable")
    _event(hook, "recovered")
    return {"status": "ROLLED_BACK", "target_id": target_id, "generation": previous, "discarded_generation": next_gen}
