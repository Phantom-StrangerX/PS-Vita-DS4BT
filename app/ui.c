#include "ui.h"

#include "gfx.h"
#include "../protocol/ds4.h"
#include "../kernel/ds4bt_api.h"

/* Palette: graphite chassis, cream silkscreen, amber VFD, rust accents. */
#define C_BODY        RGB(27, 28, 31)
#define C_BODY_DARK   RGB(14, 14, 16)
#define C_TRIM        RGB(120, 123, 128)
#define C_TRIM_DARK   RGB(62, 64, 68)
#define C_SILK        RGB(196, 186, 165)
#define C_SILK_DIM    RGB(122, 116, 104)
/* Display and LED colours follow the chosen theme (ui_set_theme). */
#define C_GLASS       (theme_pal.glass)
#define C_GLASS_TOP   (theme_pal.glass_top)
#define C_AMBER       (theme_pal.lit)
#define C_AMBER_HOT   (theme_pal.hot)
#define C_AMBER_DIM   (theme_pal.dim)
#define C_GHOST       (theme_pal.ghost)
#define C_KEY_TOP     RGB(56, 58, 63)
#define C_KEY_BOTTOM  RGB(36, 37, 41)
#define C_KEY_LEGEND  RGB(233, 216, 180)
#define C_REC         RGB(214, 58, 46)
#define C_STRIPE1     RGB(242, 169, 59)
#define C_STRIPE2     RGB(224, 112, 43)
#define C_STRIPE3     RGB(168, 64, 42)
#define C_SHELL       RGB(46, 41, 37)
#define C_SHELL_HI    RGB(70, 63, 57)
#define C_LABEL       RGB(230, 217, 188)
#define C_LABEL_INK   RGB(64, 40, 24)
#define C_TAPE        RGB(58, 40, 30)

typedef struct {
	const char *name;
	uint8_t r, g, b;
} Theme;

/* Display colours of the era: amber gas discharge, blue-green and ice-blue
 * vacuum fluorescent, red LED, green phosphor, warm white. */
static const Theme themes[UI_THEME_COUNT] = {
	{ "AMBER",     255, 176,  62 },
	{ "VFD TEAL",   70, 255, 205 },
	{ "ICE BLUE",  110, 195, 255 },
	{ "RED LED",   255,  62,  46 },
	{ "PHOSPHOR",  120, 255,  80 },
	{ "WHITE",     236, 232, 220 },
};

static struct {
	uint32_t lit, hot, dim, ghost, glass, glass_top;
} theme_pal;

static uint32_t scaled(const Theme *t, int num, int den)
{
	return RGB(t->r * num / den, t->g * num / den, t->b * num / den);
}

void ui_set_theme(int theme)
{
	if (theme < 0 || theme >= UI_THEME_COUNT)
		theme = 0;
	const Theme *t = &themes[theme];
	theme_pal.lit = RGB(t->r, t->g, t->b);
	theme_pal.hot = RGB((t->r + 255) / 2, (t->g + 255) / 2, (t->b + 255) / 2);
	theme_pal.dim = scaled(t, 48, 100);
	theme_pal.ghost = scaled(t, 17, 100);
	theme_pal.glass = scaled(t, 7, 100);
	theme_pal.glass_top = scaled(t, 10, 100);
}

const char *ui_theme_name(int theme)
{
	if (theme < 0 || theme >= UI_THEME_COUNT)
		theme = 0;
	return themes[theme].name;
}

static uint32_t hash32(uint32_t v)
{
	v ^= v >> 16; v *= 0x7feb352dU;
	v ^= v >> 15; v *= 0x846ca68bU;
	v ^= v >> 16;
	return v;
}

static int center_x(const PadRect *r, int scale, const char *s)
{
	return r->x + (r->w - gfx_text_width(scale, s)) / 2;
}

/* ---------- static chassis ---------- */

