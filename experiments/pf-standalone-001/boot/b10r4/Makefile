HOST_CC ?= cc
CROSS_CC ?= mipsel-linux-gnu-gcc
QEMU ?= qemu-mipsel
R1 = ../../../pf-launcher-001-r1
SDK = ../../../../sdk
FLAGS = -std=c11 -Wall -Wextra -Werror -Os -I../b10 -I$(R1) -I$(SDK)/include
SHARED = -shared -fPIC -fvisibility=hidden -Wl,--no-undefined,--version-script=$(R1)/exports.map
COMMON = ../b10/core.c $(SDK)/src/graphics.c $(SDK)/src/text.c
RUN = timeout -k 3s 60s

.PHONY: test test-qemu
test:
	python3 -B test_uart_rx.py -v
	mkdir -p build
	$(MAKE) -C ../b10r3 build/host/image.inc
	$(HOST_CC) $(FLAGS) $(SHARED) -DB10_R2 $(COMMON) ../b10r2/control.c -o build/r2.so
	$(HOST_CC) $(FLAGS) $(SHARED) -DB10_R3 -DB10_R3_TEST -I../b10r3/build/host $(COMMON) ../b10r3/verify.c -o build/r3.so
	$(HOST_CC) $(FLAGS) observer.c -ldl -o build/observer
	$(RUN) build/observer r2 > build/host-r2.log || { tail -24 build/host-r2.log; exit 1; }
	tail -1 build/host-r2.log
	$(RUN) build/observer r3 > build/host-r3.log || { tail -24 build/host-r3.log; exit 1; }
	tail -1 build/host-r3.log

# Run from the parent b10 target after the two independent MIPS builds.
test-qemu:
	mkdir -p build
	echo '6473d0183ceb138b721186768547ad8f51171c1da44e8168debece285fe4b812  ../b10r2/build/libemu_pocketforge.so' | sha256sum -c -
	echo '9710d91f046e6f75db90bad53375e4d2affe528ed6ef86fb2e1bf0e6f3f0ee0f  ../b10r3/build/libemu_pocketforge.so' | sha256sum -c -
	$(CROSS_CC) $(FLAGS) -march=mips32r2 -EL -mabi=32 -mhard-float observer.c -ldl -o build/observer-mips
	$(RUN) $(QEMU) -L /usr/mipsel-linux-gnu -cpu 74Kf build/observer-mips r2 > build/mips-r2.log || { tail -24 build/mips-r2.log; exit 1; }
	tail -1 build/mips-r2.log
	$(RUN) $(QEMU) -L /usr/mipsel-linux-gnu -cpu 74Kf build/observer-mips r3 > build/mips-r3.log || { tail -24 build/mips-r3.log; exit 1; }
	tail -1 build/mips-r3.log
