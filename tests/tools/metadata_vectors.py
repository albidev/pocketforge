"""Generate small synthetic PFM1 vectors and an independent Python oracle for the C suite."""

import hashlib
import json
from pathlib import Path
import re
import struct
import sys
import tempfile

from pocketforge import catalog, metadata, metadata_index


def row(flags=3, regions=0, languages=0, parent=65535, depth=0):
    return struct.pack("<BB23sHH", flags, regions, languages.to_bytes(23, "little"), parent, depth)


def index(pfc, rows):
    return b"PFM1\n" + struct.pack("<I", len(rows)) + hashlib.sha256(pfc).digest() + b"".join(rows)


def classify(blob, pfc):
    version = re.match(rb"PFM([1-9][0-9]*)\n", blob)
    if not version:
        return 1
    if version[1] != b"1":
        return 2
    if len(blob) < 41:
        return 1
    count, = struct.unpack_from("<I", blob, 5)
    if count > 65535 or len(blob) != 41 + count * 29:
        return 1
    if pfc[:4] != b"PFC1" or len(pfc) < 16:
        return 3
    n, pool, size = struct.unpack_from("<III", pfc, 4)
    if (count != n or pool != 16 + 16 * n or len(pfc) != pool + size
            or blob[9:41] != hashlib.sha256(pfc).digest()):
        return 3
    rows = list(struct.iter_unpack("<BB23sHH", blob[41:]))
    for i, (flags, regions, langs, parent, depth) in enumerate(rows):
        if flags >= 32 or regions >= 64:
            return 1
        if bool(flags & 1) == bool(regions) or bool(flags & 2) == any(langs):
            return 1
        clone = bool(flags & 4)
        if clone and struct.unpack_from("<I", pfc, 16 + 16 * i)[0] != 0:
            return 1
        if bool(flags & 8) != (clone and parent == 65535):
            return 1
        if parent == 65535:
            if depth:
                return 1
        elif (not clone or parent >= count or depth != 1 + rows[parent][4]
              or struct.unpack_from("<I", pfc, 16 + 16 * parent)[0] != 0):
            return 1
    return 0


def compiled_vector(pfc):
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        cat = root / "games.pfc"
        side = root / "side.json"
        provider = root / "provider.json"
        out = root / "games.pfm"
        cat.write_bytes(pfc)
        provenance = dict(provider_name="Example", version="1", license="CC0",
                          source_description="Generated", date="2026-12-08")
        entry = dict(mame_short_name="1", parent_short_name="2",
                     languages=[dict(value="zu", confidence="declared")])
        provider.write_text(json.dumps(dict(format_version=1, provenance=provenance,
                                            entries=[entry])))
        metadata.build_sidecar(cat, "main", [provider], str(side))
        metadata_index.compile_index(cat, side, str(out))
        return out.read_bytes()


def fixtures():
    games = [dict(system="arcade", title=str(i), path=str(i)) for i in range(3)]
    games.append(dict(system="nes", title="Z", path="Z"))
    pfc = catalog.compile_catalog(games)
    rows = [row(4, 63, 2**184 - 1, 2, 2), row(31), row(7, parent=1, depth=1), row()]
    blob = index(pfc, rows)
    yield "golden", blob, pfc, 0
    empty = catalog.compile_catalog([])
    compiled = compiled_vector(pfc)
    assert compiled == index(pfc, [row(), row(5, 0, 1 << 183, 2, 1), row(), row()])
    yield "compiled", compiled, pfc, 0
    yield "empty", index(empty, []), empty, 0
    for length in (55, 56, 63, 64, 65, 119, 120, 128):
        game = dict(system="nes", title="A", path="x" * (length - 35))
        cat = catalog.compile_catalog([game])
        assert len(cat) == length
        yield "sha" + str(length), index(cat, [row()]), cat, 0
    for version in (b"2", b"10", b"9999999999", b"1" * 11, b"2" * 42):
        yield "future" + version.decode(), b"PFM" + version + b"\n", b"", 2
    yield "carriage_return", blob[:4] + b"\r" + blob[5:], pfc, 1
    yield "no_future_lf", b"PFM12345", pfc, 1
    for k, version in enumerate((b"0", b"01", b"", b"+1")):
        yield "badversion" + str(k), b"PFM" + version + b"\n", pfc, 1
    for n in (0, 3, 4, 5, 40, len(blob) - 1):
        yield "short" + str(n), blob[:n], pfc, 1
    yield "trailing", blob + b"x", pfc, 1
    yield "nonzero", b"x" * (len(blob) + 1), pfc, 1
    yield "digest", blob, pfc[:-2] + b"Y\0", 3
    yield "count", blob, empty, 3
    yield "catalogmagic", blob, b"AAAA" + pfc[4:], 3
    wrong_magic = b"PFC2" + pfc[4:]
    yield "catalogmagic_last", index(wrong_magic, rows), wrong_magic, 3
    yield "catalogshort", blob, b"PFC1", 3
    for name, offset in (("badpfc_count", 4), ("badpfc_pool", 8)):
        malformed = bytearray(pfc)
        malformed[offset] ^= 1
        yield name, index(malformed, rows), malformed, 3
    yield "catalogpool", blob[:9] + hashlib.sha256(pfc[:-1]).digest() + blob[41:], pfc[:-1], 3
    for i in (0, 1, 3):
        changed = rows.copy()
        changed[i] = row(35)
        yield "flags" + str(i), index(pfc, changed), pfc, 1
    replacements = {
        "regionbits": row(2, 64), "regionunknown": row(3, 1), "languageunknown": row(3, 0, 1),
        "regionmissing": row(2), "languagemissing": row(1), "danglingmissing": row(7),
        "danglingspurious": row(11), "resolveddangling": row(15, parent=1, depth=1),
        "noncloneparent": row(3, parent=1, depth=1), "parentbound": row(7, parent=4, depth=1),
        "parentlast": row(7, parent=3, depth=1), "self": row(7, parent=0, depth=1),
        "cycle": row(7, parent=2, depth=0), "rootdepth": row(depth=1),
        "depthoverflow": row(7, parent=2, depth=0),
    }
    for name, replacement in replacements.items():
        changed = rows.copy()
        changed[0] = replacement
        if name == "cycle":
            changed[2] = row(7, parent=0, depth=1)
        if name == "depthoverflow":
            changed[2] = row(7, parent=1, depth=65535)
        yield name, index(pfc, changed), pfc, 1
    resolved = rows[:3] + [row(7, parent=1, depth=1)]
    yield "nonarcade_resolved", index(pfc, resolved), pfc, 1
    yield "nonarcadeclone", index(pfc, rows[:3] + [row(15)]), pfc, 1


