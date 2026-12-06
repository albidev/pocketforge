# PocketForge UI / UX Design Guidelines

## Product identity
Play. Build. Hack. Gaming first, not gaming only. Minimal native retro-tech, offline-first. English UI. No console photographs, decorative cover art requirements, web UI dependencies or mandatory animations. Preserve the existing launcher identity.

## Display and layout
- Logical canvas: 640 x 480, 4:3. Desktop scaling must preserve aspect ratio.
- Reference home: 24 px outer margin, header y=20–68, content y=80–425, footer divider y=430, controls y=441–465.
- Home: 2 x 2 cards, 286 x 154 px, 20 px horizontal gap, 19 px vertical gap. Gaming first and initially focused; Applications, Developer, Connected follow.
- Platform browser: seven rows per page, 592 x 38 px, 42 px pitch; name and small category icon left, complete ROM count right-aligned with consistent inset. Keep long names and counts from overlapping.
- These coordinates describe the existing reference layout, not a requirement to duplicate every screen. New screens must preserve margins, hierarchy and footer conventions.

## Design tokens (existing palette)
| Token | RGB |
|---|---|
| Background | #101713 |
| Surface | #1A2420 |
| Focus surface | #20392B |
| Border | #34463B |
| Icon surface | #26372E |
| Primary text | #F1F5F2 |
| Secondary text | #91AA9A |
| Gaming / brand | #71F5A1 |
| Applications | #83BAFF |
| Developer | #C4A0FF |
| Connected | #F4C77C |

Tokens live in `sdk/include/pf_theme.h` (Q05); `make test-ui-tokens` checks them against this table. Centralize tokens in the shared C SDK under W02. Do not scatter new hard-coded colors across verticals. Use mode accents for identity and focus, not as the only indication of state. Error/warning tokens require contrast and visual review.

## Typography and icons
Current original 5x7 bitmap font is the baseline; scale 3 for major titles, 2 for labels and list rows, 1 for secondary compact hints where readable. Improve punctuation and Unicode fallback before changing typeface. Any replacement must be licensed, bundled offline, legible at native resolution and measured for memory cost. Use procedural pixel icons: arcade cabinet, handheld, controller, disc, terminal, grid and network. No downloaded console images. Never silently omit unsupported characters; implement a visible fallback.

## Navigation and interaction
D-pad moves focus; A selects/confirms; B returns one level. Desktop arrows, Enter/Z and Backspace/X map to the same actions. Escape exits desktop only. Left/right may page in vertical lists; show the mapping. Preserve parent selection on return. No touch, mouse, hover or network requirement. Every actionable control must be reachable; focus must remain visible; no dead-end screens. Disabled actions must explain why. Destructive operations require explicit confirmation. Never show Play as available before a working emulator adapter.

## Screen contracts
- Home: four modes, truthful backend status.
- Gaming: Home > Platforms > Games > Details > Play. Dynamic counts, English-first within platform, search/favorites/history as separate navigable views when implemented. No fake metadata or counts. Preserve saves.
- Applications: registry > app details > launch; show incompatible or missing capabilities.
- Developer: diagnostics, build/deploy status, explicit safety gates; no destructive shortcuts.
- Connected: actual connection state, optional services, pairing and disconnect; clear offline state.
- Shared: loading, empty, error, unavailable and confirmation states; consistent back stack and footer.

## Performance and accessibility
Keep renderer C portable and SDL2 confined to desktop adapter. Avoid per-frame heap allocations, unbounded caches and unnecessary redraws. Measure frame pacing and memory on real hardware before setting release performance claims. No background animation during games. Ensure readable contrast, focus cues beyond color, bounded text with ellipsis or fallback, and no clipped content at 640x480.

## Definition of done for UI changes
- Review at native 640x480 and scaled desktop resolution.
- Test D-pad navigation, boundaries, paging, back stack, empty and error states.
- Test long titles, missing glyphs, zero and large counts; right-align complete ROM count.
- Use synthetic catalog fixtures; no personal ROM data in screenshots committed to Git.
- Capture desktop evidence when available; label physical validation separately.
- Update this document for deliberate design changes; coordinate shared widgets with W02.
- No new UI framework, external artwork or major visual redesign without maintainer approval.

Current implementation is not yet a complete public design system: Q05 extracted text, theme, input actions and the header, footer and list widgets (`docs/GRAPHICS.md`); focus/back-stack APIs, loading/error/confirmation widgets and the other launcher routes remain. W02 owns extraction of reusable primitives, typography, widgets, focus and theme APIs. This document is the design contract for that work.
