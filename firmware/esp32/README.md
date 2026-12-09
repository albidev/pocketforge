# PocketForge ESP32-S3 gateway (development RC1)

See [Development RC1](../../docs/ESP32_DEVELOPMENT_RC1.md) for the frozen baseline, CI artifact and physical bring-up gates. See [Security release gate](../../docs/ESP32_SECURITY_RELEASE_GATE.md) for production restrictions.

ESP-IDF 5.3.3 is used in CI. From this directory:
```sh
idf.py set-target esp32s3
idf.py build
```

The development firmware includes USB discovery, Wi-Fi configuration and MicroLink integration. Physical operation is not yet verified. Development credentials are not protected at rest; use disposable credentials and an isolated test tailnet only. The protected firmware is compile-only, not authorized for flashing. No eFuse changes or public endpoints.
