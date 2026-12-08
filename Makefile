CROSS_CC ?= mipsel-linux-gnu-gcc
READELF ?= mipsel-linux-gnu-readelf
QEMU ?= qemu-mipsel
# qemu-user reads QEMU_CPU: emulate the 74Kf, the closest QEMU model to the device's
# reported 74Kc core (FPU presence on the device is unverified; see docs/TOOLCHAIN.md).
export QEMU_CPU ?= 74Kf
.PHONY: native inspect-native test-native
native:
	mkdir -p build
	$(CROSS_CC) -march=mips32r2 -mabi=32 -EL -mhard-float -static -Os -Wall -Wextra -Werror apps/hello-world/main.c -o build/hello-mipsel
inspect-native: native
	$(READELF) -h -A -l build/hello-mipsel
test-native: native
	$(QEMU) build/hello-mipsel

.PHONY: probe inspect-probe test-probe
probe:
	mkdir -p build
	$(CROSS_CC) -march=mips32r2 -mabi=32 -EL -msoft-float -mno-abicalls -fno-pic -nostdlib -static -Wl,-e,_start -Wl,--build-id=none apps/hello-world/probe.S -o build/probe-mipsel
inspect-probe: probe
	$(READELF) -h -A -l build/probe-mipsel
test-probe: probe
	$(QEMU) build/probe-mipsel

HOST_CC ?= cc
UI_SRC = sdk/src/graphics.c sdk/src/text.c sdk/src/widgets.c
QR_SRC = sdk/src/qr.c sdk/vendor/qrcodegen/qrcodegen.c
GRAPHICS_SRC = $(UI_SRC) $(QR_SRC) sdk/src/keyboard.c sdk/src/connected.c sdk/src/launcher.c sdk/src/catalog.c
GATEWAY_DIR = firmware/esp32/gateway
GATEWAY_SRC = $(addprefix $(GATEWAY_DIR)/,native_client.c serial_transport.c wifi_scan.c provision.c wifi_adapter.c io_worker.c network_status.c profile_client.c pairing.c service_client.c service_profiles.c)
GRAPHICS_FLAGS = -std=c11 -Wall -Wextra -Werror -Isdk/include
.PHONY: desktop test-graphics
ifeq ($(PF_SECURE_CLIENT),1)
GATEWAY_SRC += $(GATEWAY_DIR)/secure_provision.c
GATEWAY_CRYPTO_FLAGS = -DPF_SECURE_CLIENT
GATEWAY_CRYPTO_LIBS = -lmbedcrypto
endif
desktop:
	mkdir -p build
	$(HOST_CC) $(GRAPHICS_FLAGS) $$(pkg-config --cflags sdl2) -pthread $(GATEWAY_CRYPTO_FLAGS) -I$(GATEWAY_DIR) $(GRAPHICS_SRC) $(GATEWAY_SRC) apps/graphics-demo/desktop.c -o build/graphics-desktop $$(pkg-config --libs sdl2) $(GATEWAY_CRYPTO_LIBS)
test-graphics:
	mkdir -p build
	$(HOST_CC) $(GRAPHICS_FLAGS) $(GRAPHICS_SRC) tests/graphics_test.c -o build/graphics-test
	./build/graphics-test
	$(HOST_CC) $(GRAPHICS_FLAGS) sdk/src/graphics.c $(QR_SRC) tests/qr_test.c -o build/qr-test
	./build/qr-test

.PHONY: test-launcher launcher-snap test-launcher-e2e test-search-fixture
test-search-fixture:
	$(PYTHON) tests/fixtures/launcher/search_generate.py --check

test-launcher: launcher-snap test-search-fixture
	mkdir -p build
	$(HOST_CC) $(GRAPHICS_FLAGS) $(GRAPHICS_SRC) tests/launcher_test.c -o build/launcher-test
	./build/launcher-test tests/fixtures
	$(HOST_CC) $(GRAPHICS_FLAGS) $(UI_SRC) tests/ui_test.c -o build/ui-test
	./build/ui-test
	$(HOST_CC) $(GRAPHICS_FLAGS) $(UI_SRC) sdk/src/keyboard.c tests/keyboard_test.c -o build/keyboard-test
	./build/keyboard-test
