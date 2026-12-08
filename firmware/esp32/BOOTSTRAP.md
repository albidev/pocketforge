# Protected bootstrap contract

The compile-only protected CI image must not be flashed. First validate development firmware with disposable credentials.

Owner bootstrap material in encrypted default NVS namespace pf_bootstrap:
- auth_v1: 32 random bytes, HMAC key.
- aead_v1: independent 32 random bytes, AES key.
- service_ca_v1: owner-approved PEM CA chain including terminating NUL, maximum 8192 bytes.

Generate independent keys locally using an OS cryptographic RNG. Never commit keys, pass them as command arguments, or upload NVS images containing keys. Validate CA identity independently. bootstrap_manifest.py checks input shape and prints only the CA fingerprint; it does not install material.

Physical installation remains blocked pending owner approval of flash encryption mode, partition layout, secure boot policy and a reviewed local provisioning mechanism. No unauthenticated USB bootstrap command is permitted. Verify encrypted NVS initialization and key loading before provisioning Wi-Fi. Synchronize clock from the owner Mac after Wi-Fi provisioning. Use only disposable test credentials until hardware protection is verified.

Do not mistake this contract for an implemented installer.
