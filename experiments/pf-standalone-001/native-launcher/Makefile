
HOST_CC ?= clang
CROSS_CC ?= mipsel-linux-gnu-gcc
QEMU ?= qemu-mipsel
READELF ?= mipsel-linux-gnu-readelf

R1 = ../../pf-launcher-001-r1
SDK_ROOT = build/sdk

FLAGS = -std=c11 -Wall -Wextra -Werror -Os
FLAGS += -I$(SDK_ROOT)/include

MIPS = -march=mips32r2 -mabi=32 -EL
MIPS += -mhard-float -mfp32

SDK_NAMES = graphics text widgets launcher
SDK_NAMES += launcher_saved launcher_view play
SDK_NAMES += launcher_apps catalog storage_id
SDK_NAMES += gaming_state_core emulator registry app

SDK = $(addprefix $(SDK_ROOT)/src/, \
      $(addsuffix .c,$(SDK_NAMES)))

SRC = launcher_app.c headless.c $(SDK)

.PHONY: host cross test inspect clean

build:
	mkdir -p build

host: | build
	$(HOST_CC) $(FLAGS) $(SRC) -o build/native-launcher-host

cross: | build
	$(CROSS_CC) $(FLAGS) $(MIPS) -static -Wl,-z,noexecstack $(SRC) -o build/native-launcher-mipsel

test: host
	./build/native-launcher-host ""
	./build/native-launcher-host "RABLAB"
	./build/native-launcher-host "AYAB" $(R1)/build/fixture.pfc

inspect: cross
	$(READELF) -h -A -l -d build/native-launcher-mipsel

clean:
	rm -rf build

.PHONY: cross-fbdev

cross-fbdev: | build
	$(CROSS_CC) $(FLAGS) $(MIPS) -static -Wl,-z,noexecstack -DPF_NATIVE_FBDEV $(SRC) backend_fbdev.c fb_blit.c -o build/native-launcher-fbdev-mipsel

.PHONY: cross-interactive

cross-interactive: | build
	$(CROSS_CC) $(FLAGS) $(MIPS) -I$(R1) -static -Wl,-z,noexecstack launcher_app.c interactive.c backend_fbdev.c fb_blit.c backend_input.c $(R1)/input_ipc.c $(SDK) -o build/native-launcher-interactive-mipsel

.PHONY: prepare test-host cross-tests test-qemu cross-probe

prepare:
	python3 prepare_sdk.py

test-host: test
	$(HOST_CC) $(FLAGS) test_pixel_format.c -o build/test-pixel-format
	./build/test-pixel-format
	$(HOST_CC) $(FLAGS) -fsanitize=address,undefined fb_blit.c test_fb_blit.c -o build/test-fb-blit
	./build/test-fb-blit
	$(HOST_CC) $(FLAGS) -I$(R1) -fsanitize=address,undefined backend_input.c $(R1)/input_ipc.c test_native_input.c -o build/test-native-input
	./build/test-native-input

CROSS_FLAGS = $(FLAGS) $(MIPS) -static -Wl,-z,noexecstack

cross-probe: | build
	$(CROSS_CC) $(CROSS_FLAGS) fb_probe.c -o build/fb-probe-mipsel

cross-tests: | build
	$(CROSS_CC) $(CROSS_FLAGS) test_pixel_format.c -o build/test-pixel-format-mipsel
	$(CROSS_CC) $(CROSS_FLAGS) fb_blit.c test_fb_blit.c -o build/test-fb-blit-mipsel
	$(CROSS_CC) $(CROSS_FLAGS) backend_fbdev.c fb_blit.c test_fbdev.c -o build/test-fbdev-mipsel
	$(CROSS_CC) $(CROSS_FLAGS) -I$(R1) backend_input.c $(R1)/input_ipc.c test_native_input.c -o build/test-native-input-mipsel

test-qemu: cross cross-fbdev cross-interactive cross-probe cross-tests
	$(QEMU) -cpu 74Kf build/test-pixel-format-mipsel
	$(QEMU) -cpu 74Kf build/test-fb-blit-mipsel
	$(QEMU) -cpu 74Kf build/test-fbdev-mipsel
	$(QEMU) -cpu 74Kf build/test-native-input-mipsel
	$(QEMU) -cpu 74Kf build/native-launcher-interactive-mipsel --check

.PHONY: test-lifecycle-host test-lifecycle-qemu

LIFECYCLE_SRC = launcher_app.c backend_input.c fb_blit.c
LIFECYCLE_SRC += $(R1)/input_ipc.c test_lifecycle.c $(SDK)

