/*
 * Controller app (user mode). Reads the Vita's buttons, sticks, front
 * touchscreen and motion sensors, maps them to a DualShock 4, hands the
 * result to ds4bt.skprx and draws the cassette-deck screen.
 *
 * Built without a C library: only Sony's system modules and our own code.
 */
#include <psp2/ctrl.h>
#include <psp2/display.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/motion.h>
#include <psp2/power.h>
#include <psp2/touch.h>

#include "gfx.h"
#include "gesture.h"
#include "tape.h"
#include "ui.h"
#include "../kernel/ds4bt_api.h"
#include "../protocol/ds4.h"
#include "../protocol/pad_layout.h"
#include "../protocol/vita_map.h"

#define FB_SIZE 0x200000          /* 960*544*4 rounded up to 256 KiB */
#define PAIR_HOLD_US 1500000U    /* 1.5 s */
#define FORGET_HOLD_US 3000000U   /* 3 s */
#define INPUT_POLL_US 2000U       /* sample + submit at 500 Hz */
#define RAD_TO_DS4_GYRO 916.7f    /* rad/s -> deg/s * 16 */

void *memset(void *d, int c, unsigned int n);

/* Keeps the RW segment non-empty; the Vita loader expects text + data. */
volatile int ds4bt_app_running = 1;

static void *alloc_block(const char *name, SceKernelMemBlockType type)
{
	SceUID uid = sceKernelAllocMemBlock(name, type, FB_SIZE, NULL);
	void *base = NULL;
	if (uid < 0 || sceKernelGetMemBlockBase(uid, &base) < 0)
		return NULL;
	return base;
}

static int16_t clamp16(float v)
{
	if (v > 32767.0f) return 32767;
	if (v < -32768.0f) return -32768;
	return (int16_t)v;
}

/* Vita axes -> DS4 axes. DS4 lying flat reads +1 g on Y; the Vita lying
 * flat (screen up) reads -1 g on Z. Needs checking on hardware. */
static void read_motion(Ds4BtInput *in)
{
	SceMotionSensorState m;
	if (sceMotionGetSensorState(&m, 1) < 0)
		return;
	in->accel[0] = clamp16(m.accelerometer.x * 8192.0f);
	in->accel[1] = clamp16(-m.accelerometer.z * 8192.0f);
	in->accel[2] = clamp16(-m.accelerometer.y * 8192.0f);
	in->gyro[0] = clamp16(m.gyro.x * RAD_TO_DS4_GYRO);
	in->gyro[1] = clamp16(-m.gyro.z * RAD_TO_DS4_GYRO);
	in->gyro[2] = clamp16(-m.gyro.y * RAD_TO_DS4_GYRO);
}

/* Everything the input thread hands to the screen. Tearing between fields
 * only affects what is drawn, never what is sent. */
typedef struct {
	SceCtrlData pad;
	PadTouchResult touched;
	Ds4Input mapped;
	int submit;
	int pair_hold, forget_hold;    /* 0..256 */
	volatile int gyro_on;
	/* cassette selector: the input thread detects gestures, the screen
	 * thread loads files */
	GestureOut sel;
	volatile uint32_t display_taps;   /* taps on the amber display */
} SharedInput;

static SharedInput shared;

#define THEME_FILE TAPE_DIR "color.txt"
#define THEME_NAME_FRAMES 90

static int load_theme(void)
{
	char c = '0';
	SceUID fd = sceIoOpen(THEME_FILE, SCE_O_RDONLY, 0);
	if (fd >= 0) {
		sceIoRead(fd, &c, 1);
		sceIoClose(fd);
	}
	int theme = c - '0';
	return theme >= 0 && theme < UI_THEME_COUNT ? theme : 0;
}

static void save_theme(int theme)
{
	SceUID fd = sceIoOpen(THEME_FILE,
		SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0666);
	if (fd < 0)
		return;
	char c = (char)('0' + theme);
	sceIoWrite(fd, &c, 1);
	sceIoClose(fd);
}

static int hold_progress(uint32_t held_us, uint32_t full_us, int fired)
{
	if (fired)
		return 256;
	return (int)((uint64_t)held_us * 256U / full_us);
}

/* Sampling and sending run here, at 500 Hz, independent of how long the
 * software-rendered screen takes to draw. */
