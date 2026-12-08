"""Strict host-side validator for the versioned app manifest contract."""
import json
import re
from pathlib import Path, PurePosixPath

MAX_FILE_BYTES = 65536
MAX_APP_ID_BYTES = 128
MAX_NAME_BYTES = 128
MAX_VERSION_BYTES = 64
MAX_PATH_BYTES = 256
MAX_ABI_ID_BYTES = 64
MAX_CAPABILITY_BYTES = 64
MAX_CAPABILITIES = 32
MAX_SCREENSHOTS = 16
MAX_INTEGER_DIGITS = 18  # integer tokens are classified before int(), independent of sys limits
FORMAT_VERSION = 1
SUPPORTED_RUNTIME = "0.1.0"
SUPPORTED_ABI_ID = "pocketforge.c11"
SUPPORTED_ABI_VERSION = "1.0.0"
CAPABILITIES = frozenset({
    "display", "input", "audio", "storage.app_data", "storage.readonly",
    "power.battery", "power.backlight", "usb.host", "network.client",
})

_SEMVER = re.compile(
    r"(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)"
    r"(?:-([0-9A-Za-z-]+(?:\.[0-9A-Za-z-]+)*))?"
    r"(?:\+([0-9A-Za-z-]+(?:\.[0-9A-Za-z-]+)*))?\Z"
)
_APP_ID = re.compile(r"[a-z0-9](?:[a-z0-9-]*[a-z0-9])?(?:\.[a-z0-9](?:[a-z0-9-]*[a-z0-9])?)+\Z")
# Windows device names are reserved even with an extension ("con.app"), on FAT/exFAT too.
_RESERVED_ID_SEGMENTS = frozenset({"con", "prn", "aux", "nul"} | {f"{p}{n}" for p in ("com", "lpt") for n in range(10)})
_ASSET_ORDER = ("icon", "splash", "screenshots")
_TOP_FIELDS = {"format_version", "id", "name", "version", "entrypoint", "abi", "min_runtime", "capabilities", "assets"}
_ASSET_FIELDS = {"icon", "splash", "screenshots"}


class _ManifestError(Exception):
    def __init__(self, code, message):
        self.code = code
        self.message = message


def _fail(code, message):
    raise _ManifestError(code, message)


