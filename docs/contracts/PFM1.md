# PFM1 compiled game metadata

PFM1 is an optional index for one exact [PFC1 catalog](PFC1.md). Index record *i* describes
catalog record *i*. Opening an index requires both byte buffers. An application can continue
browsing its catalog when metadata is unavailable.

## Wire format

Classify the envelope first. It consists of ASCII `PFM`, a positive decimal version without
leading zeros, and LF. A complete version greater than 1 returns VERSION at any digit width,
including with a missing or oversized body. Compare digits without integer conversion. An
incomplete or malformed envelope returns INVALID. Version 1 uses the following unaligned layout.
All body integers are unsigned little-endian. SHA-256 uses its standard digest byte order.

| Offset | Bytes | Contents |
|---|---|---|
| 0 | 5 | `PFM1` and LF |
| 5 | 4 | PFC1 record count, 0 through 65,535 inclusive |
| 9 | 32 | Raw SHA-256 of every byte of the supplied PFC1 |
| 41 | 29 × count | Contiguous records in PFC1 order |

The exact byte length is 41 + 29 × count, at most 1,900,556 bytes. An empty index still binds
the digest of its 16-byte empty catalog. Extra bytes and a count of 65,536 are INVALID.

| Record offset | Bytes | Contents |
|---|---|---|
| 0 | 1 | Flags, described below |
| 1 | 1 | Region bit set |
| 2 | 23 | Language bit set |
| 25 | 2 | Parent record index, or 65,535 for none |
| 27 | 2 | Number of resolved edges from this record to a record with no parent index |

Flag bits 0 through 4 are unknown region, unknown language, clone, dangling parent and conflict
present. Bits 5 through 7 must be zero. Each unknown bit must be set exactly when its set is
empty. Rank and title supply no evidence. Bit 4 means at least one Q08b conflict for this game,
including a checksum conflict. The JSON sidecar retains the conflicting values and provenance.

Region bits 0 through 5 mean Asia, China, Europe, Japan, USA and World. Bits 6 and 7 must be zero.
Language ordinal *i* sets bit `i % 8` of language byte `i / 8` (integer division). All 184 bits
are assigned. The following table freezes the order of `pocketforge.metadata.LANGUAGES`.

```text
aa ab ae af ak am an ar as av ay az ba be bg bh bi bm bn bo br bs ca ce ch co cr cs
cu cv cy da de dv dz ee el en eo es et eu fa ff fi fj fo fr fy ga gd gl gn gu gv ha
he hi ho hr ht hu hy hz ia id ie ig ii ik io is it iu ja jv ka kg ki kj kk kl km kn
ko kr ks ku kv kw ky la lb lg li ln lo lt lu lv mg mh mi mk ml mn mr ms mt my na nb
nd ne ng nl nn no nr nv ny oc oj om or os pa pi pl ps pt qu rm rn ro ru rw sa sc sd
se sg si sk sl sm sn so sq sr ss st su sv sw ta te tg th ti tk tl tn to tr ts tt tw
ty ug uk ur uz ve vi vo wa wo xh yi yo za zh zu
```

A declared MAME parent makes the arcade record a clone. Resolve the parent by exact,
case-sensitive short name against the final filename stem of every arcade path in this catalog.
The parent can lack a provider entry. Zero matches or multiple matches give a dangling clone
with no parent index. Without a declaration both clone and dangling are clear.

For filename evidence and arcade short names, take the basename after the last PFC1 slash.
Remove the last dot and everything after it only if that dot is neither first nor last.
Preserve case. For example, `Base.v2.zip` yields `Base.v2`, while `parent.`, `.base` and
`base` each keep their entire basename.

A resolved index must be less than count, point to an arcade record and occur on an arcade
clone. Dangling is set exactly when a clone has no resolved index. A record without a resolved
index has depth zero. Every resolved record has its parent's depth plus one, compared without
16-bit wrap. Depth therefore decreases strictly along each edge. This rejects self-links and
longer cycles in one linear pass with constant working space. The maximum depth is count − 1
in a nonempty index.

## Host compilation

```sh
pf metadata build --catalog games.pfc --root-id main --output games.json
pf metadata compile --catalog games.pfc --sidecar games.json -o games.pfm
```

`metadata build` includes the lowercase SHA-256 of its exact catalog input in the top-level
`catalog_sha256` string. Earlier Q08b sidecars lack this field. Rebuild them from their catalog
and original providers. Matching Q07 IDs alone cannot detect an edit to rank or other PFC1 bytes.

