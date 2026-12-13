CROSS_CC ?= mipsel-linux-gnu-gcc
READELF ?= mipsel-linux-gnu-readelf
QEMU ?= qemu-mipsel
QEMU_LD_PREFIX ?= /usr/mipsel-linux-gnu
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
# In-memory ID and favorite routines; no filesystem calls (portable launcher core).
GS_CORE_SRC = sdk/src/storage_id.c sdk/src/gaming_state_core.c
# Persistence: atomic writes, slots, realpath/lstat. Apps link it; the launcher does not.
GS_FS_SRC = sdk/src/storage.c sdk/src/gaming_state.c
LAUNCHER_CORE = sdk/src/launcher.c sdk/src/launcher_saved.c sdk/src/launcher_view.c sdk/src/play.c
LAUNCHER_CORE += sdk/src/launcher_apps.c
QR_SRC = sdk/src/qr.c sdk/vendor/qrcodegen/qrcodegen.c
CONNECTED_SRC = sdk/src/connected.c sdk/src/keyboard.c $(QR_SRC)
LAUNCHER_SRC = $(UI_SRC) $(LAUNCHER_CORE) $(CONNECTED_SRC) sdk/src/catalog.c $(GS_CORE_SRC)
LAUNCHER_SRC += sdk/src/emulator.c sdk/src/registry.c sdk/src/gaming_registry.c
GRAPHICS_SRC = $(LAUNCHER_SRC) $(GS_FS_SRC)
# Q30 Gaming Runtime: portable registry/save path/session, then the host POSIX backend.
GAMING_RUNTIME_SRC = sdk/src/gaming_registry.c sdk/src/emulator_meta.c \
	sdk/src/save_path.c sdk/src/game_session.c
GAMING_POSIX_SRC = sdk/src/save_posix.c sdk/src/game_posix.c
GAMING_CHILD = build/gaming/fake-game-emulator
GATEWAY_DIR = firmware/esp32/gateway
GATEWAY_SRC = $(addprefix $(GATEWAY_DIR)/,native_client.c serial_transport.c wifi_scan.c \
	provision.c wifi_adapter.c io_worker.c network_status.c profile_client.c pairing.c \
	service_client.c service_profiles.c)
DESKTOP_GATEWAY = apps/graphics-demo/desktop_gateway.c $(GATEWAY_SRC)
GRAPHICS_FLAGS = -std=c11 -Wall -Wextra -Werror -Isdk/include
# The launcher links without the persistence sources. No portable object imports a file
# call, except that catalog.o may import the read-only stdio of the catalog reader. nm cannot
# see the mode, so catalog.c must hold the token fopen exactly once, as fopen(path,"rb").
FILE_CALLS := fopen|freopen|fdopen|tmpfile|fread|fwrite|fseek|fseeko|ftell|ftello|fgetc
FILE_CALLS := $(FILE_CALLS)|getc|fgets|fputc|putc|fputs|fprintf|vfprintf|fscanf|fflush
FILE_CALLS := $(FILE_CALLS)|fclose|open|openat|read|write|close|lseek|stat|lstat|fstat
FILE_CALLS := $(FILE_CALLS)|fsync|mkstemp|realpath|rename|mkdir|unlink|remove|ftruncate
FILE_CALLS := $(FILE_CALLS)|opendir|readdir|closedir
FILE_SYMBOLS = '(^|[ _])($(FILE_CALLS))(@|$$)'
CATALOG_READ_SYMBOLS = '(^|[ _])(fopen|fread|fseek|ftell|fgetc|fclose)(@|$$)'
PLAY_SRC = $(GRAPHICS_SRC) sdk/src/runtime.c sdk/src/process_posix.c
# GRAPHICS_SRC already links gaming_registry.c through LAUNCHER_SRC (Q31 Play reasons).
GAMING_SESSION_SRC = $(filter-out sdk/src/gaming_registry.c,$(GAMING_RUNTIME_SRC))
PLAY_SRC += $(GAMING_SESSION_SRC) $(GAMING_POSIX_SRC)
PLAY_SRC += apps/graphics-demo/desktop_play.c tests/play_test.c
.PHONY: test-play
PLAY_DRIVER = $(PYTHON) tests/tools/play_fixture.py
PLAY_CHILD = build/play/fake-emulator
$(PLAY_CHILD): tests/tools/fake_emulator.c
	mkdir -p build/play
	$(HOST_CC) $(GRAPHICS_FLAGS) $< -o $@

test-play: $(PLAY_CHILD)
	mkdir -p build
	$(HOST_CC) $(GRAPHICS_FLAGS) -pthread $(PLAY_SRC) -o build/play-test
	PYTHONPATH=src $(PLAY_DRIVER) build/play-test $(PLAY_CHILD)
	PYTHONPATH=src $(PYTHON) -m unittest tests.test_emulator_meta

.PHONY: test-emulator-meta-vectors
test-emulator-meta-vectors:
	mkdir -p build
	$(PYTHON) tests/tools/generate_pfer_vectors.py --check
	$(HOST_CC) $(GRAPHICS_FLAGS) sdk/src/emulator_meta.c sdk/src/catalog.c \
		tests/emulator_meta_test.c -o build/emulator-meta-vectors
	./build/emulator-meta-vectors tests/fixtures/emulator/pfer_vectors.txt
	PYTHONPATH=src $(PYTHON) -m unittest tests.test_emulator_meta

.PHONY: test-saved-lists
test-saved-lists:
	mkdir -p build
	printf '%s\n' '#include "tests/tools/saved_seed.h"' | $(HOST_CC) $(GRAPHICS_FLAGS) \
		-x c -c -o build/saved-seed-include.o -
	$(HOST_CC) $(GRAPHICS_FLAGS) $(LAUNCHER_SRC) tests/saved_lists_test.c -o build/saved-lists
	./build/saved-lists tests/fixtures

