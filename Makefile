# Host-side unit tests for the protocol layer. The Vita builds use CMake + VitaSDK.
CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -O2

test: build/test_ds4 build/test_gesture build/test_gif
	./build/test_ds4
	./build/test_gesture
	python3 tests/check_gif.py build/test_gif build/gif

build/test_gesture: tests/test_gesture.c app/gesture.c app/gesture.h protocol/pad_layout.c
	mkdir -p build
	$(CC) $(CFLAGS) -o $@ tests/test_gesture.c app/gesture.c protocol/pad_layout.c

build/test_gif: tests/test_gif.c app/gif.c app/gif.h
	mkdir -p build
	$(CC) $(CFLAGS) -o $@ tests/test_gif.c app/gif.c

build/test_ds4: tests/test_ds4.c protocol/ds4.c protocol/ds4_sdp.c protocol/vita_map.c protocol/pad_layout.c protocol/pad_layout.h protocol/ds4.h protocol/ds4_sdp.h protocol/vita_map.h
	mkdir -p build
	$(CC) $(CFLAGS) -o $@ tests/test_ds4.c protocol/ds4.c protocol/ds4_sdp.c protocol/vita_map.c protocol/pad_layout.c

clean:
	rm -rf build

.PHONY: test clean

# PNG previews of the controller screen (needs Pillow for the PNG step).
preview:
	mkdir -p build
	$(CC) $(CFLAGS) -o build/render_preview tools/render_preview.c app/ui.c app/gfx.c app/font.c app/gif.c protocol/pad_layout.c
	python3 tools/make_sample_tape.py docs/sample-tape.gif
	for s in connected pairing noplugin; do ./build/render_preview build/$$s.ppm $$s; done
	for s in tape select; do ./build/render_preview build/$$s.ppm $$s docs/sample-tape.gif 5; done
	python3 -c "from PIL import Image; [Image.open(f'build/{s}.ppm').save(f'docs/screen-{s}.png') for s in ('connected','pairing','noplugin','tape','select')]"

.PHONY: preview