def fuzz(blob):
    seed = 2608
    for _ in range(4000):
        seed = (1664525 * seed + 1013904223) & 0xffffffff
        copy = bytearray(blob)
        copy[seed % len(copy)] ^= 1 << (seed >> 29)
        yield copy


def patches(tag, old, new):
    # Recipes resize the golden buffer (zero-filling growth), then overwrite runs of bytes.
    old = old.ljust(len(new), b"\0")
    i = 0
    while i < len(new):
        if old[i] == new[i]:
            i += 1
            continue
        start = i
        while i < len(new) and new[i] != old[i] and i - start < 32:
            i += 1
        yield f"{tag} {start} {new[start:i].hex()}\n"


def generated():
    vectors = list(fixtures())
    _, base, catalog_base, _ = vectors[0]
    yield "golden.pfm", base
    yield "golden.pfc", catalog_base
    # One two-bit reference status per seeded mutation.
    statuses = [classify(v, catalog_base) for v in fuzz(base)]
    packed = bytes(sum(statuses[i + j] << (2 * j) for j in range(4))
                   for i in range(0, len(statuses), 4))
    yield "fuzz.status", "".join(packed[i:i + 32].hex() + "\n"
                                 for i in range(0, len(packed), 32)).encode()
    for valid, filename in ((True, "valid.txt"), (False, "malformed.txt")):
        lines = []
        for name, blob, pfc, expected in vectors:
            assert classify(blob, pfc) == expected, name
            if (expected == 0) != valid:
                continue
            lines.append(f"{name} {expected} {len(blob)} {len(pfc)}\n")
            lines.extend(patches("p", base, blob))
            lines.extend(patches("c", catalog_base, pfc))
            lines.append(".\n")
        yield filename, "".join(lines).encode()
    # Exercise full-sized inputs in memory on both architectures. Persist only the digests.
    for count in (65535, 65536):
        pfc = bytearray(struct.pack("<4sIII", b"PFC1", count, 16 + 16 * count, 8 * count))
        for i in range(count):
            pfc.extend(struct.pack("<IIII", 0, 2, 8 * i, 8 * i + 2))
        for i in range(count):
            pfc.extend(f"X\0{i:05}\0".encode())
        rows = [row()] + [row(7, parent=i - 1, depth=i) for i in range(1, count)]
        if count == 65535:
            # The penultimate edge targets the largest in-catalog index.
            rows = [row(7, parent=i + 1, depth=count - 1 - i) for i in range(count - 1)]
            rows.append(row())
        blob = index(pfc, rows)
        assert classify(blob, pfc) == int(count > 65535)
        yield f"max{count}.sha", (blob[9:41].hex() + "\n").encode()


if __name__ == "__main__":
    directory = Path(sys.argv[1])
    for name, data in generated():
        path = directory / name
        if "--check" in sys.argv:
            if path.read_bytes() != data:
                raise SystemExit(f"stale PFM1 fixture: {name}")
        else:
            path.write_bytes(data)