static void brushed_metal(uint32_t *fb)
{
	for (int y = 0; y < GFX_H; y++) {
		int row = (int)(hash32((uint32_t)y * 2654435761u) % 7) - 3;
		uint32_t *line = fb + y * GFX_STRIDE;
		for (int x = 0; x < GFX_W; x++) {
			int grain = (int)(hash32((uint32_t)(y * 977 + x / 3)) & 3) - 1;
			line[x] = gfx_shade(C_BODY, row + grain);
		}
	}
	/* top-lit sheen fading downward */
	for (int y = 0; y < 200; y++)
		gfx_blend(fb, 0, y, GFX_W, 1, RGB(255, 255, 255), (200 - y) / 25);
}

static void bevel_box(uint32_t *fb, int x, int y, int w, int h)
{
	gfx_fill(fb, x - 3, y - 3, w + 6, h + 6, C_BODY_DARK);
	gfx_fill(fb, x - 2, y - 2, w + 4, 1, C_TRIM_DARK);
	gfx_fill(fb, x - 2, y + h + 1, w + 4, 1, C_TRIM);
	gfx_fill(fb, x - 2, y - 2, 1, h + 4, C_TRIM_DARK);
	gfx_fill(fb, x + w + 1, y - 2, 1, h + 4, C_TRIM);
}

static void display_glass(uint32_t *fb)
{
	const PadRect *r = &pad_display_rect;
	bevel_box(fb, r->x, r->y, r->w, r->h);
	gfx_vgradient(fb, r->x, r->y, r->w, r->h, C_GLASS_TOP, C_GLASS);
	for (int y = r->y; y < r->y + r->h; y += 2)
		gfx_blend(fb, r->x, y, r->w, 1, RGB(0, 0, 0), 40);
	/* glass reflection */
	gfx_blend(fb, r->x, r->y, r->w, 10, RGB(255, 230, 200), 10);
	/* divider before the meter section */
	gfx_fill(fb, r->x + 612, r->y + 10, 1, r->h - 20, C_GHOST);
}

static void pinstripes(uint32_t *fb)
{
	int y = 113;
	gfx_fill(fb, 24, y, 300, 2, C_STRIPE1);
	gfx_fill(fb, 24, y + 3, 300, 2, C_STRIPE2);
	gfx_fill(fb, 24, y + 6, 300, 2, C_STRIPE3);
	gfx_text(fb, 336, y, 1, C_SILK, "WIRELESS CONTROLLER SYSTEM");
	const char *model = "DUAL ANALOG  BLUETOOTH HID  MODEL VX-4";
	gfx_text(fb, 936 - gfx_text_width(1, model), y, 1, C_SILK_DIM, model);
}

static void screw(uint32_t *fb, int cx, int cy)
{
	gfx_circle(fb, cx, cy, 5, RGB(20, 18, 16));
	gfx_circle(fb, cx, cy, 4, RGB(150, 146, 140));
	gfx_fill(fb, cx - 3, cy, 7, 1, RGB(60, 56, 52));
	gfx_fill(fb, cx, cy - 3, 1, 7, RGB(60, 56, 52));
}

