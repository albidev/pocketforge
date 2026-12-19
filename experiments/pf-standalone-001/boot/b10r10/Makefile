HOST_CC ?= cc
FLAGS = -std=c11 -Os -Wall -Wextra -Werror -DR5_FIXTURE -I../b10r5 -I../b10 \
    -I../../../pf-launcher-001-r1 -I../../../../sdk/include -I../../../pf-connected-001-r2
.PHONY: test test-qemu
test:
	mkdir -p build
	$(HOST_CC) $(FLAGS) -DR10_INHERITED relay.c ../b10r7/session.c ../b10r8/collector.c -Wl,--wrap=ioctl -o build/relay
	$(HOST_CC) $(FLAGS) -DB10_R2 -DB10_R5 ../b10r5/trace.c ../b10r2/control.c \
	    ../../../../sdk/src/graphics.c ../../../../sdk/src/text.c ../b10/core.c \
	    ../b10r5/test_frontend.c ../b10r7/pair.c -Wl,--wrap=socket,--wrap=sendto -o build/frontend
	timeout -k 2s 35s python3 -B test.py
	python3 -B ../b10r11/test_routes.py

test-qemu:
	sh check.sh toolchain
