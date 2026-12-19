HOST_CC ?= cc
CROSS_CC ?= mipsel-linux-gnu-gcc
READELF ?= mipsel-linux-gnu-readelf
QEMU ?= qemu-mipsel
SDK = ../../../../sdk
R1 = ../../../pf-launcher-001-r1
USB = ../../../pf-connected-001-r2
FLAGS = -std=c11 -Os -Wall -Wextra -Werror -I. -I../b10 -I$(R1) -I$(SDK)/include -I$(USB)
CORE = -DB10_R2 -DB10_R5 trace.c ../b10r2/control.c $(SDK)/src/graphics.c $(SDK)/src/text.c
RELAY = -DPF_B10_R5_RELAY relay.c $(USB)/usb_discovery.c
TEST = -DR5_FIXTURE $(CORE) test_core.c test_relay.c -Wl,--wrap=ioctl,--wrap=poll
MIPS = -march=mips32r2 -mabi=32 -EL -mhard-float -mfp32
SHARED = -shared -fPIC -fvisibility=hidden -Wl,--no-undefined,--version-script=$(R1)/exports.map
RUN = timeout -k 2s 45s
.PHONY: test test-qemu
test:
	mkdir -p build
	$(HOST_CC) $(FLAGS) $(RELAY) -o build/relay
	$(HOST_CC) $(FLAGS) $(SHARED) $(CORE) ../b10/core.c -o build/r5.so
	$(HOST_CC) $(FLAGS) -DB10_HOST_FRAMES $(TEST) -o build/test
	$(RUN) build/test
	python3 -B test_bridge.py -v
	python3 -B test_endpoint.py -v
	python3 -B test_mac_trial.py -v
	python3 -B test_offline.py -v
	python3 -B test_startup.py -v
	$(MAKE) -C ../b10r6 test
	$(MAKE) -C ../b10r7 test

test-qemu:
	mkdir -p build
	$(CROSS_CC) $(FLAGS) $(MIPS) $(RELAY) -o build/relay-mips
	$(CROSS_CC) $(FLAGS) $(MIPS) $(SHARED) -nostdlib -fno-stack-protector $(CORE) ../b10/core.c -lc -lgcc -o build/r5-mips.so
	$(READELF) -h -d -V --dyn-syms --wide build/r5-mips.so > build/r5.elf.txt
	test "$$(awk '$$5=="GLOBAL" && $$6=="DEFAULT" && $$NF~/^retro_/ {n++} END {print n}' build/r5.elf.txt)" = 25
	! grep -E '(ioctl|waitpid|fork|execve|pthread_|connect|poll)@' build/r5.elf.txt
	$(CROSS_CC) $(FLAGS) $(MIPS) -static $(TEST) -o build/test-mips
	$(RUN) $(QEMU) -cpu 74Kf build/test-mips
	sha256sum build/relay-mips build/r5-mips.so
	sh -ex split.sh toolchain
	$(MAKE) -C ../b10r6 test-qemu
	$(MAKE) -C ../b10r7 test-qemu
