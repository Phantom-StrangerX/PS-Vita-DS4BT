#include "vita_map.h"

#include <string.h>

void vita_map_to_ds4(const VitaInput *in, const PadTouchResult *touch,
		     Ds4Input *out)
{
	static const struct { uint32_t vita, ds4; } table[] = {
		{ VITA_CROSS, DS4_BTN_CROSS }, { VITA_CIRCLE, DS4_BTN_CIRCLE },
		{ VITA_SQUARE, DS4_BTN_SQUARE }, { VITA_TRIANGLE, DS4_BTN_TRIANGLE },
		{ VITA_LTRIGGER, DS4_BTN_L1 }, { VITA_RTRIGGER, DS4_BTN_R1 },
		{ VITA_START, DS4_BTN_OPTIONS }, { VITA_SELECT, DS4_BTN_SHARE },
		{ VITA_UP, DS4_BTN_UP }, { VITA_DOWN, DS4_BTN_DOWN },
		{ VITA_LEFT, DS4_BTN_LEFT }, { VITA_RIGHT, DS4_BTN_RIGHT },
	};
	static const struct { int key; uint32_t ds4; } keys[] = {
		{ PAD_KEY_L2, DS4_BTN_L2 }, { PAD_KEY_R2, DS4_BTN_R2 },
		{ PAD_KEY_L3, DS4_BTN_L3 }, { PAD_KEY_R3, DS4_BTN_R3 },
		{ PAD_KEY_PS, DS4_BTN_PS }, { PAD_KEY_CLICK, DS4_BTN_TOUCHPAD },
	};

	memset(out, 0, sizeof(*out));
	for (size_t i = 0; i < sizeof(table) / sizeof(table[0]); i++)
		if (in->buttons & table[i].vita)
			out->buttons |= table[i].ds4;
	for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++)
		if (touch->keys & (1u << keys[i].key))
			out->buttons |= keys[i].ds4;

	out->lx = in->lx;
	out->ly = in->ly;
	out->rx = in->rx;
	out->ry = in->ry;
	for (int i = 0; i < touch->pad_count && i < 2; i++) {
		out->touch[i].active = 1;
		out->touch[i].id = touch->pad[i].id;
		out->touch[i].x = touch->pad[i].x;
		out->touch[i].y = touch->pad[i].y;
	}
	/* Resting accel reads 1 g; the app overwrites it when motion is on. */
	out->accel[1] = 8192;
}
