HOST_CC ?= cc
R1 = ../../../pf-launcher-001-r1
SDK = ../../../../sdk
FLAGS = -std=c11 -Wall -Wextra -Werror -Os -I$(R1) -I$(SDK)/include
GFX = $(SDK)/src/graphics.c $(SDK)/src/text.c
.PHONY: test test-qemu
test:
	mkdir -p build
	$(HOST_CC) $(FLAGS) -fvisibility=hidden -fPIC -shared -Wl,--no-undefined,--version-script=$(R1)/exports.map core.c observe.c $(GFX) -o build/r12.so
	$(HOST_CC) $(FLAGS) load.c -Lbuild -l:r12.so -o build/load
	LD_LIBRARY_PATH=build LD_BIND_NOW=1 ./build/load
	$(HOST_CC) $(FLAGS) $(GFX) test.c -o build/test
	tmp=$$(mktemp -d "$$PWD/build/r12.XXXXXXXX"); \
	trap 'rm -rf "$$tmp"' EXIT; \
	set -e; test -n "$$tmp"; here=$$PWD; cd "$$tmp"; \
	sh "$$here/fixtures.sh"; timeout 15s "$$here/build/test"; \
	cp preview.rgb565 "$$here/build/"
test-qemu:
	sh check.sh toolchain
