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
