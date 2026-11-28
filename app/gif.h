/* Streaming animated-GIF decoder with no C library dependencies.
 * Frames are decoded one at a time onto a full-size canvas, so memory use
 * is fixed by the GIF's dimensions, not by how many frames it has. */
#ifndef APP_GIF_H
#define APP_GIF_H

#include <stdint.h>

typedef struct {
	const uint8_t *data;
	uint32_t size;
	uint16_t width, height;      /* logical screen */
	uint32_t *canvas;            /* width * height, A8B8G8R8, alpha 0 = clear */
	uint32_t *saved;             /* for "restore to previous"; may be NULL */
	uint8_t *indices;            /* width * height scratch */
	uint32_t first_frame;        /* offset of the first block after the header */
	uint32_t pos;
	uint32_t global_palette[256];
	int has_global;
	unsigned frame_index;        /* frames decoded since the last loop */
	/* disposal of the frame currently on the canvas */
	int disposal;
	uint16_t dx, dy, dw, dh;
} Gif;

enum {
	GIF_OK = 0,
	GIF_ERR_FORMAT = -1,
	GIF_ERR_TOO_BIG = -2,
	GIF_ERR_NO_FRAMES = -3,
};

/* Reads the header. Returns GIF_OK, or an error if this isn't a GIF or the
 * canvas would be larger than max_pixels. */
int gif_open(Gif *g, const uint8_t *data, uint32_t size, uint32_t max_pixels);

/* Buffers the caller provides: canvas and indices are required, each
 * width*height entries; saved may be NULL. Clears the canvas. */
void gif_attach(Gif *g, uint32_t *canvas, uint32_t *saved, uint8_t *indices);

/* Decodes the next frame onto the canvas, looping at the end. Stores the
 * frame's display time in *delay_ms. Returns GIF_OK or an error. */
int gif_next_frame(Gif *g, uint32_t *delay_ms);

#endif