static void cassette_shell(uint32_t *fb)
{
	const PadRect *r = &pad_touchpad_rect;
	int x = r->x, y = r->y, w = r->w, h = r->h;
	gfx_round_rect(fb, x - 3, y - 3, w + 6, h + 6, 14, C_BODY_DARK);
	gfx_round_rect(fb, x, y, w, h, 12, C_SHELL);
	gfx_round_rect(fb, x + 2, y + 2, w - 4, 6, 4, C_SHELL_HI);
	screw(fb, x + 16, y + 16);
	screw(fb, x + w - 17, y + 16);
	screw(fb, x + 16, y + h - 17);
	screw(fb, x + w - 17, y + h - 17);

	/* paper label with the classic stripe band */
	int lx = x + 34, ly = y + 16, lw = w - 68, lh = 172;
	gfx_round_rect(fb, lx, ly, lw, lh, 6, C_LABEL);
	gfx_fill(fb, lx, ly + 10, lw, 6, C_STRIPE1);
	gfx_fill(fb, lx, ly + 16, lw, 6, C_STRIPE2);
	gfx_fill(fb, lx, ly + 22, lw, 6, C_STRIPE3);
	gfx_text(fb, lx + 12, ly + 36, 2, C_LABEL_INK, "WIRELESS CONTROLLER");
	gfx_text(fb, lx + lw - 30, ly + 36, 3, C_STRIPE3, "A");
	gfx_text(fb, lx + 12, ly + 58, 1, C_LABEL_INK,
		 "TYPE II  HIGH POSITION  TOUCH PAD");
	for (int i = 0; i < 2; i++)
		gfx_fill(fb, lx + 12, ly + 150 + i * 10, lw - 24, 1,
			 RGB(190, 176, 148));

	/* reel window */
	int wx = lx + 48, wy = ly + 70, ww = lw - 96, wh = 72;
	gfx_round_rect(fb, wx - 2, wy - 2, ww + 4, wh + 4, 10, RGB(28, 24, 22));
	gfx_round_rect(fb, wx, wy, ww, wh, 9, RGB(16, 13, 12));

	/* head opening at the bottom */
	int tx = x + 120, ty = y + h - 50, tw = w - 240;
	for (int j = 0; j < 40; j++) {
		int inset = (40 - j) / 3;
		gfx_fill(fb, tx - 20 + inset, ty + j, tw + 40 - 2 * inset, 1,
			 gfx_shade(C_SHELL, -10));
	}
	for (int i = 0; i < 5; i++) {
		int hx = tx + 10 + i * (tw - 20) / 4;
		gfx_round_rect(fb, hx - 7, ty + 14, 14, 14, 4, RGB(12, 10, 9));
	}
}

static void key_body(uint32_t *fb, const PadRect *r, int pressed)
{
	int off = pressed ? 3 : 0;
	gfx_fill(fb, r->x, r->y + 4, r->w, r->h - 4 + 3, C_BODY_DARK);
	gfx_vgradient(fb, r->x + 1, r->y + 1 + off, r->w - 2, r->h - 5,
		      pressed ? gfx_shade(C_KEY_TOP, -12) : C_KEY_TOP,
		      pressed ? gfx_shade(C_KEY_BOTTOM, -10) : C_KEY_BOTTOM);
	gfx_fill(fb, r->x + 1, r->y + 1 + off, r->w - 2, 1,
		 pressed ? C_KEY_TOP : RGB(92, 95, 101));
	gfx_fill(fb, r->x + 1, r->y + r->h - 5 + off, r->w - 2, 1, RGB(18, 18, 20));
	/* fine vertical ribs, like a deck's piano keys */
	for (int i = r->x + 10; i < r->x + r->w - 10; i += 4)
		gfx_blend(fb, i, r->y + r->h - 18 + off, 1, 8, RGB(0, 0, 0), 50);
}

typedef struct {
	const char *legend;
	const char *caption;
	int symbol;   /* 0 none, 1 record, 2 play, 3 pause, 4 wave, 5 eject */
} KeyFace;

static const KeyFace key_faces[PAD_KEY_COUNT] = {
	[PAD_KEY_L2]     = { "L2", "TRIGGER", 0 },
	[PAD_KEY_R2]     = { "R2", "TRIGGER", 0 },
	[PAD_KEY_L3]     = { "L3", "STICK PUSH", 0 },
	[PAD_KEY_R3]     = { "R3", "STICK PUSH", 0 },
	[PAD_KEY_PAIR]   = { "PAIR", "HOLD", 1 },
	[PAD_KEY_PS]     = { "PS", "HOME", 2 },
	[PAD_KEY_CLICK]  = { "CLICK", "TOUCH PAD", 3 },
	[PAD_KEY_GYRO]   = { "GYRO", "MOTION", 4 },
	[PAD_KEY_FORGET] = { "FORGET", "HOLD", 5 },
};

static void key_symbol(uint32_t *fb, int symbol, int x, int y, uint32_t c)
{
	switch (symbol) {
	case 1: gfx_circle(fb, x + 8, y + 8, 8, C_REC); break;
	case 2: gfx_triangle_right(fb, x + 2, y - 2, 21, c); break;
	case 3:
		gfx_fill(fb, x + 2, y, 5, 17, c);
		gfx_fill(fb, x + 11, y, 5, 17, c);
		break;
	case 4:
		for (int i = 0; i < 20; i++) {
			int yy = y + 8 - gfx_sin64(i * 64 / 10) * 6 / 1024;
			gfx_fill(fb, x + i, yy, 2, 3, c);
		}
		break;
	case 5:
		gfx_triangle_up(fb, x, y, 18, c);
		gfx_fill(fb, x, y + 12, 18, 4, c);
		break;
	default: break;
	}
}

