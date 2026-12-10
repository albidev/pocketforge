# PF-CONNECTED-001 — R1 Connected USB discovery

Status: READY for host implementation; no deploy authorization. Parent C01/C02/W05/W08 remain open.

## Motivation and scope

The maintainer reports the existing SD1 launcher works and Connected is empty. The R1 source checkpoint at `experiments/pf-launcher-001-r1` pins SDK `e93c23b3604520a60b532ffd5f6c9e108b0661ee`. Its core renders the pinned SDK and the Connected mode is a placeholder. Do not equate reported SD1 behavior with a verified binary identity. Do not overwrite that checkpoint or transplant the newer desktop Connected backend wholesale.

Use an isolated derivative of R1, preserving Gaming, catalog, native input, RGB565/1555, Libretro ABI and B-to-Home lifecycle. Add a read-only diagnostic view inside Connected, with explicit A refresh and B back, using shared SDK palette, text and 640x480 layout. No network requirement or claims of remote connectivity. Do not expose private device identifiers, names, credentials or URLs.

## Acceptance criteria

- Inspect only local USB metadata and serial-node existence. Separate unavailable inventory, no matching device, possible match, and unknown. Report USB enumeration, CDC ACM driver evidence and serial node presence independently; never infer that a node belongs to the ESP32 without binding evidence.
- No serial open or write in this slice. No configuration mutations, remote actions, network probes or filesystem writes.
- Bounded discovery, no unbounded per-frame scan; absent sysfs and permission errors are valid diagnostic outcomes. No module loading or privileged operations.
- Host fixtures cover empty, missing, unrelated and matching devices, partial metadata and absent serial node. Test Connected entry, refresh, B return, reset/unload/relaunch; preserve existing Home, Gaming and catalog frame regression.
- Cross-build and MIPS/QEMU, stock libc import/ISA audit, exact candidate hash and documented rollback required before any deployment.
- Identify the actual SD and installed core by read-only Mac checks first. Preserve original SD and NOR; do not write to the current card unless it is a verified stable replacement baseline and the owner explicitly approves the exact target. Prior Bliksem freeze gate remains in force.

## Follow-up

After physical enumeration evidence, review a separate local transport slice and keep remote service access blocked until authorization gates are met. Current gateway visibility and OTG power are not evidence of USB data transport.