test-lifecycle-host: | build
	$(HOST_CC) $(FLAGS) -I$(R1) -fsanitize=address,undefined $(LIFECYCLE_SRC) -o build/test-lifecycle-host
	./build/test-lifecycle-host

test-lifecycle-qemu: | build
	$(CROSS_CC) $(CROSS_FLAGS) -I$(R1) $(LIFECYCLE_SRC) -o build/test-lifecycle-mipsel
	$(QEMU) -cpu 74Kf build/test-lifecycle-mipsel

test-host: test-lifecycle-host
test-qemu: test-lifecycle-qemu

.PHONY: bootstrap golden-host golden-qemu verify-elf artifact-manifest

bootstrap:
	@test -d $(R1)/upstream || python3 $(R1)/prepare.py ../../..
	$(MAKE) -C $(R1) fixture
	$(MAKE) prepare

golden-host: host test-lifecycle-host
	./build/native-launcher-host "" > build/host-frames.txt
	./build/native-launcher-host "RABLAB" >> build/host-frames.txt
	./build/native-launcher-host "AYAB" $(R1)/build/fixture.pfc >> build/host-frames.txt
	diff -u fixtures/golden-frames.txt build/host-frames.txt
	./build/test-lifecycle-host > build/lifecycle-host.txt
	diff -u fixtures/golden-lifecycle.txt build/lifecycle-host.txt
	@echo "[PASS] Host golden regression"

golden-qemu: cross test-lifecycle-qemu
	$(QEMU) -cpu 74Kf build/native-launcher-mipsel "" > build/mips-frames.txt
	$(QEMU) -cpu 74Kf build/native-launcher-mipsel "RABLAB" >> build/mips-frames.txt
	$(QEMU) -cpu 74Kf build/native-launcher-mipsel "AYAB" $(R1)/build/fixture.pfc >> build/mips-frames.txt
	diff -u fixtures/golden-frames.txt build/mips-frames.txt
	$(QEMU) -cpu 74Kf build/test-lifecycle-mipsel > build/lifecycle-mips.txt
	diff -u fixtures/golden-lifecycle.txt build/lifecycle-mips.txt
	@echo "[PASS] MIPS golden regression"

ARTIFACTS = build/native-launcher-mipsel
ARTIFACTS += build/native-launcher-fbdev-mipsel
ARTIFACTS += build/native-launcher-interactive-mipsel
ARTIFACTS += build/fb-probe-mipsel

verify-elf: cross cross-fbdev cross-interactive cross-probe
	@set -e; for f in $(ARTIFACTS); do \
		$(READELF) -W -l "$$f" > "$$f.elf.txt"; \
		awk '/GNU_STACK/ { found=1; if ($$7 != "RW") exit 1 } END { if (!found) exit 1 }' "$$f.elf.txt"; \
		echo "[PASS] Non-executable stack: $$f"; \
	done

artifact-manifest: verify-elf
	sha256sum $(ARTIFACTS) > build/SHA256SUMS
	cat build/SHA256SUMS

test-host: golden-host
test-qemu: golden-qemu verify-elf

.PHONY: test-resource-host test-resource-qemu

RESOURCE_SRC = resource_guard.c
RUNTIME_SRC = $(SDK_ROOT)/src/runtime.c

test-resource-host: | build
	$(HOST_CC) $(FLAGS) -fsanitize=address,undefined $(RESOURCE_SRC) test_resource_guard.c -o build/test-resource-guard
	./build/test-resource-guard
	$(HOST_CC) $(FLAGS) -fsanitize=address,undefined $(RESOURCE_SRC) $(RUNTIME_SRC) test_resource_runtime.c -o build/test-resource-runtime
	./build/test-resource-runtime

test-resource-qemu: | build
	$(CROSS_CC) $(CROSS_FLAGS) $(RESOURCE_SRC) test_resource_guard.c -o build/test-resource-guard-mipsel
	$(QEMU) -cpu 74Kf build/test-resource-guard-mipsel
	$(CROSS_CC) $(CROSS_FLAGS) $(RESOURCE_SRC) $(RUNTIME_SRC) test_resource_runtime.c -o build/test-resource-runtime-mipsel
	$(QEMU) -cpu 74Kf build/test-resource-runtime-mipsel

test-host: test-resource-host
test-qemu: test-resource-qemu

.PHONY: simulated-host simulated-mipsel
.PHONY: test-simulated-host test-simulated-qemu

