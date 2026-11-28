/* Cassette gestures: hold still to open the tape selector, tap to cycle,
 * hold to set. Pure logic, so it is unit-tested on a PC. */
#ifndef APP_GESTURE_H
#define APP_GESTURE_H

#include <stdint.h>

#include "../protocol/pad_layout.h"

/* Cassette gestures. Entering needs a long, still hold so normal touchpad
 * use (swipes, taps, short rests) never opens the selector. */
#define SELECT_ENTER_US 2000000U  /* still finger on the cassette, 2 s */
#define SELECT_SHOW_HOLD_US 500000U   /* start drawing the progress bar */
#define SELECT_STILL_RANGE 80     /* DS4 touchpad units of drift allowed */
#define SELECT_SET_US 1000000U    /* hold to set while selecting */
#define SELECT_TAP_MAX_US 600000U
#define SELECT_IDLE_US 20000000U  /* leave without changes after 20 s */

/* Written by the input thread, read by the screen thread. The counters
 * only ever go up; the reader acts when one changes. */
typedef struct {
	volatile int select_mode;
	volatile uint32_t select_enter, select_next, select_set, select_cancel;
	volatile int cassette_hold;    /* 0..256 */
} GestureOut;

enum { GESTURE_IDLE, GESTURE_SELECTING, GESTURE_WAIT_RELEASE };

typedef struct {
	int state;
	int down;              /* one finger on the cassette */
	uint32_t down_at;
	uint16_t x0, y0;
	int moved;
	int fired;             /* this press already did something */
	uint32_t last_activity;
} Gesture;

/* Feed every input sample. Returns 1 while the cassette's touches belong
 * to the selector and must not reach the PC as touchpad input. */
int cassette_gesture(Gesture *g, const PadTouchResult *t, uint32_t now,
		     GestureOut *out);

#endif
