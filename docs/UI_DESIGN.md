# PocketForge UI / UX Design Guidelines

## Product identity
Play. Build. Hack. Gaming first, not gaming only. Minimal native retro-tech, offline-first. English UI. No console photographs, decorative cover art requirements, web UI dependencies or mandatory animations. Preserve the existing launcher identity.

## Display and layout
- Logical canvas: 640 x 480, 4:3. Desktop scaling must preserve aspect ratio.
- Reference home: 24 px outer margin, header y=20–68, content y=80–425, footer divider y=430, controls y=441–465.
- Home: 2 x 2 cards, 286 x 154 px, 20 px horizontal gap, 19 px vertical gap. Gaming first and initially focused; Applications, Developer, Connected follow.
- Platform browser: seven rows per page, 592 x 38 px, 42 px pitch; name and small category icon left, complete ROM count right-aligned with consistent inset. Keep long names and counts from overlapping.
- List headers: title left (scale 3); the screen's total ROM count is right-aligned at
  x=604, the same right edge as row counts. Tools-row summaries (`ALL PLATFORMS`,
  `ALL TITLES`, active query/filter) use that right edge too, capped at 21 cells.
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
- Gaming: Home > Platforms > Games > Details > Play. Dynamic counts, English-first within platform, platform search and language filter on the game list; favorites/history remain separate navigable views when implemented. No fake metadata or counts. Preserve saves.

### Global gaming search and page controls (Q08c)
Platforms has a first `SEARCH ALL GAMES` tools row. Focus enters on the first real
platform; UP reaches the tools row. A or Y opens `SEARCH ALL GAMES`, reusing the
Q08a virtual keyboard and 32-character ASCII query limit across the full catalog.
The language toggle hides other-language entries but preserves unknown ranks.

DONE or B opens `ALL GAMES`, mixed in catalog order. The first row is
`SEARCH AND FILTER`; game rows show the title and platform subtitle. The header
shows `N OF M ROMS`; no matches shows `NO MATCHING TITLES`. A on a result opens
that game's Details (Q09b; owner decision 2026-12-07, replacing the Q08c/Q08d hop
through its platform Games list). The footer offers `A DETAILS` on a readable result
and shows it disabled with `UNREADABLE ENTRY` otherwise. B from Details returns to
Global Results with the same saved query, filter, result and page. B from
Global Results returns to Platforms focused on `SEARCH ALL GAMES` and clears the
global query/filter.
Per-platform Q08a search behavior is unchanged.

Y on Platforms or Global Results opens global search; Y on platform Games opens
that platform's search. Y on Home, Mode and either keyboard does nothing. Desktop
Y maps to PF_SEARCH. SDL controller `SDL_CONTROLLER_BUTTON_Y` uses SDL's
positional button name; this does not assert an HC1600 physical mapping.

L1/R1 move one page on Platforms, Games and Global Results, clamping at both
ends and retaining the row slot where possible. LEFT/RIGHT keep their existing
page behavior. List hints read `L1 R1 PAGE  Y SEARCH  B BACK`, with `PAGE X OF Y`.
A token-colored track and thumb appear only for multiple pages at x=608 on the
right edge; 592×38 rows remain unchanged. Filtered later pages prefix the hints
with `FILTERED UP TO SEARCH/FILTER`; all hints remain within the content margins.
List titles fit 47 cells from x=34 (ending at x=598), leaving space before the
8-pixel thumb at x=606. The track uses border/gaming tokens and does not overlap text.

Global search needs a caller-owned match buffer with capacity for the catalog.
Without it or with insufficient capacity, the tools row explains the disabled
search and A and Y do nothing. The catalog stays read-only. Details checks Play availability
against the caller-selected emulator map.

