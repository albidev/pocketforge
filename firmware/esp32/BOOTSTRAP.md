# Protected bootstrap contract

The compile-only protected CI image must not be flashed. First validate development firmware with disposable credentials.

Owner bootstrap material in encrypted default NVS namespace pf_bootstrap:
- auth_v1: 32 random bytes, HMAC key.
- aead_v1: independent 32 random bytes, AES key.
- service_ca_v1: owner-approved PEM CA chain including terminating NUL, maximum 8192 bytes.

Generate independent keys locally using an OS cryptographic RNG. Never commit keys, pass them as command arguments, or upload NVS images containing keys. Validate CA identity independently. bootstrap_manifest.py checks input shape and prints only the CA fingerprint; it does not install material.

Physical installation remains blocked pending owner approval of flash encryption mode, partition layout, secure boot policy and a reviewed local provisioning mechanism. No unauthenticated USB bootstrap command is permitted. Verify encrypted NVS initialization and key loading before provisioning Wi-Fi. Synchronize clock from the owner Mac after Wi-Fi provisioning. Use only disposable test credentials until hardware protection is verified.

## Offline factory image preparation

bootstrap_image.py invokes the ESP-IDF NVS partition generator encrypt command with an existing device-specific NVS key partition image. It creates a 0x5000-byte encrypted default NVS image, matching the protected layout. It does not generate device keys or flash anything. This is factory-only: replacing default NVS on an existing device destroys existing Wi-Fi and MicroLink state.

Run only on a trusted local machine with encrypted temporary storage: the generator requires a temporary plaintext CSV, and deleting it is not guaranteed physical sanitization. Keep key partition images offline and never upload them. The output is sensitive even though encrypted.

Actual installation and validation against ESP-IDF 5.3.3 and physical flash protection remain required before production approval. No flashing procedure is authorized by this document.
