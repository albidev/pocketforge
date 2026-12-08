# ESP32 security release gate

Status: development hardware candidate only, NOT production ready.

## Verified software baseline
At 6474c1d6, general CI #678 and ESP32 gateway #295 passed. Coverage includes protected firmware compilation, host AES-GCM/HMAC and TLS tests, bootstrap image generation, native client/firmware envelope interoperability, MIPS QEMU crypto, secure SDL compilation, worker ownership/zeroization and owner key decoding. These are not physical-device or interactive SDL end-to-end results.

## Development hardware validation
Use an isolated test tailnet and disposable Wi-Fi credentials. No production tokens or public endpoint. Use the ordinary development firmware first. Do not flash a protected image, enable flash encryption or secure boot, or burn eFuses without explicit owner approval.
1. Record board identity, USB enumeration and existing flash layout; preserve recoverability.
2. Build/flash development firmware only after confirming the target and backup strategy.
3. Verify HELLO, Wi-Fi scan, disposable provisioning, reboot, pairing, network status and reconnect from Mac.
4. Verify R36S USB host enumeration, serial permissions, transport and gaming regression.
5. Verify private service connectivity; do not treat TLS_VERIFIED as Hermes application health.

## Production blockers (remain open)
- Install device-specific keys and CA through an owner-controlled process; verify encrypted NVS and flash protection on hardware. Protected CI uses development-mode flash encryption, not a production security configuration.
- Sanitize legacy flash before migration; logical NVS deletion is not physical sanitization.
- Authenticate the device before trusting provisioning challenges; current encrypted provisioning assumes a trusted physical USB peer. Owner keys must never be reused across untrusted devices.
- Define authorization for profile/service mutations and raw TCP commands; protected Wi-Fi provisioning alone does not authorize all serial operations.
- Validate clock bootstrap, challenge entropy, replay, timeout, reboot and bounded MicroLink calls on hardware.
- Validate actual Hermes API and authentication separately.
- Verify physical R36S runtime integration and full gaming regression before merge.

No production release claim. No irreversible provisioning operations are authorized by this document.