### Gaming search and language filter (Q08a)
The Games screen begins with a reachable `SEARCH AND FILTER` tools row followed by the current platform's games. The tools row uses the same list-row geometry; its muted summary is `ALL TITLES`, the quoted query, `NO OTHER LANG`, or the query and filter joined by two spaces. Counts cover the filtered set while retaining the platform total (`N OF M ROMS`). The D-pad virtual-keyboard screen has a 592×38 query field in list slot 0, four rows of ten 55×38 keys at 59-pixel pitch in slots 1–4, SPACE/DELETE/CLEAR/DONE wide keys in slot 5, and a 592×38 language row in slot 6. The character rows are `ABCDEFGHIJ`, `KLMNOPQRST`, `UVWXYZ0123`, and `456789.-'&`. Focus is visible through a 2-pixel gaming-accent outline versus an unfocused 1-pixel border, not color alone. A accepts the focused key/action; B keeps the query/filter and returns one level. D-pad navigation clamps at the keyboard edges; the language row ignores left/right and returns to the action covering the remembered character column. Matching is ASCII case-insensitive substring matching, preserves catalog order, and leaves unknown-language records visible when other languages are hidden. Search/filter state is scoped to one platform and clears on return to Platforms; no catalog records are modified. The portable core uses caller-provided match-index storage; if absent or too small, search is disabled with an explanation and the unfiltered list remains usable. Unreadable records remain visible when the query is empty but do not match a non-empty query. Non-ASCII title bytes do not fold to ASCII keyboard characters; diacritic folding remains open. Region/clone filtering awaits Q08b metadata. Physical-key typing is not included in Q08a.
Search queries are ASCII-only and capped at exactly 32 characters (`PF_LAUNCHER_QUERY_MAX`); the field remains NUL-terminated. SPACE is enabled only after a non-space query byte. Its disabled reasons distinguish the 32-character limit, a leading space and a repeated space. When filters are active on later list pages, the paging hint tells users to move up to SEARCH AND FILTER. Identical key sequences are not a frame-equivalence guarantee across this deeper back stack: for example, `AAUABDBBA` and `AAUABBDB` can end on different Home/Platforms selections than the pre-search stack. Frames remain byte-identical for equivalent logical screen states.
### Game details (Q09b)

Selecting a game row, or a global result, opens Details; B returns to that parent
list as it was on entry (route, query, filter, and for Games the platform), rebuilt
from the current catalog. Focus goes to the row Details came from while it still holds
the bound record, else the first row with the bound game's identity, else the first
readable row. Details is bound on entry to its record's identity: the Q07 ID (ROM
root, system, path), or ROM root, system and path when no Q07 ID exists. While
the record keeps that identity, Details shows and acts on it whatever happens to the
parent list. A stale record returns to the parent on the next action, which is consumed,
except when the configured Play row explains the change as described below.
The title uses scale 3 when it fits and
ellipsis within the content width otherwise; unsupported UTF-8 glyphs use the
visible fallback box. Show PLATFORM and the catalog FILE basename, plus
LANGUAGE and REGION as UNKNOWN with `NO DEVICE METADATA`; rank is not evidence.
CORE shows the configured PFEM core, `STANDALONE` for a mapped frontend without a core,
or `NOT CONFIGURED` when the game has no mapping.

FAVORITE and PLAY are focusable rows. Focus starts on FAVORITE only when its
store and game ID are usable, otherwise on PLAY. UP/DOWN clamp between the two.
A row is readable when its title and path both read (Games rows also need a record of
the platform). Lists, footers and A share that check: an unreadable row shows
`A DETAILS` disabled with `UNREADABLE ENTRY`.
The focused row supplies the footer A label/reason; disabled favorite states
explain missing configuration, unsupported ID, full storage or unavailable
state on the row, and A on a disabled row changes nothing. Game IDs with CR or
LF are valid Q07 identities that the Q09a store cannot hold: `ID NOT SUPPORTED`.
PLAY is enabled when the same readable record has a Q07 ID, its system has an entry in the
attached emulator map and no launch is pending. The row and focused footer explain disabled
states with `NO EMULATOR MAP`, `NO EMULATOR FOR <SYSTEM>`, `NO STABLE GAME ID` or
`LAUNCH IN PROGRESS`. With a discovered emulator registry (Q31) a blocked game names the cause,
for example `EMULATOR NOT INSTALLED`, `CORE NOT INSTALLED` or `FORMAT NOT SUPPORTED`; the full
list is in the Play contract. With a map attached and Play focused, a changed record shows
`GAME ENTRY CHANGED` while the catalog is present. A latches the reason. Navigation recovers
the parent. The last completed request shows `LAST PLAY SUCCESS`, `LAST PLAY FAILED` or
`LAST PLAY CANCELLED` only on the matching game's Details. Save failures remain visible as
`FAVORITES NOT SAVED (<STATUS>)`. FAVORITE never becomes more available than it was
on entry. With a configured store and a supported game ID,
FAVORITE shows `FAVORITES UNAVAILABLE` until re-entry if the store failed Q09a
validation on entry, was replaced, or changed through an outside gaming-state API call.
For a configured store with an unsupported ID, `ID NOT SUPPORTED` takes precedence
even after a revision change. Details compares the store revision even when two API calls
between frames restore the original count and membership. Its own successful toggle refreshes the
snapshot so FAVORITE can be used again in the same visit. Callers report store
replacement or direct field edits with `pf_launcher_gaming_changed()` before the next
input or draw and before freeing a replaced store. `FAVORITES FULL` blocks only adding: at full
capacity a favorite can still be removed.
Re-entering Details clears the last favorite action error. Details uses only the
Q09a in-memory gaming store. The desktop persists a successful favorite or history edit.
Device metadata and physical emulator handoff remain open. [Host Play protocol](contracts/PLAY.md)

### Favorites and Recent (Q22)

Platforms groups SEARCH ALL GAMES, FAVORITES and RECENT above the first platform when a gaming
store and list scratch are attached. All three tools span platforms. Entry still focuses the
first real platform. From Arcade, UP reaches Recent, then Favorites, then Search. Without a
configured store the existing Search and platform rows keep their positions.

A opens the saved list focused on its first entry. The header counts stored entries, including
missing ones, aligned with the Platforms count edge at x=604. Use the mixed-results title and
platform subtitle, seven rows per page, the shared page indicator and ellipsis. NO FAVORITES
and NO RECENT GAMES distinguish the two empty states. A missing row uses its stored relative
path and a MISSING subtitle. The footer explains GAME MISSING. Favorites offers REMOVE with
an explicit second A to confirm. B cancels. Recent leaves missing history in place.
An unavailable saved list omits the header count because its size is unknown, while a valid
empty list shows zero.

UP/DOWN move by one row. LEFT/RIGHT and L1/R1 page. Y starts the existing empty, catalog-wide
search when its match buffer is available. The keyboard and results then follow their normal
back route to Search All Games. A on a readable row opens Details. B from Details returns to
its saved list and identity, or its nearest remaining slot after removal. B from either saved
list returns focus to its Platforms link. See [Launcher saved lists](contracts/LAUNCHER_LISTS.md).

- Applications: registry > app details > launch; show incompatible or missing capabilities.
- Developer: diagnostics, build/deploy status, explicit safety gates; no destructive shortcuts.
- Connected: actual connection state, optional services, pairing and disconnect; clear offline state.
- Shared: loading, empty, error, unavailable and confirmation states; consistent back stack and footer.

### Applications list and Details (Q15b)

Home > Applications uses the blue Applications accent. With an attached index, show
`APPLICATIONS` at x=24, y=82 and `N APPS` at x=604, y=88, right-aligned. Each of seven
592×38 rows at 42 px pitch shows the manifest name at x=34, ellipsized to 34 scale-2 cells.
An invalid manifest uses its directory. The state shares the header's right edge. Display
`OK`, `DISABLED`, `INCOMPATIBLE`, `INVALID`, `ID MISMATCH` or `DUPLICATE` as text. A bar
marks focus. UP/DOWN move by one. L1/R1 or LEFT/RIGHT page with clamping and slot retention.
The blue thumb, `PAGE X OF Y` and `L1 R1 PAGE  B BACK` use the shared list geometry.
A opens Details even for an invalid manifest. B returns to the Applications Home card.

A valid empty index shows `0 APPS` and `NO APPLICATIONS`. An I/O error, invalid index or
future version shows its index-specific message at x=34, y=144 and disables Details.
The legacy Mode screen remains the destination when the caller has selected no index.

Details uses the name or directory as its scale-3 title, ellipsized to 32 cells. At y=114,
142, 170 and 198 show ID, VERSION, ENTRYPOINT and STATE with scale-2 values at x=180 (35 cells).
At y=225 explain the PFA1 reason. Required capabilities follow at y=281 in bit order, three
columns at x=24, 224 and 424, with 26 px line spacing. Use the actual capability names, `NONE`
for a valid empty declaration, and `UNKNOWN` for fields lost to an invalid manifest.
Unsupported glyphs use the shared visible fallback. The last row and footer mute LAUNCH and
explain `APP LAUNCH NOT IMPLEMENTED`. A leaves Details in place. B restores the directory's
list row and page. Y has no action on these screens. [Registry contract](contracts/APP_REGISTRY.md)

The shared list widgets accept an optional mode accent for the thumb and custom paging hint
text. Their gaming wrappers retain the existing mappings. `pf_list_page_move` returns the
destination index for a signed page direction, clamping the input and preserving the slot up to
the last row. An empty list returns zero. The count and index are 32-bit unsigned integers.

### Experimental desktop Connected settings (PF-INTEGRATION-001)

With no explicitly selected gateway device, Connected retains the offline Mode screen and one B
returns Home. In the lab adapter, A opens the focused settings section; B returns from the section,
then to Home. Diagnostics distinguish unavailable telemetry from verified connectivity. TLS
reachability is not Hermes health. Input handling and rendering never perform serial I/O. Back
is available during a request; it leaves the view, not necessarily the device operation. Do not
log or screenshot Wi-Fi input, owner keys or pairing QR screens.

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


### Connected local status freshness (R2.2c3c foundation)

Optional presentation-only state on Wi-Fi Status, Wi-Fi Details and Tailscale Status: title left, phase right at scale 2, sample age right in the existing scale-1 hint line. Text labels WAITING, REFRESHING, LIVE, STALE, PAUSED; LIVE uses the existing brand token and valid data younger than 15 seconds. Other optional phases hide all cached local telemetry. Manual mode remains unchanged by default, A and B remain available, and navigation clears presentation state. No live polling enabled by the renderer; the adapter owns verified lifecycle, time and samples. Synthetic frame tests are not physical visual acceptance.