# Portable-core renderer to PPM; review tool and e2e oracle (no SDL).
launcher-snap:
	mkdir -p build
	$(HOST_CC) $(GRAPHICS_FLAGS) $(GRAPHICS_SRC) tests/tools/launcher_snap.c -o build/launcher-snap
# GUI-free checks of the e2e oracle logic (false-pass guards); part of `check`.
.PHONY: test-e2e-oracle
test-e2e-oracle: launcher-snap
	$(PYTHON) -m unittest discover -s tests -p test_e2e_trace.py
# Design tokens match docs/UI_DESIGN.md; no color literals outside pf_theme.h.
.PHONY: test-ui-tokens
test-ui-tokens:
	$(PYTHON) -m unittest discover -s tests -p test_ui_tokens.py
# Real SDL app driven by cua-driver (macOS GUI session only; not in `check`).
test-launcher-e2e: desktop launcher-snap
	$(PYTHON) tests/e2e/launcher_cua.py $(E2E_ARGS)

# PFC1 contract: C reader against committed golden fixtures + malformed mutations,
# then Python golden/compiler tests (PYTHON must be >= 3.11).
PYTHON ?= python3
CATALOG_FIXTURES = tests/fixtures/catalog
STORAGE_FIXTURES = tests/fixtures/storage
.PHONY: test-catalog test-catalog-c test-catalog-python test-storage test-storage-c test-storage-python
test-catalog: test-catalog-c test-catalog-python
test-catalog-c:
	mkdir -p build
	$(HOST_CC) $(GRAPHICS_FLAGS) sdk/src/catalog.c tests/catalog_test.c -o build/catalog-test
	./build/catalog-test $(CATALOG_FIXTURES) build/catalog-case.pfc
test-catalog-python:
	PYTHONPATH=src $(PYTHON) $(CATALOG_FIXTURES)/generate.py --check
	PYTHONPATH=src $(PYTHON) -m unittest discover -s tests -p 'test_catalog.py' -v

test-storage: test-storage-c test-storage-python
test-storage-c:
	mkdir -p build
	$(HOST_CC) $(GRAPHICS_FLAGS) sdk/src/storage.c tests/storage_test.c -o build/storage-test
	./build/storage-test $(STORAGE_FIXTURES)
test-storage-python:
	PYTHONPATH=src $(PYTHON) -m unittest discover -s tests -p 'test_storage*.py' -v

# Q06 app-manifest contract: deterministic fixtures + stdlib validator tests.
.PHONY: test-manifest
test-manifest:
	$(PYTHON) tests/fixtures/manifest/generate.py --check
	PYTHONPATH=src $(PYTHON) -m unittest discover -s tests -p 'test_manifest.py' -v

# Q13 host-only deploy transaction: generated synthetic fixtures + dry-run/apply/recovery tests.
.PHONY: test-deploy
test-deploy:
	$(PYTHON) tests/fixtures/deploy/generate.py --check
	PYTHONPATH=src $(PYTHON) -m unittest discover -s tests -p 'test_deploy.py' -v

# Portable-core gate: the same C SDK tests cross-built for the MIPS32r2 LE
# hard-float target and executed under qemu-user. QEMU evidence only; it is
# not physical hardware validation.
CROSS_FLAGS = -march=mips32r2 -mabi=32 -EL -mhard-float -static
.PHONY: test-sdk-mipsel
test-sdk-mipsel:
	mkdir -p build
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) $(GRAPHICS_SRC) tests/graphics_test.c -o build/graphics-test-mipsel
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) $(GRAPHICS_SRC) tests/launcher_test.c -o build/launcher-test-mipsel
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) sdk/src/catalog.c tests/catalog_test.c -o build/catalog-test-mipsel
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) $(UI_SRC) tests/ui_test.c -o build/ui-test-mipsel
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) sdk/src/storage.c tests/storage_test.c -o build/storage-test-mipsel
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) sdk/src/runtime.c tests/runtime_test.c -o build/runtime-test-mipsel
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) sdk/src/transport.c tests/transport_test.c -o build/transport-test-mipsel
	$(QEMU) build/graphics-test-mipsel
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) sdk/src/graphics.c $(QR_SRC) tests/qr_test.c -o build/qr-test-mipsel
	$(QEMU) build/qr-test-mipsel
	$(QEMU) build/launcher-test-mipsel tests/fixtures
	$(QEMU) build/catalog-test-mipsel $(CATALOG_FIXTURES) build/catalog-case-mipsel.pfc
	$(QEMU) build/ui-test-mipsel
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) $(UI_SRC) sdk/src/keyboard.c tests/keyboard_test.c -o build/keyboard-test-mipsel
	$(QEMU) build/keyboard-test-mipsel
	$(QEMU) build/storage-test-mipsel $(STORAGE_FIXTURES)
	$(QEMU) build/runtime-test-mipsel tests/fixtures
	$(QEMU) build/transport-test-mipsel tests/fixtures

