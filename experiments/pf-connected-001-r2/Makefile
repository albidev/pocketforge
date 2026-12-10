HOST_CC ?= cc
CROSS_CC ?= mipsel-linux-gnu-gcc
READELF ?= mipsel-linux-gnu-readelf
QEMU ?= qemu-mipsel
SYSROOT ?= /usr/mipsel-linux-gnu
R1 = ../pf-launcher-001-r1
SDKROOT = ../../sdk
FLAGS = -std=c11 -Wall -Wextra -Werror -Os -I$(SDKROOT)/include -I$(R1)
MIPS = -march=mips32 -mabi=32 -EL -mhard-float -mfp32
SDK_NAMES = graphics text widgets launcher launcher_saved launcher_view play launcher_apps catalog storage_id gaming_state_core emulator registry connected keyboard qr
SDK = $(addprefix $(SDKROOT)/src/,$(addsuffix .c,$(SDK_NAMES))) $(SDKROOT)/vendor/qrcodegen/qrcodegen.c
CORE = core.c usb_discovery.c $(R1)/input_ipc.c $(SDK)
.PHONY: fixture test-host cross test-qemu
build:
	mkdir -p build
fixture: | build
	PYTHONPATH=../../src python3 fixtures.py
test-host: fixture
	$(HOST_CC) $(FLAGS) usb_discovery.c test_discovery.c -o build/test-discovery
	./build/test-discovery build/fixtures
	$(HOST_CC) $(FLAGS) -DPF_LAUNCHER_TEST -fPIC -shared -fvisibility=hidden $(CORE) -o build/core-host.so
	$(HOST_CC) $(FLAGS) $(R1)/test_launcher.c $(SDK) -ldl -o build/test-launcher
	env -u PF_R2_USB_ROOT ./build/test-launcher ./build/core-host.so
	$(HOST_CC) $(FLAGS) $(R1)/test_catalog_launcher.c $(SDK) -ldl -o build/test-catalog-launcher
	env -u PF_R2_USB_ROOT ./build/test-catalog-launcher ./build/core-host.so build/fixture.pfc
	$(HOST_CC) $(FLAGS) test_connected.c usb_discovery.c $(SDK) -ldl -o build/test-connected
	./build/test-connected ./build/core-host.so build/fixtures/match
cross: | build
	$(CROSS_CC) $(FLAGS) $(MIPS) -fPIC -shared -nostdlib -fno-stack-protector -fvisibility=hidden -ffunction-sections -fdata-sections -Wl,--gc-sections,--no-undefined,--exclude-libs,ALL,--version-script=$(R1)/exports.map $(CORE) -lc -lgcc -o build/libemu_pocketforge.so
	$(READELF) -h -A -d -V --dyn-syms --wide build/libemu_pocketforge.so > build/core.elf.txt
	# Catch new libc versions before the stock machine audit; not a substitute for it.
	awk '/ UND / && /@GLIBC_/ { v=$0; sub(/^.*@GLIBC_/,"",v); split(v,a,"."); if (a[1]+0>2 || (a[1]+0==2 && a[2]+0>19)) { print "Unsupported stock GLIBC import:",$0; bad=1 } } END { exit bad+0 }' build/core.elf.txt
	grep -q '__fxstat64@GLIBC_2.2' build/core.elf.txt
	grep -q '__lxstat64@GLIBC_2.2' build/core.elf.txt
	sha256sum build/libemu_pocketforge.so > build/SHA256SUMS
test-qemu: cross
	$(CROSS_CC) $(FLAGS) $(MIPS) usb_discovery.c test_discovery.c -o build/test-discovery-mips
	$(QEMU) -L $(SYSROOT) build/test-discovery-mips build/fixtures
	$(CROSS_CC) $(FLAGS) $(MIPS) -DPF_LAUNCHER_TEST -fPIC -shared -fvisibility=hidden $(CORE) -o build/core-test-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) $(R1)/test_launcher.c $(SDK) -ldl -o build/test-launcher-mips
	env -u PF_R2_USB_ROOT $(QEMU) -L $(SYSROOT) build/test-launcher-mips ./build/core-test-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) $(R1)/test_catalog_launcher.c $(SDK) -ldl -o build/test-catalog-launcher-mips
	env -u PF_R2_USB_ROOT $(QEMU) -L $(SYSROOT) build/test-catalog-launcher-mips ./build/core-test-mips.so build/fixture.pfc
	$(CROSS_CC) $(FLAGS) $(MIPS) test_connected.c usb_discovery.c $(SDK) -ldl -o build/test-connected-mips
	$(QEMU) -L $(SYSROOT) build/test-connected-mips ./build/core-test-mips.so build/fixtures/match
