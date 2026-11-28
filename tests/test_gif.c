/* Decodes a GIF with app/gif.c and writes each frame as raw RGBA, so
 * tests/check_gif.py can compare it with Pillow's decoder. */
#include <stdio.h>
#include <stdlib.h>

#include "../app/gif.h"

int main(int argc, char **argv)
{
	if (argc != 4) {
		fprintf(stderr, "usage: %s in.gif out.raw frames\n", argv[0]);
		return 2;
	}
	FILE *f = fopen(argv[1], "rb");
	if (!f)
		return 2;
	static uint8_t data[16 << 20];
	uint32_t size = (uint32_t)fread(data, 1, sizeof(data), f);
	fclose(f);
	Gif g;
	int r = gif_open(&g, data, size, 1024 * 1024);
	if (r) {
		printf("open %d\n", r);
		return 1;
	}
	uint32_t n = (uint32_t)g.width * g.height;
	uint32_t *canvas = malloc(n * 4), *saved = malloc(n * 4);
	uint8_t *idx = malloc(n);
	gif_attach(&g, canvas, saved, idx);
	FILE *o = fopen(argv[2], "wb");
	int frames = atoi(argv[3]);
	for (int i = 0; i < frames; i++) {
		uint32_t delay;
		r = gif_next_frame(&g, &delay);
		if (r) {
			printf("frame %d err %d\n", i, r);
			return 1;
		}
		fwrite(canvas, 4, n, o);
		printf("%u ", delay);
	}
	printf("\n%u %u\n", g.width, g.height);
	fclose(o);
	return 0;
}
