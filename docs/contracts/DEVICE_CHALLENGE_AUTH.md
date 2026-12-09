# Device challenge authentication

Protected provisioning currently assumes a trusted physical USB peer. A nonce supplied by an unauthenticated peer is not sufficient to establish device identity or prevent chosen-IV reuse.

## Required protocol revision
- Client generates 32 fresh bytes using a cryptographic RNG; abort if unavailable.
- Client requests a device challenge bound to those bytes.
- Device generates its own 32-byte nonce and authenticates both nonces using a dedicated device proof key derived from the device-specific provisioning key with domain separation.
- Client verifies the proof in constant time before encrypting any credential. Reject missing, malformed, stale or mismatched proof; never downgrade to the legacy challenge.
- Bind both nonces to the encrypted envelope; derive the AEAD IV from the authenticated transcript using a separately domain-separated derivation.
- Use one-shot challenge state, expiry, and clear keys on cancellation or failure.
- Keep command and response sizes within the serial framing limits; split proof retrieval if necessary.
- Update native and Python clients together. Clock authentication remains a separate domain.
- Test independent vectors, wrong key, replayed proof, modified client/device nonce, entropy failure and no credential transmission before proof verification.

A symmetric proof authenticates possession of a device-specific secret, not physical hardware identity or resistance to a live relay. Keys must not be shared across devices.

This is a protocol design gate, not an implemented security claim. Development hardware testing uses disposable credentials only.
