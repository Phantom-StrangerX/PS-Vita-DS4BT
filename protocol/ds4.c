#include "ds4.h"

#include <string.h>

/*
 * Compact DS4-compatible report descriptor. A real DS4 sends ~350 bytes,
 * but the 3.60 SceBt SDP database only leaves room for ~100 bytes once the
 * HID record is patched in, so this keeps just what hosts use:
 *   0x01 input   simple gamepad report (Windows generic HID / DirectInput)
 *   0x11 input   extended report with IMU + touchpad (Steam, DS4Windows, SDL)
 *   0x11 output  rumble + lightbar
 *   0x05 feature IMU calibration (read on connect over Bluetooth)
 * Feature 0x02 (the USB calibration id) is still answered by
 * ds4_handle_control, but it is left out of the descriptor to save 8 bytes.
 */
const uint8_t ds4_hid_report_descriptor[] = {
	0x05, 0x01, 0x09, 0x05, 0xA1, 0x01,       /* Generic Desktop / Gamepad */
	0x85, 0x01,                               /* Report ID 0x01 */
	0x09, 0x30, 0x09, 0x31, 0x09, 0x32, 0x09, 0x35, /* X Y Z Rz */
	0x15, 0x00, 0x26, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x04, 0x81, 0x02,
	0x09, 0x39, 0x25, 0x07, 0x75, 0x04, 0x95, 0x01, 0x81, 0x42, /* hat */
	0x05, 0x09, 0x19, 0x01, 0x29, 0x0E, 0x25, 0x01, /* 14 buttons */
	0x75, 0x01, 0x95, 0x0E, 0x81, 0x02,
	0x75, 0x06, 0x95, 0x01, 0x81, 0x03,       /* frame counter (const) */
	0x05, 0x01, 0x09, 0x33, 0x09, 0x34,       /* Rx Ry = L2 R2 */
	0x26, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x02, 0x81, 0x02,
	0x06, 0x00, 0xFF,                         /* Vendor page */
	0x85, 0x11, 0x09, 0x22, 0x95, 0x4D, 0x81, 0x02, /* in  0x11, 77 bytes */
	0x09, 0x23, 0x91, 0x02,                   /* out 0x11, 77 bytes */
	0x85, 0x05, 0x09, 0x33, 0x95, 0x28, 0xB1, 0x02, /* feature 0x05, 40 */
	0xC0,
};
const size_t ds4_hid_report_descriptor_size = sizeof(ds4_hid_report_descriptor);

/* Calibration that makes raw gyro 16 units per deg/s and accel 8192 per g. */
#define GYRO_SPEED 540
#define GYRO_RANGE 8640
#define ACCEL_RANGE 8192

uint32_t ds4_crc32(uint32_t crc, const uint8_t *data, size_t size)
{
	crc = ~crc;
	while (size--) {
		crc ^= *data++;
		for (int bit = 0; bit < 8; bit++)
			crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
	}
	return ~crc;
}

static void put_le16(uint8_t *p, uint16_t v)
{
	p[0] = (uint8_t)v;
	p[1] = (uint8_t)(v >> 8);
}

static void put_le32(uint8_t *p, uint32_t v)
{
	put_le16(p, (uint16_t)v);
	put_le16(p + 2, (uint16_t)(v >> 16));
}

/* CRC covers the HIDP header byte plus the report up to the CRC field. */
static void seal(uint8_t *packet, size_t report_size)
{
	size_t covered = 1 + report_size - 4;
	put_le32(packet + covered, ds4_crc32(0, packet, covered));
}

void ds4_init(Ds4State *state)
{
	memset(state, 0, sizeof(*state));
}

static uint8_t hat(uint32_t b)
{
	int up = !!(b & DS4_BTN_UP), down = !!(b & DS4_BTN_DOWN);
	int left = !!(b & DS4_BTN_LEFT), right = !!(b & DS4_BTN_RIGHT);
	if (up && down) up = down = 0;
	if (left && right) left = right = 0;
	if (up) return right ? 1 : left ? 7 : 0;
	if (down) return right ? 3 : left ? 5 : 4;
	if (right) return 2;
	if (left) return 6;
	return 8;
}

