HOST_CC ?= cc
CROSS_CC ?= mipsel-linux-gnu-gcc
READELF ?= mipsel-linux-gnu-readelf
QEMU ?= qemu-mipsel
SYSROOT ?= /usr/mipsel-linux-gnu
FLAGS = -std=c11 -Wall -Wextra -Werror -Os
MIPS = -march=mips32 -mabi=32 -EL -mhard-float -mfp32
CORE = core.c input_ipc.c
.PHONY: test sanitize cross test-qemu inspect
build:
	mkdir -p build
test: | build
	$(HOST_CC) $(FLAGS) -DPF_DIAG_TEST -fPIC -shared -fvisibility=hidden $(CORE) -o build/core-host.so
	$(HOST_CC) $(FLAGS) mock.c -ldl -o build/mock-host
	./build/mock-host ./build/core-host.so
	$(HOST_CC) $(FLAGS) input_ipc.c test_ipc.c -o build/test-ipc
	./build/test-ipc
sanitize: | build
	$(HOST_CC) $(FLAGS) -g -fsanitize=address,undefined -DPF_DIAG_TEST -fPIC -shared -fvisibility=hidden $(CORE) -o build/core-san.so
	$(HOST_CC) $(FLAGS) -g -fsanitize=address,undefined -no-pie mock.c -ldl -o build/mock-san
	./build/mock-san ./build/core-san.so
cross: | build
	$(CROSS_CC) $(FLAGS) $(MIPS) -fPIC -shared -nostdlib -ffreestanding -fno-stack-protector -fvisibility=hidden -Wl,--no-undefined $(CORE) -lc -o build/libemu_pocketforge.so
test-qemu: cross
	$(CROSS_CC) $(FLAGS) $(MIPS) -DPF_DIAG_TEST -fPIC -shared -fvisibility=hidden $(CORE) -o build/core-test-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) mock.c -ldl -o build/mock-mips
	$(QEMU) -L $(SYSROOT) build/mock-mips ./build/core-test-mips.so
	$(CROSS_CC) $(FLAGS) $(MIPS) input_ipc.c test_ipc.c -o build/test-ipc-mips
	$(QEMU) -L $(SYSROOT) build/test-ipc-mips
inspect: cross
	$(READELF) -h -A -d -V --dyn-syms --wide build/libemu_pocketforge.so