static void draw_key(uint32_t *fb, int k, int pressed, int led, int hold)
{
	const PadRect *r = &pad_key_rects[k];
	const KeyFace *f = &key_faces[k];
	int off = pressed ? 3 : 0;
	key_body(fb, r, pressed);

	/* indicator window */
	int lx = r->x + 12, ly = r->y + 12 + off;
	gfx_fill(fb, lx - 1, ly - 1, 30, 8, RGB(8, 6, 5));
	if (led) {
		gfx_blend(fb, lx - 4, ly - 4, 36, 14, C_AMBER, 60);
		gfx_fill(fb, lx, ly, 28, 6, C_AMBER);
		gfx_fill(fb, lx + 2, ly + 1, 24, 2, C_AMBER_HOT);
	} else {
		gfx_fill(fb, lx, ly, 28, 6, C_GHOST);
	}

	int big = k <= PAD_KEY_R3 ? 5 : 3;
	int text_y = r->y + (k <= PAD_KEY_R3 ? 38 : 34) + off;
	int text_x = center_x(r, big, f->legend);
	if (f->symbol) {
		int sym_w = 26;
		text_x = r->x + (r->w - gfx_text_width(big, f->legend) - sym_w) / 2 +
			sym_w;
		key_symbol(fb, f->symbol, text_x - sym_w, text_y + 2,
			   C_KEY_LEGEND);
	}
	gfx_text(fb, text_x, text_y, big, C_KEY_LEGEND, f->legend);
	gfx_text(fb, center_x(r, 1, f->caption),
		 r->y + r->h - (k <= PAD_KEY_R3 ? 34 : 30) + off, 1, C_SILK_DIM,
		 f->caption);

	if (hold > 0) {
		int w = (r->w - 24) * (hold > 256 ? 256 : hold) / 256;
		gfx_fill(fb, r->x + 12, r->y + r->h - 16 + off, r->w - 24, 4, C_GHOST);
		gfx_fill(fb, r->x + 12, r->y + r->h - 16 + off, w, 4,
			 k == PAD_KEY_PAIR ? C_REC : C_AMBER);
	}
}

void ui_draw_background(uint32_t *bg)
{
	brushed_metal(bg);
	display_glass(bg);
	pinstripes(bg);
	cassette_shell(bg);
	/* recessed wells under the key banks */
	for (int k = 0; k < PAD_KEY_COUNT; k++) {
		const PadRect *r = &pad_key_rects[k];
		gfx_fill(bg, r->x - 4, r->y - 4, r->w + 8, r->h + 11, C_BODY_DARK);
	}
	gfx_text(bg, 24, 528, 1, C_SILK_DIM,
		 "L/R = L1/R1   START = OPTIONS   SELECT = SHARE");
	const char *right = "HOLD PS BUTTON TO LEAVE";
	gfx_text(bg, 936 - gfx_text_width(1, right), 528, 1, C_SILK_DIM, right);
}

/* ---------- live parts ---------- */

static void meter(uint32_t *fb, int x, int y, const char *label, int value)
{
	/* 16 segments, value 0..16 */
	gfx_vfd_text(fb, x, y, 3, C_AMBER, C_GHOST, label);
	for (int i = 0; i < 16; i++) {
		int sx = x + 22 + i * 15;
		uint32_t c = i < value ? (i >= 13 ? C_AMBER_HOT : C_AMBER) : C_GHOST;
		if (i < value)
			gfx_blend(fb, sx - 1, y - 1, 14, 22, C_AMBER, 50);
		gfx_fill(fb, sx, y, 12, 20, c);
	}
}

static int stick_level(uint8_t x, uint8_t y)
{
	int dx = (int)x - 128, dy = (int)y - 128;
	int m = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) ?
		(dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy);
	return m < 12 ? 0 : m * 16 / 128;
}

