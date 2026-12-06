# Host CLI

From the repository root, run:

    python3 -m venv .venv
    source .venv/bin/activate
    python -m pip install -e .
    pf verify /path/to/extracted/firmware
    pf verify /path/to/extracted/firmware --json

Exit codes: 0 all listed checks match; 1 missing or mismatched files; 2 invalid input or I/O failure. This is a read-only CRC check, not signature authentication or a boot compatibility guarantee.
