# Gaming runtime

Phase 1: read-only discovery of ROM candidates in known stock platform folders, either at the root or under roms/. Titles are filenames, not verified metadata. No ROM content is opened or extracted. No language inference, archive validation, playlist deduplication or emulator launch yet.

    pf games /path/to/firmware --json

Future phases: portable catalog, favorites and history stored separately from ROMs, launcher integration, explicit TreeFrogUI adapter and save compatibility tests. Preserve stock gaming behavior; never overwrite existing saves or firmware. Test with synthetic fixtures or legally available homebrew.