static void draw_display(uint32_t *fb, const UiState *s)
{
	const PadRect *r = &pad_display_rect;
	int x = r->x + 18, y1 = r->y + 16, y2 = r->y + 56;
	const char *line1, *line2 = NULL;

	if (!s->plugin_ok) {
		line1 = "PLUGIN NOT LOADED";
		line2 = "ADD DS4BT.SKPRX TO *KERNEL";
	} else {
		switch (s->link) {
		case DS4BT_LINK_CONNECTED:
			line1 = s->extended ? "LINK  ON AIR    DS4" : "LINK  ON AIR";
			break;
		case DS4BT_LINK_DISCOVERABLE:
			line1 = (s->frame / 30) & 1 ? "PAIRING" : "PAIRING  ...";
			line2 = "PC: ADD BLUETOOTH DEVICE";
			break;
		case DS4BT_LINK_CONNECTING:
			line1 = (s->frame / 20) & 1 ? "SEARCHING" : "SEARCHING  >>";
			break;
		default:
			line1 = "STANDBY";
			break;
		}
		if (!line2) {
			if (s->bonded) {
				/* Never show the PC's Bluetooth address: screenshots
				 * of this screen get shared. */
				/* A real DS4 reconnects when you press a button; say so
				 * whenever the link is down. */
				line2 = s->link == DS4BT_LINK_IDLE ?
					"PRESS X TO CONNECT" : "HOST PAIRED";
			} else {
				line2 = "NO HOST  HOLD PAIR";
			}
		}
	}
	char sel1[24], sel2[40];
	if (s->theme_shown > 0 && !s->select_mode) {
		char *p = sel1;
		for (const char *t = "COLOR  "; *t; t++)
			*p++ = *t;
		for (const char *t = ui_theme_name(s->theme); *t; t++)
			*p++ = *t;
		*p = 0;
		line1 = sel1;
		line2 = "TAP DISPLAY FOR NEXT";
	}
	if (s->select_mode) {
		/* "TAPE SELECT  2/5" and the file name */
		char *p = sel1;
		for (const char *t = "TAPE SELECT  "; *t; t++)
			*p++ = *t;
		int a = s->select_index, b = s->select_count;
		if (a >= 10) *p++ = (char)('0' + a / 10 % 10);
		*p++ = (char)('0' + a % 10);
		*p++ = '/';
		if (b >= 10) *p++ = (char)('0' + b / 10 % 10);
		*p++ = (char)('0' + b % 10);
		*p = 0;
		line1 = sel1;
		p = sel2;
		if (s->select_error)
			for (const char *t = "CAN'T PLAY "; *t; t++)
				*p++ = *t;
		const char *n = s->select_name ? s->select_name : "";
		while (*n && p < sel2 + 30)
			*p++ = *n++;
		if (*n) {
			p[-2] = '.';
			p[-1] = '.';
		}
		*p = 0;
		line2 = sel2;
	}
	gfx_vfd_text(fb, x, y1, 4, C_AMBER, C_GHOST, line1);
	gfx_vfd_text(fb, x, y2, 3, C_AMBER, C_GHOST, line2);

	/* meter section */
	int mx = r->x + 632;
	meter(fb, mx, r->y + 12, "L", stick_level(s->lx, s->ly));
	meter(fb, mx, r->y + 38, "R", stick_level(s->rx, s->ry));
	char bat[12] = "BAT ";
	int level = s->battery_percent < 0 ? 0 : (s->battery_percent + 9) / 20;
	for (int i = 0; i < 5; i++)
		bat[4 + i] = i < level ? '|' : ' ';
	bat[9] = 0;
	gfx_vfd_text(fb, mx, r->y + 66, 3, C_AMBER, C_GHOST, bat);
	gfx_vfd_text(fb, mx + 168, r->y + 66, 3,
		     s->gyro_on ? C_AMBER : C_GHOST, C_GHOST, "GYRO");
	if (s->charging)
		gfx_vfd_text(fb, mx + 132, r->y + 66, 3, C_AMBER, C_GHOST, "+");
}

