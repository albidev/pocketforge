# Hermes gateway integration
Status: proposed; no live Hermes API contract verified.
The ESP32 provides a single fixed-destination TCP stream. PocketForge owns application authentication and TLS verification; WireGuard alone is not application authentication. Never send production tokens through an unverified endpoint.

## Connector boundary
Expose read-only status initially. Separate gateway detection, Tailnet status, TCP reachability, authenticated service status. Unknown is not healthy. No automatic remote actions. Use an injected service adapter and bounded polling outside gaming; cancel on navigation and disconnect.

## Acceptance gates
- Verify actual Hermes deployment API, hostname, port, authentication and response schema with maintainer.
- Use TLS with verified hostname and trusted CA, or a separately reviewed authenticated application protocol. Never disable verification.
- Test against synthetic service responses before connecting to production.
- No secrets in public repo, CI artifacts, serial logs or diagnostic output.
- Physical USB and Tailnet tests, credential storage review, gaming regression tests.
- Integrate with C04/C05/C07/C08/C09; do not mark parent tasks complete.

TCP probe success is not Hermes health. The initial diagnostics adapter deliberately reports service status as unknown.
