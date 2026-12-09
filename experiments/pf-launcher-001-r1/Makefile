HOST_CC ?= cc
CROSS_CC ?= mipsel-linux-gnu-gcc
READELF ?= mipsel-linux-gnu-readelf
QEMU ?= qemu-mipsel
SYSROOT ?= /usr/mipsel-linux-gnu
FLAGS = -std=c11 -Wall -Wextra -Werror -Os -Iupstream/sdk/include
MIPS = -march=mips32 -mabi=32 -EL -mhard-float -mfp32
SDK_NAMES = graphics text widgets launcher launcher_saved launcher_view play launcher_apps catalog storage_id gaming_state_core emulator registry
SDK = $(addprefix upstream/sdk/src/,$(addsuffix .c,$(SDK_NAMES)))
CORE = core.c input_ipc.c $(SDK)
.PHONY: test-controls test test-qemu cross inspect fixture
build:
	mkdir -p build
test-controls: | build
	$(HOST_CC) -std=c11 -Wall -Wextra -Werror -Os test_controls.c -o build/test-controls
	./build/test-controls
	$(HOST_CC) -std=c11 -Wall -Wextra -Werror -Os input_ipc.c test_ipc.c -o build/test-ipc
	./build/test-ipc
fixture: | build
	python3 catalog_build.py --fixture
test: test-controls fixture
	$(HOST_CC) $(FLAGS) -DPF_LAUNCHER_TEST -fPIC -shared -fvisibility=hidden $(CORE) -o build/core-host.so
	$(HOST_CC) $(FLAGS) test_launcher.c $(SDK) -ldl -o build/test-launcher
	./build/test-launcher ./build/core-host.so
	$(HOST_CC) $(FLAGS) test_catalog_launcher.c $(SDK) -ldl -o build/test-catalog-launcher
	./build/test-catalog-launcher ./build/core-host.so build/fixture.pfc
cross: | build
	$(CROSS_CC) $(FLAGS) $(MIPS) -fPIC -shared -nostdlib -fno-stack-protector -fvisibility=hidden -ffunction-sections -fdata-sections -Wl,--gc-sections,--no-undefined,--exclude-libs,ALL,--version-script=exports.map $(CORE) -lc -lgcc -o build/libemu_pocketforge.so
test-qemu: cross
	$(CROSS_CC) $(FLAGS) $(MIPS) test_controls.c -o build/test-controls-mips
	$(QEMU) -L $(SYSROOT) build/test-controls-mips
	$(CROSS_CC) $(FLAGS) $(MIPS) input_ipc.c test_ipc.c -o build/test-ipc-mips
	$(QEMU) -L $(SYSROOT) build/test-ipc-mips
	$(CROSS_CC) $(FLAGS) $(MIPS) -DPF_LAUNCHER_TEST -fPIC -shared -fvisibility=hidden $(CORE) -o build/core-test-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) test_launcher.c $(SDK) -ldl -o build/test-launcher-mips
	$(QEMU) -L $(SYSROOT) build/test-launcher-mips ./build/core-test-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) test_catalog_launcher.c $(SDK) -ldl -o build/test-catalog-launcher-mips
	$(QEMU) -L $(SYSROOT) build/test-catalog-launcher-mips ./build/core-test-mips.so build/fixture.pfc
inspect: cross
	$(READELF) -h -A -d -V --dyn-syms --wide build/libemu_pocketforge.so
