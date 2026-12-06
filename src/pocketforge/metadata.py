"""Offline, user-supplied metadata provider validation and deterministic sidecars."""

import json
import os
import re
import secrets
import stat
from pathlib import Path

from . import catalog, gaming, storage

MAX_PROVIDER_BYTES = 1_048_576
MAX_ENTRIES = 20_000
MAX_STRING_BYTES = 1024
MAX_LIST_ITEMS = 32
LANGUAGES = frozenset(
    """
    aa ab ae af ak am an ar as av ay az ba be
    bg bh bi bm bn bo br bs ca ce ch co cr cs
    cu cv cy da de dv dz ee el en eo es et eu
    fa ff fi fj fo fr fy ga gd gl gn gu gv ha
    he hi ho hr ht hu hy hz ia id ie ig ii ik
    io is it iu ja jv ka kg ki kj kk kl km kn
    ko kr ks ku kv kw ky la lb lg li ln lo lt
    lu lv mg mh mi mk ml mn mr ms mt my na nb
    nd ne ng nl nn no nr nv ny oc oj om or os
    pa pi pl ps pt qu rm rn ro ru rw sa sc sd
    se sg si sk sl sm sn so sq sr ss st su sv
    sw ta te tg th ti tk tl tn to tr ts tt tw
    ty ug uk ur uz ve vi vo wa wo xh yi yo za
    zh zu
    """.split()
)
REGIONS = frozenset(gaming.REGIONS.values())
EVIDENCE = frozenset(("declared", "filename", "unknown"))
_ROOT_ID = re.compile(r"[a-z0-9][a-z0-9._-]{0,31}\Z", re.ASCII)


class MetadataError(Exception):
    def __init__(self, code, message):
        super().__init__(message)
        self.code, self.message = code, message


def _fail(code, message):
    raise MetadataError(code, message)


