# ESP32 Tailnet gateway — experimental proposal

Target: XIAO ESP32-S3 (reported 8 MB flash / 8 MB PSRAM; verify board on arrival). HC1600 MIPS host remains offline-first. Integrate with C01–C09, not a replacement for existing gates.

## Architecture
USB CDC serial (candidate, stock driver unverified) carries bounded application RPC. ESP32 owns Wi-Fi, Tailnet identity and outbound connections. Evaluate MicroLink (https://github.com/CamM2325/microlink) as an independent, untrusted candidate; pin a reviewed revision and audit license, authentication, key storage, TLS, DERP and outbound TCP APIs before integration. No public listener, exit node, generic subnet routing or arbitrary host proxy. Use explicit service allowlist and least-privilege Tailnet policy. No credentials in repository or logs.

## PFG1 discovery protocol
ASCII lines, LF terminated, maximum 128 bytes excluding LF. Host sends HELLO 1 or STATUS. Replies: OK 1, STATUS OFFLINE, STATUS ONLINE, ERR VERSION, ERR COMMAND, ERR FRAME. ONLINE means verified network provider state, never merely Wi-Fi association. One outstanding request; timeout and reconnect handled by host. Reject nonprintable bytes and discard oversized frames until LF. No remote execution or provisioning in v1. USB is a local trust boundary; discovery exposes no secrets.

## Gates
1. Host: protocol parser tests; no device claims.
2. Mac + ESP: verify board, flash/PSRAM, build pinned ESP-IDF and reviewed upstream; measure flash, heap and reconnect behavior. Use disposable restricted Tailnet identity; revoke after test.
3. Verify outbound HTTPS to an explicitly authorized test service on Mac mini; validate certificate and repeat via iPhone hotspot. No production Hermes credentials until review.
4. HC1600: confirm CDC ACM or other supported serial transport, USB power, hotplug and clean gaming return on approved replacement SD. No NOR writes.
5. Implement service-specific RPC, bounded streaming, cancellation, credential provisioning and D-pad UI only after gates. Pause network work during games; measure power and memory.

The initial firmware-independent parser is a discovery scaffold, not a VPN implementation. No ESP-IDF build or hardware validation implied.
