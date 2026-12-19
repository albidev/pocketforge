HOST_CC ?= cc
CROSS_CC ?= mipsel-linux-gnu-gcc
QEMU ?= qemu-mipsel
SDK = ../../../../sdk
R5 = ../b10r5
FLAGS = -std=c11 -Os -Wall -Wextra -Werror -DR5_FIXTURE -I$(R5) -I../b10 \
    -I../../../pf-launcher-001-r1 -I$(SDK)/include -I../../../pf-connected-001-r2
FRONT = -DB10_R2 -DB10_R5 $(R5)/trace.c ../b10r2/control.c $(SDK)/src/graphics.c \
    $(SDK)/src/text.c ../b10/core.c $(R5)/test_frontend.c
RELAY = session.c fixture.c -Wl,--wrap=ioctl
TEST = session.c test.c -Wl,--wrap=poll,--wrap=recv
MIPS = -march=mips32r2 -mabi=32 -EL -mhard-float -mfp32 -static
.PHONY: test test-qemu
test:
	mkdir -p build
	$(HOST_CC) $(FLAGS) $(TEST) -o build/unit
	$(HOST_CC) $(FLAGS) $(RELAY) -o build/fixture
	$(HOST_CC) $(FLAGS) $(FRONT) pair.c -Wl,--wrap=socket,--wrap=sendto -o build/frontend
	timeout 5s build/unit
	timeout 45s python3 -B test_split.py -v
	$(MAKE) -C ../b10r8 test

test-qemu:
	mkdir -p build
	$(CROSS_CC) $(FLAGS) $(MIPS) $(TEST) -o build/unit-mips
	$(CROSS_CC) $(FLAGS) $(MIPS) -DR7_NAMED $(RELAY) -o build/fixture-mips
	$(CROSS_CC) $(FLAGS) $(MIPS) $(FRONT) -o build/frontend-mips
	timeout 10s $(QEMU) -cpu 74Kf build/unit-mips
	QEMU=$(QEMU) sh split.sh
	$(MAKE) -C ../b10r8 test-qemu
