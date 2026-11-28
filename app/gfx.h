/* Tiny software renderer for a 960x544 A8B8G8R8 framebuffer. No SDK
 * dependencies, so the same drawing code renders previews on a PC. */
#ifndef APP_GFX_H
#define APP_GFX_H

#include <stdint.h>

#define GFX_W 960
#define GFX_H 544
#define GFX_STRIDE 960

/* Pixel layout matches SCE_DISPLAY_PIXELFORMAT_A8B8G8R8 in memory. */
#define RGB(r, g, b) (0xFF000000u | ((uint32_t)(b) << 16) | \
	((uint32_t)(g) << 8) | (uint32_t)(r))

void gfx_fill(uint32_t *fb, int x, int y, int w, int h, uint32_t c);
void gfx_blend(uint32_t *fb, int x, int y, int w, int h, uint32_t c, int alpha);
void gfx_pixel(uint32_t *fb, int x, int y, uint32_t c);
void gfx_pixel_blend(uint32_t *fb, int x, int y, uint32_t c, int alpha);
void gfx_vgradient(uint32_t *fb, int x, int y, int w, int h,
		   uint32_t top, uint32_t bottom);
void gfx_round_rect(uint32_t *fb, int x, int y, int w, int h, int r, uint32_t c);
void gfx_frame(uint32_t *fb, int x, int y, int w, int h, uint32_t c);
void gfx_circle(uint32_t *fb, int cx, int cy, int r, uint32_t c);
void gfx_ring(uint32_t *fb, int cx, int cy, int r_out, int r_in, uint32_t c);
void gfx_triangle_right(uint32_t *fb, int x, int y, int h, uint32_t c);
void gfx_triangle_up(uint32_t *fb, int x, int y, int w, uint32_t c);
uint32_t gfx_mix(uint32_t a, uint32_t b, int t256);
uint32_t gfx_shade(uint32_t c, int delta);

/* 5x7 dot-matrix font. */
int gfx_text(uint32_t *fb, int x, int y, int scale, uint32_t c, const char *s);
int gfx_text_width(int scale, const char *s);
/* Vacuum-fluorescent style: every cell shows its unlit dots faintly. */
int gfx_vfd_text(uint32_t *fb, int x, int y, int pitch, uint32_t lit,
		 uint32_t ghost, const char *s);

/* sin(i * 2pi / 64) * 1024 */
int gfx_sin64(int i);
int gfx_cos64(int i);

#endif
