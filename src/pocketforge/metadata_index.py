"""Compile the Q08b sidecar into the PFM1 borrowed-buffer format."""

import hashlib
import re
import struct

from . import catalog, metadata, storage

MAX_GAMES = 65535
NO_PARENT = 65535
MAX_SIDECAR_BYTES = 64 * 1024 * 1024
REGIONS = ("Asia", "China", "Europe", "Japan", "USA", "World")
SET_FIELDS = {"regions": REGIONS, "languages": metadata.LANGUAGES}
CONFLICT_FIELDS = {"sha1", "crc32", "parent_short_name", *SET_FIELDS}
FIELDS = {"mame_short_name", *CONFLICT_FIELDS}
ROW = struct.Struct("<BB23sHH")


def require(ok, message):
    if not ok:
        raise metadata.MetadataError("SIDECAR_INVALID", message)


def keys(value, fields):
    require(isinstance(value, dict) and value.keys() == fields, "invalid sidecar object fields")


def array(value):
    require(isinstance(value, list), "expected sidecar array")
    return value


def reference(index, providers):
    require(type(index) is int and 0 <= index < providers, "invalid provider reference")


def evidence(field, raw, providers, *, conflict=False):
    items = array(raw) if field in SET_FIELDS else [raw]
    require(0 < len(items) <= metadata.MAX_LIST_ITEMS, "invalid evidence count")
    values = []
    confidence = None
    for item in items:
        keys(item, {"confidence", "value", "provenance"})
        value = item["value"]
        metadata._text(value, field)
        kind = item["confidence"]
        require(confidence is None or confidence == kind, "mixed evidence")
        confidence = kind
        source = item["provenance"]
        if kind == "declared":
            keys(source, {"provider_index"})
            reference(source["provider_index"], providers)
            require(source == items[0]["provenance"], "mixed declared provenance")
        elif kind == "filename" and field in SET_FIELDS and not conflict:
            require(source == {"source": "filename"}, "invalid filename provenance")
        else:
            require(not conflict and kind == "unknown" and value == "unknown"
                    and source == {"source": "none"} and len(items) == 1, "invalid evidence")
            return [] if field in SET_FIELDS else None
        if field in SET_FIELDS:
            require(value in SET_FIELDS[field] and value not in values, "invalid set value")
        elif field in ("sha1", "crc32"):
            width = 40 if field == "sha1" else 8
            require(re.fullmatch(r"[a-fA-F0-9]{%d}" % width, value), "invalid checksum")
        values.append(value)
    return sorted(values) if field in SET_FIELDS else values[0]


def game_records(raw, games, root, providers):
    by_id = {}
    for row in array(raw):
        keys(row, {"game_id", "system", "title", "metadata"})
        gid = row["game_id"]
        require(isinstance(gid, str) and gid not in by_id, "invalid or duplicate game ID")
        by_id[gid] = row
    records = []
    for game in games:
        gid = storage.game_id(root, catalog.SYSTEM_IDS.index(game["system"]), game["path"])
        row = by_id.get(gid)
        if not row or row["system"] != game["system"] or row["title"] != game["title"]:
            raise metadata.MetadataError("CATALOG_MISMATCH", "game identity mismatch")
        keys(row["metadata"], FIELDS)
        values = {k: evidence(k, v, providers) for k, v in row["metadata"].items()}
        stem = metadata.filename_stem(game["path"])
        for field, expected in metadata.filename_values(stem).items():
            if row["metadata"][field][0]["confidence"] != "declared":
                require(values[field] == sorted(expected),
                        "filename evidence disagrees with catalog")
        name = values["mame_short_name"]
        if name is not None:
            require(game["system"] == "arcade" and name == stem,
                    "invalid MAME short name")
        require(name is not None or values["parent_short_name"] is None,
                "parent requires an arcade short name")
        records.append((gid, values))
    if len(by_id) != len(records):
        raise metadata.MetadataError("CATALOG_MISMATCH", "unexpected sidecar records")
    return records, by_id


def conflict_ids(raw, by_id, providers):
    conflicts = set()
    for item in array(raw):
        keys(item, {"game_id", "field", "kept", "rejected"})
        gid = item["game_id"]
        field = item["field"]
        require(isinstance(gid, str) and gid in by_id, "unknown conflict game")
        require(isinstance(field, str) and field in CONFLICT_FIELDS, "invalid conflict field")
        kept = evidence(field, item["kept"], providers, conflict=True)
        rejected = evidence(field, item["rejected"], providers, conflict=True)
        require(kept != rejected, "identical conflict alternatives")
        raw_selected = by_id[gid]["metadata"][field]
        selected = evidence(field, raw_selected, providers, conflict=True)
        winner = raw_selected[0] if field in SET_FIELDS else raw_selected
        earlier = item["kept"][0] if field in SET_FIELDS else item["kept"]
        require(winner["provenance"]["provider_index"] <= earlier["provenance"]["provider_index"],
                "conflict winner violates provenance tie-break")
        require(kept == selected, "conflict disagrees with selected evidence")
        conflicts.add(gid)
    return conflicts


