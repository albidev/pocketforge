# PF-CONNECTED-001 R2.2a — local ESP32 status

Base `fd5476b6` (R2.1c5c). R2.1c6 physical consolidation is separately under review in PR #78, and display standby investigation #79 is open. Do not overwrite that documentation branch. R2.2a is a bounded partial prerequisite to C03/C07, not acceptance of C02–C09 or W08.

## Scope

Wi-Fi and Tailscale entries open a common read-only status view; A explicitly samples the owner-connected development board, B returns to the selected menu item. Entering the page does not perform I/O. Remote Services and Security remain unavailable in this adapter; desktop behavior and all five USB diagnostics pages remain unchanged. No background polling, configuration, pairing, credentials, addresses, remote endpoint operations, network connection from R36S or general-purpose payload interface. Do not use this experiment as a remote command transport.

One fixed local firmware status request after the existing unique candidate, cached/live descriptor, node and CDC interface checks. A dirty receive preflight remains a bounded receive-only preparation action; explicit A again is required. No command resend or retry. Accept only the exact existing firmware reply, four consistent combinations of three flags: association, IP, Tailnet. The view reports board telemetry, not independent Internet reachability or device authentication. Unknown stays unknown on malformed replies, I/O failure, unavailable target or cleanup failure. No raw reply or identifiers displayed. Clear sample on entry, back, refresh and core reset; a successful sample is labelled last sample, not continuous live status.

## Tests and gates

Synthetic parser positive/negative cases, no stale values on parse failure, ordinary file / ambiguous / absent device rejection, UI navigation and frame parity in host/MIPS CI. No positive USB hardware result claimed. The existing physical LED baseline remains unchanged. No ESP32 firmware update required. Before console deployment require passing CI, actual stock libc audit, confirmed approved replacement media, explicit target approval and rollback. Never write original SD or NOR. Verify status against direct Mac read-only observation, disconnected refresh, B/reset and no effect on existing LED/gaming behavior. Existing reliability and power-management gates remain open.

Project State and Execution Queue consolidation deferred until PR #78 is merged to avoid conflicting edits. No tests independently run in this editing session; CI pending.