.PHONY: test-launcher-portable
test-launcher-portable:
	mkdir -p build/launcher-portable-objs
	$(HOST_CC) $(GRAPHICS_FLAGS) $(LAUNCHER_SRC) tests/tools/launcher_snap.c \
		-o build/launcher-portable
	@for src in $(LAUNCHER_SRC); do \
		obj=build/launcher-portable-objs/$$(basename $$src .c).o; \
		$(HOST_CC) $(GRAPHICS_FLAGS) -c $$src -o $$obj || exit 1; \
		nm -u $$obj > $$obj.syms || { echo "launcher-portable: nm failed: $$obj"; exit 1; }; \
		allow='^$$'; \
		if [ "$$src" = sdk/src/catalog.c ]; then allow=$(CATALOG_READ_SYMBOLS); fi; \
		if grep -E $(FILE_SYMBOLS) $$obj.syms | grep -Ev "$$allow"; then \
			echo "launcher-portable: $$src imports file calls"; exit 1; fi; \
	done
	@if [ "$$(grep -ow fopen sdk/src/catalog.c | wc -l)" -ne 1 ] \
		|| [ "$$(grep -cF 'fopen(path,"rb")' sdk/src/catalog.c)" -ne 1 ]; then \
		echo "launcher-portable: catalog.c needs exactly one fopen(path,\"rb\")"; exit 1; fi
	@echo "launcher-portable: ok"
DESKTOP_APPS = apps/graphics-demo/desktop_apps.c
DESKTOP_SRC = $(DESKTOP_APPS) apps/graphics-demo/desktop.c apps/graphics-demo/desktop_play.c
DESKTOP_SRC += sdk/src/runtime.c sdk/src/process_posix.c $(GAMING_SESSION_SRC) $(GAMING_POSIX_SRC)
.PHONY: desktop test-graphics
ifeq ($(PF_SECURE_CLIENT),1)
GATEWAY_SRC += $(GATEWAY_DIR)/secure_provision.c
GATEWAY_CRYPTO_FLAGS = -DPF_SECURE_CLIENT $(MBEDTLS_CFLAGS)
GATEWAY_CRYPTO_LIBS = $(MBEDTLS_LDFLAGS) -lmbedcrypto
endif
GATEWAY_FLAGS = -I$(GATEWAY_DIR) $(GATEWAY_CRYPTO_FLAGS)
ifeq ($(shell uname -s),Linux)
GATEWAY_PTY_LIBS = -lutil
endif

.PHONY: test-desktop-gateway test-desktop-gateway-san
test-desktop-gateway-san: GATEWAY_TEST_FLAGS = $(SANITIZE_FLAGS)
test-desktop-gateway test-desktop-gateway-san:
	mkdir -p build
	$(HOST_CC) $(GRAPHICS_FLAGS) $(GATEWAY_FLAGS) $(GATEWAY_TEST_FLAGS) -pthread \
		$(LAUNCHER_SRC) $(DESKTOP_GATEWAY) tests/desktop_gateway_test.c -o build/$@ \
		$(GATEWAY_PTY_LIBS) $(GATEWAY_CRYPTO_LIBS)
	./build/$@

check: test-desktop-gateway
test-sanitize: test-desktop-gateway-san

desktop:
	mkdir -p build
	$(HOST_CC) $(GRAPHICS_FLAGS) $(GATEWAY_FLAGS) $$(pkg-config --cflags sdl2) $(GRAPHICS_SRC) \
		-pthread $(DESKTOP_SRC) $(DESKTOP_GATEWAY) -o build/graphics-desktop \
		$$(pkg-config --libs sdl2) $(GATEWAY_CRYPTO_LIBS)
	@nm build/graphics-desktop > build/graphics-desktop.syms
	@if grep pf_test_ build/graphics-desktop.syms; then exit 1; fi

.PHONY: test-desktop-play-trace test-desktop-play-trace-san
test-desktop-play-trace-san: TRACE_FLAGS = $(SANITIZE_FLAGS)
test-desktop-play-trace test-desktop-play-trace-san: $(PLAY_CHILD) $(GAMING_CHILD)
	mkdir -p build
	$(HOST_CC) $(GRAPHICS_FLAGS) $(TRACE_FLAGS) $$(pkg-config --cflags sdl2) \
		-Dmain=pf_test_desktop_main -DSDL_Init=pf_test_sdl_init \
		-DSDL_CreateRenderer=pf_test_renderer -DSDL_RenderPresent=pf_test_present \
		-DSDL_free=pf_test_free \
		-c apps/graphics-demo/desktop.c -o build/$@.o
	$(HOST_CC) $(GRAPHICS_FLAGS) $(TRACE_FLAGS) -Dpf_runtime_step=pf_test_step \
		-Dpf_launcher_play_finished=pf_test_play_finished \
		-Dclock_gettime=pf_test_clock_gettime \
		-c apps/graphics-demo/desktop_play.c -o build/$@-play.o
	$(HOST_CC) $(GRAPHICS_FLAGS) $(TRACE_FLAGS) -Dpf_runtime_step=pf_test_step \
		-c sdk/src/game_session.c -o build/$@-session.o
	$(HOST_CC) $(GRAPHICS_FLAGS) $(GATEWAY_FLAGS) $(TRACE_FLAGS) $$(pkg-config --cflags sdl2) -pthread \
		$(GRAPHICS_SRC) sdk/src/runtime.c sdk/src/process_posix.c build/$@.o \
		build/$@-play.o build/$@-session.o sdk/src/emulator_meta.c sdk/src/save_path.c \
		$(GAMING_POSIX_SRC) $(DESKTOP_APPS) $(DESKTOP_GATEWAY) tests/desktop_play_trace.c \
		-o build/$@ $$(pkg-config --libs sdl2) $(GATEWAY_CRYPTO_LIBS)
	PYTHONPATH=src $(PLAY_DRIVER) build/$@ $(PLAY_CHILD) $(GAMING_CHILD)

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
GAMING_STATE_FIXTURES = tests/fixtures/gaming_state
GAMING_STATE_SRC = $(GS_CORE_SRC) $(GS_FS_SRC) tests/gaming_state_test.c
GAMING_STATE_TEST = -DPF_GS_TEST_REVISION_SEED=-2 $(GAMING_STATE_SRC)
EMULATOR_FIXTURES = tests/fixtures/emulator
EMULATOR_SRC = sdk/src/emulator.c sdk/src/catalog.c sdk/src/storage_id.c tests/emulator_test.c
.PHONY: test-emulator test-emulator-frames test-emulator-frames-mipsel
SDL2_AVAILABLE := $(shell pkg-config --exists sdl2 2>/dev/null && echo yes)
.PHONY: test-desktop-frames
test-desktop-frames: FRAME_CC = $(HOST_CC)
test-desktop-frames:
	mkdir -p build
	@for opt in -O0 -O2 -Os; do \
		for src in $(DESKTOP_APPS) apps/graphics-demo/desktop.c apps/graphics-demo/desktop_play.c \
			apps/graphics-demo/desktop_gateway.c; do \
			$(FRAME_CC) $(GRAPHICS_FLAGS) $(GATEWAY_FLAGS) $$(pkg-config --cflags sdl2) $$opt \
				-Wframe-larger-than=4096 -c $$src -o build/$@.o || exit 1; \
		done; \
	done
	@echo "desktop-frames: 12 host compilations"

