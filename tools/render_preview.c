/* Renders the controller screen on a PC: render_preview out.ppm [scene] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../app/gif.h"
#include "../app/ui.h"
#include "../app/gfx.h"
#include "../kernel/ds4bt_api.h"
#include "../protocol/ds4.h"

static uint32_t fb[GFX_STRIDE * GFX_H], bg[GFX_STRIDE * GFX_H];

int main(int argc, char **argv)
{
	const char *scene = argc > 2 ? argv[2] : "connected";
	UiState s;
	memset(&s, 0, sizeof(s));
	s.plugin_ok = 1;
	s.lx = s.ly = s.rx = s.ry = 128;
	s.battery_percent = 72;
	s.frame = 10;
	if (!strcmp(scene, "connected")) {
		s.link = DS4BT_LINK_CONNECTED;
		s.extended = 1;
		s.bonded = 1;
		uint8_t peer[6] = { 0x5C, 0xF3, 0x70, 0x9A, 0x1E, 0x42 };
		memcpy(s.peer, peer, 6);
		s.keys_down = (1u << PAD_KEY_R2);
		s.ds4_buttons = DS4_BTN_R2 | DS4_BTN_CROSS;
		s.lx = 40; s.ly = 120; s.rx = 200; s.ry = 90;
		s.gyro_on = 1;
		s.finger_count = 1;
		s.finger[0].x = 1300; s.finger[0].y = 420;
		s.lightbar[0] = 0; s.lightbar[1] = 64; s.lightbar[2] = 255;
	} else if (!strcmp(scene, "pairing")) {
		s.link = DS4BT_LINK_DISCOVERABLE;
		s.keys_down = (1u << PAD_KEY_PAIR);
		s.pair_hold = 180;
		s.frame = 31;
	} else if (!strcmp(scene, "noplugin")) {
		s.plugin_ok = 0;
	} else if (!strcmp(scene, "tape") || !strcmp(scene, "select")) {
		/* render_preview out.ppm tape|select file.gif [frame] */
		static uint8_t data[8 << 20];
		static uint32_t canvas[1024 * 1024], saved[1024 * 1024];
		static uint8_t idx[1024 * 1024];
		static Gif g;
		FILE *in = argc > 3 ? fopen(argv[3], "rb") : NULL;
		if (!in)
			return 1;
		uint32_t size = (uint32_t)fread(data, 1, sizeof(data), in);
		fclose(in);
		if (gif_open(&g, data, size, 1024 * 1024))
			return 1;
		gif_attach(&g, canvas, saved, idx);
		int frames = argc > 4 ? atoi(argv[4]) : 1;
		uint32_t delay;
		for (int i = 0; i < frames; i++)
			if (gif_next_frame(&g, &delay))
				return 1;
		s.tape = canvas;
		s.tape_w = g.width;
		s.tape_h = g.height;
		s.link = DS4BT_LINK_CONNECTED;
		s.extended = 1;
		s.bonded = 1;
		uint8_t peer[6] = { 0x5C, 0xF3, 0x70, 0x9A, 0x1E, 0x42 };
		memcpy(s.peer, peer, 6);
		s.lx = 60; s.ly = 128; s.rx = 160; s.ry = 128;
		if (!strcmp(scene, "select")) {
			s.select_mode = 1;
			s.select_index = 2;
			s.select_count = 4;
			s.select_name = "sunset-drive.gif";
			s.cassette_hold = 150;
			s.finger_count = 1;
			s.finger[0].x = 960; s.finger[0].y = 470;
		} else {
			s.finger_count = 1;
			s.finger[0].x = 1350; s.finger[0].y = 380;
		}
	}
	/* render_preview out.ppm scene [gif] [frame]; THEME=n picks a colour */
	const char *theme_env = getenv("THEME");
	s.theme = theme_env ? atoi(theme_env) : 0;
	if (theme_env)
		s.theme_shown = 1;
	ui_set_theme(s.theme);
	ui_draw_background(bg);
	ui_draw_frame(fb, bg, &s);
	FILE *f = fopen(argv[1], "wb");
	if (!f)
		return 1;
	fprintf(f, "P6\n%d %d\n255\n", GFX_W, GFX_H);
	for (int i = 0; i < GFX_W * GFX_H; i++) {
		uint32_t p = fb[i];
		unsigned char rgb[3] = { (unsigned char)p, (unsigned char)(p >> 8),
					 (unsigned char)(p >> 16) };
		fwrite(rgb, 1, 3, f);
	}
	fclose(f);
	return 0;
}
