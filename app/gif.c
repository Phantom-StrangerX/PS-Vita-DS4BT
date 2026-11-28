#include "gif.h"

/* Same layout as gfx.h's RGB(): A8B8G8R8 in memory. */
#define GIF_RGB(r, g, b) (0xFF000000u | ((uint32_t)(b) << 16) | \
	((uint32_t)(g) << 8) | (uint32_t)(r))

#define MIN_DELAY_MS 20U
#define DEFAULT_DELAY_MS 100U

static void fill32(uint32_t *p, uint32_t v, uint32_t n)
{
	while (n--)
		*p++ = v;
}

static void copy32(uint32_t *d, const uint32_t *s, uint32_t n)
{
	while (n--)
		*d++ = *s++;
}

static void read_palette(const uint8_t *p, int count, uint32_t *out)
{
	for (int i = 0; i < count; i++, p += 3)
		out[i] = GIF_RGB(p[0], p[1], p[2]);
}

int gif_open(Gif *g, const uint8_t *data, uint32_t size, uint32_t max_pixels)
{
	uint8_t *z = (uint8_t *)g;
	for (unsigned i = 0; i < sizeof(*g); i++)
		z[i] = 0;
	if (size < 13 || data[0] != 'G' || data[1] != 'I' || data[2] != 'F' ||
	    data[3] != '8' || (data[4] != '7' && data[4] != '9') || data[5] != 'a')
		return GIF_ERR_FORMAT;
	g->data = data;
	g->size = size;
	g->width = (uint16_t)(data[6] | data[7] << 8);
	g->height = (uint16_t)(data[8] | data[9] << 8);
	if (!g->width || !g->height)
		return GIF_ERR_FORMAT;
	if ((uint32_t)g->width * g->height > max_pixels)
		return GIF_ERR_TOO_BIG;
	uint8_t flags = data[10];
	uint32_t pos = 13;
	if (flags & 0x80) {
		int count = 2 << (flags & 7);
		if (pos + 3U * count > size)
			return GIF_ERR_FORMAT;
		read_palette(data + pos, count, g->global_palette);
		g->has_global = 1;
		pos += 3U * count;
	}
	g->first_frame = pos;
	g->pos = pos;
	return GIF_OK;
}

void gif_attach(Gif *g, uint32_t *canvas, uint32_t *saved, uint8_t *indices)
{
	g->canvas = canvas;
	g->saved = saved;
	g->indices = indices;
	fill32(canvas, 0, (uint32_t)g->width * g->height);
	g->disposal = 0;
}

/* Skips a chain of data sub-blocks. */
static uint32_t skip_blocks(const Gif *g, uint32_t pos)
{
	while (pos < g->size) {
		uint8_t n = g->data[pos++];
		if (!n)
			break;
		pos += n;
	}
	return pos;
}

typedef struct {
	const Gif *g;
	uint32_t pos;       /* next byte in the sub-block chain */
	uint32_t left;      /* bytes left in the current sub-block */
	uint32_t bits;
	int nbits;
	int ended;
} BitReader;

static int next_byte(BitReader *r)
{
	if (r->ended)
		return -1;
	if (!r->left) {
		if (r->pos >= r->g->size) {
			r->ended = 1;
			return -1;
		}
		r->left = r->g->data[r->pos++];
		if (!r->left) {
			r->ended = 1;
			return -1;
		}
	}
	if (r->pos >= r->g->size) {
		r->ended = 1;
		return -1;
	}
	r->left--;
	return r->g->data[r->pos++];
}

static int read_code(BitReader *r, int size)
{
	while (r->nbits < size) {
		int b = next_byte(r);
		if (b < 0)
			return -1;
		r->bits |= (uint32_t)b << r->nbits;
		r->nbits += 8;
	}
	int code = (int)(r->bits & ((1u << size) - 1));
	r->bits >>= size;
	r->nbits -= size;
	return code;
}

/* LZW-decodes up to `count` palette indices. Missing pixels (a truncated
 * file) are left as index 0 but marked absent via the return value. */
static uint32_t lzw_decode(Gif *g, uint32_t pos, int min_size,
			   uint8_t *out, uint32_t count, uint32_t *end_pos)
{
	static uint16_t prefix[4096];
	static uint8_t suffix[4096];
	static uint8_t stack[4097];
	BitReader r = { g, pos, 0, 0, 0, 0 };
	int clear = 1 << min_size, eoi = clear + 1;
	int size = min_size + 1, next = clear + 2;
	int prev = -1;
	uint8_t first = 0;
	uint32_t n = 0;

	for (int i = 0; i < clear; i++) {
		prefix[i] = 0xFFFF;
		suffix[i] = (uint8_t)i;
	}
	while (n < count) {
		int code = read_code(&r, size);
		if (code < 0 || code == eoi)
			break;
		if (code == clear) {
			size = min_size + 1;
			next = clear + 2;
			prev = -1;
			continue;
		}
		if (prev < 0) {
			if (code >= clear)
				break;
			first = (uint8_t)code;
			out[n++] = first;
			prev = code;
			continue;
		}
		int sp = 0, cur = code;
		if (code >= next) {
			if (code > next)
				break;           /* corrupt */
			stack[sp++] = first;
			cur = prev;
		}
		while (cur >= clear && sp < 4096) {
			stack[sp++] = suffix[cur];
			cur = prefix[cur];
		}
		if (cur >= clear)
			break;
		stack[sp++] = (uint8_t)cur;
		first = (uint8_t)cur;
		while (sp && n < count)
			out[n++] = stack[--sp];
		if (next < 4096) {
			prefix[next] = (uint16_t)prev;
			suffix[next] = first;
			next++;
			if (next == (1 << size) && size < 12)
				size++;
		}
		prev = code;
	}
	/* Skip whatever the encoder left in this image's block chain. */
	uint32_t p = r.pos + r.left;
	if (!r.ended)
		p = skip_blocks(g, p);
	*end_pos = p;
	return n;
}

