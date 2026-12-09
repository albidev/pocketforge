# Credential Vault contract

Status: proposed implementation contract, not a security certification.

## Trust boundaries

- R36S UI and USB host are not trusted secret storage.
- ESP32-S3 owns Wi-Fi credentials, MicroLink identity and service credentials.
- Service profiles contain opaque credential references only.
- USB physical access is not authentication. Never expose a credential read/export command.
- TLS must authenticate the configured hostname independently of the Tailnet IPv4 destination before sending any application credential.

## Storage

Use ESP-IDF supported encrypted NVS with a hardware-backed key protection scheme supported by the exact board and IDF release. Verify partition layout, key provisioning and MicroLink storage behavior before enabling production storage. Development plaintext NVS is explicitly insecure; refuse production credential writes when encryption cannot be verified. Do not silently downgrade.

No eFuse burns, secure boot activation, flash encryption activation or irreversible provisioning without explicit owner approval and a documented recovery plan.

Existing config_v1/config_v2 may contain plaintext Wi-Fi passwords. Migration must not claim secure deletion merely because an NVS key was erased. Require a documented flash sanitization and reprovisioning procedure, including backups and MicroLink identity implications.

## API

- status: unavailable / development-insecure / protected
- put: bounded reference and credential, explicit provisioning authorization
- delete: explicit authorization, no automatic retry
- use: internal-only credential access, scoped to a verified service and TLS session
- no list of secret values, no export, no logging
- clear temporary buffers and reject unknown outcomes until reconciliation

Provisioning transport is a separate security gate: raw USB commands alone are insufficient for production secrets. Define authenticated provisioning and session expiry before enabling writes.

## Acceptance gates

1. Host mock tests: invalid references, capacity, failure injection, no plaintext fallback.
2. ESP32 build with supported partition and encryption configuration.
3. Hardware verification of encryption status, reboot persistence, interrupted writes and recovery.
4. Confirm no secrets in logs, diagnostics, QR snapshots or serial responses.
5. Verify TLS hostname, trust roots, clock validity and negative certificate cases before service authentication.
6. Verify owner-approved provisioning and recovery on the actual XIAO ESP32-S3.

Until these gates pass, do not enable authenticated Hermes requests or claim production credential protection.

## Envelope transport

The staged encrypted envelope is limited to 272 bytes, including the 16-byte authentication tag. USB chunks carry at most 32 bytes and must arrive in order. The frame assembler is not yet connected to the firmware dispatcher; production provisioning remains disabled.