static void reel(uint32_t *fb, int cx, int cy, int pack, int angle)
{
	gfx_circle(fb, cx, cy, pack, C_TAPE);
	gfx_ring(fb, cx, cy, pack, pack - 2, gfx_shade(C_TAPE, 18));
	gfx_circle(fb, cx, cy, 18, RGB(222, 214, 200));
	gfx_circle(fb, cx, cy, 11, RGB(16, 13, 12));
	for (int t = 0; t < 6; t++) {
		int a = angle + t * 64 / 6;
		int tx = cx + gfx_cos64(a) * 12 / 1024;
		int ty = cy + gfx_sin64(a) * 12 / 1024;
		gfx_fill(fb, tx - 2, ty - 2, 4, 4, RGB(222, 214, 200));
	}
}

/* Scales the GIF to cover the label (cropping the overflow, never
 * stretching), nearest neighbour. Clear pixels show dark glass. */
static void draw_tape_picture(uint32_t *fb, const UiState *s)
{
	int sw = s->tape_w, sh = s->tape_h;
	/* source pixels per destination pixel, 16.16, the smaller of the two
	 * ratios so the picture covers the whole label */
	uint32_t step_x = ((uint32_t)sw << 16) / UI_TAPE_W;
	uint32_t step_y = ((uint32_t)sh << 16) / UI_TAPE_H;
	uint32_t step = step_x < step_y ? step_x : step_y;
	uint32_t x0 = (((uint32_t)sw << 16) - step * UI_TAPE_W) / 2;
	uint32_t y0 = (((uint32_t)sh << 16) - step * UI_TAPE_H) / 2;
	static uint16_t col[UI_TAPE_W];
	for (int x = 0; x < UI_TAPE_W; x++) {
		uint32_t sx = (x0 + step * (uint32_t)x + step / 2) >> 16;
		col[x] = (uint16_t)(sx < (uint32_t)sw ? sx : (uint32_t)sw - 1);
	}
	for (int y = 0; y < UI_TAPE_H; y++) {
		uint32_t sy = (y0 + step * (uint32_t)y + step / 2) >> 16;
		if (sy >= (uint32_t)sh)
			sy = (uint32_t)sh - 1;
		const uint32_t *src = s->tape + sy * (uint32_t)sw;
		uint32_t *dst = fb + (UI_TAPE_Y + y) * GFX_STRIDE + UI_TAPE_X;
		for (int x = 0; x < UI_TAPE_W; x++) {
			uint32_t c = src[col[x]];
			dst[x] = (c >> 24) ? c : C_GLASS;
		}
	}
	/* dark bezel so it sits in the panel like a screen */
	gfx_frame(fb, UI_TAPE_X - 1, UI_TAPE_Y - 1, UI_TAPE_W + 2, UI_TAPE_H + 2,
		  C_BODY_DARK);
	gfx_frame(fb, UI_TAPE_X - 2, UI_TAPE_Y - 2, UI_TAPE_W + 4, UI_TAPE_H + 4,
		  C_BODY_DARK);
}

static void draw_reels(uint32_t *fb, const UiState *s)
{
	const PadRect *r = &pad_touchpad_rect;
	int lx = r->x + 34, lw = r->w - 68;
	int wx = lx + 48, wy = r->y + 16 + 70, ww = lw - 96, wh = 72;
	int spinning = s->plugin_ok && s->link == DS4BT_LINK_CONNECTED;
	int angle = spinning ? -(int)(s->frame & 63) : 0;
	int cy = wy + wh / 2;
	/* tape between the packs */
	gfx_fill(fb, wx + 60, cy + 30, ww - 120, 2, C_TAPE);
	reel(fb, wx + 64, cy, 33, angle);
	reel(fb, wx + ww - 64, cy, 25, angle + 7);
	/* window glare */
	gfx_blend(fb, wx + 4, wy + 3, ww - 8, 6, RGB(255, 255, 255), 18);
}

