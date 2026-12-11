# PF-CONNECTED-001 R2.2a — local ESP32 status

Base `fd5476b6` (R2.1c5c). R2.1c6 physical consolidation was merged in PR #78 (`39ffa025`), and display standby investigation #79 is open. R2.2a is a bounded partial prerequisite to C03/C07, not acceptance of C02–C09 or W08.

## Scope

Wi-Fi and Tailscale entries open a common read-only status view; A explicitly samples the owner-connected development board, B returns to the selected menu item. Entering the page does not perform I/O. Remote Services and Security remain unavailable in this adapter; desktop behavior and all five USB diagnostics pages remain unchanged. No background polling, configuration, pairing, credentials, addresses, remote endpoint operations, network connection from R36S or general-purpose payload interface. Do not use this experiment as a remote command transport.

One fixed local firmware status request after the existing unique candidate, cached/live descriptor, node and CDC interface checks. A dirty receive preflight remains a bounded receive-only preparation action; explicit A again is required. No command resend or retry. Accept only the exact existing firmware reply, four consistent combinations of three flags: association, IP, Tailnet. The view reports board telemetry, not independent Internet reachability or device authentication. Unknown stays unknown on malformed replies, I/O failure, unavailable target or cleanup failure. No raw reply or identifiers displayed. Clear sample on entry, back, refresh and core reset; a successful sample is labelled last sample, not continuous live status.

## Tests and gates

Synthetic parser positive/negative cases, no stale values on parse failure, ordinary file / ambiguous / absent device rejection, UI navigation and frame parity in host/MIPS CI. Positive USB hardware results are recorded below. The existing physical LED baseline remains unchanged. No ESP32 firmware update required. Before console deployment require passing CI, actual stock libc audit, confirmed approved replacement media, explicit target approval and rollback. Never write original SD or NOR. Verify status against direct Mac read-only observation, disconnected refresh, B/reset and no effect on existing LED/gaming behavior. Existing reliability and power-management gates remain open.



## Physical acceptance — 2026-12-11

PR #80 merged as `277a326c`; all 15 CI checks passed on `b955654`. Native launcher logs confirm host/MIPS status parser (4 valid, 13 invalid cases), synthetic USB rejection 4/4, LED preparation regression 17/17 and shared Connected UI regression. Maintainer cross-build and stock libc audit passed (43 versioned imports, 25 Libretro exports). Candidate SHA-256 `a30bd86d578e641a0598141a6e37d45d4c02396806d96624a788e24e407742b3`.

Physical photograph shows USB CANDIDATE PRESENT, GATEWAY RESPONSE AVAILABLE, WI-FI ASSOCIATION AVAILABLE, IP ACQUISITION AVAILABLE, TAILNET AVAILABLE, with LAST SAMPLE / A TO REFRESH and LOCAL STATUS ONLY. Maintainer additionally reports all seven regression checks PASS: access from Wi-Fi Networks and Tailscale, five consecutive successful refreshes, disconnected refresh without false online state, recovery after reconnect, LED Lab regression and B navigation. Combined acceptance: 12/12 for this scoped development sample.

The installed readback/rollback/eject transcript and independent contemporaneous Mac comparison were not supplied. Board-reported status does not establish independent network reachability, authenticated device identity or network access from the console. Full soak, power management (#79), gaming/save/lifecycle and authorization gates remain open. No new firmware flash, configuration, pairing or remote functionality is authorized by this acceptance.

Next: retain the read-only status baseline; review the existing local status UX and authorization boundaries, and verify offline behavior without introducing credential handling or remote capabilities. Continue standby and gaming regression independently.
