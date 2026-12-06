# PocketForge

**Play. Build. Hack.**

An open-source gaming and computing platform for Linux handhelds.

PocketForge extends retro handhelds with native applications and developer tools without sacrificing their gaming capabilities.

## Principles

- Gaming first, not gaming only.
- Offline-first; no mandatory AI or network services.
- Preserve gaming compatibility and measure performance regressions.
- Hardware-agnostic interfaces, device-specific adapters.
- No mandatory internal flash modification.
- Reproducible builds and reversible deployment.

## Status

Experimental, pre-alpha. Initial target: HiChip HC1600 / MIPS32r2 little-endian R36S-family clone (XB-6 card label). Static firmware checks have passed; physical TreeFrogUI boot and native execution are pending. Standard RK3326 R36S devices are not yet supported.

## Architecture

Initially integrate with TreeFrogUI and PicoArch on stock Linux. Add a native SDK, host CLI and application lifecycle manager before considering a custom kernel. Gaming and native applications should coexist on one SD card in the eventual product.

See [architecture](docs/ARCHITECTURE.md), [roadmap](ROADMAP.md) and [agent guidance](AGENTS.md).

## Upstream projects

- [TreeFrogUI](https://github.com/tzubertowski/TreeFrogUI)
- [r36sx-hclinux](https://github.com/ozkaoz/r36sx-hclinux)
- [r36sx_disasm](https://github.com/Witali/r36sx_disasm)

No commercial ROMs, proprietary BIOS images or firmware dumps are distributed here. Upstream licensing must be reviewed before redistribution.

*Your handheld. Your games. Your code.*

## AI-assisted development

Start with [AGENTS.md](AGENTS.md), then [project state](docs/PROJECT_STATE.md), [execution queue](docs/EXECUTION_QUEUE.md) and [agent runbook](docs/AGENT_RUNBOOK.md). The queue contains bounded tasks with dependencies and validation gates. Agents must distinguish host tests from physical validation.
