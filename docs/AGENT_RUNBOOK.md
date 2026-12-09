# Autonomous engineering runbook

## Start every session
1. Read root AGENTS.md, ROADMAP.md, docs/PROJECT_STATE.md and docs/EXECUTION_QUEUE.md.
2. Inspect git status, current branch, recent commits, relevant source and tests. Do not overwrite another contributor's changes.
3. Read the selected track roadmap and WIRING.md; inspect open issues/PRs if accessible. Claim one bounded task in a branch/PR or issue comment when available. Do not duplicate active work.
4. Run relevant baseline tests; record failures before editing. If tools or hardware are unavailable, record the limitation and select an unblocked host task.

## HC1600 hardware gate
Read [physical lab handoff](HC1600_HARDWARE_LAB.md) and [experiment ledger](HC1600_EXPERIMENTS.md) before native, HAL, firmware, USB or deployment work. Distinguish Q25 from the local content-mode builds. No more Bliksem writes or repeated forced boots; no powered card swaps. Keep unrelated host work moving. Record exact artifact hashes, boot stage and one controlled variable per physical experiment. Only resume after maintainer-approved stable replacement-media baseline. No integrity bypass or original SD/NOR writes.

## Execution loop
Select the first ready queue item (or explicit maintainer task). Verify dependencies at the required contract or implementation level. Write a short implementation plan and acceptance tests. Implement the smallest complete slice, add positive/negative tests, run checks, inspect diff and update docs/state. Open a PR if permitted; never assume merge permission. Continue to the next independent ready item only when the current slice is tested or explicitly blocked. Stop on conflicting edits, security-sensitive changes, destructive operations, or missing approval. Do not wait for routine implementation decisions.

## Commands (current repository)
```sh
python3 -m venv .venv
. .venv/bin/activate
python -m pip install -e .
python -m unittest discover -s tests -v
pf --help
make test-graphics test-launcher
make test-catalog PYTHON=python   # PFC1 golden + malformed tests (Python >= 3.11)
# SDL2 and pkg-config required:
make desktop
./build/graphics-desktop
# Optional local catalog argument, never commit it:
# ./build/graphics-desktop /path/to/games.pfc
docker build -t pocketforge-mips:dev toolchain
docker run --rm -v "$PWD:/work" -w /work pocketforge-mips:dev make test-native test-probe
```
Check Dockerfile and Makefile before use. CI jobs and the required-check list are in [CI.md](CI.md) (`make check`, `make test-sanitize`, `make test-sdk-mipsel`). Do not report unrun checks as passing.

## Engineering rules
Python host tools: standard library first, deterministic outputs, explicit errors, safe paths. C runtime: C11, -Wall -Wextra -Werror, explicit ownership, bounded buffers, checked arithmetic and I/O; no shell interpolation. Keep SDL2 in desktop adapter, not core. Prefer synthetic fixtures, no personal catalog or vendor binaries. Preserve PFC1 compatibility; version breaking changes. UI English, 640x480, D-pad/A/B, minimal pixel icons, right-aligned counts, no console photos. Unknown hardware state must be explicit.

## Completion and handoff
A slice is complete only with acceptance evidence, tests and docs. A parent roadmap task remains open until all its gates pass. Update PROJECT_STATE.md and EXECUTION_QUEUE.md with status, commit/PR, exact checks and results, known failures, next ready slice. Use this report:
- Task ID / scope / contract versions
- Changed files and rationale
- Tests run and results; tests not run and why
- Hardware evidence or pending
- Risks, compatibility, rollback
- Next task and blockers
Do not invent logs or mark a physical gate passed from simulator results. No release publishing, merging, hardware writes or secret provisioning without authorization.

## UI design contract

All UI work must follow [UI / UX Design Guidelines](UI_DESIGN.md). Read it before modifying screens, rendering, navigation, typography or shared widgets. Apply its UI acceptance checks before handoff.
