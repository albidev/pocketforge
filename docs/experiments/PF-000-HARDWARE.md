# PF-000 hardware acceptance protocol

Status: physical validation pending. Use only a verified replacement SD, with explicit maintainer approval. Never write original SD or internal NOR.

## Preparation
1. Download the successful PF-000 CI artifact; record commit and run ID. Verify SHA256SUMS from the kit directory using shasum -a 256 -c SHA256SUMS (macOS).
2. Preserve a full private image of original media. Verify replacement capacity and clone using the approved project workflow. Boot the unmodified clone, launch and exit a stock game, verify saves, then power off.
3. On the Mac, identify replacement media with diskutil list and diskutil info. Do not rely on volume name. Disconnect original media.
4. Run python3 package.py prepare /path/to/replacement /path/to/libemu_pocketforge.so /host/new-private-bundle. Run python3 package.py verify /host/new-private-bundle. Keep this bundle private.
5. Review the additive preview and original hashes. The kit does not contain a physical activation writer. Stop here until the maintainer approves the exact target and reviewed activation procedure.

## Physical test after approved activation
- Boot replacement SD. If boot fails, power off and revert to stock media.
- Open FC/NES and find PocketForge. If absent, record scanner failure; do not modify firmware.
- Launch once. Record whether the PF-000 screen and heartbeat appear. If rejected, stop; do not bypass authentication or stub unknown vendor functions.
- Press A and observe the indicator. Press B once; if shutdown is unsupported use the stock exit menu.
- Verify return to launcher and stock game launch/exit. Record any crash, hang, graphics corruption or save regression.
- USB keyboard testing is a separate gate; no keyboard support claim from static drivers or QEMU.
- Collect frontend logs if available. diagnostics.sh requires an authorized shell and is not launched automatically.

## Recovery
Power off before removing media. Use original SD only as a stock reference, never as a write target. On the replacement card, restore the original registry bytes from the verified private bundle and remove only the two known added files after verifying their hashes. If state is ambiguous, stop and restore the full replacement image instead. Verify original hashes and repeat stock boot/game/save checks. No NOR operations.

## Evidence template
Commit / CI run:
Replacement media identity / capacity:
Stock clone boot and game baseline:
Registry and candidate hashes:
PocketForge visible / launch:
Heartbeat / A input / B exit:
Stock regression:
Logs available:
Rollback verified:
USB keyboard (separate):
Failure details / photos:
Outcome: PASS / FAIL / BLOCKED per gate, not overall support claim.
