/*
 * DualShock 4 (CUH-ZCT2, 054C:09CC) Bluetooth HID protocol layer.
 *
 * Pure C, no VitaSDK dependencies, so it builds and is unit-tested on a PC.
 * The kernel plugin owns the Bluetooth transport (SDP, L2CAP PSM 0x11/0x13)
 * and calls into this module to build input reports and answer host
 * requests. Packets passed in and out include the HIDP transaction header
 * byte (0xA1 input / 0xA2 output / 0xA3 feature / 0x4X GET_REPORT).
 */
#ifndef DS4_H
#define DS4_H

#include <stddef.h>
#include <stdint.h>

/* Identity the host sees. Windows, Steam and DS4Windows key off VID/PID. */
#define DS4_VENDOR_ID          0x054C
#define DS4_PRODUCT_ID         0x09CC
#define DS4_VERSION            0x0100
#define DS4_CLASS_OF_DEVICE    0x002508 /* Peripheral / Gamepad */
#define DS4_LOCAL_NAME         "Wireless Controller"

/* Report sizes, counted from the report ID (HIDP header not included). */
#define DS4_REPORT_01_SIZE     10  /* simple mode, before the host asks for 0x11 */
#define DS4_REPORT_11_SIZE     78  /* extended mode, ends in CRC32 */
#define DS4_FEATURE_05_SIZE    41  /* IMU calibration, ends in CRC32 */
#define DS4_FEATURE_02_SIZE    37  /* IMU calibration (legacy id) */

/* Largest packet this module emits, HIDP header included. */
#define DS4_MAX_PACKET         (1 + DS4_REPORT_11_SIZE)

enum {
	DS4_HIDP_INPUT      = 0xA1,
	DS4_HIDP_OUTPUT     = 0xA2,
	DS4_HIDP_FEATURE    = 0xA3,
	DS4_HIDP_GET_REPORT = 0x40, /* low 2 bits = report type, bit 3 = size present */
	DS4_HIDP_SET_REPORT = 0x50,
	DS4_HIDP_HANDSHAKE_OK = 0x00,
	DS4_HIDP_HANDSHAKE_INVALID_ID = 0x02,
	DS4_HIDP_HANDSHAKE_UNSUPPORTED = 0x03,
	DS4_HIDP_REPORT_TYPE_FEATURE = 0x03,
};

/* DS4 buttons, as the app should fill them after mapping Vita input. */
enum {
	DS4_BTN_SQUARE   = 1u << 0,
	DS4_BTN_CROSS    = 1u << 1,
	DS4_BTN_CIRCLE   = 1u << 2,
	DS4_BTN_TRIANGLE = 1u << 3,
	DS4_BTN_L1       = 1u << 4,
	DS4_BTN_R1       = 1u << 5,
	DS4_BTN_L2       = 1u << 6,
	DS4_BTN_R2       = 1u << 7,
	DS4_BTN_SHARE    = 1u << 8,
	DS4_BTN_OPTIONS  = 1u << 9,
	DS4_BTN_L3       = 1u << 10,
	DS4_BTN_R3       = 1u << 11,
	DS4_BTN_PS       = 1u << 12,
	DS4_BTN_TOUCHPAD = 1u << 13,
	DS4_BTN_UP       = 1u << 14,
	DS4_BTN_DOWN     = 1u << 15,
	DS4_BTN_LEFT     = 1u << 16,
	DS4_BTN_RIGHT    = 1u << 17,
};

#define DS4_TOUCH_WIDTH  1920
#define DS4_TOUCH_HEIGHT 942

typedef struct {
	uint8_t active;
	uint8_t id;      /* 7-bit tracking id; bump it on each new touch */
	uint16_t x, y;   /* 0..1919, 0..941 */
} Ds4Touch;

typedef struct {
	uint32_t buttons;            /* DS4_BTN_* */
	uint8_t lx, ly, rx, ry;      /* 0..255, 0x80 centre, Y down */
	uint8_t l2, r2;              /* analog triggers 0..255 */
	int16_t gyro[3];             /* pitch, yaw, roll, raw DS4 units */
	int16_t accel[3];            /* x, y, z, raw DS4 units (8192 = 1g) */
	Ds4Touch touch[2];
	uint8_t battery;             /* 0..10 */
	uint8_t charging;
} Ds4Input;

/* What the host asked for through output report 0x11. Vita can't rumble,
 * but the app may show the lightbar colour or flash the screen. */
typedef struct {
	uint8_t rumble_weak, rumble_strong;
	uint8_t red, green, blue;
	uint8_t flash_on, flash_off;
} Ds4Output;

typedef struct {
	int extended;          /* host switched us to report 0x11 */
	uint8_t counter;       /* 6-bit frame counter */
	uint16_t timestamp;    /* 5.33 us units */
	uint8_t touch_packet;  /* touch packet counter */
	Ds4Output output;
} Ds4State;

extern const uint8_t ds4_hid_report_descriptor[];
extern const size_t ds4_hid_report_descriptor_size;

uint32_t ds4_crc32(uint32_t crc, const uint8_t *data, size_t size);

void ds4_init(Ds4State *state);

/* Builds the next interrupt-channel input packet (0xA1 ...). Returns its
 * length. Uses report 0x01 until the host has read feature 0x02/0x05, then
 * report 0x11 with CRC, which is what real DS4s do. `elapsed_us` advances
 * the timestamp field. */
size_t ds4_make_input(Ds4State *state, const Ds4Input *input,
		      uint32_t elapsed_us, uint8_t packet[DS4_MAX_PACKET]);

/* Handles a packet the host sent on the control channel (GET_REPORT,
 * SET_REPORT, ...). Writes the reply into `reply` and returns its length,
 * or 0 if nothing should be sent. */
size_t ds4_handle_control(Ds4State *state, const uint8_t *packet, size_t size,
			  uint8_t reply[DS4_MAX_PACKET]);

/* Handles a packet the host sent on the interrupt channel (0xA2 0x11 ...).
 * Returns 1 if `state->output` changed. */
int ds4_handle_interrupt(Ds4State *state, const uint8_t *packet, size_t size);

#endif