test-emulator-frames: FRAME_CC = $(HOST_CC)
test-emulator-frames-mipsel: FRAME_CC = $(CROSS_CC) $(CROSS_FLAGS)
test-emulator-frames test-emulator-frames-mipsel:
	mkdir -p build
	@for src in sdk/src/emulator.c tests/emulator_test.c; do \
		for opt in -O0 -O2 -Os; do \
			$(FRAME_CC) $(GRAPHICS_FLAGS) $$opt -Wframe-larger-than=4096 \
				-c $$src -o build/$@.o || exit 1; \
		done; \
	done

test-emulator: test-emulator-frames
	mkdir -p build
	$(HOST_CC) $(GRAPHICS_FLAGS) $(EMULATOR_SRC) -o build/emulator-test
	./build/emulator-test $(EMULATOR_FIXTURES)
	$(PYTHON) $(EMULATOR_FIXTURES)/generate.py --check
	PYTHONPATH=src $(PYTHON) -m unittest discover -s tests -p test_emulator.py -v

.PHONY: test-catalog test-catalog-c test-catalog-python test-storage test-storage-c
.PHONY: test-storage-python test-gaming-state test-gaming-state-c test-gaming-state-python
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
	$(HOST_CC) $(GRAPHICS_FLAGS) sdk/src/storage.c sdk/src/storage_id.c tests/storage_test.c \
		-o build/storage-test
	./build/storage-test $(STORAGE_FIXTURES)
test-storage-python:
	PYTHONPATH=src $(PYTHON) -m unittest discover -s tests -p 'test_storage*.py' -v

test-gaming-state: test-gaming-state-c test-gaming-state-python
test-gaming-state-c:
	mkdir -p build
	$(HOST_CC) $(GRAPHICS_FLAGS) $(GAMING_STATE_TEST) -o build/gaming-state-test
	./build/gaming-state-test $(GAMING_STATE_FIXTURES)
test-gaming-state-python:
	PYTHONPATH=src $(PYTHON) $(GAMING_STATE_FIXTURES)/generate.py --check
	PYTHONPATH=src $(PYTHON) -m unittest discover -s tests -p 'test_gaming_state.py' -v

APPS_READ_TEST = -DPF_DESKTOP_APPS_READ=pf_test_apps_read

.PHONY: test-desktop-gaming
test-desktop-gaming:
	mkdir -p build
	$(HOST_CC) $(GRAPHICS_FLAGS) $(GRAPHICS_SRC) $(APPS_READ_TEST) \
		$(DESKTOP_APPS) tests/desktop_gaming_test.c \
		-o build/desktop-gaming-test
	./build/desktop-gaming-test tests/fixtures
	PYTHONPATH=src $(PYTHON) tests/tools/apps_fixture.py build/desktop-gaming-test

# Q06 app-manifest contract: deterministic fixtures + stdlib validator tests.
.PHONY: test-manifest
test-manifest:
	$(PYTHON) tests/fixtures/manifest/generate.py --check
	PYTHONPATH=src $(PYTHON) -m unittest discover -s tests -p 'test_manifest.py' -v