def _pairs(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            _fail("KEY_DUPLICATE", f"duplicate key: {key}")
        result[key] = value
    return result


def _constant(value):
    _fail("PROVIDER_JSON_INVALID", f"non-standard JSON constant: {value}")


def _read_json(data):
    if not isinstance(data, bytes):
        _fail("PROVIDER_JSON_INVALID", "provider input must be bytes")
    if len(data) > MAX_PROVIDER_BYTES:
        _fail("LIMIT_EXCEEDED", f"provider exceeds {MAX_PROVIDER_BYTES} bytes")
    try:
        text = data.decode("utf-8", "strict")
        value = json.loads(text, object_pairs_hook=_pairs, parse_constant=_constant)
    except MetadataError:
        raise
    except (UnicodeDecodeError, json.JSONDecodeError, RecursionError, ValueError):
        _fail("PROVIDER_JSON_INVALID", "provider is not strict UTF-8 JSON")
    stack = [value]
    while stack:
        item = stack.pop()
        if isinstance(item, str):
            try:
                encoded = item.encode("utf-8", "strict")
            except UnicodeEncodeError:
                _fail("PROVIDER_JSON_INVALID", "provider contains a lone surrogate")
            if len(encoded) > MAX_STRING_BYTES:
                _fail("LIMIT_EXCEEDED", "provider string exceeds byte limit")
        elif isinstance(item, dict):
            stack.extend(item.keys())
            stack.extend(item.values())
        elif isinstance(item, list):
            stack.extend(item)
    return value


def _obj(value, label):
    if not isinstance(value, dict):
        _fail("PROVIDER_SCHEMA_INVALID", f"{label} must be an object")
    return value


def _fields(obj, allowed, required=()):
    unknown = set(obj) - set(allowed)
    if unknown:
        _fail("PROVIDER_SCHEMA_INVALID", f"unknown field: {sorted(unknown)[0]}")
    missing = set(required) - set(obj)
    if missing:
        _fail("PROVIDER_SCHEMA_INVALID", f"missing field: {sorted(missing)[0]}")


def _text(value, label, *, optional=False):
    if optional and value is None:
        return
    if not isinstance(value, str) or not value or "\0" in value:
        _fail("PROVIDER_SCHEMA_INVALID", f"{label} must be a non-empty string")
    try:
        size = len(value.encode("utf-8", "strict"))
    except UnicodeEncodeError:
        _fail("PROVIDER_JSON_INVALID", f"{label} contains a lone surrogate")
    if size > MAX_STRING_BYTES:
        _fail("LIMIT_EXCEEDED", f"{label} exceeds {MAX_STRING_BYTES} UTF-8 bytes")


def _validate_entry(entry):
    entry = _obj(entry, "entry")
    allowed = {
        "mame_short_name",
        "parent_short_name",
        "system",
        "rom_name",
        "rom_path",
        "sha1",
        "crc32",
        "regions",
        "languages",
    }
    _fields(entry, allowed)
    arcade = "mame_short_name" in entry
    keyed = arcade or ("system" in entry and ("rom_name" in entry or "rom_path" in entry))
    if not keyed:
        _fail("PROVIDER_SCHEMA_INVALID", "entry requires MAME key or system plus ROM name/path")
    if arcade and any(k in entry for k in ("system", "rom_name", "rom_path")):
        _fail("PROVIDER_SCHEMA_INVALID", "MAME and file match keys cannot be mixed")
    for key in (
        "mame_short_name",
        "parent_short_name",
        "system",
        "rom_name",
        "rom_path",
        "sha1",
        "crc32",
    ):
        if key in entry:
            _text(entry[key], key)
    if "system" in entry and entry["system"] not in catalog.SYSTEM_IDS:
        _fail("PROVIDER_SCHEMA_INVALID", "unknown PFC1 system key")
    if "sha1" in entry and not re.fullmatch(r"[0-9a-fA-F]{40}", entry["sha1"]):
        _fail("PROVIDER_SCHEMA_INVALID", "sha1 must be 40 hexadecimal digits")
    if "crc32" in entry and not re.fullmatch(r"[0-9a-fA-F]{8}", entry["crc32"]):
        _fail("PROVIDER_SCHEMA_INVALID", "crc32 must be 8 hexadecimal digits")
    for key, vocab in (("regions", REGIONS), ("languages", LANGUAGES)):
        if key not in entry:
            continue
        values = entry[key]
        if not isinstance(values, list) or len(values) > MAX_LIST_ITEMS:
            _fail(
                "LIMIT_EXCEEDED" if isinstance(values, list) else "PROVIDER_SCHEMA_INVALID",
                f"{key} must be an array of at most {MAX_LIST_ITEMS}",
            )
        clean = []
        seen_values = set()
        for item in values:
            item = _obj(item, key + " item")
            _fields(item, {"value", "confidence"}, ("value", "confidence"))
            _text(item["value"], key + " value")
            if not isinstance(item["confidence"], str) or item["confidence"] not in EVIDENCE:
                _fail("VOCABULARY_UNKNOWN", f"unknown confidence: {item['confidence']}")
            if item["value"] not in vocab:
                _fail("VOCABULARY_UNKNOWN", f"unknown {key} value: {item['value']}")
            if item["value"] in seen_values:
                _fail("KEY_DUPLICATE", f"duplicate {key} value: {item['value']}")
            seen_values.add(item["value"])
            if item["confidence"] == "filename":
                _fail(
                    "PROVIDER_SCHEMA_INVALID", "provider cannot claim PocketForge filename evidence"
                )
            clean.append(item)
        entry[key] = clean
    return entry


def validate_provider_bytes(data):
    """Return a JSON-serializable validation result; never throw for invalid input."""
    try:
        value = _read_json(data)
        root = _obj(value, "provider")
        _fields(root, {"format_version", "provenance", "entries"}, ("format_version", "entries"))
        if "provenance" not in root:
            _fail("PROVENANCE_MISSING", "provider requires provenance")
        if type(root["format_version"]) is not int or root["format_version"] != 1:
            _fail("PROVIDER_SCHEMA_INVALID", "format_version must be integer 1")
        provenance = _obj(root["provenance"], "provenance")
        required = ("provider_name", "version", "license", "source_description", "date")
        missing_provenance = set(required) - set(provenance)
        if missing_provenance:
            _fail(
                "PROVENANCE_MISSING", f"missing provenance field: {sorted(missing_provenance)[0]}"
            )
        _fields(provenance, set(required), required)
        for key in required:
            _text(provenance[key], key)
        if not re.fullmatch(r"\d{4}-\d{2}-\d{2}", provenance["date"]):
            _fail("PROVIDER_SCHEMA_INVALID", "date must be ISO 8601 date")
        import datetime

        try:
            datetime.date.fromisoformat(provenance["date"])
        except ValueError:
            _fail("PROVIDER_SCHEMA_INVALID", "date must be a valid ISO 8601 date")
        entries = root["entries"]
        if not isinstance(entries, list):
            _fail("PROVIDER_SCHEMA_INVALID", "entries must be an array")
        if len(entries) > MAX_ENTRIES:
            _fail("LIMIT_EXCEEDED", f"entries exceeds {MAX_ENTRIES}")
        normalized = []
        keys = set()
        for raw in entries:
            entry = _validate_entry(raw)
            if "parent_short_name" in entry and "mame_short_name" not in entry:
                _fail("PROVIDER_SCHEMA_INVALID", "parent_short_name requires MAME key")
            key = (
                ("mame", entry["mame_short_name"])
                if "mame_short_name" in entry
                else (entry["system"], entry.get("rom_path", entry.get("rom_name")))
            )
            if key in keys:
                _fail("KEY_DUPLICATE", f"duplicate match key: {key}")
            keys.add(key)
            normalized.append(entry)
        names = {e.get("mame_short_name") for e in normalized}
        warnings = []
        for e in normalized:
            parent = e.get("parent_short_name")
            if parent and parent not in names:
                warnings.append(
                    {
                        "code": "PARENT_DANGLING",
                        "mame_short_name": e["mame_short_name"],
                        "parent_short_name": parent,
                    }
                )
        graph = {
            e["mame_short_name"]: e["parent_short_name"]
            for e in normalized
            if "mame_short_name" in e and e.get("parent_short_name")
        }
        for start in graph:
            seen, node = set(), start
            while node in graph:
                if node in seen:
                    warnings.append({"code": "PARENT_CYCLE", "mame_short_name": start})
                    break
                seen.add(node)
                node = graph[node]
        return {"valid": True, "provider": root, "warnings": warnings, "errors": []}
    except MetadataError as exc:
        return {
            "valid": False,
            "provider": None,
            "warnings": [],
            "errors": [{"code": exc.code, "message": exc.message}],
        }


def validate_provider_file(path):
    if not isinstance(path, (str, os.PathLike)) or not os.fspath(path):
        return {
            "valid": False,
            "provider": None,
            "warnings": [],
            "errors": [{"code": "IO_ERROR", "message": "provider path must be non-empty"}],
        }
    try:
        with open(path, "rb") as stream:
            data = stream.read(MAX_PROVIDER_BYTES + 1)
    except OSError as exc:
        return {
            "valid": False,
            "provider": None,
            "warnings": [],
            "errors": [{"code": "IO_ERROR", "message": str(exc)}],
        }
    return validate_provider_bytes(data)


def _atomic_sidecar(output, data, protected):
    if not isinstance(output, str) or not output:
        _fail("OUTPUT_INVALID", "output path must be non-empty")
    absolute = Path(os.path.abspath(output))
    try:
        canonical_parent = Path(os.path.realpath(absolute.parent, strict=True))
        canonical_target = canonical_parent / absolute.name
        canonical_inputs = {
            Path(os.path.realpath(os.fspath(path), strict=True)) for path in protected
        }
        parent_info = os.stat(canonical_parent)
        if not stat.S_ISDIR(parent_info.st_mode):
            _fail("OUTPUT_INVALID", "output parent must be a directory")
        parent_identity = (parent_info.st_dev, parent_info.st_ino)
        input_identities = set()
        for path in protected:
            info = os.stat(path)
            input_identities.add((info.st_dev, info.st_ino))
        if canonical_target in canonical_inputs:
            _fail("OUTPUT_INVALID", "output must not equal an input")
        for candidate in (absolute, canonical_target):
            try:
                info = os.stat(candidate)
            except FileNotFoundError:
                continue
            if (info.st_dev, info.st_ino) in input_identities:
                _fail("OUTPUT_INVALID", "output aliases an input file")
        try:
            final = os.lstat(absolute)
        except FileNotFoundError:
            final = None
        if final is not None and not stat.S_ISREG(final.st_mode):
            _fail("OUTPUT_INVALID", "output must be a regular, non-symlink file")
    except MetadataError:
        raise
    except (OSError, RuntimeError) as exc:
        _fail("OUTPUT_INVALID", f"cannot identify output, parent, or inputs: {exc}")

    required_dir_fd = (os.open, os.stat, os.unlink, os.rename)
    if not all(function in os.supports_dir_fd for function in required_dir_fd) or not hasattr(
        os, "O_DIRECTORY"
    ):
        _fail("OUTPUT_INVALID", "platform lacks safe directory-relative file operations")

    directory_fd = None
    file_fd = None
    temporary_name = None
    try:
        directory_flags = os.O_RDONLY | os.O_DIRECTORY | getattr(os, "O_NOFOLLOW", 0)
        directory_fd = os.open(canonical_parent, directory_flags)
        opened_parent = os.fstat(directory_fd)
        if (
            not stat.S_ISDIR(opened_parent.st_mode)
            or (opened_parent.st_dev, opened_parent.st_ino) != parent_identity
        ):
            _fail("OUTPUT_INVALID", "output parent changed during validation")
        # Also refuse a retargeted spelling, although all writes below use directory_fd.
        selected_parent = os.stat(absolute.parent)
        if (selected_parent.st_dev, selected_parent.st_ino) != parent_identity:
            _fail("OUTPUT_INVALID", "output parent path changed during validation")

        for _ in range(32):
            candidate_name = ".pf-tmp-" + secrets.token_hex(8)
            flags = os.O_WRONLY | os.O_CREAT | os.O_EXCL | getattr(os, "O_NOFOLLOW", 0)
            try:
                file_fd = os.open(candidate_name, flags, 0o600, dir_fd=directory_fd)
            except FileExistsError:
                continue
            temporary_name = candidate_name
            break
        if file_fd is None or temporary_name is None:
            _fail("OUTPUT_INVALID", "unable to allocate a unique sidecar temporary file")

        view = memoryview(data)
        while view:
            written = os.write(file_fd, view)
            if written <= 0:
                raise OSError("short sidecar write")
            view = view[written:]
        os.fsync(file_fd)
        os.close(file_fd)
        file_fd = None

        try:
            destination = os.stat(absolute.name, dir_fd=directory_fd, follow_symlinks=False)
        except FileNotFoundError:
            destination = None
        if destination is not None:
            if not stat.S_ISREG(destination.st_mode):
                _fail("OUTPUT_INVALID", "output destination must be a regular, non-symlink file")
            if (destination.st_dev, destination.st_ino) in input_identities:
                _fail("OUTPUT_INVALID", "output destination aliases an input file")
        # If dir_fd replacement is unsupported, the call raises and we fail closed;
        # there is deliberately no path-based fallback.
        os.replace(temporary_name, absolute.name, src_dir_fd=directory_fd, dst_dir_fd=directory_fd)
        temporary_name = None
        os.fsync(directory_fd)
    except MetadataError:
        raise
    except (OSError, TypeError, NotImplementedError, ValueError) as exc:
        _fail("OUTPUT_INVALID", f"atomic sidecar write failed: {exc}")
    finally:
        if file_fd is not None:
            try:
                os.close(file_fd)
            except OSError:
                pass
        if directory_fd is not None:
            if temporary_name is not None:
                try:
                    os.unlink(temporary_name, dir_fd=directory_fd)
                except FileNotFoundError:
                    pass
                except OSError:
                    pass
            try:
                os.close(directory_fd)
            except OSError:
                pass


def build_sidecar(catalog_path, root_id, provider_paths, output):
    if not isinstance(catalog_path, (str, os.PathLike)) or not os.fspath(catalog_path):
        _fail("IO_ERROR", "catalog path must be non-empty")
    if any(
        not isinstance(path, (str, os.PathLike)) or not os.fspath(path) for path in provider_paths
    ):
        _fail("IO_ERROR", "provider paths must be non-empty")
    if not isinstance(root_id, str) or not _ROOT_ID.fullmatch(root_id):
        _fail("OUTPUT_INVALID", "invalid ROM root ID")
    try:
        catalog_data = Path(catalog_path).read_bytes()
        games = catalog.read_catalog(catalog_data)
    except OSError as exc:
        _fail("IO_ERROR", str(exc))
    except ValueError as exc:
        _fail("CATALOG_INVALID", str(exc))
    protected = [catalog_path, *provider_paths]
    provider_inputs = []
    warnings = []
    registry_by_key = {}
    for path in provider_paths:
        result = validate_provider_file(path)
        if not result["valid"]:
            error = result["errors"][0]
            _fail(error["code"], error["message"])
        provenance = result["provider"]["provenance"]
        provenance_key = json.dumps(
            provenance, ensure_ascii=False, sort_keys=True, separators=(",", ":")
        )
        registry_by_key[provenance_key] = provenance
        provider_inputs.append(
            (provenance_key, provenance, result["provider"]["entries"], result["warnings"])
        )
    registry_keys = sorted(registry_by_key)
    providers_registry = [registry_by_key[key] for key in registry_keys]
    registry_index = {key: index for index, key in enumerate(registry_keys)}
    providers = [
        (provenance, entries, registry_index[key])
        for key, provenance, entries, _ in provider_inputs
    ]
    for key, _, _, provider_warnings in provider_inputs:
        warnings.extend(dict(w, provider_index=registry_index[key]) for w in provider_warnings)
    warnings.sort(
        key=lambda warning: json.dumps(
            warning, ensure_ascii=False, sort_keys=True, separators=(",", ":")
        )
    )
    records = []
    conflicts = []
    for game in games:
        system_id = catalog.SYSTEM_IDS.index(game["system"])
        gid = storage.game_id(root_id, system_id, game["path"])
        unknown = {"value": "unknown", "confidence": "unknown", "provenance": {"source": "none"}}
        data = {
            "regions": [],
            "languages": [],
            "sha1": dict(unknown),
            "crc32": dict(unknown),
            "parent_short_name": dict(unknown),
            "mame_short_name": dict(unknown),
        }
        for field in ("regions", "languages"):
            values = gaming.metadata(Path(game["path"]).stem)[field]
            data[field] = [
                {
                    "value": val
                    if field == "regions"
                    else next(
                        (k for k, v in gaming.LANGUAGES.items() if v == val and len(k) == 2), val
                    ),
                    "confidence": "filename",
                    "provenance": {"source": "filename"},
                }
                for val in values
            ]
        match_entries = []
        for prov, entries, provider_index in providers:
            for entry in entries:
                if "mame_short_name" in entry:
                    match = (
                        game["system"] == "arcade"
                        and entry["mame_short_name"] == Path(game["path"]).stem
                    )
                else:
                    match = (
                        entry.get("system") == game["system"]
                        and entry.get("rom_path", game["path"]) == game["path"]
                        and entry.get("rom_name", Path(game["path"]).name)
                        == Path(game["path"]).name
                    )
                if match:
                    match_entries.append((prov, entry, provider_index))
        for prov, entry, provider_index in match_entries:
            provider_ref = {"provider_index": provider_index}
            for field in ("sha1", "crc32"):
                if field not in entry:
                    continue
                candidate = {
                    "value": entry[field],
                    "confidence": "declared",
                    "provenance": provider_ref,
                }
                current = data[field]
                if current["confidence"] == "unknown":
                    data[field] = candidate
                elif current["value"] != candidate["value"]:
                    conflicts.append(
                        {"game_id": gid, "field": field, "kept": current, "rejected": candidate}
                    )
                elif provider_index < current["provenance"]["provider_index"]:
                    data[field] = candidate
            if "mame_short_name" in entry:
                mame = {
                    "value": entry["mame_short_name"],
                    "confidence": "declared",
                    "provenance": provider_ref,
                }
                if data["mame_short_name"]["confidence"] == "unknown":
                    data["mame_short_name"] = mame
                elif data["mame_short_name"]["value"] != mame["value"]:
                    conflicts.append(
                        {
                            "game_id": gid,
                            "field": "mame_short_name",
                            "kept": data["mame_short_name"],
                            "rejected": mame,
                        }
                    )
                elif provider_index < data["mame_short_name"]["provenance"]["provider_index"]:
                    data["mame_short_name"] = mame
                parent = entry.get("parent_short_name")
                if parent is not None:
                    parent_value = {
                        "value": parent,
                        "confidence": "declared",
                        "provenance": provider_ref,
                    }
                    current_parent = data["parent_short_name"]
                    if current_parent["confidence"] == "unknown":
                        data["parent_short_name"] = parent_value
                    elif current_parent["value"] != parent:
                        conflicts.append(
                            {
                                "game_id": gid,
                                "field": "parent_short_name",
                                "kept": current_parent,
                                "rejected": parent_value,
                            }
                        )
                    elif provider_index < current_parent["provenance"]["provider_index"]:
                        data["parent_short_name"] = parent_value
            for field in ("regions", "languages"):
                declared = [
                    {"value": item["value"], "confidence": "declared", "provenance": provider_ref}
                    for item in entry.get(field, [])
                    if item["confidence"] == "declared"
                ]
                declared.sort(key=lambda item: item["value"])
                if not declared:
                    continue
                current = [item for item in data[field] if item["confidence"] == "declared"]
                if not current:
                    data[field] = [
                        item for item in data[field] if item["confidence"] != "filename"
                    ] + declared
                elif {item["value"] for item in current} != {item["value"] for item in declared}:
                    conflicts.append(
                        {"game_id": gid, "field": field, "kept": current, "rejected": declared}
                    )
                else:
                    data[field] = [
                        earlier
                        if earlier["provenance"]["provider_index"]
                        <= later["provenance"]["provider_index"]
                        else later
                        for earlier, later in zip(current, declared)
                    ]
        for field in ("regions", "languages"):
            if not data[field]:
                data[field] = [
                    {"value": "unknown", "confidence": "unknown", "provenance": {"source": "none"}}
                ]
        records.append(
            {"game_id": gid, "system": game["system"], "title": game["title"], "metadata": data}
        )
    records.sort(key=lambda r: r["game_id"])
    result = {
        "format_version": 1,
        "rom_root_id": root_id,
        "providers": providers_registry,
        "games": records,
        "conflicts": conflicts,
        "warnings": warnings,
    }
    data = (
        json.dumps(
            result, ensure_ascii=False, sort_keys=True, separators=(",", ":"), allow_nan=False
        )
        + "\n"
    ).encode("utf-8")
    _atomic_sidecar(output, data, protected)
    return {
        "valid": True,
        "output": os.path.abspath(output),
        "games": len(records),
        "warnings": warnings,
        "conflicts": conflicts,
    }