SIM_SRC = simulated.c native_runtime.c resource_guard.c
SIM_SRC += launcher_app.c backend_input.c fb_blit.c
SIM_SRC += $(R1)/input_ipc.c $(SDK) $(RUNTIME_SRC)

simulated-host: | build
	$(HOST_CC) $(FLAGS) -I$(R1) -fsanitize=address,undefined $(SIM_SRC) -o build/native-sim-host

simulated-mipsel: | build
	$(CROSS_CC) $(CROSS_FLAGS) -I$(R1) $(SIM_SRC) -o build/native-sim-mipsel

test-simulated-host: simulated-host
	./build/native-sim-host "" > build/sim-host-frames.txt
	./build/native-sim-host "RABLAB" >> build/sim-host-frames.txt
	./build/native-sim-host "AYAB" $(R1)/build/fixture.pfc >> build/sim-host-frames.txt
	diff -u fixtures/golden-frames.txt build/sim-host-frames.txt
	@echo "[PASS] Host coordinated launcher golden parity"

test-simulated-qemu: simulated-mipsel
	$(QEMU) -cpu 74Kf build/native-sim-mipsel "" > build/sim-mips-frames.txt
	$(QEMU) -cpu 74Kf build/native-sim-mipsel "RABLAB" >> build/sim-mips-frames.txt
	$(QEMU) -cpu 74Kf build/native-sim-mipsel "AYAB" $(R1)/build/fixture.pfc >> build/sim-mips-frames.txt
	diff -u fixtures/golden-frames.txt build/sim-mips-frames.txt
	@echo "[PASS] MIPS coordinated launcher golden parity"

test-host: test-simulated-host
test-qemu: test-simulated-qemu

.PHONY: test-sim-faults-host test-sim-faults-qemu

test-sim-faults-host: simulated-host
	@set -e; for fault in acquire input present release; do \
		PF_SIM_FAULT=$$fault ./build/native-sim-host RABLAB > /dev/null; \
	done

test-sim-faults-qemu: simulated-mipsel
	@set -e; for fault in acquire input present release; do \
		PF_SIM_FAULT=$$fault $(QEMU) -cpu 74Kf build/native-sim-mipsel RABLAB > /dev/null; \
	done

test-host: test-sim-faults-host
test-qemu: test-sim-faults-qemu

# PF-EVDEV-001 — Independent Linux input backend
EVDEV_DIR = ../evdev
EVDEV_COMMON = $(EVDEV_DIR)/event_decoder.c
EVDEV_COMMON += $(EVDEV_DIR)/button_map.c
EVDEV_COMMON += $(EVDEV_DIR)/navigation.c

EVDEV_LINUX = $(EVDEV_COMMON) $(EVDEV_DIR)/linux_evdev.c

EVDEV_SRC = $(EVDEV_DIR)/evdev_simulated.c
EVDEV_SRC += $(EVDEV_LINUX)
EVDEV_SRC += $(EVDEV_DIR)/runtime_input.c
EVDEV_SRC += native_runtime.c resource_guard.c
EVDEV_SRC += launcher_app.c fb_blit.c
EVDEV_SRC += $(SDK) $(RUNTIME_SRC)

.PHONY: evdev-simulated test-evdev-host test-evdev-qemu

evdev-simulated:
	mkdir -p $(EVDEV_DIR)/build
	$(CROSS_CC) $(CROSS_FLAGS) -I. -I$(R1) $(EVDEV_SRC) -o $(EVDEV_DIR)/build/evdev-simulated-mipsel

test-evdev-host:
	mkdir -p $(EVDEV_DIR)/build
	@set -e; for unit in event_decoder button_map navigation; do \
	  $(HOST_CC) $(FLAGS) -I$(R1) -fsanitize=address,undefined $(EVDEV_COMMON) $(EVDEV_DIR)/test_$$unit.c -o $(EVDEV_DIR)/build/test-$$unit-host; \
	  $(EVDEV_DIR)/build/test-$$unit-host; \
	done