REGISTRY_SRC = sdk/src/registry.c sdk/src/storage_id.c tests/registry_test.c
REGISTRY_FIXTURES = tests/fixtures/registry
.PHONY: test-registry
test-registry:
	mkdir -p build
	$(HOST_CC) $(GRAPHICS_FLAGS) $(REGISTRY_SRC) -o build/registry-test
	./build/registry-test $(REGISTRY_FIXTURES)
	$(PYTHON) $(REGISTRY_FIXTURES)/generate.py --check
	PYTHONPATH=src $(PYTHON) -m unittest discover -s tests -p 'test_registry*.py' -v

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
test-sdk-mipsel: test-emulator-frames-mipsel
	mkdir -p build
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) $(GRAPHICS_SRC) tests/graphics_test.c -o build/graphics-test-mipsel
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) $(GRAPHICS_SRC) tests/launcher_test.c -o build/launcher-test-mipsel
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) $(LAUNCHER_SRC) tests/tools/launcher_snap.c \
		-o build/launcher-portable-mipsel
	@# 32-bit stack frames of the launcher core, unoptimized and with inlining.
	@for opt in -O0 -O2 -Os; do \
		for src in $(LAUNCHER_CORE) sdk/src/widgets.c apps/graphics-demo/desktop_play.c \
			sdk/src/app.c apps/sample/sample.c; do \
			$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) $$opt -Wframe-larger-than=4096 \
				-c $$src -o build/launcher-frame-mipsel.o || exit 1; done; done
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) $(EMULATOR_SRC) -o build/emulator-test-mipsel
	$(QEMU) build/emulator-test-mipsel $(EMULATOR_FIXTURES)
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) sdk/src/catalog.c tests/catalog_test.c -o build/catalog-test-mipsel
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) $(UI_SRC) tests/ui_test.c -o build/ui-test-mipsel
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) sdk/src/storage.c sdk/src/storage_id.c \
		tests/storage_test.c -o build/storage-test-mipsel
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) $(GAMING_STATE_TEST) \
		-o build/gaming-state-test-mipsel
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) sdk/src/runtime.c tests/runtime_test.c -o build/runtime-test-mipsel
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) sdk/src/transport.c tests/transport_test.c -o build/transport-test-mipsel
	@for opt in -O0 -O2 -Os; do \
		$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) $$opt -Wframe-larger-than=4096 \
			-c sdk/src/process_posix.c -o build/process-frame-mipsel.o || exit 1; done
	mkdir -p build/process-mipsel
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) tests/tools/fake_child.c \
		-o build/process-mipsel/fake-child
	$(call build_process_test,$(CROSS_CC) $(CROSS_FLAGS),build/process-test-mipsel)
	@if $(QEMU) build/process-test-mipsel build/process-mipsel --probe-exec; then \
		$(QEMU) build/process-test-mipsel build/process-mipsel; else test $$? -eq 77; fi
	@for opt in -O0 -O2 -Os; do \
		$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) $$opt -Wframe-larger-than=4096 \
			-c sdk/src/registry.c -o build/registry-frame-mipsel.o || exit 1; done
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) $(REGISTRY_SRC) -o build/registry-test-mipsel
	$(QEMU) build/registry-test-mipsel $(REGISTRY_FIXTURES)
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) $(LAUNCHER_SRC) tests/saved_lists_test.c \
		-o build/saved-lists-mipsel
	$(QEMU) build/saved-lists-mipsel tests/fixtures
	$(QEMU) build/graphics-test-mipsel
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) sdk/src/graphics.c $(QR_SRC) tests/qr_test.c -o build/qr-test-mipsel
	$(QEMU) build/qr-test-mipsel
	$(QEMU) build/launcher-test-mipsel tests/fixtures
	$(QEMU) build/catalog-test-mipsel $(CATALOG_FIXTURES) build/catalog-case-mipsel.pfc
	$(QEMU) build/ui-test-mipsel
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) $(UI_SRC) sdk/src/keyboard.c tests/keyboard_test.c -o build/keyboard-test-mipsel
	$(QEMU) build/keyboard-test-mipsel
	$(QEMU) build/storage-test-mipsel $(STORAGE_FIXTURES)
	$(QEMU) build/gaming-state-test-mipsel $(GAMING_STATE_FIXTURES)
	$(QEMU) build/runtime-test-mipsel tests/fixtures
	$(QEMU) build/transport-test-mipsel tests/fixtures

# Host C tests under AddressSanitizer + UndefinedBehaviorSanitizer (clang or gcc).
SANITIZE_FLAGS = -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -g
.PHONY: test-sanitize
test-sanitize: test-search-fixture build/process/fake-child
	mkdir -p build
	$(HOST_CC) $(GRAPHICS_FLAGS) $(SANITIZE_FLAGS) $(GRAPHICS_SRC) tests/graphics_test.c -o build/graphics-test-san
	$(HOST_CC) $(GRAPHICS_FLAGS) $(SANITIZE_FLAGS) $(GRAPHICS_SRC) tests/launcher_test.c -o build/launcher-test-san
	$(HOST_CC) $(GRAPHICS_FLAGS) $(SANITIZE_FLAGS) sdk/src/catalog.c tests/catalog_test.c -o build/catalog-test-san
	$(HOST_CC) $(GRAPHICS_FLAGS) $(SANITIZE_FLAGS) sdk/src/storage.c sdk/src/storage_id.c \
		tests/storage_test.c -o build/storage-test-san
	$(HOST_CC) $(GRAPHICS_FLAGS) $(SANITIZE_FLAGS) $(GAMING_STATE_TEST) \
		-o build/gaming-state-test-san
	$(HOST_CC) $(GRAPHICS_FLAGS) $(SANITIZE_FLAGS) sdk/src/runtime.c tests/runtime_test.c -o build/runtime-test-san
	$(HOST_CC) $(GRAPHICS_FLAGS) $(SANITIZE_FLAGS) $(GRAPHICS_SRC) \
		$(APPS_READ_TEST) $(DESKTOP_APPS) tests/desktop_gaming_test.c \
		-o build/desktop-gaming-test-san
	$(HOST_CC) $(GRAPHICS_FLAGS) $(SANITIZE_FLAGS) sdk/src/transport.c \
		tests/transport_test.c -o build/transport-test-san
	$(HOST_CC) $(GRAPHICS_FLAGS) $(SANITIZE_FLAGS) $(REGISTRY_SRC) -o build/registry-test-san
	./build/registry-test-san $(REGISTRY_FIXTURES)
	$(HOST_CC) $(GRAPHICS_FLAGS) $(SANITIZE_FLAGS) $(LAUNCHER_SRC) tests/saved_lists_test.c \
		-o build/saved-lists-san
	./build/saved-lists-san tests/fixtures
	$(HOST_CC) $(GRAPHICS_FLAGS) $(SANITIZE_FLAGS) $(EMULATOR_SRC) -o build/emulator-test-san
	./build/emulator-test-san $(EMULATOR_FIXTURES)
	./build/graphics-test-san
	./build/launcher-test-san tests/fixtures
	$(HOST_CC) $(GRAPHICS_FLAGS) $(SANITIZE_FLAGS) $(UI_SRC) tests/ui_test.c -o build/ui-test-san
	./build/ui-test-san
	./build/catalog-test-san $(CATALOG_FIXTURES) build/catalog-case-san.pfc
	./build/storage-test-san $(STORAGE_FIXTURES)
	./build/gaming-state-test-san $(GAMING_STATE_FIXTURES)
	./build/desktop-gaming-test-san tests/fixtures
	PYTHONPATH=src $(PYTHON) tests/tools/apps_fixture.py build/desktop-gaming-test-san
	$(call build_process_test,$(HOST_CC) $(SANITIZE_FLAGS),build/process-test-san)
	./build/process-test-san build/process
	./build/runtime-test-san tests/fixtures
	./build/transport-test-san tests/fixtures

