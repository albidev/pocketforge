# Gateway handoff
Follow AGENTS.md. C01/C02: verify USB serial and power; C03/C04: provider and service contract; C05: Hermes read-only adapter; C07/C08/C09: UI, budgets and security. Do not mark parent tasks complete.

Host test: compile gateway/protocol.c and test_protocol.c with C11 warnings and sanitizers. Add fragmentation, reconnect and malformed frame tests. ESP-IDF build: use 5.3.x, set-target esp32s3, resolve and review dependency lock, inspect partition and size. Verify USB Serial/JTAG driver and console separation; no physical compatibility claim.

Next provider slice: inspect exact MicroLink 2.3.0 source and license, configure WiFi locally, call microlink_init/start only after network ready, expose connected state without leaking keys. Test disposable restricted identity before production. Outbound TCP only to explicitly provisioned service IDs, bounded request/response, cancellation and timeouts. TLS certificate verification at application layer; no arbitrary URL or command execution. Hermes endpoint and auth contract must be confirmed, not guessed. Test mock service first. No public listeners, routes or OTA. Verify hotspot reconnect and power. Revoke test identity after use.

No firmware build or hardware test has been completed in this environment.
