HOST_CC ?= cc
R1 = ../../../pf-launcher-001-r1
SDK = ../../../../sdk
FLAGS = -std=c11 -Wall -Wextra -Werror -Os -I$(R1) -I$(SDK)/include -I../../../pf-connected-001-r2
SRC = core.c $(SDK)/src/graphics.c $(SDK)/src/text.c
.PHONY: test test-qemu
test:
	python3 -B test_stock.py
	python3 -B test_services.py
	python3 -B test_hcdaemon.py
	python3 -B test_sandisk.py -v
	mkdir -p build
	$(HOST_CC) $(FLAGS) -fvisibility=hidden -fPIC -shared -Wl,--no-undefined,--version-script=$(R1)/exports.map $(SRC) observe.c -o build/r6.so
	$(HOST_CC) $(FLAGS) $(SDK)/src/graphics.c $(SDK)/src/text.c test.c -o build/test
	tmp=$$(mktemp -d "$$PWD/build/r6.XXXXXXXX"); \
	trap 'rm -rf "$$tmp"' EXIT; \
	set -e; test -n "$$tmp"; here=$$PWD; cd "$$tmp"; \
	sh "$$here/fixtures.sh"; timeout 15s "$$here/build/test"; \
	cp preview.rgb565 "$$here/build/"
test-qemu:
	sh -ex check.sh toolchain
