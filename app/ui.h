/* The controller screen. Pure drawing code: main.c feeds it state, and
 * tools/render_preview.c renders the same screen to a PNG on a PC. */
#ifndef UI_H
#define UI_H

#include <stdint.h>

#include "../protocol/pad_layout.h"

typedef struct {
	int plugin_ok;           /* kernel plugin answered */
	int link;                /* DS4BT_LINK_* */
	int extended;            /* host reads full DS4 reports */
	int bonded;
	uint8_t peer[6];
	uint16_t keys_down;      /* PadKey bits currently touched */
	uint32_t ds4_buttons;    /* everything being sent, for the key LEDs */
	uint8_t lx, ly, rx, ry;
	int pair_hold;           /* 0..256 progress of the PAIR hold */
	int forget_hold;         /* 0..256 progress of the FORGET hold */
	int gyro_on;
	int battery_percent;
	int charging;
	uint8_t lightbar[3];
	int finger_count;
	struct { uint16_t x, y; } finger[2];   /* DS4 touchpad coords */
	uint32_t frame;
	/* cassette picture: a GIF frame, or NULL for the spinning reels */
	const uint32_t *tape;
	int tape_w, tape_h;
	/* tape selection mode */
	int select_mode;
	int select_index, select_count;   /* 1-based position shown */
	const char *select_name;
	int select_error;                 /* the shown choice failed to load */
	int cassette_hold;                /* 0..256 hold progress on the cassette */
	int theme_shown;                  /* frames left to show the colour name */
	int theme;
} UiState;

/* Where the picture goes: the whole cassette spot, 536 x 268 (2:1). It
 * matches pad_touchpad_rect, so the GIF is the touchpad. */
#define UI_TAPE_X 212
#define UI_TAPE_Y 124
#define UI_TAPE_W 536
#define UI_TAPE_H 268

#define UI_THEME_COUNT 6

/* Picks the display/LED colour. Call before ui_draw_background (the display
 * glass is part of the background) and redraw the background after a change. */
void ui_set_theme(int theme);
const char *ui_theme_name(int theme);
void ui_draw_background(uint32_t *bg);
void ui_draw_frame(uint32_t *fb, const uint32_t *bg, const UiState *s);

#endif
