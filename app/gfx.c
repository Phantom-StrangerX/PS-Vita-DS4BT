#include "gfx.h"

static int clip(int *x, int *y, int *w, int *h)
{
	if (*x < 0) { *w += *x; *x = 0; }
	if (*y < 0) { *h += *y; *y = 0; }
	if (*x + *w > GFX_W) *w = GFX_W - *x;
	if (*y + *h > GFX_H) *h = GFX_H - *y;
	return *w > 0 && *h > 0;
}

void gfx_fill(uint32_t *fb, int x, int y, int w, int h, uint32_t c)
{
	if (!clip(&x, &y, &w, &h))
		return;
	for (int j = 0; j < h; j++) {
		uint32_t *row = fb + (y + j) * GFX_STRIDE + x;
		for (int i = 0; i < w; i++)
			row[i] = c;
	}
}

uint32_t gfx_mix(uint32_t a, uint32_t b, int t)
{
	if (t <= 0) return a;
	if (t >= 256) return b;
	uint32_t r = ((a & 0xFF) * (256 - t) + (b & 0xFF) * t) >> 8;
	uint32_t g = (((a >> 8) & 0xFF) * (256 - t) + ((b >> 8) & 0xFF) * t) >> 8;
	uint32_t bl = (((a >> 16) & 0xFF) * (256 - t) + ((b >> 16) & 0xFF) * t) >> 8;
	return 0xFF000000u | (bl << 16) | (g << 8) | r;
}

static int clamp8(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

uint32_t gfx_shade(uint32_t c, int d)
{
	return RGB(clamp8((int)(c & 0xFF) + d), clamp8((int)((c >> 8) & 0xFF) + d),
		   clamp8((int)((c >> 16) & 0xFF) + d));
}

void gfx_pixel(uint32_t *fb, int x, int y, uint32_t c)
{
	if (x >= 0 && y >= 0 && x < GFX_W && y < GFX_H)
		fb[y * GFX_STRIDE + x] = c;
}

void gfx_pixel_blend(uint32_t *fb, int x, int y, uint32_t c, int alpha)
{
	if (x >= 0 && y >= 0 && x < GFX_W && y < GFX_H)
		fb[y * GFX_STRIDE + x] = gfx_mix(fb[y * GFX_STRIDE + x], c, alpha);
}

void gfx_blend(uint32_t *fb, int x, int y, int w, int h, uint32_t c, int alpha)
{
	if (!clip(&x, &y, &w, &h))
		return;
	for (int j = 0; j < h; j++) {
		uint32_t *row = fb + (y + j) * GFX_STRIDE + x;
		for (int i = 0; i < w; i++)
			row[i] = gfx_mix(row[i], c, alpha);
	}
}

void gfx_vgradient(uint32_t *fb, int x, int y, int w, int h,
		   uint32_t top, uint32_t bottom)
{
	for (int j = 0; j < h; j++)
		gfx_fill(fb, x, y + j, w, 1, gfx_mix(top, bottom,
			h > 1 ? j * 256 / (h - 1) : 0));
}

void gfx_round_rect(uint32_t *fb, int x, int y, int w, int h, int r, uint32_t c)
{
	for (int j = 0; j < h; j++) {
		int inset = 0;
		int dy = j < r ? r - j : (j >= h - r ? j - (h - r - 1) : 0);
		if (dy) {
			while (inset < r && (r - inset) * (r - inset) + dy * dy > r * r)
				inset++;
		}
		gfx_fill(fb, x + inset, y + j, w - 2 * inset, 1, c);
	}
}

void gfx_frame(uint32_t *fb, int x, int y, int w, int h, uint32_t c)
{
	gfx_fill(fb, x, y, w, 1, c);
	gfx_fill(fb, x, y + h - 1, w, 1, c);
	gfx_fill(fb, x, y, 1, h, c);
	gfx_fill(fb, x + w - 1, y, 1, h, c);
}

void gfx_circle(uint32_t *fb, int cx, int cy, int r, uint32_t c)
{
	gfx_ring(fb, cx, cy, r, -1, c);
}

void gfx_ring(uint32_t *fb, int cx, int cy, int ro, int ri, uint32_t c)
{
	for (int dy = -ro; dy <= ro; dy++) {
		for (int dx = -ro; dx <= ro; dx++) {
			int d = dx * dx + dy * dy;
			if (d <= ro * ro && (ri < 0 || d >= ri * ri))
				gfx_pixel(fb, cx + dx, cy + dy, c);
		}
	}
}

void gfx_triangle_right(uint32_t *fb, int x, int y, int h, uint32_t c)
{
	for (int j = 0; j < h; j++) {
		int half = h / 2;
		int len = j <= half ? j : h - 1 - j;
		gfx_fill(fb, x, y + j, len + 1, 1, c);
	}
}

void gfx_triangle_up(uint32_t *fb, int x, int y, int w, uint32_t c)
{
	int h = w / 2;
	for (int j = 0; j < h; j++)
		gfx_fill(fb, x + h - 1 - j, y + j, 2 * j + 2, 1, c);
}

static const int16_t sin_table[16] = {
	0, 25, 50, 74, 98, 121, 142, 162, 181, 198, 213, 226, 237, 245, 251, 255,
};

int gfx_sin64(int i)
{
	i &= 63;
	int q = i >> 4, k = i & 15;
	int v;
	switch (q) {
	case 0: v = sin_table[k]; break;
	case 1: v = k ? sin_table[16 - k] : 256; break;
	case 2: v = -sin_table[k]; break;
	default: v = k ? -sin_table[16 - k] : -256; break;
	}
	return v * 4;
}

int gfx_cos64(int i) { return gfx_sin64(i + 16); }
