HOST_CC ?= cc
CROSS_CC ?= mipsel-linux-gnu-gcc
READELF ?= mipsel-linux-gnu-readelf
QEMU ?= qemu-mipsel
R1 = ../../../pf-launcher-001-r1
SDK = ../../../../sdk
FLAGS = -std=c11 -Wall -Wextra -Werror -Os -DB10_R3 -I../b10 -I$(R1) -I$(SDK)/include
COMMON = verify.c $(SDK)/src/graphics.c $(SDK)/src/text.c
MIPS = -march=mips32 -mabi=32 -EL
FP = -mhard-float -mfp32
SO = build/libemu_pocketforge.so
ELF = build/pfb10.elf
HELPER_SHA = 61091ed07ac240f7ce2f2b943b78e4f5dd7972bcabf1da881f3428d366f9a36b
WRAP = -Wl,--wrap=open,--wrap=read,--wrap=close
EMBED = od -An -v -tu1 $< | awk '{for(i=1;i<=NF;i++)printf "%s,",$$i;print ""}'

.PHONY: test test-qemu
test: build/host/image.inc
	python3 -B test_plan.py -v
	python3 -B test_run_r3.py -v
	cp build/fixture.elf build/check-input.elf
	$(HOST_CC) $(FLAGS) -Ibuild/host -DB10_HOST_FRAMES -DB10_R3_TEST $(COMMON) ../b10r2/test.c -o build/test
	./build/test
	$(HOST_CC) $(FLAGS) -Ibuild/host $(WRAP) verify.c test_io.c -o build/test-io
	./build/test-io

build/host/image.inc: build/fixture.elf
	$(EMBED) > $@

build/fixture.elf: ../b10/fixture.c
	mkdir -p build/host
	$(HOST_CC) $(FLAGS) $< -o $@

build/mips/image.inc: $(ELF)
	$(EMBED) > $@

$(ELF): ../b10/child.S
	mkdir -p build/mips
	$(CROSS_CC) $(MIPS) -msoft-float -nostdlib -static -mno-abicalls -fno-pic \
	  -Wl,--build-id=none,-e,_start,-z,noexecstack,-s $< -o $@

test-qemu: build/mips/image.inc
	echo "$(HELPER_SHA)  $(ELF)" | sha256sum -c -
	cp $(ELF) build/check-input.elf
	$(CROSS_CC) $(FLAGS) -Ibuild/mips $(MIPS) $(FP) -static -DB10_R3_TEST $(COMMON) ../b10r2/test.c -o build/test-mips
	$(QEMU) -cpu 74Kf build/test-mips
	$(CROSS_CC) $(FLAGS) -Ibuild/mips $(MIPS) $(FP) -static $(WRAP) verify.c test_io.c -o build/test-io-mips
	$(QEMU) -cpu 74Kf build/test-io-mips
	$(CROSS_CC) $(FLAGS) -Ibuild/mips $(MIPS) $(FP) -fPIC -shared -nostdlib -fno-stack-protector \
	  -fvisibility=hidden -ffunction-sections -fdata-sections \
	  -Wl,--gc-sections,--no-undefined,--exclude-libs,ALL,--version-script=$(R1)/exports.map \
	  ../b10/core.c $(COMMON) -lc -lgcc -o $(SO)
	$(READELF) -h -A -d -V --dyn-syms --wide $(SO) > build/r3.elf.txt
	grep -q '0x50001007' build/r3.elf.txt
	grep -q 'Shared library: \[libc.so.6\]' build/r3.elf.txt
	test "$$(grep -c '(NEEDED)' build/r3.elf.txt)" = 1
	awk '$$5 == "GLOBAL" && $$6 == "DEFAULT" && $$NF ~ /^retro_/ {n++} END {exit n!=25}' build/r3.elf.txt
	awk -f imports.awk build/r3.elf.txt
	sha256sum $(SO) $(ELF) > build/SHA256SUMS
	sha256sum -c build/SHA256SUMS
	@echo "[PASS] B10 R3 FILE ONLY SHA256 $$(head -1 build/SHA256SUMS | cut -d' ' -f1)"
