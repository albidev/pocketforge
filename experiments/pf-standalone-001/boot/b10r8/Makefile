HOST_CC ?= cc
CROSS_CC ?= mipsel-linux-gnu-gcc
QEMU ?= qemu-mipsel
FLAGS = -std=c11 -Os -Wall -Wextra -Werror -DR5_FIXTURE -I../../../../sdk/include -I../../../pf-connected-001-r2
TEST = ../b10r7/session.c collector.c test.c -Wl,--wrap=ioctl
MIPS = -march=mips32r2 -mabi=32 -EL -mhard-float -mfp32 -static
.PHONY: test test-qemu
test:
	mkdir -p build
	$(HOST_CC) $(FLAGS) $(TEST) -o build/test
	timeout -k 2s 25s build/test
	$(MAKE) -C ../b10r9 test

test-qemu:
	mkdir -p build
	$(CROSS_CC) $(FLAGS) $(MIPS) $(TEST) -o build/test-mips
	timeout -k 2s 45s $(QEMU) -cpu 74Kf build/test-mips
	$(MAKE) -C ../b10r9 test-qemu