static void dispose_previous(Gif *g)
{
	uint32_t w = g->width;
	if (g->disposal == 2) {
		for (uint32_t y = 0; y < g->dh; y++)
			fill32(g->canvas + (g->dy + y) * w + g->dx, 0, g->dw);
	} else if (g->disposal == 3 && g->saved) {
		for (uint32_t y = 0; y < g->dh; y++)
			copy32(g->canvas + (g->dy + y) * w + g->dx,
			       g->saved + (g->dy + y) * w + g->dx, g->dw);
	}
	g->disposal = 0;
}

int gif_next_frame(Gif *g, uint32_t *delay_ms)
{
	int disposal = 0, transparent = -1;
	uint32_t delay = 0;
	int looped = 0;

	for (;;) {
		if (g->pos >= g->size || g->data[g->pos] == 0x3B) {
			/* End of file: loop, unless there was nothing to show. */
			if (looped || !g->frame_index)
				return GIF_ERR_NO_FRAMES;
			looped = 1;
			g->pos = g->first_frame;
			g->frame_index = 0;
			fill32(g->canvas, 0, (uint32_t)g->width * g->height);
			g->disposal = 0;
			continue;
		}
		uint8_t block = g->data[g->pos++];
		if (block == 0x21) {
			if (g->pos >= g->size)
				return GIF_ERR_FORMAT;
			uint8_t label = g->data[g->pos++];
			if (label == 0xF9 && g->pos + 5 < g->size &&
			    g->data[g->pos] >= 4) {
				const uint8_t *e = g->data + g->pos + 1;
				disposal = (e[0] >> 2) & 7;
				delay = (uint32_t)(e[1] | e[2] << 8) * 10U;
				transparent = (e[0] & 1) ? e[3] : -1;
			}
			g->pos = skip_blocks(g, g->pos);
			continue;
		}
		if (block != 0x2C) {
			/* Unknown block: treat as the end of the animation. */
			g->pos = g->size;
			continue;
		}
		if (g->pos + 9 > g->size)
			return GIF_ERR_FORMAT;
		const uint8_t *d = g->data + g->pos;
		uint32_t fx = d[0] | d[1] << 8, fy = d[2] | d[3] << 8;
		uint32_t fw = d[4] | d[5] << 8, fh = d[6] | d[7] << 8;
		uint8_t flags = d[8];
		g->pos += 9;
		uint32_t local_palette[256];
		const uint32_t *palette = g->global_palette;
		int palette_count = g->has_global ? 256 : 0;
		if (flags & 0x80) {
			int count = 2 << (flags & 7);
			if (g->pos + 3U * count > g->size)
				return GIF_ERR_FORMAT;
			read_palette(g->data + g->pos, count, local_palette);
			for (int i = count; i < 256; i++)
				local_palette[i] = GIF_RGB(0, 0, 0);
			palette = local_palette;
			palette_count = 256;
			g->pos += 3U * count;
		}
		if (g->pos >= g->size)
			return GIF_ERR_FORMAT;
		int min_size = g->data[g->pos++];
		if (min_size < 2 || min_size > 11)
			return GIF_ERR_FORMAT;

		/* Clip the frame to the canvas. */
		uint32_t cw = 0, ch = 0;
		if (fx < g->width && fy < g->height) {
			cw = fx + fw > g->width ? g->width - fx : fw;
			ch = fy + fh > g->height ? g->height - fy : fh;
		}
		uint32_t count = fw * fh;
		uint32_t limit = (uint32_t)g->width * g->height;
		uint32_t decoded = 0;
		uint32_t end = g->pos;
		if (count <= limit) {
			decoded = lzw_decode(g, g->pos, min_size, g->indices,
					     count, &end);
		} else {
			/* Frame bigger than the canvas: can't hold it, skip it. */
			end = skip_blocks(g, g->pos);
			cw = ch = 0;
		}
		g->pos = end;

		dispose_previous(g);
		/* "Restore previous" on the first frame would blank the picture;
		 * keep it, as most decoders do. */
		if (disposal == 3 && !g->frame_index)
			disposal = 1;
		if (disposal == 3 && g->saved)
			copy32(g->saved, g->canvas, limit);

		int interlaced = (flags & 0x40) != 0;
		static const uint8_t start[4] = { 0, 4, 2, 1 };
		static const uint8_t step[4] = { 8, 8, 4, 2 };
		uint32_t row_index = 0;
		for (int pass = 0; pass < (interlaced ? 4 : 1); pass++) {
			uint32_t y0 = interlaced ? start[pass] : 0;
			uint32_t dy = interlaced ? step[pass] : 1;
			for (uint32_t y = y0; y < fh; y += dy, row_index++) {
				if (y >= ch)
					continue;
				const uint8_t *src = g->indices + row_index * fw;
				uint32_t *dst = g->canvas + (fy + y) * g->width + fx;
				for (uint32_t x = 0; x < cw; x++) {
					if (row_index * fw + x >= decoded)
						break;
					int idx = src[x];
					if (idx == transparent || idx >= palette_count)
						continue;
					dst[x] = palette[idx];
				}
			}
		}
		g->disposal = disposal;
		g->dx = (uint16_t)fx;
		g->dy = (uint16_t)fy;
		g->dw = (uint16_t)cw;
		g->dh = (uint16_t)ch;
		g->frame_index++;
		*delay_ms = delay < MIN_DELAY_MS ? DEFAULT_DELAY_MS : delay;
		return GIF_OK;
	}
}
