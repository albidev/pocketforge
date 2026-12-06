# Host CLI

From the repository root, run:

    python3 -m venv .venv
    source .venv/bin/activate
    python -m pip install -e .
    pf verify /path/to/extracted/firmware
    pf verify /path/to/extracted/firmware --json

Exit codes: 0 all listed checks match; 1 missing or mismatched files; 2 invalid input or I/O failure. This is a read-only CRC check, not signature authentication or a boot compatibility guarantee.

## Hardware intelligence

    pf inspect /path/to/original.img
    pf inspect /path/to/extracted/tree
    pf fingerprint /path/to/extracted/tree
    pf compare /path/to/base /path/to/staging --json
    pf doctor

Inspect reads the first MBR sector (512-byte sectors assumed), recognizing plain and known XOR encoding. It does not mount or parse FAT. Fingerprint reports preliminary DTB string hints, not live hardware. Raw-image fingerprint reports image metadata only. Compare covers seven boot-critical paths, not the entire filesystem; differences are informational (exit 0). Doctor checks executable presence, not toolchain ABI. All commands are read-only; errors return 2.

## Game catalog (PFC1)

    pf games /path/to/sd-root > games.json
    pf catalog games.json games.pfc
    pf catalog-info games.pfc

`catalog` compiles a JSON game list into a new PFC1 file and refuses to overwrite an existing output. `catalog-info` reads a PFC1 file without modifying it, validates it strictly against [the PFC1 contract](contracts/PFC1.md), prints JSON per-system record counts and exits 0. It exits 2 and names the first violation when the file is invalid. Keep personal catalogs out of Git.

## Offline game metadata provider (Q08b)

    pf metadata check provider.json
    pf metadata build --catalog games.pfc --root-id main --provider provider.json --output metadata.json

`check` validates a local, user-supplied strict-JSON provider and prints JSON (exit 0 valid, 1 invalid, 2 I/O failure). `build` applies zero or more `--provider` files in command-line order to every PFC1 record and atomically writes a deterministic JSON sidecar only to the explicit output path (exit 0 success, 2 error). Sidecars carry a full provenance registry; declared values and conflicts refer to it by index. Empty catalog/provider paths are refused as `IO_ERROR`; empty output is `OUTPUT_INVALID`, never the current directory. No network, scraping, bundled third-party data, ROM modification, or automatic deletion occurs. Format, exact-match keys, evidence/provenance policy, limits and codes are normative in [METADATA.md](contracts/METADATA.md). The compiled device representation is undecided; this host draft does not mark G03 complete.

## App manifest (Q06)

    pf manifest-check path/to/APP_MANIFEST.json

`manifest-check` reads a UTF-8 JSON app manifest without modifying it, always prints the JSON validation result on stdout, and exits 0 when accepted (including unknown-optional-capability warnings), 1 for invalid manifest content, or 2 for file read failure (result code `FILE_READ`). The normative schema, limits, stable error codes, version negotiation and compatibility rules are in [APP_MANIFEST.md](contracts/APP_MANIFEST.md). This host-side check does not install or launch an app.

## Host-only deploy transaction (Q13)

The deploy workflow only accepts an explicitly selected ordinary host directory
with a `.pocketforge-target.json` marker. It never discovers disks or scans
`/Volumes`; physical media, original SD and NOR are prohibited. Create a
throwaway directory and marker deliberately, and use an explicit manifest:

```sh
pf deploy plan --target ./host-staging --target-id demo-host-a --source ./build/package
pf deploy apply --target ./host-staging --target-id demo-host-a --source ./build/package --confirm --plan-id <plan_id from plan>
pf deploy verify --target ./host-staging --target-id demo-host-a
pf deploy recover --target ./host-staging --target-id demo-host-a
pf deploy rollback --target ./host-staging --target-id demo-host-a
```

`plan` is read-only and reports `writes: 0` plus a `plan_id`; inspect the report,
then pass that `plan_id` to the separate, explicit `apply --confirm --plan-id`
command. `apply` fails with `PLAN_STALE` and writes nothing if the source or the
target's active generation changed since that plan. The source directory contains
`deploy.json` with `format_version: 1`, the matching `target_id`, and a `files`
map from safe relative paths to `{ "sha256": "…", "size": N }`. Deploy stages
an immutable generation, verifies checksums, then atomically switches the
activation record while retaining the previous generation. `recover` rolls
back an incomplete transaction; `rollback` explicitly restores the previous
committed generation. All results are JSON; errors exit 2, including argument errors (`USAGE_INVALID`). An empty `--target`/`--source` is refused, never read as the current directory. Marker, journal,
transaction states, recovery behavior and stable codes are defined in
[DEPLOY.md](contracts/DEPLOY.md). Host-only tests provide no evidence of device
mount mapping or physical-media behavior.
