# ESP32 security release gate

Status: NOT production ready. A successful development CI is not evidence of encrypted storage or a working TLS handshake.

## Development hardware validation
Use an isolated test tailnet and disposable Wi-Fi credentials. No production tokens. Do not enable flash encryption, secure boot, or burn eFuses without explicit owner approval. Do not expose a public endpoint.

## Production blockers
- Review and test a dedicated protected partition layout and provisioning build. Default CI does not exercise the protected compile-time branch.
- Establish owner-controlled key and CA installation, verify encrypted NVS initialization and flash protection on the physical board. No plaintext key artifacts in CI or source control.
- Sanitize legacy flash before production migration; logical NVS deletion is not physical sanitization.
- Protect Wi-Fi credentials at rest and in transit. The development CFG PASS command is plaintext over USB; do not use it for production credentials.
- Validate AES-GCM and HMAC interoperability against firmware, tampering, replay, timeout and reboot behavior.
- Validate TLS positive and negative certificate/hostname/time cases, bounded MicroLink calls and memory usage.
- Verify actual Hermes API and authentication separately. TLS_VERIFIED is reachability, not application health.
- Run full gaming regression and physical USB integration before merge.

No release claim until these gates are evidenced. Hardware development testing is a separate milestone, not production approval.
