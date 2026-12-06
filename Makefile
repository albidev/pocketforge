CROSS_CC ?= mipsel-linux-gnu-gcc
READELF ?= mipsel-linux-gnu-readelf
QEMU ?= qemu-mipsel
.PHONY: native inspect-native test-native
native:
	mkdir -p build
	$(CROSS_CC) -march=mips32r2 -mabi=32 -EL -msoft-float -static -Os -Wall -Wextra -Werror apps/hello-world/main.c -o build/hello-mipsel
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
