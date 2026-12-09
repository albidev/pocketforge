HOST_CC ?= cc
CROSS_CC ?= mipsel-linux-gnu-gcc
READELF ?= mipsel-linux-gnu-readelf
QEMU ?= qemu-mipsel
SYSROOT ?= /usr/mipsel-linux-gnu
FLAGS = -std=c11 -Wall -Wextra -Werror -Os
MIPS = -march=mips32 -mabi=32 -EL -mhard-float -mfp32
.PHONY: host cross inspect test test-qemu
host:
	mkdir -p build
	$(HOST_CC) $(FLAGS) -fPIC -shared -fvisibility=hidden core.c -o build/core-host.so
	$(HOST_CC) $(FLAGS) mock.c -ldl -o build/mock-host
cross:
	mkdir -p build
	$(CROSS_CC) $(FLAGS) $(MIPS) -fPIC -shared -nostdlib -ffreestanding -fno-stack-protector -fvisibility=hidden -Wl,--no-undefined core.c -o build/libemu_pocketforge.so
inspect: cross
	$(READELF) -h -A -d -V -Ws build/libemu_pocketforge.so
test: host
	./build/mock-host ./build/core-host.so
test-qemu: cross
	$(CROSS_CC) $(FLAGS) $(MIPS) mock.c -ldl -o build/mock-mips
	$(QEMU) -L $(SYSROOT) build/mock-mips ./build/libemu_pocketforge.so