# Q21 desktop POSIX adapter. Only the test driver is instrumented across exec.
PROCESS_SRC = sdk/src/runtime.c sdk/src/process_posix.c tests/process_test.c
.PHONY: test-play-sanitize test-play-mipsel
test-sanitize: test-play-sanitize
test-play-sanitize: $(PLAY_CHILD)
	mkdir -p build
	$(HOST_CC) $(GRAPHICS_FLAGS) $(SANITIZE_FLAGS) -pthread $(PLAY_SRC) -o build/play-test-san
	PYTHONPATH=src $(PLAY_DRIVER) build/play-test-san $(PLAY_CHILD)

test-sdk-mipsel: test-play-mipsel
test-play-mipsel:
	mkdir -p build
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) -pthread $(PLAY_SRC) -o build/play-test-mipsel
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) tests/tools/fake_emulator.c \
		-o build/fake-emulator-mipsel
	$(QEMU) build/play-test-mipsel tests/fixtures --portable

# Link the production adapter plus a waitpid-interrupted copy for the deferred-reap test.
define build_process_test
$(1) $(GRAPHICS_FLAGS) -pthread -Dpf_process_runtime_init=pf_test_process_init \
	-Dclock_gettime=pf_test_clock_gettime -Dnanosleep=pf_test_nanosleep \
	-DPF_PROCESS_NO_CLOSE_RANGE -Dkill=pf_test_kill -Dwaitid=pf_test_waitid \
	-Dchdir=pf_test_chdir -Dproc_pidinfo=pf_test_proc_pidinfo \
	-Dread=pf_test_read -Dwrite=pf_test_write \
	-Dwaitpid=pf_test_waitpid -Dexecve=pf_test_execve -c sdk/src/process_posix.c -o $(2)-fault.o
$(1) $(GRAPHICS_FLAGS) -pthread $(PROCESS_SRC) $(2)-fault.o -o $(2)
endef
.PHONY: test-process
build/process/fake-child: tests/tools/fake_child.c
	mkdir -p build/process
	$(HOST_CC) $(GRAPHICS_FLAGS) $< -o $@

test-process: build/process/fake-child
	$(call build_process_test,$(HOST_CC),build/process-test)
	./build/process-test build/process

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

# Q08b provider and Q26 PFM1 share this host gate and synthetic data.
METADATA_SRC = sdk/src/metadata.c tests/metadata_test.c
METADATA_FIX = tests/fixtures/pfm1
.PHONY: test-metadata metadata-fixtures test-metadata-san test-metadata-mipsel
metadata-fixtures:
	PYTHONPATH=src $(PYTHON) tests/tools/metadata_vectors.py $(METADATA_FIX) --check

.PHONY: test-metadata-python
test-metadata-python:
	$(PYTHON) tests/fixtures/metadata/generate.py --check
	HOST_CC='$(subst ','"'"',$(HOST_CC))' PYTHONPATH=src $(PYTHON) -m unittest discover \
		-s tests -p 'test_metadata*.py' -v

test-metadata: test-metadata-python metadata-fixtures
	mkdir -p build
	$(HOST_CC) $(GRAPHICS_FLAGS) $(METADATA_SRC) -o build/metadata-test
	./build/metadata-test $(METADATA_FIX)

.PHONY: test-metadata-host-cc
test-metadata-host-cc:
	$(PYTHON) -m unittest discover -s tests -p test_make_metadata.py -v

test-sanitize: test-metadata-san
test-metadata-san: metadata-fixtures
	mkdir -p build
	$(HOST_CC) $(GRAPHICS_FLAGS) $(SANITIZE_FLAGS) $(METADATA_SRC) -o build/metadata-test-san
	./build/metadata-test-san $(METADATA_FIX)

test-sdk-mipsel: test-metadata-mipsel
test-metadata-mipsel:
	mkdir -p build
	@for opt in -O0 -Os; do \
		$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) $$opt -Wframe-larger-than=4096 \
			-c sdk/src/metadata.c -o build/metadata-frame-mipsel.o || exit 1; done
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) $(METADATA_SRC) -o build/metadata-test-mipsel
	$(QEMU) build/metadata-test-mipsel $(METADATA_FIX)

# Q30 Gaming Runtime: emulator registry, save directories, game session lifecycle.
# Contract: docs/contracts/GAMING_RUNTIME.md. The portable test needs no file or process
# calls; the host test drives the POSIX save backend and the Q21 process adapter with a
# synthetic emulator in private temporary directories.
GAMING_CORE_SRC = $(GAMING_RUNTIME_SRC) sdk/src/emulator.c sdk/src/catalog.c \
	sdk/src/storage_id.c sdk/src/runtime.c
