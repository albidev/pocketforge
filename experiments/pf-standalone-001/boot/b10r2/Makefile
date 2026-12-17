HOST_CC ?= cc
CROSS_CC ?= mipsel-linux-gnu-gcc
READELF ?= mipsel-linux-gnu-readelf
QEMU ?= qemu-mipsel
R1 = ../../../pf-launcher-001-r1
SDK = ../../../../sdk
FLAGS = -std=c11 -Wall -Wextra -Werror -Os -DB10_R2 -I../b10 -I$(R1) -I$(SDK)/include
COMMON = control.c $(SDK)/src/graphics.c $(SDK)/src/text.c
MIPS = -march=mips32 -mabi=32 -EL
FP = -mhard-float -mfp32
SO = build/libemu_pocketforge.so

.PHONY: test test-qemu
test:
	python3 -B test_plan.py
	python3 -B test_run_r2.py
	mkdir -p build
	$(HOST_CC) $(FLAGS) -DB10_HOST_FRAMES $(COMMON) test.c -o build/test
	./build/test

test-qemu:
	mkdir -p build
	$(CROSS_CC) $(FLAGS) $(MIPS) $(FP) -static $(COMMON) test.c -o build/test-mips
	$(QEMU) -cpu 74Kf build/test-mips
	$(CROSS_CC) $(FLAGS) $(MIPS) $(FP) -fPIC -shared -nostdlib -fno-stack-protector \
	  -fvisibility=hidden -ffunction-sections -fdata-sections \
	  -Wl,--gc-sections,--no-undefined,--exclude-libs,ALL,--version-script=$(R1)/exports.map \
	  ../b10/core.c $(COMMON) -lc -lgcc -o $(SO)
	$(READELF) -h -A -d -V --dyn-syms --wide $(SO) > build/r2.elf.txt
	grep -q '0x50001007' build/r2.elf.txt
	grep -q 'Shared library: \[libc.so.6\]' build/r2.elf.txt
	test "$$(grep -c '(NEEDED)' build/r2.elf.txt)" = 1
	awk '$$5 == "GLOBAL" && $$6 == "DEFAULT" && $$NF ~ /^retro_/ {n++} END {exit n!=25}' build/r2.elf.txt
	awk -f imports.awk build/r2.elf.txt
	test ! -e build/pfb10.elf
	sha256sum $(SO) > build/SHA256SUMS
	sha256sum -c build/SHA256SUMS
	@echo "[PASS] B10 R2 NO CHILD SHA256 $$(cut -d' ' -f1 build/SHA256SUMS)"