# Host C tests under AddressSanitizer + UndefinedBehaviorSanitizer (clang or gcc).
SANITIZE_FLAGS = -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -g
.PHONY: test-sanitize
test-sanitize: test-search-fixture
	mkdir -p build
	$(HOST_CC) $(GRAPHICS_FLAGS) $(SANITIZE_FLAGS) $(GRAPHICS_SRC) tests/graphics_test.c -o build/graphics-test-san
	$(HOST_CC) $(GRAPHICS_FLAGS) $(SANITIZE_FLAGS) $(GRAPHICS_SRC) tests/launcher_test.c -o build/launcher-test-san
	$(HOST_CC) $(GRAPHICS_FLAGS) $(SANITIZE_FLAGS) sdk/src/catalog.c tests/catalog_test.c -o build/catalog-test-san
	$(HOST_CC) $(GRAPHICS_FLAGS) $(SANITIZE_FLAGS) sdk/src/storage.c tests/storage_test.c -o build/storage-test-san
	$(HOST_CC) $(GRAPHICS_FLAGS) $(SANITIZE_FLAGS) sdk/src/runtime.c tests/runtime_test.c -o build/runtime-test-san
	$(HOST_CC) $(GRAPHICS_FLAGS) $(SANITIZE_FLAGS) sdk/src/transport.c tests/transport_test.c -o build/transport-test-san
	./build/graphics-test-san
	./build/launcher-test-san tests/fixtures
	$(HOST_CC) $(GRAPHICS_FLAGS) $(SANITIZE_FLAGS) $(UI_SRC) tests/ui_test.c -o build/ui-test-san
	./build/ui-test-san
	./build/catalog-test-san $(CATALOG_FIXTURES) build/catalog-case-san.pfc
	./build/storage-test-san $(STORAGE_FIXTURES)
	./build/runtime-test-san tests/fixtures
	./build/transport-test-san tests/fixtures

# Q10 portable foreground lifecycle and resource lease tests.
.PHONY: test-runtime
test-runtime:
	mkdir -p build
	$(HOST_CC) $(GRAPHICS_FLAGS) sdk/src/runtime.c tests/runtime_test.c -o build/runtime-test
	./build/runtime-test tests/fixtures

# Q16 portable mock transport and trust-policy contract tests.
.PHONY: test-transport
test-transport:
	mkdir -p build
	$(HOST_CC) $(GRAPHICS_FLAGS) sdk/src/transport.c tests/transport_test.c -o build/transport-test
	./build/transport-test tests/fixtures

# Q08b offline metadata provider contract: synthetic provider fixtures + validator/build tests.
.PHONY: test-metadata
test-metadata:
	$(PYTHON) tests/fixtures/metadata/generate.py --check
	PYTHONPATH=src $(PYTHON) -m unittest discover -s tests -p 'test_metadata.py' -v

# Required host checks (CI job "c-host"); see docs/CI.md.
.PHONY: check
check: test-graphics test-launcher test-catalog test-storage test-runtime test-transport test-e2e-oracle test-ui-tokens test-manifest test-deploy test-metadata

# Toolchain identity and clean-build repeatability; run inside the toolchain image
# (see docs/TOOLCHAIN.md). CI job "mipsel-qemu" runs both.
.PHONY: toolchain-verify toolchain-repro
toolchain-verify:
	sh toolchain/verify.sh check toolchain/versions.lock
toolchain-repro:
	sh toolchain/repro.sh