test-evdev-qemu: evdev-simulated
	@set -e; for unit in event_decoder button_map navigation linux_evdev; do \
	  $(CROSS_CC) $(CROSS_FLAGS) -I$(R1) $(EVDEV_LINUX) $(EVDEV_DIR)/test_$$unit.c -o $(EVDEV_DIR)/build/test-$$unit-mipsel; \
	  $(QEMU) -cpu 74Kf $(EVDEV_DIR)/build/test-$$unit-mipsel; \
	done
	$(QEMU) -cpu 74Kf $(EVDEV_DIR)/build/evdev-simulated-mipsel "" > $(EVDEV_DIR)/build/frames.txt
	$(QEMU) -cpu 74Kf $(EVDEV_DIR)/build/evdev-simulated-mipsel RABLAB >> $(EVDEV_DIR)/build/frames.txt
	$(QEMU) -cpu 74Kf $(EVDEV_DIR)/build/evdev-simulated-mipsel AYAB $(R1)/build/fixture.pfc >> $(EVDEV_DIR)/build/frames.txt
	diff -u fixtures/golden-frames.txt $(EVDEV_DIR)/build/frames.txt
	@set -e; for fault in acquire input present release; do \
	  PF_SIM_FAULT=$$fault $(QEMU) -cpu 74Kf $(EVDEV_DIR)/build/evdev-simulated-mipsel RABLAB > /dev/null; \
	done
	mipsel-linux-gnu-nm $(EVDEV_DIR)/build/evdev-simulated-mipsel > $(EVDEV_DIR)/build/symbols.txt
	! grep -E 'pf_input_attach|pf_input_sample|pf_native_input_poll' $(EVDEV_DIR)/build/symbols.txt
	@echo "[PASS] PF-EVDEV-001 complete MIPS regression"

test-host: test-evdev-host
test-qemu: test-evdev-qemu


# Current SDK lane: keep the historical R0 snapshot and its reproducible
# boot artifact checks unchanged. Independent evdev, no stock input IPC.
CURRENT_SDK = ../../../sdk
CURRENT_FLAGS = -std=c11 -Wall -Wextra -Werror -Os -I$(CURRENT_SDK)/include -I. -I$(R1) -DPF_NATIVE_CURRENT_SDK
CURRENT_NAMES = graphics text widgets launcher launcher_saved launcher_view play
CURRENT_NAMES += launcher_apps catalog storage_id gaming_state_core emulator registry app runtime
CURRENT_NAMES += connected keyboard qr
CURRENT_SRC = $(addprefix $(CURRENT_SDK)/src/,$(addsuffix .c,$(CURRENT_NAMES)))
CURRENT_SRC += $(CURRENT_SDK)/vendor/qrcodegen/qrcodegen.c
CURRENT_NATIVE_SRC = $(EVDEV_DIR)/evdev_simulated.c $(EVDEV_LINUX) $(EVDEV_DIR)/runtime_input.c
CURRENT_NATIVE_SRC += native_runtime.c resource_guard.c launcher_app.c fb_blit.c $(CURRENT_SRC)

.PHONY: current-sdk-host current-sdk-mipsel test-current-sdk-host test-current-sdk-qemu
current-sdk-host: | build
	$(HOST_CC) $(CURRENT_FLAGS) $(CURRENT_NATIVE_SRC) -o build/native-current-host

current-sdk-mipsel: | build
	$(CROSS_CC) $(CURRENT_FLAGS) $(MIPS) -static -Wl,-z,noexecstack $(CURRENT_NATIVE_SRC) -o build/native-current-mipsel

test-current-sdk-host: current-sdk-host
	./build/native-current-host RABLAB
	./build/native-current-host RDAAAB
	./build/native-current-host AYAB $(R1)/build/fixture.pfc
	@set -e; for fault in acquire input present release; do \
	  PF_SIM_FAULT=$$fault ./build/native-current-host RABLAB >/dev/null; \
	done

test-current-sdk-qemu: current-sdk-mipsel
	$(QEMU) -cpu 74Kf build/native-current-mipsel RABLAB
	$(QEMU) -cpu 74Kf build/native-current-mipsel RDAAAB
	$(QEMU) -cpu 74Kf build/native-current-mipsel AYAB $(R1)/build/fixture.pfc
	@set -e; for fault in acquire input present release; do \
	  PF_SIM_FAULT=$$fault $(QEMU) -cpu 74Kf build/native-current-mipsel RABLAB >/dev/null; \
	done
	mipsel-linux-gnu-nm build/native-current-mipsel > build/native-current.symbols
	! grep -E 'pf_input_attach|pf_input_sample|pf_native_input_poll|pf_usb_net_status|pf_status_local_source' build/native-current.symbols
	@echo "[PASS] Current SDK native runtime independent of stock input and USB backend"

test-host: test-current-sdk-host
test-qemu: test-current-sdk-qemu

# S02-R2: distinct read-only hardware capability preflight. Preserve B07.
.PHONY: current-sdk-preflight-mipsel test-current-sdk-preflight-qemu
current-sdk-preflight-mipsel: | build
	$(CROSS_CC) $(CURRENT_FLAGS) $(MIPS) -static -Wl,-z,noexecstack -I$(EVDEV_DIR) current_preflight.c $(EVDEV_LINUX) -o build/native-current-preflight-mipsel

