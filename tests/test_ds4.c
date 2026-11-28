#include <stdio.h>
#include <string.h>

#include "../protocol/ds4.h"
#include "../protocol/vita_map.h"
#include "../protocol/ds4_sdp.h"

static int failures;
#define CHECK(cond) do { if (!(cond)) { \
	fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #cond); \
	failures++; } } while (0)

static uint32_t le32(const uint8_t *p)
{
	return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

static void test_crc(void)
{
	CHECK(ds4_crc32(0, (const uint8_t *)"123456789", 9) == 0xCBF43926u);
}

static void test_descriptor_fits_sdp_budget(void)
{
	/* 3.60 SDP DB patch region leaves ~100 bytes for the descriptor. */
	CHECK(ds4_hid_report_descriptor_size == 96);
	CHECK(ds4_hid_report_descriptor[0] == 0x05);
	CHECK(ds4_hid_report_descriptor[ds4_hid_report_descriptor_size - 1] == 0xC0);
}

static void test_simple_report(void)
{
	Ds4State s;
	ds4_init(&s);
	Ds4Input in = { .lx = 0x10, .ly = 0x20, .rx = 0x30, .ry = 0x40 };
	in.buttons = DS4_BTN_CROSS | DS4_BTN_UP | DS4_BTN_RIGHT | DS4_BTN_R1 |
		     DS4_BTN_PS | DS4_BTN_L2;
	uint8_t p[DS4_MAX_PACKET];
	size_t n = ds4_make_input(&s, &in, 1000, p);
	CHECK(n == 11);
	CHECK(p[0] == 0xA1 && p[1] == 0x01);
	CHECK(p[2] == 0x10 && p[3] == 0x20 && p[4] == 0x30 && p[5] == 0x40);
	CHECK(p[6] == (1 | (DS4_BTN_CROSS << 4)));  /* hat NE + cross */
	CHECK(p[7] == ((DS4_BTN_R1 | DS4_BTN_L2) >> 4));
	CHECK((p[8] & 0x03) == 0x01);               /* PS, frame 0 */
	CHECK(p[9] == 0xFF && p[10] == 0x00);       /* digital L2 -> full */

	ds4_make_input(&s, &in, 1000, p);
	CHECK((p[8] >> 2) == 1);                     /* counter advanced */
}

static void test_hat_neutral_and_opposites(void)
{
	Ds4State s;
	ds4_init(&s);
	Ds4Input in = { .buttons = DS4_BTN_UP | DS4_BTN_DOWN };
	uint8_t p[DS4_MAX_PACKET];
	ds4_make_input(&s, &in, 0, p);
	CHECK((p[6] & 0x0F) == 8);
	in.buttons = DS4_BTN_LEFT | DS4_BTN_DOWN;
	ds4_make_input(&s, &in, 0, p);
	CHECK((p[6] & 0x0F) == 5);
}

static void test_feature_05_switches_to_extended(void)
{
	Ds4State s;
	ds4_init(&s);
	uint8_t req[] = { 0x43, 0x05 };
	uint8_t r[DS4_MAX_PACKET];
	size_t n = ds4_handle_control(&s, req, sizeof(req), r);
	CHECK(n == 42);
	CHECK(r[0] == 0xA3 && r[1] == 0x05);
	CHECK(le32(r + 38) == ds4_crc32(0, r, 38));
	CHECK((int16_t)(r[22] | r[23] << 8) == 540);   /* gyro speed + */
	CHECK(s.extended);

	/* GET_REPORT with the size-present bit set is handled the same. */
	uint8_t req2[] = { 0x4B, 0x05, 0x40, 0x00 };
	CHECK(ds4_handle_control(&s, req2, sizeof(req2), r) == 42);
}

static void test_unknown_feature_is_rejected(void)
{
	Ds4State s;
	ds4_init(&s);
	uint8_t req[] = { 0x43, 0x81 };
	uint8_t r[DS4_MAX_PACKET];
	CHECK(ds4_handle_control(&s, req, sizeof(req), r) == 1);
	CHECK(r[0] == DS4_HIDP_HANDSHAKE_INVALID_ID);
	CHECK(!s.extended);
}

static void test_extended_report(void)
{
	Ds4State s;
	ds4_init(&s);
	s.extended = 1;
	Ds4Input in = { .lx = 0x80, .ly = 0x80, .rx = 0x80, .ry = 0x80,
			.buttons = DS4_BTN_TOUCHPAD, .battery = 7, .charging = 1,
			.gyro = { 1, -2, 3 }, .accel = { 0, 8192, 0 } };
	in.touch[0] = (Ds4Touch){ .active = 1, .id = 5, .x = 1919, .y = 941 };
	uint8_t p[DS4_MAX_PACKET];
	size_t n = ds4_make_input(&s, &in, 16000, p);
	CHECK(n == 79);
	CHECK(p[1] == 0x11 && p[2] == 0xC0);
	CHECK(p[4] == 0x80);                          /* lx */
	CHECK((p[10] & 0x02) == 0x02);                 /* touchpad click */
	CHECK((uint16_t)(p[13] | p[14] << 8) == 3000); /* 16 ms in 5.33 us */
	CHECK((int16_t)(p[18] | p[19] << 8) == -2);    /* gyro yaw */
	CHECK((int16_t)(p[24] | p[25] << 8) == 8192);  /* accel y */
	CHECK(p[33] == 0x17);                          /* battery 7, cable */
	CHECK(p[36] == 1 && p[37] == 1);               /* 1 packet, counter 1 */
	CHECK(p[38] == 5);                             /* active, id 5 */
	CHECK((p[39] | (p[40] & 0x0F) << 8) == 1919);
	CHECK(((p[40] >> 4) | p[41] << 4) == 941);
	CHECK(p[42] & 0x80);                           /* finger 2 inactive */
	CHECK(le32(p + 75) == ds4_crc32(0, p, 75));
}

static void test_output_report(void)
{
	Ds4State s;
	ds4_init(&s);
	uint8_t pkt[1 + 78] = { 0xA2, 0x11, 0xC0, 0x20, 0xF3, 0, 0,
				0x40, 0x80, 0xFF, 0x00, 0x10, 0x05, 0x06 };
	CHECK(ds4_handle_interrupt(&s, pkt, sizeof(pkt)) == 1);
	CHECK(s.output.rumble_weak == 0x40 && s.output.rumble_strong == 0x80);
	CHECK(s.output.red == 0xFF && s.output.green == 0 && s.output.blue == 0x10);
	CHECK(s.output.flash_on == 5 && s.output.flash_off == 6);
	CHECK(s.extended);
	CHECK(ds4_handle_interrupt(&s, pkt, sizeof(pkt)) == 0); /* unchanged */
}

static void test_vita_mapping(void)
{
	VitaInput v = { .buttons = VITA_CROSS | VITA_LTRIGGER | VITA_START |
				   VITA_SELECT | VITA_LEFT,
			.lx = 1, .ly = 2, .rx = 3, .ry = 4 };
	/* Touch points are in front-panel units (2x screen pixels). */
	PadTouchPoint pts[4] = {
		{ 1, 2 * 100, 2 * 150 },   /* L2 key */
		{ 2, 2 * 850, 2 * 300 },   /* R3 key */
		{ 3, 2 * 212, 2 * 124 },   /* cassette top-left corner */
		{ 4, 2 * 300, 2 * 450 },   /* PS key */
	};
	PadTouchResult t;
	pad_layout_resolve(pts, 4, &t);
	CHECK(t.keys == ((1u << PAD_KEY_L2) | (1u << PAD_KEY_R3) |
			 (1u << PAD_KEY_PS)));
	CHECK(t.pad_count == 1 && t.pad[0].id == 3);
	CHECK(t.pad[0].x == 0 && t.pad[0].y == 0);

	Ds4Input d;
	vita_map_to_ds4(&v, &t, &d);
	CHECK(d.buttons == (DS4_BTN_CROSS | DS4_BTN_L1 | DS4_BTN_OPTIONS |
			    DS4_BTN_SHARE | DS4_BTN_LEFT | DS4_BTN_L2 |
			    DS4_BTN_R3 | DS4_BTN_PS));
	CHECK(d.lx == 1 && d.ry == 4);
	CHECK(d.touch[0].active && !d.touch[1].active);
}

static void test_touchpad_corners(void)
{
	const PadRect *r = &pad_touchpad_rect;
	PadTouchPoint pts[2] = {
		{ 7, (uint16_t)(2 * (r->x + r->w) - 1), (uint16_t)(2 * (r->y + r->h) - 1) },
		{ 8, (uint16_t)(2 * (r->x + r->w / 2)), (uint16_t)(2 * (r->y + r->h / 2)) },
	};
	PadTouchResult t;
	pad_layout_resolve(pts, 2, &t);
	CHECK(t.keys == 0 && t.pad_count == 2);
	CHECK(t.pad[0].x == DS4_TOUCH_WIDTH - 1 || t.pad[0].x == DS4_TOUCH_WIDTH - 2);
	CHECK(t.pad[0].y <= DS4_TOUCH_HEIGHT - 1 && t.pad[0].y >= DS4_TOUCH_HEIGHT - 3);
	CHECK(t.pad[1].x == 960 && t.pad[1].y == 471);
}

static void test_layout_keys_do_not_overlap(void)
{
	for (int a = 0; a < PAD_KEY_COUNT; a++) {
		const PadRect *ra = &pad_key_rects[a];
		CHECK(ra->x >= 0 && ra->y >= 0 && ra->x + ra->w <= PAD_SCREEN_W &&
		      ra->y + ra->h <= PAD_SCREEN_H);
		const PadRect *t = &pad_touchpad_rect;
		CHECK(ra->x + ra->w <= t->x || t->x + t->w <= ra->x ||
		      ra->y + ra->h <= t->y || t->y + t->h <= ra->y);
		for (int b = a + 1; b < PAD_KEY_COUNT; b++) {
			const PadRect *rb = &pad_key_rects[b];
			CHECK(ra->x + ra->w <= rb->x || rb->x + rb->w <= ra->x ||
			      ra->y + ra->h <= rb->y || rb->y + rb->h <= ra->y);
		}
	}
}

static void test_sdp_records(void)
{
	uint8_t db[290];
	CHECK(ds4_build_sdp_records(db, sizeof(db)) == sizeof(db));
	CHECK(ds4_sdp_records_valid(db, sizeof(db)));
	/* HID record fits SceBt's one-byte record size and holds our descriptor. */
	size_t hid = db[0];
	CHECK(hid <= 255);
	const uint8_t *d = NULL;
	for (size_t i = 0; i + ds4_hid_report_descriptor_size <= hid; i++)
		if (!memcmp(db + i, ds4_hid_report_descriptor,
			    ds4_hid_report_descriptor_size))
			d = db + i;
	CHECK(d != NULL);
	CHECK(d && d[-2] == 0x25 && d[-1] == ds4_hid_report_descriptor_size);
	/* Service class is HID 0x1124. */
	CHECK(!memcmp(db + 1 + 8, "\x08\x00\x01\x35\x03\x19\x11\x24", 8));
	/* Second record is the padding record and ends exactly at the boundary. */
	CHECK(db[hid] == sizeof(db) - hid);
	/* A region too small for both records is refused, not overrun. */
	uint8_t small[200];
	CHECK(ds4_build_sdp_records(small, sizeof(small)) == 0);
}

static void test_eir(void)
{
	uint8_t eir[DS4_EIR_SIZE];
	ds4_build_eir(eir);
	CHECK(eir[0] == 20 && eir[1] == 0x09);
	CHECK(!memcmp(eir + 2, "Wireless Controller", 19));
	CHECK(eir[21] == 3 && eir[22] == 3 && eir[23] == 0x24 && eir[24] == 0x11);
}

int main(void)
{
	test_sdp_records();
	test_eir();
	test_crc();
	test_descriptor_fits_sdp_budget();
	test_simple_report();
	test_hat_neutral_and_opposites();
	test_feature_05_switches_to_extended();
	test_unknown_feature_is_rejected();
	test_extended_report();
	test_output_report();
	test_vita_mapping();
	test_touchpad_corners();
	test_layout_keys_do_not_overlap();
	if (failures) {
		fprintf(stderr, "%d check(s) failed\n", failures);
		return 1;
	}
	printf("all DS4 protocol tests passed (descriptor %zu bytes)\n",
	       ds4_hid_report_descriptor_size);
	return 0;
}