static void draw_selection(uint32_t *fb, const UiState *s)
{
	const PadRect *r = &pad_touchpad_rect;
	/* blinking amber frame round the label */
	uint32_t c = (s->frame / 20) & 1 ? C_AMBER : C_AMBER_DIM;
	for (int i = 0; i < 3; i++)
		gfx_frame(fb, UI_TAPE_X - 4 - i, UI_TAPE_Y - 4 - i,
			  UI_TAPE_W + 8 + 2 * i, UI_TAPE_H + 8 + 2 * i, c);
	/* hint on a dark band across the bottom of the picture */
	const char *hint = "TAP: NEXT      HOLD: SET";
	gfx_blend(fb, UI_TAPE_X, UI_TAPE_Y + UI_TAPE_H - 30, UI_TAPE_W, 30,
		  C_BODY_DARK, 190);
	gfx_text(fb, r->x + (r->w - gfx_text_width(2, hint)) / 2,
		 UI_TAPE_Y + UI_TAPE_H - 23, 2, C_AMBER, hint);
}

static void draw_cassette(uint32_t *fb, const UiState *s)
{
	const PadRect *r = &pad_touchpad_rect;
	if (s->tape && s->tape_w > 0 && s->tape_h > 0)
		draw_tape_picture(fb, s);
	else
		draw_reels(fb, s);
	if (s->select_mode)
		draw_selection(fb, s);
	if (s->cassette_hold > 0) {
		int w = UI_TAPE_W * (s->cassette_hold > 256 ? 256 : s->cassette_hold) / 256;
		gfx_fill(fb, UI_TAPE_X, UI_TAPE_Y + UI_TAPE_H - 5, w, 5, C_AMBER_HOT);
	}

	for (int i = 0; i < s->finger_count && i < 2; i++) {
		int fx = r->x + s->finger[i].x * r->w / DS4_TOUCH_WIDTH;
		int fy = r->y + s->finger[i].y * r->h / DS4_TOUCH_HEIGHT;
		gfx_ring(fb, fx, fy, 16, 13, C_AMBER);
		gfx_ring(fb, fx, fy, 20, 17, C_AMBER_DIM);
		gfx_fill(fb, fx - 1, fy - 24, 2, 8, C_AMBER);
		gfx_fill(fb, fx - 1, fy + 17, 2, 8, C_AMBER);
		gfx_fill(fb, fx - 24, fy - 1, 8, 2, C_AMBER);
		gfx_fill(fb, fx + 17, fy - 1, 8, 2, C_AMBER);
	}

	/* lightbar: a thin strip along the shell's top edge in the host's colour */
	if (s->lightbar[0] | s->lightbar[1] | s->lightbar[2])
		gfx_fill(fb, r->x + 40, r->y + 3, r->w - 80, 3,
			 RGB(s->lightbar[0], s->lightbar[1], s->lightbar[2]));
}

void ui_draw_frame(uint32_t *fb, const uint32_t *bg, const UiState *s)
{
	const uint32_t *src = bg;
	uint32_t *dst = fb;
	for (int i = 0; i < GFX_STRIDE * GFX_H; i++)
		dst[i] = src[i];

	draw_display(fb, s);
	draw_cassette(fb, s);

	static const uint32_t key_buttons[PAD_KEY_COUNT] = {
		[PAD_KEY_L2] = DS4_BTN_L2, [PAD_KEY_R2] = DS4_BTN_R2,
		[PAD_KEY_L3] = DS4_BTN_L3, [PAD_KEY_R3] = DS4_BTN_R3,
		[PAD_KEY_PS] = DS4_BTN_PS, [PAD_KEY_CLICK] = DS4_BTN_TOUCHPAD,
	};
	for (int k = 0; k < PAD_KEY_COUNT; k++) {
		int pressed = (s->keys_down >> k) & 1;
		int led = key_buttons[k] ? (s->ds4_buttons & key_buttons[k]) != 0 :
			pressed;
		int hold = 0;
		if (k == PAD_KEY_PAIR) {
			hold = s->pair_hold;
			led = led || (s->link == DS4BT_LINK_DISCOVERABLE &&
				      ((s->frame / 15) & 1));
		} else if (k == PAD_KEY_FORGET) {
			hold = s->forget_hold;
		} else if (k == PAD_KEY_GYRO) {
			led = s->gyro_on;
		}
		draw_key(fb, k, pressed, led, hold);
	}
}