The compiler reads regular files through nonblocking descriptors. PFC1 retains its existing
byte limit of 2,147,483,647 bytes. The compile limit for strict UTF-8 JSON is 67,108,864 bytes
inclusive. Build can emit a larger sidecar even within the 65,535-record limit. Long titles,
paths or provider evidence can push it over the byte budget. For example, 30,000 synthetic
records with 1,023-byte titles and paths build a 79,230,180-byte sidecar without providers.
Compile returns LIMIT_EXCEEDED before decoding an oversized sidecar. The compiler
validates the catalog, digest, one-to-one Q07 IDs, title and system, provider references,
evidence, conflicts and warnings. It maps games into PFC1 order regardless of JSON game order.
It copies selected region/language evidence and resolves parents without traversing recursively.
For regions or languages without a declaration, the compiler re-derives filename evidence from
the catalog stem. Each conflict must retain the selected declared value or set. Its recorded
winner can have a higher registry index if a later identical declaration won the provenance
tie-break. Contradictions return SIDECAR_INVALID. A conflict with field `mame_short_name`
also returns SIDECAR_INVALID because every matching MAME key equals the arcade filename stem.
An absent, foreign or duplicate game cannot silently acquire another game's metadata.
The PFC1 and sidecar remain read-only. Publication uses the existing metadata parent and input
identity checks and Q07 pinned-directory atomic replacement. See [METADATA.md](METADATA.md).

The command prints one JSON result. Success exits 0. Failure exits 2 and reports a stable code.

| Code | Meaning |
|---|---|
| CATALOG_INVALID | PFC1 strict decoding failed |
| CATALOG_MISMATCH | Digest, count or game identity disagrees with PFC1 |
| SIDECAR_UNBOUND | Legacy JSON lacks a catalog digest |
| SIDECAR_VERSION | Unsupported integer sidecar version |
| SIDECAR_INVALID | Malformed JSON, schema, evidence, reference or duplicate game |
| PARENT_CYCLE | Resolved parent graph contains a cycle |
| LIMIT_EXCEEDED | Input byte, decoded string or catalog record limit exceeded |
| IO_ERROR | Input path, type or read failed |
| OUTPUT_INVALID | Output validation or atomic publication failed |
| USAGE_INVALID | Invalid CLI arguments |

## Portable API and evidence

`pf_metadata_open(view, data, size, catalog, catalog_size)` clears an available output on
failure. After envelope and v1 length/count checks, it checks the supplied PFC1 header, table
extent, pool extent, count and digest before validating every metadata record. Callers supply
an already validated PFC1 snapshot. PFC1 string and ordering validation belongs to the catalog
reader. The digest identifies bytes and supplies no provider authentication.

| Status | Value | Meaning |
|---|---|---|
| PF_METADATA_OK | 0 | All records validated and the view is bound |
| PF_METADATA_INVALID | 1 | Invalid output pointer, index envelope, layout or record |
| PF_METADATA_VERSION | 2 | Recognized future PFM version |
| PF_METADATA_CATALOG_MISMATCH | 3 | Missing, incompatible or different catalog buffer |

Both inputs can be unaligned. Output objects must be disjoint from inputs and each other.
The PFM1 bytes must stay immutable and alive while the view is in use. The PFC1 buffer can be
released after open. The reader performs no allocation or file I/O. Open takes time linear in
catalog bytes plus index records. A valid 65,535-record PFC1 can occupy 135,264,256 bytes
(16 header bytes plus 65,535 × (16 record bytes + two 1,024-byte terminated strings)).
Every successful open hashes all of those bytes. Open once per immutable snapshot and reuse
the view for lookups. Device timing is unmeasured.

`pf_metadata_get(view, index, entry)` copies flags, masks
and parent in constant time. It returns 1 for an existing record, 0 for a null argument or
out-of-range index. A zero-initialized or failed view contains no records.

Host tests compare synthetic golden bytes, compiler output, malformed records and seeded
mutations with an independent Python oracle. Sanitizers exercise the same portable test binary
source and vectors. The maintainer ran the 54-vector suite under pinned mipsel QEMU at
`3225810`. At `df197d7` the maintainer's pinned QEMU run reported
`PFM1: 58 vectors, 4000 seeded parity iterations, 417465 checks`. Pinned reruns are pending
for `ddf0450` and the round-3 head (code at `08d9631`). HC1600 timing and physical validation
remain open. Region/clone filter UI,
launcher integration, licensed DAT converters, metadata downloads, conflict presentation and
physical deployment remain outside Q26. G03/G04 stay open.
