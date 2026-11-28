/* Maps PS Vita controls onto a DualShock 4. Pure C so it is unit-tested on a PC. */
#ifndef VITA_MAP_H
#define VITA_MAP_H

#include <stdint.h>
#include "ds4.h"
#include "pad_layout.h"

/* SceCtrl button bits (psp2/ctrl.h), repeated here so this file has no SDK dependency. */
enum {
	VITA_SELECT = 0x00000001, VITA_START = 0x00000008,
	VITA_UP = 0x00000010, VITA_RIGHT = 0x00000020,
	VITA_DOWN = 0x00000040, VITA_LEFT = 0x00000080,
	VITA_LTRIGGER = 0x00000100, VITA_RTRIGGER = 0x00000200,
	VITA_TRIANGLE = 0x00001000, VITA_CIRCLE = 0x00002000,
	VITA_CROSS = 0x00004000, VITA_SQUARE = 0x00008000,
};

typedef struct {
	uint32_t buttons;               /* SceCtrlData.buttons */
	uint8_t lx, ly, rx, ry;         /* SceCtrlData sticks */
} VitaInput;

/*
 * Layout:
 *   Face buttons, D-pad, sticks  -> same
 *   L / R                        -> L1 / R1
 *   Start / Select               -> Options / Share
 *   Front screen keys            -> L2, R2, L3, R3, PS, touchpad click
 *   Front screen cassette window -> DS4 touchpad (two fingers)
 */
void vita_map_to_ds4(const VitaInput *in, const PadTouchResult *touch,
		     Ds4Input *out);

#endif