GAMING_HOST_SRC = $(GAMING_CORE_SRC) $(GAMING_POSIX_SRC) sdk/src/storage.c \
	sdk/src/process_posix.c tests/gaming_host_test.c
GAMING_PROCESS_NAMES = fork|vfork|execve|execv|execvp|posix_spawn|posix_spawnp|system|popen
GAMING_PROCESS_NAMES := $(GAMING_PROCESS_NAMES)|access|chdir|mkdirat|fstatat|fdopendir
GAMING_PROCESS_CALLS = '(^|[ _])($(GAMING_PROCESS_NAMES))(@|$$)'

.PHONY: test-gaming-runtime test-gaming-runtime-san test-gaming-runtime-mipsel
.PHONY: test-gaming-runtime-frames test-gaming-runtime-frames-mipsel test-gaming-runtime-portable
$(GAMING_CHILD): tests/tools/fake_game_emulator.c
	mkdir -p build/gaming
	$(HOST_CC) -std=c11 -Wall -Wextra -Werror tests/tools/fake_game_emulator.c -o $@
test-gaming-runtime-frames: FRAME_CC = $(HOST_CC)
test-gaming-runtime-frames-mipsel: FRAME_CC = $(CROSS_CC) $(CROSS_FLAGS)
test-gaming-runtime-frames test-gaming-runtime-frames-mipsel:
	mkdir -p build/gaming
	@for src in $(GAMING_RUNTIME_SRC) $(GAMING_POSIX_SRC); do \
		for opt in -O0 -O2 -Os; do \
			$(FRAME_CC) $(GRAPHICS_FLAGS) $$opt -Wframe-larger-than=4096 \
				-c $$src -o build/gaming/frame.o || exit 1; \
		done; \
	done
# The portable units must not reference file, directory or process calls.
test-gaming-runtime-portable:
	mkdir -p build/gaming
	@for src in $(GAMING_RUNTIME_SRC); do \
		$(HOST_CC) $(GRAPHICS_FLAGS) -c $$src -o build/gaming/portable.o || exit 1; \
		if nm -u build/gaming/portable.o | grep -E $(FILE_SYMBOLS); then \
			echo "$$src: file call in a portable Gaming Runtime unit"; exit 1; fi; \
		if nm -u build/gaming/portable.o | grep -E $(GAMING_PROCESS_CALLS); then \
			echo "$$src: process call in a portable Gaming Runtime unit"; exit 1; fi; \
	done
	@echo "gaming-runtime-portable: no file or process imports"
	@grep -Eq '^#define DIR_FLAGS .*O_CLOEXEC' sdk/src/save_posix.c || \
		{ echo "save_posix.c: directory open flags need O_CLOEXEC"; exit 1; }
	@for src in sdk/src/save_posix.c sdk/src/game_posix.c; do \
		if grep -E 'open(at)?\(' $$src | grep -Ev 'O_CLOEXEC|DIR_FLAGS'; then \
			echo "$$src: open call without O_CLOEXEC"; exit 1; fi; \
	done
test-gaming-runtime: test-gaming-runtime-frames test-gaming-runtime-portable $(GAMING_CHILD)
	$(HOST_CC) $(GRAPHICS_FLAGS) $(GAMING_CORE_SRC) tests/gaming_runtime_test.c \
		-o build/gaming/runtime-test
	./build/gaming/runtime-test
	$(HOST_CC) $(GRAPHICS_FLAGS) sdk/src/emulator_meta.c sdk/src/catalog.c \
		tests/emulator_meta_test.c -o build/gaming/meta-test
	./build/gaming/meta-test tests/fixtures/emulator/pfer_vectors.txt
	$(HOST_CC) $(GRAPHICS_FLAGS) -pthread $(GAMING_HOST_SRC) -o build/gaming/host-test
	./build/gaming/host-test $(CURDIR)/$(GAMING_CHILD)
test-sanitize: test-gaming-runtime-san
test-gaming-runtime-san: $(GAMING_CHILD)
	mkdir -p build/gaming
	$(HOST_CC) $(GRAPHICS_FLAGS) $(SANITIZE_FLAGS) $(GAMING_CORE_SRC) tests/gaming_runtime_test.c \
		-o build/gaming/runtime-test-san
	./build/gaming/runtime-test-san
	$(HOST_CC) $(GRAPHICS_FLAGS) $(SANITIZE_FLAGS) sdk/src/emulator_meta.c sdk/src/catalog.c \
		tests/emulator_meta_test.c -o build/gaming/meta-test-san
	./build/gaming/meta-test-san tests/fixtures/emulator/pfer_vectors.txt
	$(HOST_CC) $(GRAPHICS_FLAGS) $(SANITIZE_FLAGS) -pthread $(GAMING_HOST_SRC) \
		-o build/gaming/host-test-san
	./build/gaming/host-test-san $(CURDIR)/$(GAMING_CHILD)
test-sdk-mipsel: test-gaming-runtime-mipsel
test-gaming-runtime-mipsel: test-gaming-runtime-frames-mipsel
	mkdir -p build/gaming
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) $(GAMING_CORE_SRC) tests/gaming_runtime_test.c \
		-o build/gaming/runtime-test-mipsel
	$(QEMU) build/gaming/runtime-test-mipsel
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) sdk/src/emulator_meta.c sdk/src/catalog.c \
		tests/emulator_meta_test.c -o build/gaming/meta-test-mipsel
	$(QEMU) build/gaming/meta-test-mipsel tests/fixtures/emulator/pfer_vectors.txt
	$(CROSS_CC) $(CROSS_FLAGS) $(GRAPHICS_FLAGS) -pthread $(GAMING_HOST_SRC) \
		-o build/gaming/host-test-mipsel
	$(QEMU) build/gaming/host-test-mipsel --save-only

