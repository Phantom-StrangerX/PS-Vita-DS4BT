#include "gesture.h"

static int abs_i(int v)
{
	return v < 0 ? -v : v;
}

int cassette_gesture(Gesture *g, const PadTouchResult *t, uint32_t now,
		     GestureOut *out)
{
	int one = t->pad_count == 1;
	int any = t->pad_count > 0;
	if (one && !g->down) {
		g->down = 1;
		g->down_at = now;
		g->x0 = t->pad[0].x;
		g->y0 = t->pad[0].y;
		g->moved = 0;
		g->fired = 0;
	} else if (one && g->down) {
		if (abs_i(t->pad[0].x - g->x0) + abs_i(t->pad[0].y - g->y0) >
		    SELECT_STILL_RANGE)
			g->moved = 1;
	}
	uint32_t held = g->down ? now - g->down_at : 0;
	int released = g->down && !one;
	out->cassette_hold = 0;

	switch (g->state) {
	case GESTURE_IDLE:
		if (g->down && one && !g->moved) {
			if (held >= SELECT_SHOW_HOLD_US)
				out->cassette_hold = (int)((uint64_t)(held -
					SELECT_SHOW_HOLD_US) * 256U /
					(SELECT_ENTER_US - SELECT_SHOW_HOLD_US));
			if (held >= SELECT_ENTER_US) {
				out->select_mode = 1;
				out->select_enter++;
				g->state = GESTURE_SELECTING;
				g->fired = 1;
				g->last_activity = now;
			}
		}
		break;
	case GESTURE_SELECTING:
		if (any)
			g->last_activity = now;
		if (g->down && !g->fired) {
			out->cassette_hold = (int)((uint64_t)held * 256U /
				SELECT_SET_US);
			if (held >= SELECT_SET_US) {
				out->select_set++;
				g->fired = 1;
				g->state = GESTURE_WAIT_RELEASE;
			}
		}
		if (released && !g->fired && held <= SELECT_TAP_MAX_US)
			out->select_next++;
		if (!any && now - g->last_activity >= SELECT_IDLE_US) {
			out->select_cancel++;
			out->select_mode = 0;
			g->state = GESTURE_IDLE;
		}
		break;
	case GESTURE_WAIT_RELEASE:
		if (!any) {
			out->select_mode = 0;
			g->state = GESTURE_IDLE;
		}
		break;
	}
	if (!one)
		g->down = 0;
	return g->state != GESTURE_IDLE;
}

