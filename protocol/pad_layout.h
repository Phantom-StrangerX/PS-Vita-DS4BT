/*
 * Front touchscreen layout, shared by the renderer (app/) and the input
 * mapping so what you see is exactly what you press. Screen coordinates
 * are 960x544; the front touch panel reports 1920x1088 (2x).
 */
#ifndef PAD_LAYOUT_H
#define PAD_LAYOUT_H

#include <stdint.h>

#define PAD_SCREEN_W 960
#define PAD_SCREEN_H 544
#define PAD_TOUCH_SCALE 2
#define PAD_MAX_TOUCHES 6

typedef struct {
	int16_t x, y, w, h;
} PadRect;

enum PadKey {
	PAD_KEY_L2 = 0,
	PAD_KEY_R2,
	PAD_KEY_L3,
	PAD_KEY_R3,
	PAD_KEY_PAIR,    /* hold: open a new pairing window */
	PAD_KEY_PS,
	PAD_KEY_CLICK,   /* touchpad click */
	PAD_KEY_GYRO,    /* tap: motion on/off */
	PAD_KEY_FORGET,  /* hold: forget the remembered PC */
	PAD_KEY_COUNT
};

extern const PadRect pad_key_rects[PAD_KEY_COUNT];
extern const PadRect pad_touchpad_rect;   /* the cassette window */
extern const PadRect pad_display_rect;    /* amber status display */

typedef struct {
	uint8_t id;
	uint16_t x, y;   /* front panel coordinates, 0..1919 x 0..1087 */
} PadTouchPoint;

typedef struct {
	uint16_t keys;   /* bit (1 << PadKey) */
	uint8_t pad_count;
	struct {
		uint8_t id;
		uint16_t x, y;   /* DS4 touchpad coordinates, 1920 x 942 */
	} pad[2];
} PadTouchResult;

int pad_rect_contains(const PadRect *r, int x, int y);
void pad_layout_resolve(const PadTouchPoint *points, int count,
			PadTouchResult *out);

#endif
