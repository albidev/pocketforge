# Launcher saved lists (Q22)

## Ownership and availability

A caller that supplies a validated PFC1 catalog, a Q09a gaming store and a zero-initialized
`pf_launcher_saved_list` enables Favorites and Recent in Platforms. Each launcher owns the use
of its scratch until detached. Allocate scratch on the heap or statically. Its largest field
is 1,000 record indices (4,000 bytes), alongside the row count and validity flag. The
SDK allocates nothing per frame. The search match buffer is independent and optional.

The desktop adapter supplies scratch after loading an explicit gaming root (OK, EMPTY or
FALLBACK). A missing or unreadable root leaves the legacy Platforms layout in place.
The two new `pf_screen` values append to the existing enum. Trace names are `favorites` and
`recent`. A zero-based `saved_index` of zero also represents an empty list.

## Identity, bounds and errors

The store determines row order and supplies every identity. Favorites are in bytewise ID order
(up to 1,000). Recent is in descending successful-play sequence order (up to 100). A lookup
compares the complete Q07 root, system and relative path, including case. The default root
ID is `main`. On duplicate PFC1 paths the first exact record wins. A title never resolves an ID.

Entry and refresh validate the whole store, then stream the catalog at most once. Binary
lookup uses the store's sorted favorites or a temporary permutation of at most 100 history
rows. The resulting row-to-record table includes a missing sentinel. A draw visits only the
visible page. Drawing and opening a resolved row recheck its readable title, path and exact
identity. A stale record cannot open another game's Details.

An unmatched ID remains a row labeled MISSING with its stored path. A on a missing Recent row
leaves it in place. A on a missing favorite asks for confirmation. B cancels. A second A
refreshes and checks the confirmed ID is still present and missing, removes it through
`pf_gs_set_favorite`, then marks the store dirty only on success. A changed identity or a
rediscovered game cancels the operation. An unreadable resolved record disables Details.
The confirmation footer labels B as CANCEL. The shared `pf_footer_actions` widget takes the
same arguments as `pf_footer` with a B label before the optional reason. Both action labels
are NUL-terminated display strings. Layout and surface clipping follow the standard footer.
The widget returns no status. The existing `pf_footer` supplies BACK as the default B label.

An invalid store or catalog read failure during resolution shows LIST UNAVAILABLE and
disables row actions. No new store status codes or disk formats are defined.
The app reports persistence errors through `gaming_save_status`; the list displays that status.

## Refresh and return

Install the current store and scratch pointers (or NULL on detach), call
`pf_launcher_gaming_changed` before the next draw/input, then release any old memory.
The new scratch may be freshly zeroed. Platforms retains the selected platform or tool when
the links move. Removing a focused Favorites or Recent link selects the first platform.
If the catalog is temporarily detached, Gaming shows Mode. After the catalog returns,
A opens the platform that had focus before the store and scratch changed.
The launcher holds the focused saved-list ID independently of scratch and uses it to find the
same game in the replacement store, falling back to the old slot clamped to the new list.
Call it also after an in-place external store change. While a saved list is open this
refreshes immediately and cancels pending removal. While Details is open it preserves the
existing notification contract. B or stale-Details recovery rebuilds the saved parent,
then focuses the same ID wherever it moved. If the ID left the list, use its old slot
clamped to the last row. An empty list resets focus to zero.

After replacing a catalog, clear `indexed` for the platform counts. After changing the catalog
or ROM root while viewing a saved list, also notify before drawing to refresh missing entries.
Clearing `indexed` alone refreshes the list on the next input. Catalog refresh cancels a
pending removal. The launcher retains no borrowed store strings. It never writes the catalog
or ROMs, and visiting a list or Details never records a play.

## Evidence and open work

Host tests cover synthetic lookup, removal, history order, restart and navigation. The queue
records frame hashes, mutation results, host timings and cross-test status. Device storage
mapping, physical performance, launch outcomes from an emulator (Q24), and notification-free
store change detection (Q23) remain outside this interface.
