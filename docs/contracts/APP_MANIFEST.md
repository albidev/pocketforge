# APP_MANIFEST — version 1 (normative host contract)

Status: Q06 draft, host validation implemented. This contract defines a declarative UTF-8 JSON manifest for native applications. It is not a package format, installer, registry, or runtime protocol.

## Ownership and boundary

The Python host tooling parses and validates source JSON using only the standard library.
The portable C core reads the compiled PFA1 listing defined in [APP_REGISTRY](APP_REGISTRY.md).
Q06 validation establishes manifest syntax and declared compatibility. Launch and authorization
require separate runtime policy.

## Encoding, envelope and fields

Input is one UTF-8 JSON object, maximum 65,536 bytes including whitespace. UTF-8 must be strict; duplicate object keys are invalid. Every decoded key and string must consist of Unicode scalar values: a JSON escape of a lone surrogate (`\ud800`) anywhere is `JSON_UTF8_INVALID`, while a valid escaped surrogate pair is one character. Integer tokens longer than 18 digits are `LIMIT_EXCEEDED` wherever they appear, so the result never depends on the Python process's integer-conversion limit. JSON numbers must be integers where specified; booleans are not integers for `format_version`. Unknown fields are rejected at every defined object level. The validator reports the first error in schema order — the order of the field table below, then `required` before `optional`, then `icon`, `splash`, `screenshots` — never in JSON member order; within an array, the first offending element wins. Optional unknown capabilities produce warnings, not errors.

Envelope checks precede v1 field validation. First check the input type and byte limit,
decode strict UTF-8, parse JSON (including duplicate keys, numeric token limits and constants),
check Unicode scalars throughout, then require an object at the root. At that point an integer
`format_version` greater than 1 gives `FORMAT_VERSION_UNSUPPORTED`, even when required v1
fields are missing or unknown fields are present. For all other envelopes, check unknown
top-level fields, then missing required fields, then the type and value of `format_version`
before validating the remaining fields in schema order.

Version 1 has these top-level fields (all except `assets` required):

| Field | Type | Rule |
|---|---|---|
| `format_version` | integer | Exactly `1`; future versions are rejected, never interpreted as v1. |
| `id` | string | Stable reverse-DNS identifier, grammar below; 1–128 UTF-8 bytes. |
| `name` | string | Display name, 1–128 UTF-8 bytes, no NUL. |
| `version` | string | Semantic Versioning 2.0.0, maximum 64 UTF-8 bytes (the bound for every semantic-version string, including `abi.version`). |
| `entrypoint` | string | Required safe relative path, maximum 256 UTF-8 bytes. |
| `abi` | object | Exactly `{"id": string ≤64 bytes, "version": semver ≤64 bytes}`; compatible ABI policy below. |
| `min_runtime` | string | Minimum runtime semantic version; maximum 64 UTF-8 bytes. |
| `capabilities` | object | Exactly `{"required": [string…], "optional": [string…]}`; each list max 32 unique values; each identifier 1–64 UTF-8 bytes, known or not. |
| `assets` | object | Optional; only `icon`, `splash` (one path each), `screenshots` (array of at most 16 paths). |

Every bounded string is measured in UTF-8 bytes, not Unicode code points. Strings cannot be empty or contain NUL unless explicitly stated (none do). JSON escaping does not bypass decoded string limits.

## App identity and versions

`id` is lowercase reverse-DNS with at least two dot-separated segments. Each segment is 1–63 ASCII characters, starts/ends with `[a-z0-9]`, and otherwise contains only `[a-z0-9-]`; the full ID is at most 128 bytes. Thus an ID is a safe single path segment for per-app data: slash, backslash, colon, `.`/`..`, uppercase and empty segments are impossible. The first segment must not be a Windows reserved device name (`con`, `prn`, `aux`, `nul`, `com0`–`com9`, `lpt0`–`lpt9`), because Windows reserves those names even with an extension and the per-app directory may live on FAT/exFAT media read from Windows. IDs are stable and must not be silently renamed or reused for another app.

`version` follows SemVer 2.0.0 (three numeric components, no leading zeroes, optional prerelease and build metadata); prerelease numeric identifiers may not have leading zeroes. App version ordering/upgrade policy is not implied by this validator.

## Entrypoint and assets

Paths are slash-separated relative paths. Reject absolute paths, empty path/segments, `.` or `..` segments, backslashes, colon, NUL, and paths over 256 UTF-8 bytes; every path violation, including length, is `PATH_UNSAFE`. `.` inside an ordinary filename is allowed. The rule applies equally to `entrypoint`, icon, splash, and each screenshot path. Validation is lexical; a future consumer must resolve paths beneath the package root and verify containment after filesystem resolution (including symlinks). This contract does not prove that referenced assets exist or are safe to decode.

## ABI and runtime compatibility

This version supports ABI identifier `pocketforge.c11` at ABI major 1, minor 0. ABI patch versions are compatible; a manifest is accepted only when the identifier matches, major versions match, and its minor version is no newer than the supported minor. A different ID, major, or newer minor is `ABI_INCOMPATIBLE`. This deliberately conservative rule does not infer compatibility from an app's own version.