static int input_thread(SceSize args, void *argp)
{
	(void)args;
	(void)argp;
	uint16_t previous_keys = 0;
	uint32_t pair_start = 0, forget_start = 0;
	int pair_down = 0, forget_down = 0;
	int pair_fired = 0, forget_fired = 0;
	Gesture gesture;
	memset(&gesture, 0, sizeof(gesture));
	int display_down = 0;

	for (;;) {
		SceCtrlData pad;
		memset(&pad, 0, sizeof(pad));
		sceCtrlPeekBufferPositive(0, &pad, 1);
		SceTouchData touch;
		memset(&touch, 0, sizeof(touch));
		sceTouchPeek(SCE_TOUCH_PORT_FRONT, &touch, 1);

		PadTouchPoint points[PAD_MAX_TOUCHES];
		int count = (int)touch.reportNum;
		if (count > PAD_MAX_TOUCHES)
			count = PAD_MAX_TOUCHES;
		for (int i = 0; i < count; i++) {
			points[i].id = touch.report[i].id;
			points[i].x = (uint16_t)(touch.report[i].x < 0 ? 0 : touch.report[i].x);
			points[i].y = (uint16_t)(touch.report[i].y < 0 ? 0 : touch.report[i].y);
		}
		PadTouchResult touched;
		pad_layout_resolve(points, count, &touched);

		/* A tap on the display cycles its colour. The display isn't part
		 * of the touchpad, so these touches never reach the PC. */
		int on_display = 0;
		for (int i = 0; i < count; i++)
			if (pad_rect_contains(&pad_display_rect,
			    points[i].x / PAD_TOUCH_SCALE,
			    points[i].y / PAD_TOUCH_SCALE))
				on_display = 1;
		if (on_display && !display_down)
			shared.display_taps++;
		display_down = on_display;

		VitaInput vita = { pad.buttons, pad.lx, pad.ly, pad.rx, pad.ry };
		Ds4Input mapped;
		vita_map_to_ds4(&vita, &touched, &mapped);

		/* App keys: GYRO toggles on press, PAIR and FORGET need a hold. */
		uint32_t now = sceKernelGetProcessTimeLow();
		int selecting = cassette_gesture(&gesture, &touched, now, &shared.sel);
		uint16_t pressed_now = touched.keys & (uint16_t)~previous_keys;
		if (pressed_now & (1u << PAD_KEY_GYRO))
			shared.gyro_on = !shared.gyro_on;
		int pair_now = (touched.keys & (1u << PAD_KEY_PAIR)) != 0;
		int forget_now = (touched.keys & (1u << PAD_KEY_FORGET)) != 0;
		if (pair_now && !pair_down)
			pair_start = now;
		if (forget_now && !forget_down)
			forget_start = now;
		pair_down = pair_now;
		forget_down = forget_now;
		if (!pair_down)
			pair_fired = 0;
		if (!forget_down)
			forget_fired = 0;
		uint32_t pair_held = pair_down ? now - pair_start : 0;
		uint32_t forget_held = forget_down ? now - forget_start : 0;
		if (pair_held >= PAIR_HOLD_US && !pair_fired) {
			ds4btStartPairing();
			pair_fired = 1;
		}
		if (forget_held >= FORGET_HOLD_US && !forget_fired) {
			ds4btForgetHost();
			forget_fired = 1;
		}
		previous_keys = touched.keys;

		Ds4BtInput in;
		memset(&in, 0, sizeof(in));
		in.size = sizeof(in);
		in.buttons = mapped.buttons;
		in.lx = mapped.lx; in.ly = mapped.ly;
		in.rx = mapped.rx; in.ry = mapped.ry;
		in.l2 = mapped.l2; in.r2 = mapped.r2;
		in.accel[1] = 8192;
		if (shared.gyro_on)
			read_motion(&in);
		for (int i = 0; i < 2 && !selecting; i++) {
			in.touch[i].active = mapped.touch[i].active;
			in.touch[i].id = mapped.touch[i].id;
			in.touch[i].x = mapped.touch[i].x;
			in.touch[i].y = mapped.touch[i].y;
		}
		int submit = ds4btSubmitInput(&in);

		shared.pad = pad;
		shared.touched = touched;
		shared.mapped = mapped;
		shared.submit = submit;
		shared.pair_hold = hold_progress(pair_held, PAIR_HOLD_US, pair_fired);
		shared.forget_hold = hold_progress(forget_held, FORGET_HOLD_US,
			forget_fired);

		sceKernelDelayThread(INPUT_POLL_US);
	}
	return 0;
}

int _start(SceSize args, void *argp) __attribute__((used));