/* Writes the 9 bytes shared by reports 0x01 and 0x11: sticks, buttons, triggers. */
static void put_common(uint8_t *p, const Ds4Input *in, uint8_t counter)
{
	uint32_t b = in->buttons;
	p[0] = in->lx;
	p[1] = in->ly;
	p[2] = in->rx;
	p[3] = in->ry;
	p[4] = (uint8_t)(hat(b) | ((b & 0x0F) << 4));            /* face */
	p[5] = (uint8_t)((b >> 4) & 0xFF);                          /* L1..R3 */
	p[6] = (uint8_t)(((b >> 12) & 0x03) | ((counter & 0x3F) << 2)); /* PS, TP */
	/* Digital L2/R2 alone still report as a full analog pull. */
	p[7] = in->l2 ? in->l2 : (b & DS4_BTN_L2) ? 0xFF : 0;
	p[8] = in->r2 ? in->r2 : (b & DS4_BTN_R2) ? 0xFF : 0;
}

static void put_touch(uint8_t *p, const Ds4Touch *t)
{
	uint16_t x = t->x < DS4_TOUCH_WIDTH ? t->x : DS4_TOUCH_WIDTH - 1;
	uint16_t y = t->y < DS4_TOUCH_HEIGHT ? t->y : DS4_TOUCH_HEIGHT - 1;
	p[0] = (uint8_t)((t->active ? 0 : 0x80) | (t->id & 0x7F));
	p[1] = (uint8_t)x;
	p[2] = (uint8_t)(((x >> 8) & 0x0F) | ((y & 0x0F) << 4));
	p[3] = (uint8_t)(y >> 4);
}

size_t ds4_make_input(Ds4State *state, const Ds4Input *in,
		      uint32_t elapsed_us, uint8_t packet[DS4_MAX_PACKET])
{
	uint8_t counter = state->counter;
	state->counter = (uint8_t)((counter + 1) & 0x3F);
	state->timestamp = (uint16_t)(state->timestamp + (elapsed_us * 3u) / 16u);

	packet[0] = DS4_HIDP_INPUT;
	uint8_t *r = packet + 1;

	if (!state->extended) {
		memset(r, 0, DS4_REPORT_01_SIZE);
		r[0] = 0x01;
		put_common(r + 1, in, counter);
		return 1 + DS4_REPORT_01_SIZE;
	}

	memset(r, 0, DS4_REPORT_11_SIZE);
	r[0] = 0x11;
	r[1] = 0xC0;  /* HID + CRC present */
	r[2] = 0x00;
	put_common(r + 3, in, counter);
	put_le16(r + 12, state->timestamp);
	for (int i = 0; i < 3; i++) {
		put_le16(r + 15 + 2 * i, (uint16_t)in->gyro[i]);
		put_le16(r + 21 + 2 * i, (uint16_t)in->accel[i]);
	}
	r[32] = (uint8_t)((in->battery > 10 ? 10 : in->battery) |
			  (in->charging ? 0x10 : 0));
	r[35] = 1;  /* one touch packet */
	if (in->touch[0].active || in->touch[1].active)
		state->touch_packet++;
	r[36] = state->touch_packet;
	put_touch(r + 37, &in->touch[0]);
	put_touch(r + 41, &in->touch[1]);
	seal(packet, DS4_REPORT_11_SIZE);
	return 1 + DS4_REPORT_11_SIZE;
}