def _object_pairs(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            _fail("JSON_DUPLICATE_KEY", f"duplicate JSON key: {key}")
        result[key] = value
    return result


def _semver(value, label):
    if not isinstance(value, str):
        _fail("TYPE_INVALID", f"{label} must be a semantic-version string")
    if len(_utf8(value, label)) > MAX_VERSION_BYTES or not _SEMVER.fullmatch(value):
        _fail("VERSION_INVALID", f"invalid {label} semantic version")
    match = _SEMVER.fullmatch(value)
    major, minor, patch = (int(match.group(i)) for i in range(1, 4))
    prerelease = match.group(4)
    if prerelease and any(part.isdigit() and len(part) > 1 and part.startswith("0") for part in prerelease.split(".")):
        _fail("VERSION_INVALID", f"invalid {label} semantic version")
    return major, minor, patch, prerelease is not None


def _utf8(value, label):
    try:
        return value.encode("utf-8", "strict")
    except UnicodeEncodeError:
        _fail("JSON_UTF8_INVALID", f"{label} contains an invalid Unicode scalar")


def _check_scalars(value):
    """Reject escaped lone surrogates (\\ud800) in any key or string, iteratively."""
    stack = [value]
    while stack:
        item = stack.pop()
        if isinstance(item, str):
            _utf8(item, "manifest string")
        elif isinstance(item, dict):
            stack.extend(item.keys())
            stack.extend(item.values())
        elif isinstance(item, list):
            stack.extend(item)


def _parse_int(token):
    if len(token.lstrip("-")) > MAX_INTEGER_DIGITS:
        _fail("LIMIT_EXCEEDED", f"integer exceeds {MAX_INTEGER_DIGITS} digits")
    return int(token)


def _string(value, label, max_bytes):
    if not isinstance(value, str):
        _fail("TYPE_INVALID", f"{label} must be a string")
    size = len(_utf8(value, label))
    if size == 0 or size > max_bytes or "\0" in value:
        _fail("LIMIT_EXCEEDED", f"{label} must be 1..{max_bytes} UTF-8 bytes without NUL")
    return value


def _safe_relative_path(value, label):
    if not isinstance(value, str):
        _fail("TYPE_INVALID", f"{label} must be a string")
    if "\x00" in value:
        _fail("PATH_UNSAFE", f"{label} contains NUL")
    if not value:
        _fail("PATH_UNSAFE", f"{label} must not be empty")
    if len(_utf8(value, label)) > MAX_PATH_BYTES:
        _fail("PATH_UNSAFE", f"{label} exceeds {MAX_PATH_BYTES} UTF-8 bytes")
    path = value
    pure = PurePosixPath(path)
    if (pure.is_absolute() or "\\" in path or ":" in path or
            any(part in ("", ".", "..") for part in path.split("/"))):
        _fail("PATH_UNSAFE", f"{label} must be a safe relative slash-separated path")
    return path


def _require_object(value, label):
    if not isinstance(value, dict):
        _fail("TYPE_INVALID", f"{label} must be an object")
    return value


def _app_id(app_id):
    if not isinstance(app_id, str):
        _fail("TYPE_INVALID", "id must be a string")
    if len(_utf8(app_id, "id")) > MAX_APP_ID_BYTES:
        _fail("APP_ID_INVALID", "id exceeds 128 UTF-8 bytes")
    parts = app_id.split(".")
    if not _APP_ID.fullmatch(app_id) or any(len(part) > 63 for part in parts):
        _fail("APP_ID_INVALID", "id must be lowercase reverse-DNS with valid segments")
    if parts[0] in _RESERVED_ID_SEGMENTS:
        _fail("APP_ID_INVALID", "id must not start with a reserved device name")


def _listing_fields(value):
    _app_id(value["id"])
    _string(value["name"], "name", MAX_NAME_BYTES)
    _semver(value["version"], "version")
    _safe_relative_path(value["entrypoint"], "entrypoint")


def validate_bytes(data):
    """Return {valid, manifest, errors, warnings}; never raises for input errors."""
    return _validate_bytes(data, check_compatibility=True)


def _validate_bytes(data, *, check_compatibility):
    try:
        if not isinstance(data, bytes):
            _fail("TYPE_INVALID", "manifest input must be bytes")
        if len(data) > MAX_FILE_BYTES:
            _fail("FILE_TOO_LARGE", f"manifest exceeds {MAX_FILE_BYTES} bytes")
        try:
            text = data.decode("utf-8", "strict")
        except UnicodeDecodeError:
            _fail("JSON_UTF8_INVALID", "manifest is not valid UTF-8")
        try:
            value = json.loads(text, object_pairs_hook=_object_pairs, parse_int=_parse_int,
                               parse_constant=lambda item: _fail("JSON_INVALID", f"invalid JSON constant: {item}"))
        except _ManifestError:
            raise
        except (json.JSONDecodeError, RecursionError, ValueError):
            _fail("JSON_INVALID", "manifest is not valid JSON")
        _check_scalars(value)
        _require_object(value, "manifest root")
        version = value.get("format_version")
        if type(version) is int and version > FORMAT_VERSION:
            _fail("FORMAT_VERSION_UNSUPPORTED", f"unsupported manifest format version: {version}")
        unknown = set(value) - _TOP_FIELDS
        if unknown:
            _fail("FIELD_UNKNOWN", f"unknown manifest field: {sorted(unknown)[0]}")
        required_fields = _TOP_FIELDS - {"assets"}
        missing = required_fields - set(value)
        if missing:
            _fail("FIELD_MISSING", f"missing manifest field: {sorted(missing)[0]}")
        format_version = value["format_version"]
        if type(format_version) is not int:
            _fail("TYPE_INVALID", "format_version must be an integer")
        if format_version != FORMAT_VERSION:
            _fail("FORMAT_VERSION_UNSUPPORTED", f"unsupported manifest format version: {format_version}")
        _listing_fields(value)
        abi = _require_object(value["abi"], "abi")
        if set(abi) != {"id", "version"}:
            _fail("FIELD_MISSING" if set(abi) < {"id", "version"} else "FIELD_UNKNOWN", "abi requires only id and version")
        abi_id = _string(abi["id"], "abi.id", MAX_ABI_ID_BYTES)
        abi_version = _semver(abi["version"], "abi.version")
        supported_abi = _semver(SUPPORTED_ABI_VERSION, "supported ABI")
        compatible = (abi_id == SUPPORTED_ABI_ID and abi_version[0] == supported_abi[0]
                      and abi_version[1] <= supported_abi[1])
        if check_compatibility and not compatible:
            _fail("ABI_INCOMPATIBLE", "manifest ABI is not supported by this validator")
        min_runtime = _semver(value["min_runtime"], "min_runtime")
        current_runtime = _semver(SUPPORTED_RUNTIME, "supported runtime")
        newer = min_runtime[:3] > current_runtime[:3] or (
            min_runtime[:3] == current_runtime[:3] and min_runtime[3] and not current_runtime[3]
        )
        if check_compatibility and newer:
            _fail("RUNTIME_INCOMPATIBLE", "minimum runtime is newer than the supported runtime")
        caps = _require_object(value["capabilities"], "capabilities")
        if set(caps) != {"required", "optional"}:
            _fail("FIELD_MISSING" if set(caps) < {"required", "optional"} else "FIELD_UNKNOWN", "capabilities requires only required and optional")
        warnings = []
        for kind in ("required", "optional"):
            entries = caps[kind]
            if not isinstance(entries, list) or any(not isinstance(item, str) for item in entries):
                _fail("TYPE_INVALID", f"capabilities.{kind} must be an array of strings")
            if len(entries) > MAX_CAPABILITIES or len(set(entries)) != len(entries):
                _fail("LIMIT_EXCEEDED", f"capabilities.{kind} has duplicates or exceeds {MAX_CAPABILITIES} entries")
            for capability in entries:
                _string(capability, "capability", MAX_CAPABILITY_BYTES)
                if capability not in CAPABILITIES:
                    if kind == "required":
                        _fail("CAPABILITY_UNKNOWN_REQUIRED", f"unknown required capability: {capability}")
                    warnings.append({"code": "CAPABILITY_UNKNOWN_OPTIONAL", "message": f"unknown optional capability ignored: {capability}"})
        if "assets" in value:
            assets = _require_object(value["assets"], "assets")
            extra = set(assets) - _ASSET_FIELDS
            if extra:
                _fail("FIELD_UNKNOWN", f"unknown asset field: {sorted(extra)[0]}")
            for key in _ASSET_ORDER:  # schema order, never JSON member order
                if key not in assets:
                    continue
                asset = assets[key]
                if key == "screenshots":
                    if not isinstance(asset, list):
                        _fail("TYPE_INVALID", "assets.screenshots must be an array of paths")
                    if len(asset) > MAX_SCREENSHOTS:
                        _fail("LIMIT_EXCEEDED", f"assets.screenshots exceeds {MAX_SCREENSHOTS} entries")
                    for path in asset:
                        _safe_relative_path(path, "assets.screenshots item")
                else:
                    _safe_relative_path(asset, f"assets.{key}")
        return {"valid": True, "manifest": value, "errors": [], "warnings": warnings}
    except _ManifestError as exc:
        return {"valid": False, "manifest": None, "errors": [{"code": exc.code, "message": exc.message}], "warnings": []}


def validate_file(path):
    """Read at most the contract limit plus one byte and return stable file errors."""
    try:
        with Path(path).open("rb") as stream:
            data = stream.read(MAX_FILE_BYTES + 1)
    except OSError as exc:
        return {"valid": False, "manifest": None,
                "errors": [{"code": "FILE_READ", "message": str(exc)}], "warnings": []}
    return validate_bytes(data)