int _start(SceSize args, void *argp)
{
	(void)args;
	(void)argp;
	uint32_t *fbs[2] = {
		alloc_block("ds4bt_fb0", SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW),
		alloc_block("ds4bt_fb1", SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW),
	};
	uint32_t *bg = alloc_block("ds4bt_bg", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW);
	if (!fbs[0] || !fbs[1] || !bg) {
		sceKernelExitProcess(0);
		return 0;
	}
	sceIoMkdir(TAPE_DIR, 0777);
	int theme = load_theme();
	ui_set_theme(theme);
	ui_draw_background(bg);

	sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
	sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
	sceTouchEnableTouchForce(SCE_TOUCH_PORT_FRONT);
	sceMotionStartSampling();

	memset(&shared, 0, sizeof(shared));
	shared.submit = -1;
	tape_setup();
	/* Higher priority than this rendering thread, on another core. */
	SceUID input_uid = sceKernelCreateThread("ds4bt_input", input_thread,
		64, 0x4000, 0, SCE_KERNEL_CPU_MASK_USER_1, NULL);
	if (input_uid < 0 || sceKernelStartThread(input_uid, 0, NULL) < 0) {
		sceKernelExitProcess(0);
		return 0;
	}

	UiState ui;
	memset(&ui, 0, sizeof(ui));
	ui.battery_percent = -1;
	int back = 0;
	uint32_t seen_enter = 0, seen_next = 0, seen_set = 0, seen_cancel = 0;
	int saved_choice = tape_current_choice();
	int select_error = 0;
	uint32_t seen_display_taps = 0;
	ui.theme = theme;

	for (;;) {
		/* Selector events from the input thread. Loading happens here, so
		 * a slow memory card never holds up the controller. */
		if (shared.sel.select_enter != seen_enter) {
			seen_enter = shared.sel.select_enter;
			seen_next = shared.sel.select_next;
			seen_set = shared.sel.select_set;
			seen_cancel = shared.sel.select_cancel;
			tape_rescan();
			saved_choice = tape_current_choice();
			select_error = 0;
		}
		if (shared.sel.select_next != seen_next) {
			seen_next = shared.sel.select_next;
			int next = (tape_current_choice() + 1) % tape_choice_count();
			select_error = tape_show(next) != TAPE_OK;
		}
		if (shared.sel.select_set != seen_set) {
			seen_set = shared.sel.select_set;
			if (!select_error) {
				tape_save();
				saved_choice = tape_current_choice();
			} else {
				tape_show(saved_choice);
			}
			select_error = 0;
		}
		if (shared.sel.select_cancel != seen_cancel) {
			seen_cancel = shared.sel.select_cancel;
			tape_show(saved_choice);
			select_error = 0;
		}
		if (shared.display_taps != seen_display_taps) {
			seen_display_taps = shared.display_taps;
			theme = (theme + 1) % UI_THEME_COUNT;
			ui_set_theme(theme);
			ui_draw_background(bg);
			save_theme(theme);
			ui.theme = theme;
			ui.theme_shown = THEME_NAME_FRAMES;
		} else if (ui.theme_shown > 0) {
			ui.theme_shown--;
		}
		ui.select_mode = shared.sel.select_mode;
		ui.select_index = tape_current_choice() + 1;
		ui.select_count = tape_choice_count();
		ui.select_name = tape_current_choice() ?
			tape_choice_name(tape_current_choice()) : "REELS";
		ui.select_error = select_error;
		ui.cassette_hold = shared.sel.cassette_hold;
		ui.tape = tape_frame(sceKernelGetProcessTimeLow(), &ui.tape_w,
			&ui.tape_h);

		SceCtrlData pad = shared.pad;
		PadTouchResult touched = shared.touched;
		Ds4Input mapped = shared.mapped;

		Ds4BtStatus status;
		memset(&status, 0, sizeof(status));
		status.size = sizeof(status);
		int got_status = ds4btGetStatus(&status);
		ui.plugin_ok = shared.submit >= 0 && got_status >= 0;
		ui.gyro_on = shared.gyro_on;
		ui.link = (int)status.link;
		ui.extended = (int)status.extended;
		ui.bonded = (int)status.bonded;
		for (int i = 0; i < 6; i++)
			ui.peer[i] = status.peer[i];
		for (int i = 0; i < 3; i++)
			ui.lightbar[i] = status.lightbar[i];
		ui.keys_down = touched.keys;
		ui.ds4_buttons = mapped.buttons;
		ui.lx = pad.lx; ui.ly = pad.ly; ui.rx = pad.rx; ui.ry = pad.ry;
		ui.pair_hold = shared.pair_hold;
		ui.forget_hold = shared.forget_hold;
		if ((ui.frame & 63) == 0) {
			ui.battery_percent = scePowerGetBatteryLifePercent();
			ui.charging = scePowerIsBatteryCharging() > 0;
		}
		ui.finger_count = touched.pad_count;
		for (int i = 0; i < touched.pad_count && i < 2; i++) {
			ui.finger[i].x = touched.pad[i].x;
			ui.finger[i].y = touched.pad[i].y;
		}
		ui.frame++;

		ui_draw_frame(fbs[back], bg, &ui);
		SceDisplayFrameBuf frame = {
			.size = sizeof(SceDisplayFrameBuf),
			.base = fbs[back],
			.pitch = GFX_STRIDE,
			.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8,
			.width = GFX_W,
			.height = GFX_H,
		};
		sceDisplaySetFrameBuf(&frame, SCE_DISPLAY_SETBUF_NEXTFRAME);
		sceDisplayWaitVblankStart();
		back ^= 1;

		/* The screen stays on while you play. */
		sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
		sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_OLED_DIMMING);
	}
	return 0;
}