def validate_warnings(raw, providers):
    for item in array(raw):
        require(isinstance(item, dict), "invalid warning")
        fields = {"code", "mame_short_name", "provider_index"}
        if item.get("code") == "PARENT_DANGLING":
            fields.add("parent_short_name")
            metadata._text(item.get("parent_short_name"), "parent_short_name")
        else:
            require(item.get("code") == "PARENT_CYCLE", "unknown warning")
        keys(item, fields)
        metadata._text(item["mame_short_name"], "mame_short_name")
        reference(item["provider_index"], providers)


def validate_sidecar(data, games, digest):
    try:
        # Q07 IDs contain a path plus a root and system prefix.
        side = metadata._read_json(data, MAX_SIDECAR_BYTES, storage.MAX_RELATIVE_BYTES + 64)
        require(isinstance(side, dict), "expected sidecar object")
        require(type(side.get("format_version")) is int, "invalid sidecar version")
        if side["format_version"] != 1:
            raise metadata.MetadataError("SIDECAR_VERSION", "unsupported sidecar version")
        if "catalog_sha256" not in side:
            raise metadata.MetadataError("SIDECAR_UNBOUND", "rebuild sidecar with metadata build")
        keys(side, {"format_version", "catalog_sha256", "rom_root_id", "providers",
                    "games", "conflicts", "warnings"})
        stored = side["catalog_sha256"]
        require(isinstance(stored, str) and re.fullmatch("[a-f0-9]{64}", stored),
                "invalid catalog digest")
        if stored != digest.hex():
            raise metadata.MetadataError("CATALOG_MISMATCH", "sidecar names a different catalog")
        root = side["rom_root_id"]
        require(isinstance(root, str) and metadata._ROOT_ID.fullmatch(root), "invalid root ID")
        providers = len(array(side["providers"]))
        for provider in side["providers"]:
            metadata._validate_provenance(provider)
        records, by_id = game_records(side["games"], games, root, providers)
        conflicts = conflict_ids(side["conflicts"], by_id, providers)
        validate_warnings(side["warnings"], providers)
        return records, conflicts
    except metadata.MetadataError as exc:
        if exc.code.startswith("PROVIDER_") or exc.code in {"KEY_DUPLICATE", "PROVENANCE_MISSING"}:
            raise metadata.MetadataError("SIDECAR_INVALID", exc.message) from exc
        raise


def parent_depths(parents):
    """Memoize each trail once. Depth is the reader's constant-space acyclicity proof."""
    depths = {}
    for start in range(len(parents)):
        trail = []
        node = start
        while node != NO_PARENT and node not in depths:
            depths[node] = None
            trail.append(node)
            node = parents[node]
        depth = -1 if node == NO_PARENT else depths[node]
        if depth is None:
            raise metadata.MetadataError("PARENT_CYCLE", "cyclic catalog parent references")
        for node in reversed(trail):
            depth += 1
            depths[node] = depth
    return depths


def compile_index(catalog_path, sidecar_path, output):
    pfc = metadata.read_regular(catalog_path, catalog.MAX_CATALOG_BYTES)
    try:
        games = catalog.read_catalog(pfc)
    except ValueError as exc:
        raise metadata.MetadataError("CATALOG_INVALID", str(exc)) from exc
    if len(games) > MAX_GAMES:
        raise metadata.MetadataError("LIMIT_EXCEEDED", "too many games for PFM1")
    digest = hashlib.sha256(pfc).digest()
    sidecar = metadata.read_regular(sidecar_path, MAX_SIDECAR_BYTES)
    records, conflicts = validate_sidecar(sidecar, games, digest)
    names = {}
    for index, game in enumerate(games):
        if game["system"] == "arcade":
            stem = metadata.filename_stem(game["path"])
            names[stem] = NO_PARENT if stem in names else index
    parents = [names.get(values["parent_short_name"], NO_PARENT) for _, values in records]
    depths = parent_depths(parents)
    result = bytearray(b"PFM1\n" + struct.pack("<I", len(games)) + digest)
    for i, (gid, values) in enumerate(records):
        regions = sum(1 << REGIONS.index(v) for v in values["regions"])
        languages = sum(1 << metadata.LANGUAGES.index(v) for v in values["languages"])
        clone = values["parent_short_name"] is not None
        flags = int(not regions) | int(not languages) << 1 | int(clone) << 2
        flags |= int(clone and parents[i] == NO_PARENT) << 3 | int(gid in conflicts) << 4
        result.extend(ROW.pack(flags, regions, languages.to_bytes(23, "little"),
                               parents[i], depths[i]))
    metadata._atomic_sidecar(output, result, [catalog_path, sidecar_path])
    return {"valid": True, "games": len(games), "output": output}
