HOST_CC ?= cc
CROSS_CC ?= mipsel-linux-gnu-gcc
READELF ?= mipsel-linux-gnu-readelf
QEMU ?= qemu-mipsel
R1 = ../../../pf-launcher-001-r1
SDK = ../../../../sdk
FLAGS = -std=c11 -Wall -Wextra -Werror -Os -I$(R1) -I$(SDK)/include
COMMON = probe.c $(SDK)/src/graphics.c $(SDK)/src/text.c
MIPS = -march=mips32 -mabi=32 -EL
FP = -mhard-float -mfp32
SO = build/libemu_pocketforge.so
ELF = build/pfb10.elf

.PHONY: test test-qemu
test:
	$(MAKE) -C ../b10r2 test
	$(MAKE) -C ../b10r3 test
	$(MAKE) -C ../b10r4 test
	$(MAKE) -C ../b10r5 test
	python3 -B test_audit.py
	python3 -B test_rehearse.py
	python3 -B test_trial.py
	python3 -B test_preserve.py
	python3 -B test_recover.py
	mkdir -p build/host
	$(HOST_CC) $(FLAGS) fixture.c -o build/fixture.elf
	od -An -v -tu1 build/fixture.elf | awk '{for(i=1;i<=NF;i++)printf "%s,",$$i;print ""}' > build/host/image.inc
	$(HOST_CC) $(FLAGS) -Ibuild/host -DB10_HOST_TEST $(COMMON) test.c -o build/test
	./build/test
	$(HOST_CC) $(FLAGS) -Ibuild/host -Wl,--wrap=waitpid $(COMMON) test.c -o build/test-status
	./build/test-status

test-qemu:
	$(MAKE) -C ../b10r2 test-qemu
	$(MAKE) -C ../b10r3 test-qemu
	$(MAKE) -C ../b10r4 test-qemu
	$(MAKE) -C ../b10r5 test-qemu
	mkdir -p build/mips
	$(CROSS_CC) $(MIPS) -msoft-float -nostdlib -static -mno-abicalls -fno-pic \
	  -Wl,--build-id=none,-e,_start,-z,noexecstack,-s child.S -o $(ELF)
	$(READELF) -h -l -W $(ELF) > build/child.elf.txt
	grep -q 'Type:.*EXEC' build/child.elf.txt
	awk '/GNU_STACK/ { found=1; if ($$7 != "RW") exit 1 } /INTERP|DYNAMIC/ { exit 1 } END { if (!found) exit 1 }' build/child.elf.txt
	@set -e; for i in 1 2 3; do \
	  $(QEMU) -cpu 74Kf $(ELF) & pid=$$!; status=0; wait $$pid || status=$$?; \
	  test "$$status" = "$$((32 + pid % 64))"; echo "[PASS] MIPS ELF pid $$pid exit $$status"; done
	od -An -v -tu1 $(ELF) | awk '{for(i=1;i<=NF;i++)printf "%s,",$$i;print ""}' > build/mips/image.inc
	$(CROSS_CC) $(FLAGS) -Ibuild/mips $(MIPS) $(FP) -static -Wl,--wrap=waitpid $(COMMON) test.c -o build/test-mips
	$(QEMU) -cpu 74Kf build/test-mips
	$(CROSS_CC) $(FLAGS) -Ibuild/mips $(MIPS) $(FP) -fPIC -shared -nostdlib -fno-stack-protector \
	  -fvisibility=hidden -ffunction-sections -fdata-sections \
	  -Wl,--gc-sections,--no-undefined,--exclude-libs,ALL,--version-script=$(R1)/exports.map \
	  core.c $(COMMON) -lc -lgcc -o $(SO)
	$(READELF) -h -A -d -V --dyn-syms --wide $(SO) > build/b10.elf.txt
	grep -q '0x50001007' build/b10.elf.txt
	grep -q 'Shared library: \[libc.so.6\]' build/b10.elf.txt
	test "$$(grep -c '(NEEDED)' build/b10.elf.txt)" = 1
	awk '$$5 == "GLOBAL" && $$6 == "DEFAULT" && $$NF ~ /^retro_/ {n++} END {exit n!=25}' build/b10.elf.txt
	sha256sum $(SO) $(ELF) | tee build/SHA256SUMS
	sha256sum -c build/SHA256SUMS