test-current-sdk-preflight-qemu: current-sdk-preflight-mipsel
	$(QEMU) -cpu 74Kf build/native-current-preflight-mipsel --check
	@$(QEMU) -cpu 74Kf build/native-current-preflight-mipsel --probe /dev/null /dev/null; rc=$$?; test $$rc -eq 1
	@$(QEMU) -cpu 74Kf build/native-current-preflight-mipsel --probe; rc=$$?; test $$rc -eq 2
	$(READELF) -W -l build/native-current-preflight-mipsel > build/native-current-preflight.elf.txt
	awk '/GNU_STACK/ { found=1; if ($$7 != "RW") exit 1 } END { if (!found) exit 1 }' build/native-current-preflight.elf.txt

test-qemu: test-current-sdk-preflight-qemu

# S03: Linux adapter composition with injected owner and synthetic devices.
CURRENT_LINUX_SRC = current_linux.c current_owner.c test_current_linux.c backend_fbdev.c
CURRENT_LINUX_SRC += $(filter-out $(EVDEV_DIR)/evdev_simulated.c,$(CURRENT_NATIVE_SRC))
.PHONY: test-current-linux-qemu
test-current-linux-qemu: | build
	$(CROSS_CC) $(CURRENT_FLAGS) $(MIPS) -static -Wl,-z,noexecstack -I$(EVDEV_DIR) $(CURRENT_LINUX_SRC) -o build/test-current-linux-mipsel
	$(QEMU) -cpu 74Kf build/test-current-linux-mipsel
	mipsel-linux-gnu-nm build/test-current-linux-mipsel > build/test-current-linux.symbols
	! grep -E 'pf_input_attach|pf_input_sample|pf_native_input_poll|pf_usb_net_status|pf_status_local_source' build/test-current-linux.symbols

test-qemu: test-current-linux-qemu

# S04: transactional resource ownership, independent of physical provider.
.PHONY: test-current-owner-host test-current-owner-qemu
test-current-owner-host: | build
	$(HOST_CC) $(CURRENT_FLAGS) -fsanitize=address,undefined current_owner.c test_current_owner.c -o build/test-current-owner-host
	./build/test-current-owner-host

test-current-owner-qemu: | build
	$(CROSS_CC) $(CURRENT_FLAGS) $(MIPS) -static -Wl,-z,noexecstack current_owner.c test_current_owner.c -o build/test-current-owner-mipsel
	$(QEMU) -cpu 74Kf build/test-current-owner-mipsel

test-host: test-current-owner-host
test-qemu: test-current-owner-qemu

# S05: separate local, non-deployable candidate manifest; do not alter B07.
CURRENT_CANDIDATE = build/native-current-mipsel build/native-current-preflight-mipsel
CURRENT_CANDIDATE += build/test-current-linux-mipsel
.PHONY: current-candidate-manifest
current-candidate-manifest: test-current-sdk-qemu test-current-sdk-preflight-qemu test-current-linux-qemu test-current-owner-qemu
	@set -e; for f in $(CURRENT_CANDIDATE); do \
	  $(READELF) -W -l "$$f" > "$$f.candidate.elf.txt"; \
	  awk '/GNU_STACK/ { found=1; if ($$7 != "RW") exit 1 } /INTERP/ { exit 1 } END { if (!found) exit 1 }' "$$f.candidate.elf.txt"; \
	done
	sha256sum $(CURRENT_CANDIDATE) > build/CURRENT_CANDIDATE_SHA256SUMS
	sha256sum -c build/CURRENT_CANDIDATE_SHA256SUMS

test-qemu: current-candidate-manifest

# B09 observes the running stock system only. Keep the S05 manifest separate.
.PHONY: b09-host b09-qemu
b09-host:
	$(MAKE) -C ../boot/b09 test
b09-qemu:
	$(MAKE) -C ../boot/b09 test-qemu
test-host: b09-host
test-qemu: b09-qemu

# B10 requires Linux procfs and a GNU-compatible linker for the process tests.
.PHONY: b10-host b10-qemu
b10-host:
ifeq ($(shell uname -s),Linux)
	$(MAKE) -C ../boot/b10 test
else
	@echo "SKIP B10 Linux process tests on this host"
endif
b10-qemu:
	$(MAKE) -C ../boot/b10 test-qemu
test-host: b10-host
test-qemu: b10-qemu