# Required host checks (CI job "c-host"); see docs/CI.md.
.PHONY: check
CHECK_TARGETS = test-graphics test-launcher test-catalog test-storage test-gaming-state
CHECK_TARGETS += test-saved-lists test-play
CHECK_TARGETS += test-runtime test-transport test-desktop-gaming test-launcher-portable
CHECK_TARGETS += test-e2e-oracle test-ui-tokens test-emulator test-process
CHECK_TARGETS += test-manifest test-deploy test-metadata test-registry
CHECK_TARGETS += test-metadata-host-cc test-gaming-runtime test-emulator-meta-vectors
.PHONY: test-packages
test-packages:
	PYTHONPATH=src $(PYTHON) -m unittest discover -s tests -p test_packages.py -v

.PHONY: test-package-fixture
test-package-fixture:
	bash tests/q15c-ext4-fixture.sh

check: $(CHECK_TARGETS) test-packages test-package-fixture
ifeq ($(SDL2_AVAILABLE),yes)
check: test-desktop-frames test-desktop-play-trace
test-sanitize: test-desktop-play-trace-san
else
.PHONY: skip-desktop-sdl
check test-sanitize: skip-desktop-sdl
skip-desktop-sdl:
	@echo "Skipping desktop SDL2 checks (sdl2 unavailable via pkg-config)"
endif

# Toolchain identity and clean-build repeatability; run inside the toolchain image
# (see docs/TOOLCHAIN.md). CI job "mipsel-qemu" runs both.
.PHONY: toolchain-verify toolchain-repro
toolchain-verify:
	sh toolchain/verify.sh check toolchain/versions.lock
toolchain-repro:
	sh toolchain/repro.sh

# PF-000 uses the public Libretro v1 interface and its own static RGB565 surface.
PF000_CORE = cores/pf000/core.c
PF000_TEST = tests/pf000_frontend_test.c
PF000_FIXTURES = tests/fixtures/pf000
.PHONY: test-pf000 test-pf000-sanitize
test-pf000:
	mkdir -p build
	$(PYTHON) $(PF000_FIXTURES)/generate.py --check
	$(HOST_CC) $(GRAPHICS_FLAGS) $(PF000_CORE) $(PF000_TEST) -o build/pf000-test
	./build/pf000-test $(PF000_FIXTURES)

test-pf000-sanitize:
	mkdir -p build
	$(HOST_CC) $(GRAPHICS_FLAGS) $(SANITIZE_FLAGS) $(PF000_CORE) $(PF000_TEST) \
		-o build/pf000-test-san
	./build/pf000-test-san $(PF000_FIXTURES)

check: test-pf000
test-sanitize: test-pf000-sanitize

PF000_MIPS = -march=mips32 -mabi=32 -EL -mhard-float -mfp32
PF000_SO = build/pf000_libretro.so
.PHONY: pf000-mipsel test-pf000-mipsel test-pf000-elf
pf000-mipsel:
	mkdir -p build
	$(CROSS_CC) $(GRAPHICS_FLAGS) $(PF000_MIPS) -Wframe-larger-than=4096 -fPIC -shared -Os \
		-ffreestanding -nostdlib -Wl,-z,defs,--version-script=cores/pf000/exports.map \
		$(PF000_CORE) -o $(PF000_SO)
	LC_ALL=C $(READELF) -W -h -d --dyn-syms -V -x .MIPS.abiflags -x .dynstr $(PF000_SO) \
		> build/pf000.readelf
	LC_ALL=C awk -v require_dynstr=1 -f toolchain/pf000-abi.awk build/pf000.readelf

test-pf000-mipsel: pf000-mipsel
	$(CROSS_CC) $(GRAPHICS_FLAGS) $(PF000_MIPS) -DPF000_DLOPEN $(PF000_TEST) \
		-ldl -o build/pf000-test-mipsel
	QEMU_LD_PREFIX="$(QEMU_LD_PREFIX)" $(QEMU) build/pf000-test-mipsel \
		$(PF000_FIXTURES) ./$(PF000_SO)

test-sdk-mipsel: test-pf000-mipsel
test-pf000-elf:
	$(PYTHON) -m unittest discover -s tests -p test_pf000_elf.py
test-pf000: test-pf000-elf test-pf000-prefix
.PHONY: test-pf000-prefix
test-pf000-prefix:
	$(PYTHON) -m unittest discover -s tests -p test_pf000_make.py

.PHONY: test-apps-list test-apps-list-san test-apps-list-mipsel
test-apps-list test-apps-list-san test-apps-list-mipsel:
	mkdir -p build
	$(APPS_CC) $(GRAPHICS_FLAGS) $(APPS_FLAGS) $(LAUNCHER_SRC) $(DESKTOP_APPS) \
		tests/apps_list_test.c -o build/$@
	$(APPS_RUN) build/$@ tests/fixtures

APPS_CC = $(HOST_CC)
test-apps-list-san: APPS_FLAGS = $(SANITIZE_FLAGS)
test-apps-list-mipsel: APPS_CC = $(CROSS_CC)
test-apps-list-mipsel: APPS_FLAGS = $(CROSS_FLAGS)
test-apps-list-mipsel: APPS_RUN = $(QEMU)
check: test-apps-list
test-sanitize: test-apps-list-san
test-sdk-mipsel: test-apps-list-mipsel

# Both backends link the same app, graphics primitives and lifecycle implementation.
SAMPLE_SRC = $(UI_SRC) sdk/src/app.c apps/sample/sample.c
SAMPLE_FLAGS = $(GRAPHICS_FLAGS) -Wframe-larger-than=4096
SAMPLE_FIXTURES = tests/fixtures/sample
SAMPLE_SCRIPT = UADADDAUALRA<Y>BA

.PHONY: sample-headless sample-golden test-sample test-sample-sanitize test-sample-mipsel
sample-headless:
	mkdir -p build
	$(HOST_CC) $(SAMPLE_FLAGS) $(SAMPLE_SRC) apps/sample/headless.c -o build/sample-headless

