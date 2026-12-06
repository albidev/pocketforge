# Gaming runtime

Phase 1: read-only discovery of ROM candidates in known stock platform folders, either at the root or under roms/. Titles are filenames, not verified metadata. No ROM content is opened or extracted. Filename region and language tags are recognized conservatively. No archive validation, playlist deduplication or emulator launch yet.

    pf games /path/to/firmware --json

Future phases: portable catalog, favorites and history stored separately from ROMs, launcher integration, explicit TreeFrogUI adapter and save compatibility tests. Preserve stock gaming behavior; never overwrite existing saves or firmware. Test with synthetic fixtures or legally available homebrew.

## Gaming intelligence

    pf games /path/to/firmware --stats
    pf games /path/to/firmware --english-first --json
    pf games /path/to/firmware --hash --stats

All 14 stock platform directory names are recognized. Extension coverage is provisional. English-first ordering prioritizes explicit English tags, then USA/Europe/World without explicit language, then unknown, then other declared languages. No files are removed. Tags are unverified filename metadata. Hashing is opt-in and reads entire files; identical hashes identify identical file bytes, not necessarily equivalent ROMs inside different archives. JSON output can be redirected to a host-side catalog outside the firmware tree.
