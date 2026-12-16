/* PC harness: drives the UI with scripted key presses and saves screenshots. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "ui.h"

#define W 128
#define H 160

static uint16_t fb[W * H];
static int shot_no;

uint32_t plat_now(void) {
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static void shot(const char *name) {
	char fn[64];
	FILE *f;
	int i;
	ui_render(fb, W, H);
	snprintf(fn, sizeof(fn), "%02d_%s.ppm", shot_no++, name);
	f = fopen(fn, "wb");
	fprintf(f, "P6\n%d %d\n255\n", W, H);
	for (i = 0; i < W * H; i++) {
		unsigned c = fb[i];
		fputc((c >> 11) << 3 | (c >> 13), f);
		fputc(((c >> 5) & 63) << 2 | ((c >> 9) & 3), f);
		fputc((c & 31) << 3 | ((c >> 2) & 7), f);
	}
	fclose(f);
}

static void key(int k) { ui_key(1, k); ui_key(0, k); }
static void keys(const char *s) { while (*s) key(*s++); }
static void ticks(void) { int i; for (i = 0; i < 4; i++) ui_tick(); }

int main(void) {
	ui_init(12345);
	shot("menu");
	key(0x04);
	shot("menu_exit");
	key(0x05);
	key(0x05); key(0x05); key(0x05); key(0x07);
	shot("menu_level");
	key(0x04); key(0x04); key(0x04);
	key('5');                      /* play white vs phone */
	shot("start");
	key('5');                      /* select e2 pawn */
	shot("selected");
	keys("22");                    /* cursor to e4 */
	key('5');
	ui_tick();                     /* shows "thinking" */
	shot("thinking");
	ui_tick();                     /* engine moves */
	shot("after_reply");
	/* knight g1-f3 */
	keys("88866"); key('5'); keys("12"); key('5'); ticks();
	shot("knight");
	key(0x08);                     /* undo */
	shot("undo");
	/* check position */
	ui_debug_fen("rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 1 3", 1, 1);
	shot("mate");
	ui_debug_fen("4k3/1P6/8/8/8/8/8/4K2r w - - 0 1", 1, 1);
	shot("check");
	ui_debug_fen("4k3/1P6/8/8/8/8/8/4K3 w - - 0 1", 1, 1);
	/* cursor starts on e2; go to b7 and promote */
	keys("44422222"); key('5'); key('2'); key('5');
	shot("promo");
	key('6');
	shot("promo_rook");
	key('5');
	shot("promoted");
	/* play black vs phone */
	ui_debug_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", 0, 1);
	ticks();
	shot("black_view");
	return 0;
}