sample-golden: sample-headless
	build/sample-headless '$(SAMPLE_SCRIPT)' > build/sample-golden.txt
	cp build/sample-golden.txt $(SAMPLE_FIXTURES)/frames.txt

test-sample test-sample-sanitize: SAMPLE_CC = $(HOST_CC)
test-sample test-sample-sanitize: SAMPLE_PIPE_TEST = \
	$(PYTHON) tests/sample_closed_pipe.py build/$@/headless
test-sample-sanitize: SAMPLE_EXTRA = $(SANITIZE_FLAGS)
test-sample-mipsel: SAMPLE_CC = $(CROSS_CC)
test-sample-mipsel: SAMPLE_EXTRA = $(CROSS_FLAGS)
test-sample-mipsel: SAMPLE_RUN = $(QEMU)
test-sample test-sample-sanitize test-sample-mipsel:
	mkdir -p build/$@
	$(SAMPLE_CC) $(SAMPLE_EXTRA) $(SAMPLE_FLAGS) $(SAMPLE_SRC) apps/sample/headless.c \
		-o build/$@/headless
	$(SAMPLE_CC) $(SAMPLE_EXTRA) $(SAMPLE_FLAGS) -Dmain=sample_headless_main \
		-c apps/sample/headless.c -o build/$@/headless.o
	$(SAMPLE_CC) $(SAMPLE_EXTRA) $(SAMPLE_FLAGS) $(SAMPLE_SRC) tests/sample_unbuffered.c \
		build/$@/headless.o -o build/$@/headless-unbuffered
	$(SAMPLE_CC) $(SAMPLE_EXTRA) $(SAMPLE_FLAGS) $(SAMPLE_SRC) tests/sample_test.c \
		-o build/$@/sample-test
	sh tests/sample_cli.sh build/$@ $(SAMPLE_RUN)
	$(SAMPLE_PIPE_TEST)
	$(SAMPLE_RUN) build/$@/headless '$(SAMPLE_SCRIPT)' > build/$@/frames.txt
	$(SAMPLE_RUN) build/$@/sample-test $(SAMPLE_FIXTURES) < build/$@/frames.txt

check: test-sample
test-sanitize: test-sample-sanitize
test-sdk-mipsel: test-sample-mipsel

.PHONY: sample-desktop test-sample-desktop test-sample-desktop-san
SAMPLE_SDL_CFLAGS = $(GRAPHICS_FLAGS) $$(pkg-config --cflags sdl2)
SAMPLE_SDL_LIBS = $$(pkg-config --libs sdl2)
sample-desktop:
	mkdir -p build
	$(HOST_CC) $(SAMPLE_SDL_CFLAGS) $(SAMPLE_SRC) apps/sample/desktop.c \
		-o build/sample-desktop $(SAMPLE_SDL_LIBS)

test-sample-desktop-san: SAMPLE_EXTRA = $(SANITIZE_FLAGS)
test-sample-desktop test-sample-desktop-san:
	mkdir -p build/$@
	$(HOST_CC) $(SAMPLE_EXTRA) $(SAMPLE_SDL_CFLAGS) -DSDL_CreateWindow=sample_test_window \
		-DSDL_RenderPresent=sample_test_present -DSDL_WaitEvent=sample_test_wait \
		-Dpf_app_run=sample_test_run -c apps/sample/desktop.c -o build/$@/desktop.o
	$(HOST_CC) $(SAMPLE_EXTRA) $(SAMPLE_SDL_CFLAGS) $(SAMPLE_SRC) tests/sample_desktop_test.c \
		build/$@/desktop.o -o build/$@/desktop $(SAMPLE_SDL_LIBS)
	SDL_VIDEODRIVER=dummy build/$@/desktop > build/$@/native.txt
	cmp $(SAMPLE_FIXTURES)/frames.txt build/$@/native.txt
	PF_SAMPLE_TEST_DOUBLE=1 SDL_VIDEODRIVER=dummy build/$@/desktop > build/$@/scaled.txt
	cmp $(SAMPLE_FIXTURES)/frames.txt build/$@/scaled.txt
	@for last in escape backspace x quit close; do \
		PF_SAMPLE_TEST_END=$$last SDL_VIDEODRIVER=dummy build/$@/desktop || exit 1; \
	done
	@rc=0; \
		PF_SAMPLE_TEST_END=wait-error SDL_VIDEODRIVER=dummy build/$@/desktop \
			2> build/$@/wait-error.txt || rc=$$?; \
		test $$rc -eq 1
	@printf '%s\n' 'Sample desktop: scripted wait failure' | cmp - build/$@/wait-error.txt
	@echo "sample events: 14 key bindings, repeat, quit, close, resize, expose, wait error"
	@echo "sample desktop: native and double-size SDL readbacks match the golden"

ifeq ($(SDL2_AVAILABLE),yes)
check: test-sample-desktop
test-sanitize: test-sample-desktop-san
endif

# Public SDK header interoperability.
.PHONY: test-sdk-headers test-sdk-headers-mipsel

test-sdk-headers:
	mkdir -p build/sdk-headers
	$(HOST_CC) -std=c11 -Wall -Wextra -Werror -Isdk/include tests/sdk_headers_test.c -o build/sdk-headers/test
	./build/sdk-headers/test

test-sdk-headers-mipsel:
	mkdir -p build/sdk-headers
	$(CROSS_CC) $(CROSS_FLAGS) -std=c11 -Wall -Wextra -Werror -Isdk/include tests/sdk_headers_test.c -o build/sdk-headers/test-mipsel
	$(QEMU) build/sdk-headers/test-mipsel

check: test-sdk-headers
test-sdk-mipsel: test-sdk-headers-mipsel
