# ESP32-S3 discovery firmware (experimental)
ESP-IDF 5.3.x recommended. From this directory:
```sh
idf.py set-target esp32s3
idf.py build
```
This is a USB Serial/JTAG discovery image only. MicroLink dependency is a candidate pin, not audited or connected. Build has not been executed. Do not treat it as a VPN gateway. Verify the USB console/log channel does not contaminate protocol frames. No secrets required. Do not flash until build and board checks pass.

Upstream README reviewed: outbound TCP, interactive login, NVS persistence, IPv4 only, no Tailscale SSH/MagicDNS server, max 64 peers. NVS keys are unencrypted by default. Review exact component source and dependency lock before enabling networking. Use restricted disposable identity, no inbound listeners, no routes, certificate verification enabled. Do not disable key expiry merely for convenience.
