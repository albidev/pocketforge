# Offline game metadata provider (Q08b)

Status: **Q08b review draft**. This contract defines a host-only import boundary; it does not complete G03 or implement search, device filters, or a device metadata reader.

## Boundary and inputs

A provider is a local, user-supplied UTF-8 strict-JSON file. PocketForge performs no network access, scraping, or automatic download, and ships no third-party metadata. A maintainer may later supply converters for licensed DAT files; no converter or licensing conclusion is implied here. Provider data is optional and cannot remove, hide, or alter a catalog record.

`pf metadata check PROVIDER` validates one provider. `pf metadata build --catalog PFC --root-id ID [--provider PROVIDER ...] --output SIDECAR` reads one PFC1 catalog and zero or more providers, in CLI order. Root ID uses the Q07 grammar (`[a-z0-9][a-z0-9._-]{0,31}`), default `main`. Provider match keys are exact, case-sensitive values: `mame_short_name` for arcade short-name matching; or `system` (frozen PFC1 system key) with `rom_name` (exact catalog path basename) or `rom_path` (exact full catalog relative path), including arcade file-key matches. If both ROM key forms occur, both must agree to match. Optional SHA-1/CRC-32 fields are validated and retained in provider input; they are not used to read or hash ROM content in this slice.

## Provider JSON v1

One top-level object with exactly `format_version`, `provenance`, and `entries`; format version is JSON integer 1 (not boolean or float). `provenance` has exactly required nonempty strings: `provider_name`, `version`, `license` (SPDX identifier or free text), `source_description`, and `date` (valid ISO 8601 calendar date `YYYY-MM-DD`). Provenance is attached to every declared result using provider name and included in conflicts/warnings; source descriptive content remains the user's responsibility.

Each entry has exactly a match key and optional fields from the following set: `mame_short_name`, `parent_short_name`, `system`, `rom_name`, `rom_path`, `sha1`, `crc32`, `regions`, `languages`. MAME key cannot be combined with file keys; parent applies only to MAME. Entry keys must be unique within a provider. `parent_short_name` refers to a clone's parent. Dangling references and parent cycles are warnings; they are retained and never traversed recursively. Duplicate exact entry keys reject.

`regions` and `languages` are arrays of `{ "value": ..., "confidence": ... }`. Values are optional. Each list rejects repeated values. Region vocabulary is exactly: `USA`, `Europe`, `Japan`, `World`, `China`, `Asia` (aligned with `gaming.REGIONS`). Language vocabulary is ISO 639-1 two-letter lowercase codes from the closed list enforced by `pocketforge.metadata.LANGUAGES`; unknown codes reject instead of being guessed. Confidence is `declared` or `unknown` in provider input. `filename` is reserved for PocketForge's own filename evidence and cannot be asserted by provider files. Missing fields mean unknown; no inference from English rank is permitted.

All objects reject unknown fields. Input encoding is strict UTF-8; duplicate keys, lone surrogate escapes, `NaN` and infinities reject. Bounds (inclusive): provider file 1,048,576 bytes; 20,000 entries; every decoded key/string 1,024 UTF-8 bytes; 32 region/language values per entry. Limits are measured after JSON decoding except file bytes. Validation is bounded by these limits.

## Sidecar build and merge policy

Every `read_catalog()` PFC1 record is emitted exactly once, including records without metadata. Stable game ID is `storage.game_id(root_id, PFC1 system ID, path)` and records are sorted by ID. Sidecar JSON uses UTF-8, sorted object keys, compact separators, deterministic arrays, and one trailing LF. Filename evidence is derived from the catalog ROM path basename (without extension), not the PFC1 display title, because the catalog compiler may strip language/region tags from the title. Rank is never treated as proof or converted to English; absent evidence is emitted explicitly as `{ "value": "unknown", "confidence": "unknown" }`.

For filename evidence and arcade short names, take the basename after the last PFC1 slash.
Remove the last dot and everything after it only if that dot is neither first nor last.
Preserve case. For example, `Base.v2.zip` yields `Base.v2`, while `parent.`, `.base` and
`base` each keep their entire basename.

The sidecar has a top-level `providers` registry containing each distinct complete provenance block (`provider_name`, `version`, `license`, `source_description`, `date`), sorted by canonical JSON serialization. Each declared metadata value and both sides of each conflict reference this registry with `provenance: { "provider_index": N }`; the index always addresses the exact full provenance object, so providers with the same name but different versions/licenses remain distinct. The stable registry order preserves byte determinism when conflict-free providers are supplied in a different order. CLI provider order still controls precedence: earliest differing declaration wins and both conflict values reference their full provenance.

Example v1 sidecar fragment for a synthetic one-game catalog. The complete file also carries
the root ID, conflicts, warnings and all metadata fields.

```json
{
  "format_version": 1,
  "catalog_sha256": "047e7bea37de7dfd1fb56f5398365cca45cce212e34304f511e18ff212a66132",
  "providers": [{"date":"2026-12-06","license":"CC0-1.0","provider_name":"Synthetic Gazetteer","source_description":"Synthetic data","version":"1"}],
  "games": [{"game_id":"game:v1:main:7:FC/pixel.nes","system":"nes","title":"Pixel Run","metadata":{"languages":[{"value":"fr","confidence":"declared","provenance":{"provider_index":0}}]}}]
}
```

