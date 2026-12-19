HOST_CC ?= cc
CROSS_CC ?= mipsel-linux-gnu-gcc
QEMU ?= qemu-mipsel
SDK = ../../../../sdk
R5 = ../b10r5
FLAGS = -std=c11 -Os -Wall -Wextra -Werror -DR5_FIXTURE -I$(R5) -I../b10 \
    -I../../../pf-launcher-001-r1 -I$(SDK)/include -I../../../pf-connected-001-r2
FRONT = -DB10_R2 -DB10_R5 $(R5)/trace.c ../b10r2/control.c $(SDK)/src/graphics.c \
    $(SDK)/src/text.c ../b10/core.c ../b10r7/pair.c
TEST = $(FRONT) ../b10r7/session.c ../b10r8/collector.c lab.c \
    -Wl,--wrap=socket,--wrap=sendto,--wrap=ioctl,--wrap=retro_run,--wrap=retro_set_input_state
MIPS = -march=mips32r2 -mabi=32 -EL -mhard-float -mfp32 -static
.PHONY: test test-qemu
test:
	mkdir -p build
	$(HOST_CC) $(FLAGS) -Dmain=r5_frontend -c $(R5)/test_frontend.c -o build/frontend.o
	$(HOST_CC) $(FLAGS) $(TEST) build/frontend.o -o build/lab
	timeout -k 2s 40s python3 -B check.py
	$(MAKE) -C ../b10r10 test
	$(MAKE) -C ../b10r12 test

test-qemu:
	mkdir -p build
	$(CROSS_CC) $(FLAGS) $(MIPS) -Dmain=r5_frontend -c $(R5)/test_frontend.c -o build/frontend-mips.o
	$(CROSS_CC) $(FLAGS) $(MIPS) $(TEST) build/frontend-mips.o -o build/lab-mips
	QEMU=$(QEMU) sh check.sh
	$(MAKE) -C ../b10r10 test-qemu
	$(MAKE) -C ../b10r12 test-qemu
