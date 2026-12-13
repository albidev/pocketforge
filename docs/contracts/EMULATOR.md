# PFEM v1 emulator launch map

PFER metadata is defined separately in [EMULATOR_META.md](EMULATOR_META.md); PFEM v1 remains frozen.

PFEM describes how to build a launch request for a catalog game. The map producer supplies the
frontend and any core. The caller selects the emulator root and the read-only ROM root.
A successful request consists of an absolute executable, a working directory and an argument vector.
The generated [example map](../../tests/fixtures/emulator/example.pfem) uses invented paths.

## Version and encoding

Read the first line as an envelope before applying any v1 limit or decoding the body. The envelope
has optional UTF-8 BOM, ASCII `PFEM `, a positive decimal version without leading zeros, and LF or
CRLF. Version comparison uses digits and requires no machine-integer conversion. A malformed or
unterminated envelope is CORRUPT. Every recognized version above 1 is UNSUPPORTED, including with
a malformed or oversized body. An empty file is CORRUPT.

The v1 file starts with the seven bytes `PFEM 1\n` (LF is byte 0x0A). It is strict UTF-8 without
an initial BOM. NUL and CR anywhere are errors. Every row ends with LF, including the last.
The header alone is a valid empty map. Blank lines, comments and trailing partial rows are errors.

## Rows and limits

Each row has these fields, in order, separated by one horizontal tab (0x09).

| Field | Value |
|---|---|
| System | Exact lowercase PFC1 key, e.g. `nes`. |
| Executable | Nonempty path relative to the emulator root. |
| Core | Path relative to the same root. An empty field selects a standalone frontend. |
| Arguments | One or more nonempty fields. Each field supplies exactly one argument. |

Keys use the frozen PFC1 spelling so a person can review a map without translating numeric IDs.
Rows may appear in any order. Each of the 14 systems can have zero or one row. An omitted system
has no adapter. A duplicate or unknown key rejects the entire map. The fifteenth row necessarily
repeats a key or names an unknown system. [PFC1 system table](PFC1.md#frozen-system-ids)

| Quantity | Inclusive maximum |
|---|---:|
| Entire v1 file, including header and delimiters | 4096 bytes |
| Entries | 14 |
| Executable, core or relative ROM path | 1023 UTF-8 bytes each |
| Absolute emulator root or ROM root, including leading slash | 1023 UTF-8 bytes each |
| Argument field before expansion | 255 UTF-8 bytes |
| Final argc, including executable at index 0 | 16 |
| Final argv string storage, including every terminating NUL | 4096 bytes |

All byte counts exclude C terminators except the final storage budget. The trailing NULL pointer
and the separate cwd buffer consume none of that budget. File, token, argc and argv storage limits
report LIMIT. An out-of-bounds path in a row reports CORRUPT. An invalid builder path reports
INVALID. An otherwise valid map can exceed the argv storage budget for a particular choice of roots.

## Expansion and paths

The working directory is exactly the emulator root. Argument zero is the executable joined to
that root. The remaining fields retain their original order. Each exact `{rom}` field becomes the
ROM root joined to the relative ROM path. Each exact `{core}` becomes the emulator root joined to
the core path. Require at least one `{rom}`. Require at least one `{core}` when the core field is
set, and reject `{core}` when it is empty. A repeated placeholder produces a separate full argument
each time. Expansion happens once.

Every other token is literal, including `pre{rom}`, unknown braces, leading and trailing spaces,
quotes, semicolons, dollar signs, backticks and wildcards. PFEM has no quoting, escaping, word
splitting, variable expansion, globbing or shell evaluation. Tab and LF are structural bytes.
Consumers must pass the vector directly to an explicit executable.

Paths follow Q07's lexical rules. Reject empty, absolute or overlong relative paths, backslashes,
colons, NUL, invalid UTF-8 and empty, dot or dot-dot segments. Preserve case, Unicode spelling
and other PFC1 path bytes. A root must be either `/` or one leading slash followed by a valid
relative path, within the root limit. Join at exactly one slash. The game ID identifies a ROM
root by ID. Supply the corresponding root path separately. [Storage contract](STORAGE.md)

## API, ownership and errors

`pf_emulator_parse` borrows the exact input byte range until the caller discards the map. All C
string inputs use explicit byte lengths. The map and its immutable bytes must remain intact while
lookup or build reads them. Use separate input and output objects. A parse failure clears the
destination map, including any earlier entries. Use a parsed or zero-initialized map for lookup.
`pf_emulator_lookup` takes the PFC1 ID and returns a borrowed entry or a NULL output on error.

`pf_emulator_build` checks the system before the paths. Supply caller-owned plan storage at a
stable address. On success, `plan.argv[0]` is the executable, `plan.argv[plan.argc]` is NULL,
and cwd and every argument are NUL-terminated copies. The plan survives release of all inputs.
On error the output is cleared, including argc, argv and cwd. Keep large plan storage off the
device stack. The builder reads no files and allocates no heap memory.

The host mirror accepts map bytes and returns entries keyed by system name. Pass the parsed entries
unchanged to `build_argv(entries, system, emulator_root, rom_root, relative)` for a plan with
`cwd` and an `argv` tuple. Failures raise `EmulatorError` with a numeric `status`.
`pf emulator-check MAP` emits one JSON object. Success includes status OK and the configured keys
in PFC1 ID order. Failure includes the status name. The exit code is the corresponding number.

| Code | Name | Meaning |
|---:|---|---|
| 0 | OK | Successful parse, lookup or build. |
| 1 | CORRUPT | Malformed envelope, v1 encoding, row, path or placeholder configuration. |
| 2 | UNSUPPORTED | Recognized future version. |
| 3 | NO_ADAPTER | Valid PFC1 system with an omitted row. |
| 4 | INVALID | Invalid API argument, root or relative ROM path. |
| 5 | LIMIT | File size, token size, argc or expanded argv storage exceeds its limit. |
| 6 | UNKNOWN_SYSTEM | Unknown key in a map or unknown system requested. |
| 7 | DUPLICATE | A key appears more than once. |
| 8 | IO | The host could not open or read the map, or its descriptor was not a regular file. |

After version dispatch, check file size, then whole-file encoding/framing, then rows in file
order. Thus an oversized v1 file with a BOM reports LIMIT. A CR between version digits makes
the envelope CORRUPT before dispatch. Within each row, read system, executable and core fields,
check key and uniqueness, validate paths, then check argument fields in order and required
placeholders. A duplicate key with an unsafe executable reports DUPLICATE. A NUL in a
duplicate row's argument makes the entire v1 file CORRUPT before the key is checked.

## Evidence and open decisions

Q20 has synthetic host evidence for parsing and lexical construction. A later adapter must verify
file type, availability and containment at use time, including symlinks. Q21 owns process handling.
Q24 owns Play integration with the Q10 coordinator. Save behavior, resource restoration, actual
device roots and physical launch/return remain open. [Runtime contract](RUNTIME.md)

Static inspection recorded that stock config.xml maps core names/files and extensions. The stock
configuration contents are outside the repository. TreeFrogUI or PicoArch accepting any particular
argv, cwd or core is an unverified hypothesis. Q20 establishes no working device command line.
The G07/W04 physical gates remain open. [HC1600 findings](../HC1600_FIRMWARE_FINDINGS.md)
