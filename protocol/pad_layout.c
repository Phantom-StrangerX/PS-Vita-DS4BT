#include "pad_layout.h"

#include <string.h>

#include "ds4.h"

/* Left column: L2 over L3. Right column: R2 over R3. Centre: the cassette
 * window is the DS4 touchpad (2.04:1, same as the real pad). Bottom row:
 * transport keys. */
const PadRect pad_key_rects[PAD_KEY_COUNT] = {
	[PAD_KEY_L2]     = {  24, 124, 168, 128 },
	[PAD_KEY_R2]     = { 768, 124, 168, 128 },
	[PAD_KEY_L3]     = {  24, 264, 168, 128 },
	[PAD_KEY_R3]     = { 768, 264, 168, 128 },
	[PAD_KEY_PAIR]   = {  24, 408, 168, 112 },
	[PAD_KEY_PS]     = { 210, 408, 168, 112 },
	[PAD_KEY_CLICK]  = { 396, 408, 168, 112 },
	[PAD_KEY_GYRO]   = { 582, 408, 168, 112 },
	[PAD_KEY_FORGET] = { 768, 408, 168, 112 },
};
const PadRect pad_touchpad_rect = { 212, 124, 536, 268 };
const PadRect pad_display_rect = { 24, 14, 912, 96 };

int pad_rect_contains(const PadRect *r, int x, int y)
{
	return x >= r->x && x < r->x + r->w && y >= r->y && y < r->y + r->h;
}

void pad_layout_resolve(const PadTouchPoint *points, int count,
			PadTouchResult *out)
{
	memset(out, 0, sizeof(*out));
	if (count > PAD_MAX_TOUCHES)
		count = PAD_MAX_TOUCHES;
	for (int i = 0; i < count; i++) {
		int x = points[i].x / PAD_TOUCH_SCALE;
		int y = points[i].y / PAD_TOUCH_SCALE;
		int hit = 0;
		for (int k = 0; k < PAD_KEY_COUNT; k++) {
			if (pad_rect_contains(&pad_key_rects[k], x, y)) {
				out->keys |= (uint16_t)(1u << k);
				hit = 1;
				break;
			}
		}
		if (hit || out->pad_count >= 2 ||
		    !pad_rect_contains(&pad_touchpad_rect, x, y))
			continue;
		const PadRect *r = &pad_touchpad_rect;
		/* Use the panel's full 2x resolution inside the window. */
		uint32_t px = (uint32_t)(points[i].x - r->x * PAD_TOUCH_SCALE);
		uint32_t py = (uint32_t)(points[i].y - r->y * PAD_TOUCH_SCALE);
		out->pad[out->pad_count].id = points[i].id & 0x7F;
		out->pad[out->pad_count].x = (uint16_t)(px * DS4_TOUCH_WIDTH /
			((uint32_t)r->w * PAD_TOUCH_SCALE));
		out->pad[out->pad_count].y = (uint16_t)(py * DS4_TOUCH_HEIGHT /
			((uint32_t)r->h * PAD_TOUCH_SCALE));
		out->pad_count++;
	}
}
