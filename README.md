<div align="center">

<img src="assets/logo.svg" width="120" alt="PocketForge logo">

# PocketForge

### Play. Build. Hack.

**An open-source gaming and computing platform for Linux handhelds.**

Turn a retro gaming handheld into a pocket-sized platform for native applications, development and hardware experimentation — without giving up the games.

[![License](https://img.shields.io/badge/license-Apache--2.0-blue)](LICENSE)
[![CI](https://github.com/albidev/pocketforge/actions/workflows/ci.yml/badge.svg)](https://github.com/albidev/pocketforge/actions/workflows/ci.yml)
![Status](https://img.shields.io/badge/status-pre--alpha-orange)
![Platform](https://img.shields.io/badge/platform-Linux-333333)
![Core](https://img.shields.io/badge/core-C11-blue)
![Tooling](https://img.shields.io/badge/tooling-Python-blue)
![Offline](https://img.shields.io/badge/design-offline--first-success)

[Vision](#vision) · [Capabilities](#capabilities) · [Architecture](#architecture) · [Development](#development) · [Roadmap](#roadmap)

</div>

## Vision

Retro handhelds are small, affordable Linux computers with a display, physical controls and portable power. Why limit them to emulation?

PocketForge aims to make these devices programmable, extensible and useful beyond gaming. The goal is a unified experience where games, native applications, developer utilities and optional connected tools coexist on a single SD card.

Gaming is not an afterthought. Existing games, saves, controls and performance are part of the compatibility contract.

## Capabilities

| Mode | Product direction |
| --- | --- |
| **Gaming** | Browse game libraries, search across platforms, manage metadata, favorites and play history, and return seamlessly from emulators. |
| **Applications** | Run native utilities and community-built applications through a shared SDK and application lifecycle. |
| **Developer** | Inspect firmware, build native software, simulate the handheld on a desktop and deploy changes reversibly. |
| **Connected** | Explore optional USB peripherals, networking, hardware diagnostics and authorized security research in controlled environments. |

These are product directions, not a list of released features.

### Hardware experimentation

External microcontrollers such as the ESP32-S3 are an exploratory expansion direction for PocketForge. A modular peripheral architecture could complement the handheld with dedicated I/O and wireless capabilities while the Linux device provides the interface and orchestration.

Peripheral protocols, hardware integration and security tooling are not yet claimed as supported features. Security research should be performed only on systems and devices you own or are authorized to test.

## Current status

> **Experimental / pre-alpha.** PocketForge is under active development. Host and emulator validation do not establish physical device compatibility.

| Component | Evidence |
| --- | --- |
| Firmware inspection and board fingerprinting | Host-tested against local stock data |
| Native MIPS hello-world | QEMU-tested |
| Launcher and shared UI SDK | Host and QEMU tested; desktop UI visually exercised |
| ROM catalog, platform browsing and search | Host and QEMU tested |
| Offline metadata pipeline | Host-tested |
| Storage primitives | Host and QEMU tested |
| Application manifest validation | Host-tested |
| Runtime lifecycle | Portable coordinator tested with fake adapters |
| Deployment and rollback | Host-directory transaction tested |
| Transport and trust policy | Mock transport tested; no real network integration |
| Physical boot, native I/O and emulator handoff | Pending physical validation |

A private local catalog containing 10,437 candidate ROM paths across 14 systems has been exercised on the host. This is not a count of verified unique games, and the catalog is not distributed.

See [project state](docs/PROJECT_STATE.md) for detailed evidence, limitations and open validation gates.

## Hardware compatibility

| Device / platform | Status |
| --- | --- |
| R36S-family clone, HiChip HC1600, MIPS32r2 little-endian | Initial research target; physical support unverified |
| Standard R36S, Rockchip RK3326 | Not yet supported |
| Other Linux handhelds | Future adapter candidates |
| Desktop SDL2 | Development and simulation backend |

The initial device has an XB-6 SD card label; this is not a confirmed PCB identifier. CPU/ABI, RAM, framebuffer, input and USB behavior still require live validation.

See [HC1600 firmware findings](docs/HC1600_FIRMWARE_FINDINGS.md).

## Architecture

PocketForge starts with stock Linux rather than requiring a replacement operating system.

```mermaid
flowchart TD
    UI["Unified launcher"]
    UI --> G["Gaming"]
    UI --> A["Applications"]
    UI --> D["Developer"]
    UI --> C["Connected"]
    G --> R["Portable SDK / runtime"]
    A --> R
    D --> R
    C --> R
    R --> H["Hardware abstraction and adapters"]
    H --> S["Stock Linux / frontend"]
    H --> E["Desktop SDL2"]
    H -.-> P["Future peripherals"]
```

*Target architecture: some layers are currently contracts or test implementations rather than production adapters.*

The portable C core separates UI, catalog, storage and lifecycle logic from device-specific interfaces. Python host tooling handles firmware inspection, catalog compilation, validation and deployment preparation. SDL2 provides a desktop development backend.

The initial integration route uses TreeFrogUI and PicoArch; a stock Libretro adapter is also being investigated. A custom kernel is optional research, not a prerequisite.

Read the [architecture](docs/ARCHITECTURE.md) and [graphics SDK](docs/GRAPHICS.md).

## Development

Clone the repository and inspect the host tooling:

```sh
git clone https://github.com/albidev/pocketforge.git
cd pocketforge
make check
```

The project also provides dedicated validation targets:

```sh
make test-catalog
make test-sanitize
make test-sdk-mipsel
make toolchain-verify
make toolchain-repro
```

Targets have different host and cross-toolchain prerequisites; consult [CI](docs/CI.md) and [toolchain documentation](docs/TOOLCHAIN.md) before running them.

### Repository layout

| Path | Purpose |
| --- | --- |
| `src/pocketforge/` | Python host CLI, firmware intelligence, catalogs and deployment |
| `sdk/` | Portable C SDK, UI and shared runtime primitives |
| `apps/` | Native probes and desktop graphics demo |
| `boards/` | Board profiles and hardware evidence |
| `toolchain/` | Pinned cross-compilation environment |
| `tests/` | Automated tests and synthetic fixtures |
| `docs/` | Architecture, contracts, roadmaps and engineering guidance |

### Engineering principles

- Gaming first, not gaming only.
- Offline-first, with no mandatory network or AI services.
- Portable interfaces and device-specific adapters.
- Reproducible builds and reversible deployment.
- Preserve saves and measure gaming performance regressions.
- Never write internal NOR or the original SD card.
- Keep host, QEMU and physical validation evidence distinct.

## Roadmap

| Milestone | Planned scope |
| --- | --- |
| v0.1 | Native foundation and physical ABI validation |
| v0.2 | SDK and hardware abstraction |
| v0.3 | Gaming-first unified launcher |
| v0.4 | Application and developer lifecycle |
| v0.5 | Optional connected services |
| v0.6 | Isolated experimental custom Linux |
| v1.0 | Stable integrated platform |

Milestones are proposed scopes, not release dates or completed gates.

Explore the [master roadmap](ROADMAP.md) and detailed tracks: [Gaming](docs/roadmaps/GAMING.md), [Applications](docs/roadmaps/APPLICATIONS.md), [Developer](docs/roadmaps/DEVELOPER.md), [Connected](docs/roadmaps/CONNECTED.md) and [Wiring](docs/roadmaps/WIRING.md).

## Contributing

Contributions to portable software, device research, documentation and reproducible tests are welcome. Start with the engineering instructions and select a bounded task with explicit acceptance criteria.

PocketForge supports AI-assisted development through documented contracts, dependency-aware tasks and review gates. Agents and human contributors follow the same evidence and safety requirements.

- [AGENTS.md](AGENTS.md) — engineering rules and reading order.
- [Project state](docs/PROJECT_STATE.md) — current evidence and known gaps.
- [Execution queue](docs/EXECUTION_QUEUE.md) — implementation tasks and dependencies.
- [Agent runbook](docs/AGENT_RUNBOOK.md) — development and review workflow.
- [UI design guidelines](docs/UI_DESIGN.md) — handheld interface conventions.

Use synthetic fixtures and never commit proprietary firmware, commercial ROMs, BIOS images, private catalogs or credentials. Physical replacement SD operations require explicit approval and a verified target.

## License and project policies

Original PocketForge contributions are licensed under [Apache License 2.0](LICENSE), subject to third-party rights. See [NOTICE](NOTICE) and [third-party notices](THIRD_PARTY_NOTICES.md) for attribution and the outstanding provenance audit.

[Contributing](CONTRIBUTING.md) · [Security](SECURITY.md) · [Code of conduct](CODE_OF_CONDUCT.md) · [Support](SUPPORT.md) · [Changelog](CHANGELOG.md) · [Citation](CITATION.cff)

## Upstream projects

PocketForge builds on the work of the handheld Linux and emulation communities.

- [TreeFrogUI](https://github.com/tzubertowski/TreeFrogUI)
- [r36sx-hclinux](https://github.com/ozkaoz/r36sx-hclinux)
- [r36sx_disasm](https://github.com/Witali/r36sx_disasm)

No commercial ROMs, proprietary BIOS images or firmware dumps are distributed here. Upstream licensing must be reviewed before redistribution.

---

<div align="center">

**Your handheld. Your games. Your code.**

Play. Build. Hack.

</div>
