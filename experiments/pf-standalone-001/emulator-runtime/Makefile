HOST_CC ?= clang
CROSS_CC ?= mipsel-linux-gnu-gcc
QEMU ?= qemu-mipsel

CORE = ../../../cores/pf000
SRC = core_host.c $(CORE)/core.c
SRC += video_bridge.c $(NATIVE)/fb_blit.c
SRC += gamepad_bridge.c audio_bridge.c frame_clock.c clock_posix.c

FLAGS = -std=c11 -Wall -Wextra -Werror -Os
FLAGS += -I$(CORE)

MIPS = -march=mips32r2 -mabi=32 -EL
MIPS += -mhard-float -mfp32
MIPS += -static -Wl,-z,noexecstack

.PHONY: host cross test-host test-qemu

build:
	mkdir -p build

host: | build
	$(HOST_CC) $(FLAGS) $(VIDEO_FLAGS) $(GAMEPAD_FLAGS) -fsanitize=address,undefined $(SRC) -o build/core-host

cross: | build
	$(CROSS_CC) $(FLAGS) $(VIDEO_FLAGS) $(GAMEPAD_FLAGS) $(MIPS) $(SRC) -o build/core-mipsel

test-host: host
	./build/core-host > build/host-frames.txt
	cat build/host-frames.txt

test-qemu: cross
	$(QEMU) -cpu 74Kf build/core-mipsel > build/mips-frames.txt
	cat build/mips-frames.txt

NATIVE = ../native-launcher
SDK_ROOT = $(NATIVE)/build/sdk

VIDEO_FLAGS = -I$(SDK_ROOT)/include -I$(NATIVE)
VIDEO_SRC = video_bridge.c test_video_bridge.c
VIDEO_SRC += $(NATIVE)/fb_blit.c

.PHONY: test-video-host test-video-qemu

test-video-host: | build
	$(HOST_CC) $(FLAGS) $(VIDEO_FLAGS) $(GAMEPAD_FLAGS) -fsanitize=address,undefined $(VIDEO_SRC) -o build/test-video-host
	./build/test-video-host

test-video-qemu: | build
	$(CROSS_CC) $(FLAGS) $(VIDEO_FLAGS) $(GAMEPAD_FLAGS) $(MIPS) $(VIDEO_SRC) -o build/test-video-mipsel
	$(QEMU) -cpu 74Kf build/test-video-mipsel

test-host: test-video-host
test-qemu: test-video-qemu

R1 = ../../pf-launcher-001-r1

GAMEPAD_FLAGS = -I$(R1)
GAMEPAD_SRC = gamepad_bridge.c test_gamepad_bridge.c

.PHONY: test-gamepad-host test-gamepad-qemu

test-gamepad-host: | build
	$(HOST_CC) $(FLAGS) $(GAMEPAD_FLAGS) -fsanitize=address,undefined $(GAMEPAD_SRC) -o build/test-gamepad-host
	./build/test-gamepad-host

test-gamepad-qemu: | build
	$(CROSS_CC) $(FLAGS) $(GAMEPAD_FLAGS) $(MIPS) $(GAMEPAD_SRC) -o build/test-gamepad-mipsel
	$(QEMU) -cpu 74Kf build/test-gamepad-mipsel

test-host: test-gamepad-host
test-qemu: test-gamepad-qemu

AUDIO_SRC = audio_bridge.c test_audio_bridge.c

.PHONY: test-audio-host test-audio-qemu

test-audio-host: | build
	$(HOST_CC) $(FLAGS) -fsanitize=address,undefined $(AUDIO_SRC) -o build/test-audio-host
	./build/test-audio-host

test-audio-qemu: | build
	$(CROSS_CC) $(FLAGS) $(MIPS) $(AUDIO_SRC) -o build/test-audio-mipsel
	$(QEMU) -cpu 74Kf build/test-audio-mipsel

test-host: test-audio-host
test-qemu: test-audio-qemu

CLOCK_SRC = frame_clock.c test_frame_clock.c

.PHONY: test-clock-host test-clock-qemu

test-clock-host: | build
	$(HOST_CC) $(FLAGS) -fsanitize=address,undefined $(CLOCK_SRC) -o build/test-clock-host
	./build/test-clock-host

test-clock-qemu: | build
	$(CROSS_CC) $(FLAGS) $(MIPS) $(CLOCK_SRC) -o build/test-clock-mipsel
	$(QEMU) -cpu 74Kf build/test-clock-mipsel

test-host: test-clock-host
test-qemu: test-clock-qemu

POSIX_SRC = clock_posix.c frame_clock.c test_clock_posix.c

.PHONY: test-posix-host test-posix-qemu

test-posix-host: | build
	$(HOST_CC) $(FLAGS) -fsanitize=address,undefined $(POSIX_SRC) -o build/test-posix-host
	./build/test-posix-host

test-posix-qemu: | build
	$(CROSS_CC) $(FLAGS) $(MIPS) $(POSIX_SRC) -o build/test-posix-mipsel
	$(QEMU) -cpu 74Kf build/test-posix-mipsel

test-host: test-posix-host
test-qemu: test-posix-qemu

.PHONY: test-paced-host test-paced-qemu

test-paced-host: host
	./build/core-host --paced > build/host-paced.txt
	tail -n 5 build/host-paced.txt

test-paced-qemu: cross
	$(QEMU) -cpu 74Kf build/core-mipsel --paced > build/mips-paced.txt
	tail -n 5 build/mips-paced.txt

test-host: test-paced-host
test-qemu: test-paced-qemu

.PHONY: golden-host golden-qemu bootstrap

bootstrap:
	$(MAKE) -C $(NATIVE) bootstrap

golden-host: test-host
	diff -u fixtures/golden-frames.txt build/host-frames.txt
	diff -u fixtures/golden-paced.txt build/host-paced.txt

golden-qemu: test-qemu
	diff -u fixtures/golden-frames.txt build/mips-frames.txt
	diff -u fixtures/golden-paced.txt build/mips-paced.txt
