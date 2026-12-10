# PocketForge ESP32-S3 gateway (development RC1)

See [Development RC1](../../docs/ESP32_DEVELOPMENT_RC1.md) for the frozen baseline, CI artifact and physical bring-up gates. See [Security release gate](../../docs/ESP32_SECURITY_RELEASE_GATE.md) for production restrictions.

ESP-IDF 5.3.3 is used in CI, pinned by image digest. The ESP32-S3 component lock pins
MicroLink 2.3.0 and its registry component hash. From this directory:
```sh
idf.py set-target esp32s3
idf.py build
```

The development firmware includes USB discovery, Wi-Fi configuration and MicroLink integration. Physical operation is not yet verified. Development credentials are not protected at rest; use disposable credentials and an isolated test tailnet only. The protected firmware is compile-only, not authorized for flashing. No eFuse changes or public endpoints.

See the [integration handoff](../../docs/ESP32_INTEGRATION.md) for desktop opt-in, test evidence,
and the merge/release gates. ESP32-C3 is not a supported target in this baseline.

## Host setup CLI

`python gateway/setup_cli.py DEVICE --wifi-only` configures only Wi-Fi on a Development device; it leaves the existing service endpoint unchanged. Optional `PF_WIFI_SSID` and `PF_WIFI_PASSWORD` environment variables are read only in this mode; otherwise interactive prompts are used. Without the flag the original Wi-Fi and authorized service endpoint prompts remain. Keep credentials outside the repository and use the isolated lab policy above. Wi-Fi-only is not an isolation switch: firmware may initialize MicroLink after association. See [physical checkpoint](../../docs/ESP32_RC1_PHYSICAL_2026-12-10.md).