The validator's declared compatibility baseline is runtime `0.1.0`. `min_runtime` may not be newer than that baseline; a greater version (including a prerelease requirement at the same core version when the baseline is stable) is `RUNTIME_INCOMPATIBLE`. A future runtime must explicitly update its supported version, ABI policy, tests, and contract evidence; callers must not silently override this baseline. Both policies are host-side validation decisions, not device negotiation.

## Capability vocabulary and semantics

Recognized capability identifiers in v1 are:

- `display` — draw to the foreground display.
- `input` — receive foreground input.
- `audio` — output audio.
- `storage.app_data` — read/write the app's private data directory.
- `storage.readonly` — read declared user-selected data.
- `power.battery` — read battery status.
- `power.backlight` — request display brightness changes.
- `usb.host` — request USB host access.
- `network.client` — request outbound network access.

A required capability unknown to this validator rejects the manifest with `CAPABILITY_UNKNOWN_REQUIRED`; a runtime must not launch an app if any required capability is unavailable or denied. An optional unknown capability is ignored and reported as `CAPABILITY_UNKNOWN_OPTIONAL`; the app must function without it. Known optional capabilities may likewise be omitted by a runtime. Listing a capability is a declaration, not a grant. Authorization, prompting, resource policy, and whether a listed capability is implemented are outside this slice. Capability identifiers are append-only and must not be silently redefined.

## Validation and CLI results

`pocketforge.manifest.validate_bytes()` returns `valid`, parsed `manifest` (or null), `errors` and `warnings`. It reports the first error; each error has stable `code` and explanatory `message`. Codes:

| Code | Meaning |
|---|---|
| `FILE_READ` | CLI could not read the file. |
| `FILE_TOO_LARGE` | Input exceeds 65,536 bytes. |
| `JSON_UTF8_INVALID` | Invalid UTF-8 or an invalid Unicode scalar. |
| `JSON_DUPLICATE_KEY` | Duplicate key in any JSON object. |
| `JSON_INVALID` | Malformed JSON or non-standard JSON constant. |
| `TYPE_INVALID` | Value has the wrong JSON type. |
| `FIELD_MISSING` / `FIELD_UNKNOWN` | Required field absent / unknown field present. |
| `FORMAT_VERSION_UNSUPPORTED` | `format_version` is not exactly 1. |
| `APP_ID_INVALID` | ID violates the grammar or length bound. |
| `VERSION_INVALID` | Invalid SemVer or overlong version. |
| `LIMIT_EXCEEDED` | String/list/integer-token bound or NUL violation outside path-specific classification (includes more than 16 screenshots). |
| `PATH_UNSAFE` | Unsafe relative path. |
| `ABI_INCOMPATIBLE` | ABI identifier or version is unsupported. |
| `RUNTIME_INCOMPATIBLE` | Minimum runtime is above the declared baseline. |
| `CAPABILITY_UNKNOWN_REQUIRED` | Unknown required capability. |

A valid manifest can carry warning `CAPABILITY_UNKNOWN_OPTIONAL`. CLI: `pf manifest-check PATH` always prints the JSON result on stdout; exit 0 means accepted (warnings may exist), 1 means invalid manifest, and 2 means file I/O failure (the result carries `FILE_READ`, and a one-line summary also goes to stderr). Validation is read-only. No shell is invoked.

## Version negotiation and compatibility

A reader accepts only the exact manifest `format_version` it implements. A future format is rejected rather than ignored or partially interpreted. Unknown fields are errors, so extensions require a format-version change and coordinated schema update. Unknown optional capability identifiers are the only forward-compatible extension in v1 and are ignored with warning; unknown required capabilities reject. Existing IDs and capability meanings are stable. Breaking field/meaning changes require a new format version and an explicit migration path. No implicit downgrade, field coercion, or reinterpretation is allowed.

## Explicitly undecided

Q15a specifies discovery and the compiled listing in [APP_REGISTRY](APP_REGISTRY.md) (PFA1).
Q06 leaves package/container format, signatures/trust, checksums, installation/update/uninstall,
app-data migration, launch/process protocol, capability grants/consent, filesystem symlink
policy at runtime, asset existence/content limits, localization, publisher identity, dependency
declarations, app version upgrade ordering and physical/device compatibility to later roadmap
slices (including A03–A08, W03/W04/W07/W08). Installation and execution require separate
authorization.

## Synthetic validation coverage

Fixtures under `tests/fixtures/manifest/` are deterministic synthetic JSON bytes. `generate.py --check` verifies freshness. Tests cover every documented byte and count bound at N and N+1 (multibyte where applicable), lone surrogates in every string field, schema-order error selection across member permutations, reserved device names, integer classification under different process limits, CLI JSON on missing/directory/unreadable files, valid minimal/full manifests; absolute, parent, backslash, NUL and overlong paths/strings; bad IDs and versions; required/optional unknown capabilities; incompatible ABI/runtime; future format; wrong types; duplicate keys; invalid UTF-8; unknown fields; and file-size limit. Run `make test-manifest` or the full `make check`.
