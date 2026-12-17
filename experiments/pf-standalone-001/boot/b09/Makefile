HOST_CC ?= cc
CROSS_CC ?= mipsel-linux-gnu-gcc
READELF ?= mipsel-linux-gnu-readelf
QEMU ?= qemu-mipsel
R1 = ../../../pf-launcher-001-r1
SDK = ../../../../sdk
FLAGS = -std=c11 -Wall -Wextra -Werror -Os -I$(R1) -I$(SDK)/include
SRC = core.c snapshot.c $(SDK)/src/graphics.c $(SDK)/src/text.c
MIPS = -march=mips32 -mabi=32 -EL -mhard-float -mfp32
SO = build/libemu_pocketforge.so

.PHONY: test test-qemu
test:
	python3 -B test_preflight.py
	python3 -B test_card_plan.py
	python3 -B test_volume.py
	python3 -B test_deploy.py
	mkdir -p build
	$(HOST_CC) $(FLAGS) -DPF_B09_TEST $(SRC) test.c -o build/test
	./build/test
	$(HOST_CC) $(FLAGS) -fPIC -fvisibility=hidden -shared $(SRC) -o build/host.so

test-qemu:
	mkdir -p build
	$(CROSS_CC) $(FLAGS) $(MIPS) -static -DPF_B09_TEST $(SRC) test.c -o build/test-mips
	$(QEMU) -cpu 74Kf build/test-mips
	$(CROSS_CC) $(FLAGS) $(MIPS) -fPIC -shared -nostdlib -fno-stack-protector \
	  -fvisibility=hidden -ffunction-sections -fdata-sections \
	  -Wl,--gc-sections,--no-undefined,--exclude-libs,ALL,--version-script=$(R1)/exports.map \
	  $(SRC) -lc -lgcc -o $(SO)
	$(READELF) -h -A -d -V --dyn-syms --wide $(SO) > build/b09.elf.txt
	grep -q '0x50001007' build/b09.elf.txt
	grep -q 'Shared library: \[libc.so.6\]' build/b09.elf.txt
	test "$$(grep -c '(NEEDED)' build/b09.elf.txt)" = 1
	awk '$$5 == "GLOBAL" && $$6 == "DEFAULT" && $$NF ~ /^retro_/ {n++} END {exit n!=25}' build/b09.elf.txt
	sha256sum $(SO) | tee build/SHA256SUMS
	sha256sum -c build/SHA256SUMS
