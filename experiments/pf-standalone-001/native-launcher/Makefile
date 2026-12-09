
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