static size_t feature_05(uint8_t *packet)
{
	static const int16_t cal[17] = {
		0, 0, 0,                                 /* gyro bias */
		GYRO_RANGE, GYRO_RANGE, GYRO_RANGE,      /* pitch/yaw/roll + */
		-GYRO_RANGE, -GYRO_RANGE, -GYRO_RANGE,   /* pitch/yaw/roll - */
		GYRO_SPEED, GYRO_SPEED,
		ACCEL_RANGE, -ACCEL_RANGE, ACCEL_RANGE, -ACCEL_RANGE,
		ACCEL_RANGE, -ACCEL_RANGE,
	};
	packet[0] = DS4_HIDP_FEATURE;
	uint8_t *r = packet + 1;
	memset(r, 0, DS4_FEATURE_05_SIZE);
	r[0] = 0x05;
	for (int i = 0; i < 17; i++)
		put_le16(r + 1 + 2 * i, (uint16_t)cal[i]);
	seal(packet, DS4_FEATURE_05_SIZE);
	return 1 + DS4_FEATURE_05_SIZE;
}

static size_t feature_02(uint8_t *packet)
{
	/* USB ordering: each axis' + and - are adjacent. */
	static const int16_t cal[17] = {
		0, 0, 0,
		GYRO_RANGE, -GYRO_RANGE, GYRO_RANGE, -GYRO_RANGE,
		GYRO_RANGE, -GYRO_RANGE,
		GYRO_SPEED, GYRO_SPEED,
		ACCEL_RANGE, -ACCEL_RANGE, ACCEL_RANGE, -ACCEL_RANGE,
		ACCEL_RANGE, -ACCEL_RANGE,
	};
	packet[0] = DS4_HIDP_FEATURE;
	uint8_t *r = packet + 1;
	memset(r, 0, DS4_FEATURE_02_SIZE);
	r[0] = 0x02;
	for (int i = 0; i < 17; i++)
		put_le16(r + 1 + 2 * i, (uint16_t)cal[i]);
	return 1 + DS4_FEATURE_02_SIZE;
}

static int parse_output_11(Ds4State *state, const uint8_t *r, size_t size)
{
	if (size < 13 || r[0] != 0x11)
		return 0;
	Ds4Output out = {
		.rumble_weak = r[6], .rumble_strong = r[7],
		.red = r[8], .green = r[9], .blue = r[10],
		.flash_on = r[11], .flash_off = r[12],
	};
	int changed = memcmp(&out, &state->output, sizeof(out)) != 0;
	state->output = out;
	state->extended = 1;  /* a host that writes 0x11 reads 0x11 */
	return changed;
}

size_t ds4_handle_control(Ds4State *state, const uint8_t *packet, size_t size,
			  uint8_t reply[DS4_MAX_PACKET])
{
	if (size < 1)
		return 0;
	uint8_t type = packet[0] & 0xF0;
	uint8_t param = packet[0] & 0x0F;

	switch (type) {
	case DS4_HIDP_GET_REPORT:
		if ((param & 0x03) != DS4_HIDP_REPORT_TYPE_FEATURE || size < 2)
			break;
		if (packet[1] == 0x05) {
			state->extended = 1;
			return feature_05(reply);
		}
		if (packet[1] == 0x02) {
			state->extended = 1;
			return feature_02(reply);
		}
		reply[0] = DS4_HIDP_HANDSHAKE_INVALID_ID;
		return 1;
	case DS4_HIDP_SET_REPORT:
		if (size >= 2)
			parse_output_11(state, packet + 1, size - 1);
		reply[0] = DS4_HIDP_HANDSHAKE_OK;
		return 1;
	case 0x60: /* GET_PROTOCOL: report protocol */
		reply[0] = 0xA0;
		reply[1] = 0x01;
		return 2;
	case 0x70: /* SET_PROTOCOL */
		reply[0] = DS4_HIDP_HANDSHAKE_OK;
		return 1;
	case 0x10: /* HID_CONTROL (suspend, virtual cable unplug): transport's job */
		return 0;
	default:
		break;
	}
	reply[0] = DS4_HIDP_HANDSHAKE_UNSUPPORTED;
	return 1;
}

int ds4_handle_interrupt(Ds4State *state, const uint8_t *packet, size_t size)
{
	if (size < 2 || packet[0] != DS4_HIDP_OUTPUT)
		return 0;
	return parse_output_11(state, packet + 1, size - 1);
}