A provider's declared value supersedes a filename heuristic for that field. In the case of multiple providers, the earliest provider's declared value wins. Later differing declared values produce a conflict containing kept and rejected values, both provenance references; they are not merged. For identical value sets, the lowest stable registry index supplies deterministic provenance. Unmatched provider entries do not delete or hide a game.

Output is written only to explicit `--output`. Parent directory must already exist. Output equal to catalog or any provider input, a filesystem-identity alias (including hard links and case variants on case-insensitive filesystems), symlink output, missing parent, empty output, or non-regular existing target is refused before writing. Identity checks snapshot protected inputs as `(st_dev, st_ino)` and compare canonical paths, output names and the final destination relative to the checked directory.

The writer resolves the parent once, opens that canonical directory with directory/no-follow flags where available, and requires `fstat(dirfd)` to match the checked parent identity. It creates a unique `.pf-tmp-*` with `O_CREAT|O_EXCL|O_NOFOLLOW` relative to that fd, writes and fsyncs it, rechecks any existing destination relative to the same fd (regular file and not a protected input identity), replaces by `os.replace(..., src_dir_fd=dirfd, dst_dir_fd=dirfd)`, then fsyncs the directory fd. All failures before replace clean up the temporary file. Platforms without the required directory-relative operations fail closed as `OUTPUT_INVALID`; there is no path-based write fallback.

This guarantees that retargeting the selected parent symlink after the path check cannot redirect the write into a protected input: a retarget observed before writing is refused, and operations after opening remain bound to the checked directory. Protected input identities are snapshots; a hostile process replacing an input file itself after its snapshot is out of scope, as are hostile concurrent directory-entry races beyond the final destination identity check and physical power-loss durability (see Q07 [STORAGE.md](STORAGE.md)). If directory `fsync` fails after replacement, the new sidecar may already be visible; reread and validate the target, as Q07 requires for post-rename durability errors. A valid existing regular output is replaced atomically; catalog, provider files and ROMs remain read-only. No output is written on validation failure.

A `mame_short_name` declaration matches only the exact arcade filename stem. File-key
entries cannot declare this field. All matching declarations therefore agree on its value,
and `mame_short_name` is invalid as a sidecar conflict field.

Each optional `sha1`/`crc32` attached to a matching entry is retained under the game's metadata with declared confidence and a full provenance reference; PocketForge does not read or hash ROM bytes. Differing provider checksum declarations follow the same earlier-provider conflict rule as other fields.

## CLI result and stable codes

`catalog_sha256` is an additive v1 sidecar field. Compiling a sidecar built before Q26
returns SIDECAR_UNBOUND. Regenerate it with the original catalog, root ID and providers
in their original order, then compile it. The check command accepts provider inputs.
See [build and compile commands](PFM1.md#host-compilation).

Both subcommands print one JSON result to stdout. `metadata check` exits 0 valid, 1 invalid provider, 2 I/O failure. `metadata build` exits 0 success and 2 for invalid catalog/provider/output or I/O errors. Argument errors print JSON `USAGE_INVALID` and exit 2. Empty catalog/provider path strings are rejected as `IO_ERROR` (they never mean the current directory); empty output is `OUTPUT_INVALID`. JSON CLI output uses ASCII escapes for diagnostics, so lone-surrogate text in rejected provider keys is still one valid UTF-8 JSON result. Result errors use these stable codes: `PROVIDER_JSON_INVALID`, `PROVIDER_SCHEMA_INVALID`, `PROVENANCE_MISSING`, `LIMIT_EXCEEDED`, `VOCABULARY_UNKNOWN`, `KEY_DUPLICATE`, `CATALOG_INVALID`, `OUTPUT_INVALID`, `IO_ERROR`, and `USAGE_INVALID`. Duplicate entry match keys report `KEY_DUPLICATE`; JSON member duplicates report the same code. A malformed provider schema has no special guessed defaults. Provider validation and building are read-only except the explicitly selected output sidecar.

## Explicitly undecided

Q26 defines the compiled index, catalog binding and portable reader in [PFM1.md](PFM1.md).
New sidecars include `catalog_sha256` for compilation. G04 region/clone filter UI, licensed DAT
converters, provider authenticity/trust, checksums over ROM contents, metadata refresh/migration,
search ranking/UI, physical validation and conflict UX remain open. G03 remains open.

## Synthetic coverage

`tests/fixtures/metadata/generate.py` emits synthetic examples only. `--check` verifies exact fixture bytes. `make test-metadata` and the Python unittest suite exercise strict JSON/schema, provenance, vocabularies, limits, parent warnings, merge precedence/conflicts, rank-2 unknown language, catalog completeness, deterministic sidecar output, filesystem-identity and symlink-parent output guards, interrupted atomic-write cleanup, checksum retention, filename evidence, arcade file keys and CLI JSON/exit behavior. No real ROMs, DATs, or catalog data are used.
