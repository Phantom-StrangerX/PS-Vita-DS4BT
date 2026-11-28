/*
 * Syscalls the controller app uses to talk to ds4bt.skprx. Shared by both
 * sides. Only the app whose title ID is DS4BT_TITLE_ID may call them, and
 * input is only forwarded while that app is in the foreground.
 */
#ifndef DS4BT_API_H
#define DS4BT_API_H

#include <stdint.h>

#define DS4BT_TITLE_ID "DSBT00001"

typedef struct {
	uint8_t active;
	uint8_t id;
	uint16_t x, y;           /* DS4 touchpad coordinates, 1920 x 942 */
} Ds4BtTouch;

typedef struct {
	uint32_t size;           /* sizeof(Ds4BtInput), for future growth */
	uint32_t buttons;        /* DS4_BTN_* from protocol/ds4.h */
	uint8_t lx, ly, rx, ry;  /* 0..255, 0x80 centre */
	uint8_t l2, r2;
	uint8_t reserved[2];
	int16_t gyro[3];
	int16_t accel[3];
	Ds4BtTouch touch[2];
} Ds4BtInput;

enum {
	DS4BT_LINK_IDLE = 0,        /* not paired / not connected */
	DS4BT_LINK_DISCOVERABLE,    /* NEW PAIR window open */
	DS4BT_LINK_CONNECTING,      /* paging the saved PC or opening channels */
	DS4BT_LINK_CONNECTED,       /* HID channels up, reports flowing */
};

typedef struct {
	uint32_t size;
	uint32_t link;              /* DS4BT_LINK_* */
	uint32_t extended;          /* host switched to report 0x11 */
	uint32_t bonded;            /* a PC is remembered */
	uint8_t peer[6];            /* remembered PC address, MSB first */
	uint8_t lightbar[3];        /* last colour the host asked for */
	uint8_t rumble[2];          /* weak, strong */
	uint8_t reserved[5];
} Ds4BtStatus;

#ifdef __cplusplus
extern "C" {
#endif

int ds4btSubmitInput(const Ds4BtInput *input);
int ds4btGetStatus(Ds4BtStatus *status);
int ds4btStartPairing(void);
int ds4btForgetHost(void);
int ds4btDisable(void);

#ifdef __cplusplus
}
#endif

#endif
