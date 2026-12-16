/* Chess for SC6531E feature phones: fpdoom framework glue. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "syscode.h"
#include "ui.h"

void lcd_appinit(void) {
	struct sys_display *disp = &sys_data.display;
	disp->w2 = disp->w1;
	disp->h2 = disp->h1;
}

void keytrn_init(void) {
	uint8_t keymap[64];
	int i;
	sys_getkeymap(keymap);
	for (i = 0; i < 64; i++) {
		sys_data.keytrn[0][i] = keymap[i];
		sys_data.keytrn[1][i] = keymap[i];
	}
}

uint32_t plat_now(void) { return sys_timer_ms(); }

int main(int argc, char **argv) {
	struct sys_display *disp = &sys_data.display;
	int w = disp->w2, h = disp->h2, dirty = 1, key;
	uint8_t *mem;
	uint16_t *fb;
	(void)argc; (void)argv;

	printf("chess: display %dx%d\n", w, h);
	mem = malloc(w * h * 2 + 31);
	if (!mem) return 1;
	fb = (uint16_t*)(mem + (-(intptr_t)mem & 31));
	memset(fb, 0, w * h * 2);
	ui_init(sys_timer_ms());

	sys_framebuffer(fb);
	sys_start();
	while (sys_event(&key) != EVENT_END);

	for (;;) {
		int flags = ui_tick();
		if (flags & UI_EXIT) break;
		if (flags & UI_REDRAW) dirty = 1;
		if (dirty) {
			sys_wait_refresh();
			ui_render(fb, w, h);
			sys_start_refresh();
			dirty = 0;
		}
		for (;;) {
			int type = sys_event(&key);
			flags = 0;
			if (type == EVENT_END) break;
			if (type == EVENT_QUIT) goto end;
			flags = ui_key(type == EVENT_KEYDOWN, key & 0x7fff);
			if (flags & UI_EXIT) goto end;
			if (flags & UI_REDRAW) dirty = 1;
		}
		if (!dirty) sys_wait_ms(10);
	}
end:
	printf("chess: exit\n");
	sys_wait_refresh();
	free(mem);
	return 0;
}
