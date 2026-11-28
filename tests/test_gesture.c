/* Cassette selector gestures, simulated at the app's 2 ms input rate. */
#include <stdio.h>
#include <string.h>

#include "../app/gesture.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static Gesture g;
static GestureOut out;
static uint32_t now;
static int suppressed;   /* samples where touches were withheld from the PC */

static void run(int fingers, int x, int y, uint32_t ms)
{
	PadTouchResult t;
	memset(&t, 0, sizeof(t));
	t.pad_count = (uint8_t)fingers;
	for (int i = 0; i < fingers; i++) {
		t.pad[i].x = (uint16_t)(x + i * 300);
		t.pad[i].y = (uint16_t)y;
	}
	for (uint32_t i = 0; i < ms * 1000; i += 2000) {
		suppressed += cassette_gesture(&g, &t, now, &out);
		now += 2000;
	}
}

static void reset(void)
{
	memset(&g, 0, sizeof(g));
	memset(&out, 0, sizeof(out));
	now = 1000000;
	suppressed = 0;
}

int main(void)
{
	/* Normal play: taps, swipes, a 1.5 s rest, two fingers -> nothing. */
	reset();
	run(1, 900, 400, 100); run(0, 0, 0, 100);
	for (int i = 0; i < 100; i++) run(1, 300 + i * 12, 400, 10);
	run(0, 0, 0, 100);
	run(1, 900, 400, 1500); run(0, 0, 0, 100);
	run(2, 900, 400, 3000); run(0, 0, 0, 100);
	CHECK(out.select_enter == 0 && !out.select_mode && suppressed == 0);

	/* A slow drag held for 3 s must not open it either. */
	reset();
	for (int i = 0; i < 300; i++) run(1, 400 + i, 400, 10);
	run(0, 0, 0, 50);
	CHECK(out.select_enter == 0);

	/* Hold still 2 s -> selection mode; small jitter is fine. */
	reset();
	run(1, 900, 400, 1000);
	CHECK(out.cassette_hold > 0 && out.cassette_hold < 256);
	run(1, 930, 420, 1002);
	CHECK(out.select_enter == 1 && out.select_mode);
	run(1, 930, 420, 500);      /* keep holding after it opened: no tap */
	run(0, 0, 0, 100);
	CHECK(out.select_next == 0 && out.select_mode);

	/* Taps cycle. */
	run(1, 500, 300, 120); run(0, 0, 0, 200);
	run(1, 500, 300, 120); run(0, 0, 0, 200);
	CHECK(out.select_next == 2);
	CHECK(suppressed > 0);

	/* Hold 1 s -> set, mode ends once the finger lifts. */
	run(1, 500, 300, 1010);
	CHECK(out.select_set == 1 && out.select_mode);
	run(0, 0, 0, 10);
	CHECK(!out.select_mode && out.select_next == 2);

	/* Back in normal mode, touches go to the PC again. */
	int before = suppressed;
	run(1, 500, 300, 100); run(0, 0, 0, 100);
	CHECK(suppressed == before && out.select_next == 2);

	/* Idle in selection mode for 20 s -> cancel. */
	reset();
	run(1, 900, 400, 2010); run(0, 0, 0, 10);
	CHECK(out.select_mode);
	run(0, 0, 0, 20100);
	CHECK(out.select_cancel == 1 && !out.select_mode);

	/* A medium press (between tap and set) does nothing. */
	reset();
	run(1, 900, 400, 2010); run(0, 0, 0, 10);
	run(1, 500, 300, 800); run(0, 0, 0, 10);
	CHECK(out.select_next == 0 && out.select_set == 0 && out.select_mode);

	printf(failures ? "gesture tests FAILED\n" : "gesture tests passed\n");
	return failures != 0;
}
