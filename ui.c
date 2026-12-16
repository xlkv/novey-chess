/* Chess user interface for a 128x160 screen and a phone keypad. */
#include "ui.h"
#include "chess.h"

#include <stdio.h>
#include <string.h>

#include "pieces.h"

static const uint8_t font_data[] = {
#include "font8x16.h"
};

#define RGB(r, g, b) (uint16_t)(((r) >> 3) << 11 | ((g) >> 2) << 5 | ((b) >> 3))

#define C_LIGHT RGB(238, 238, 210)
#define C_DARK RGB(118, 150, 86)
#define C_LAST_L RGB(246, 246, 130)
#define C_LAST_D RGB(186, 202, 68)
#define C_SEL RGB(255, 214, 64)
#define C_CHECK RGB(232, 72, 60)
#define C_CURSOR RGB(20, 100, 255)
#define C_BAR RGB(36, 36, 36)
#define C_BAR_CHECK RGB(170, 30, 30)
#define C_BAR_END RGB(30, 70, 150)
#define C_TEXT RGB(255, 255, 255)
#define C_DIM RGB(150, 150, 150)
#define C_MENU_BG RGB(24, 40, 28)
#define C_MENU_SEL RGB(118, 150, 86)

#define MAX_HIST 400

enum { MODE_MENU, MODE_PLAY, MODE_PROMO, MODE_CONFIRM };
enum { LV_EASY, LV_MEDIUM, LV_HARD };

static struct {
	int mode, menu_sel, level;
	int human[2], flip;
	pos_t pos;
	int nhist;
	int cx, cy, sel_sq;
	int nlegal, status;
	move_t last_move;
	char last_str[32];
	char msg[20];
	int promo_sel, promo_from, promo_to;
	int think_shown;
	int rsoft_down;
	uint32_t rsoft_time;
	uint32_t seed;
} ui;

static pos_t hist_pos[MAX_HIST];
static uint32_t hist_key[MAX_HIST];
static move_t hist_move[MAX_HIST];
static move_t legal[MAX_MOVES];

static const char *const level_names[3] = { "Oson", "O'rta", "Qiyin" };
static const uint8_t promo_types[4] = { QUEEN, ROOK, BISHOP, KNIGHT };

/* ---------------- game logic ---------------- */

static int square_at(int cx, int cy) {
	int file = ui.flip ? 7 - cx : cx;
	int rank = ui.flip ? cy : 7 - cy;
	return SQ(file, rank);
}

static void screen_of(int sq, int *cx, int *cy) {
	int file = SQ_FILE(sq), rank = SQ_RANK(sq);
	*cx = ui.flip ? 7 - file : file;
	*cy = ui.flip ? rank : 7 - rank;
}

static void refresh(void) {
	ui.nlegal = gen_legal(&ui.pos, legal);
	ui.status = pos_status(&ui.pos, hist_key, ui.nhist);
}

static void set_cursor_home(void) {
	/* put the cursor on the e-pawn of the human player */
	int side = ui.human[ui.pos.side] ? ui.pos.side : ui.pos.side ^ 1;
	int sq = side == WHITE ? SQ(4, 1) : SQ(4, 6);
	screen_of(sq, &ui.cx, &ui.cy);
}

static void start_game(int human_white, int human_black) {
	pos_start(&ui.pos);
	ui.nhist = 0;
	ui.human[WHITE] = human_white;
	ui.human[BLACK] = human_black;
	ui.flip = !human_white && human_black;
	ui.sel_sq = -1;
	ui.last_move = 0;
	ui.last_str[0] = 0;
	ui.msg[0] = 0;
	ui.think_shown = 0;
	ui.mode = MODE_PLAY;
	refresh();
	set_cursor_home();
}

static void do_move(move_t m) {
	pos_t next;
	char buf[16];
	int n;
	if (ui.nhist >= MAX_HIST) {
		/* drop the oldest half of the history to make room */
		n = MAX_HIST / 2;
		memmove(hist_pos, hist_pos + n, (MAX_HIST - n) * sizeof(*hist_pos));
		memmove(hist_key, hist_key + n, (MAX_HIST - n) * sizeof(*hist_key));
		memmove(hist_move, hist_move + n, (MAX_HIST - n) * sizeof(*hist_move));
		ui.nhist -= n;
	}
	move_str(&ui.pos, m, buf);
	if (ui.pos.side == WHITE) snprintf(ui.last_str, sizeof(ui.last_str), "%d.%s", ui.pos.fullmove, buf);
	else snprintf(ui.last_str, sizeof(ui.last_str), "%d...%s", ui.pos.fullmove, buf);
	hist_pos[ui.nhist] = ui.pos;
	hist_key[ui.nhist] = ui.pos.key;
	hist_move[ui.nhist] = m;
	ui.nhist++;
	make_move(&ui.pos, m, &next);
	ui.pos = next;
	ui.last_move = m;
	ui.sel_sq = -1;
	ui.msg[0] = 0;
	refresh();
}

static void undo(void) {
	if (!ui.nhist) { strcpy(ui.msg, "Orqaga yo'q"); return; }
	/* step back until it is a human's turn (against the phone: 2 moves) */
	do ui.nhist--;
	while (ui.nhist > 0 && !ui.human[hist_pos[ui.nhist].side]);
	ui.pos = hist_pos[ui.nhist];
	ui.last_move = ui.nhist ? hist_move[ui.nhist - 1] : 0;
	ui.last_str[0] = 0;
	ui.sel_sq = -1;
	ui.think_shown = 0;
	strcpy(ui.msg, "Orqaga qaytildi");
	refresh();
}

static int find_move(int from, int to, int promo) {
	int i;
	for (i = 0; i < ui.nlegal; i++) {
		move_t m = legal[i];
		if (M_FROM(m) == from && M_TO(m) == to && (int)M_PROMO(m) == promo) return i;
	}
	return -1;
}

static int has_moves_from(int sq) {
	int i;
	for (i = 0; i < ui.nlegal; i++)
		if (M_FROM(legal[i]) == sq) return 1;
	return 0;
}

static int is_target(int sq) {
	int i;
	if (ui.sel_sq < 0) return 0;
	for (i = 0; i < ui.nlegal; i++)
		if (M_FROM(legal[i]) == ui.sel_sq && M_TO(legal[i]) == sq) return 1;
	return 0;
}

static void press_select(void) {
	int sq = square_at(ui.cx, ui.cy);
	int pc = ui.pos.sq[sq];
	if (ui.status != ST_PLAY) { ui.mode = MODE_MENU; return; }
	if (!ui.human[ui.pos.side]) return;
	if (pc && PSIDE(pc) == ui.pos.side && sq != ui.sel_sq) {
		if (has_moves_from(sq)) { ui.sel_sq = sq; ui.msg[0] = 0; }
		else strcpy(ui.msg, "Yurish yo'q");
		return;
	}
	if (ui.sel_sq < 0) {
		strcpy(ui.msg, pc ? "Bu raqib donasi" : "Donani tanlang");
		return;
	}
	if (sq == ui.sel_sq) { ui.sel_sq = -1; return; }
	if (find_move(ui.sel_sq, sq, QUEEN) >= 0) {
		ui.mode = MODE_PROMO;
		ui.promo_sel = 0;
		ui.promo_from = ui.sel_sq;
		ui.promo_to = sq;
		return;
	}
	{
		int i = find_move(ui.sel_sq, sq, 0);
		if (i < 0) { strcpy(ui.msg, "Bunday yurmaydi"); return; }
		do_move(legal[i]);
	}
}

static void engine_move(void) {
	search_t s;
	move_t m;
	memset(&s, 0, sizeof(s));
	s.now = plat_now;
	s.seed = ui.seed ^ plat_now() ^ (uint32_t)ui.nhist * 2654435761u;
	switch (ui.level) {
	case LV_EASY: s.max_depth = 2; s.time_ms = 800; s.noise = 60; break;
	case LV_MEDIUM: s.max_depth = 5; s.time_ms = 2000; break;
	default: s.max_depth = 64; s.time_ms = 5000; break;
	}
	m = search_best(&ui.pos, hist_key, ui.nhist, &s);
	printf("ai: depth %d, score %d, nodes %u, %u ms\n",
			s.depth, s.score, (unsigned)s.nodes, (unsigned)s.elapsed);
	if (m) do_move(m);
}

/* ---------------- input ---------------- */

static int key_dir(int key, int *dx, int *dy) {
	*dx = 0; *dy = 0;
	switch (key) {
	case K_UP: case '2': *dy = -1; break;
	case K_DOWN: case '8': *dy = 1; break;
	case K_LEFT: case '4': *dx = -1; break;
	case K_RIGHT: case '6': *dx = 1; break;
	case '1': *dx = -1; *dy = -1; break;
	case '3': *dx = 1; *dy = -1; break;
	case '7': *dx = -1; *dy = 1; break;
	case '9': *dx = 1; *dy = 1; break;
	default: return 0;
	}
	return 1;
}

static int is_select(int key) {
	return key == K_CENTER || key == '5' || key == K_DIAL;
}

int ui_key(int down, int key) {
	int dx, dy;
	if (key == K_RSOFT) {
		if (down) { ui.rsoft_down = 1; ui.rsoft_time = plat_now(); }
		else ui.rsoft_down = 0;
	}
	if (!down) return 0;

	if (ui.mode == MODE_MENU) {
		if (key_dir(key, &dx, &dy)) {
			if (dy) ui.menu_sel = (ui.menu_sel + dy + 5) % 5;
			else if (ui.menu_sel == 3) ui.level = (ui.level + dx + 3) % 3;
			return UI_REDRAW;
		}
		if (is_select(key)) {
			switch (ui.menu_sel) {
			case 0: start_game(1, 0); break;
			case 1: start_game(0, 1); break;
			case 2: start_game(1, 1); break;
			case 3: ui.level = (ui.level + 1) % 3; break;
			case 4: return UI_EXIT; /* back to the phone: reboot */
			}
			return UI_REDRAW;
		}
		return 0;
	}

	if (ui.mode == MODE_PROMO) {
		if (key_dir(key, &dx, &dy)) {
			if (dx) ui.promo_sel = (ui.promo_sel + dx + 4) % 4;
		} else if (is_select(key)) {
			int i = find_move(ui.promo_from, ui.promo_to, promo_types[ui.promo_sel]);
			ui.mode = MODE_PLAY;
			if (i >= 0) do_move(legal[i]);
		} else if (key == K_RSOFT) {
			ui.mode = MODE_PLAY;
		}
		return UI_REDRAW;
	}

	if (ui.mode == MODE_CONFIRM) {
		ui.mode = MODE_PLAY;
		ui.msg[0] = 0;
		if (is_select(key)) ui.mode = MODE_MENU;
		return UI_REDRAW;
	}

	/* MODE_PLAY */
	ui.msg[0] = 0;
	if (key_dir(key, &dx, &dy)) {
		ui.cx = (ui.cx + dx) & 7;
		ui.cy = (ui.cy + dy) & 7;
	} else if (is_select(key)) {
		press_select();
	} else if (key == K_RSOFT) {
		ui.sel_sq = -1;
	} else if (key == K_LSOFT) {
		undo();
	} else if (key == K_STAR) {
		int sq = square_at(ui.cx, ui.cy);
		ui.flip ^= 1;
		screen_of(sq, &ui.cx, &ui.cy);
	} else if (key == K_0) {
		ui.mode = MODE_CONFIRM;
		strcpy(ui.msg, "Menyuga? 5 = ha");
	}
	return UI_REDRAW;
}

int ui_tick(void) {
	if (ui.rsoft_down && plat_now() - ui.rsoft_time > 1500) return UI_EXIT;
	if (ui.mode == MODE_PLAY && ui.status == ST_PLAY && !ui.human[ui.pos.side]) {
		if (!ui.think_shown) { ui.think_shown = 1; return UI_REDRAW; }
		engine_move();
		ui.think_shown = 0;
		return UI_REDRAW;
	}
	return 0;
}

void ui_init(uint32_t seed) {
	memset(&ui, 0, sizeof(ui));
	chess_init();
	ui.seed = seed;
	ui.level = LV_MEDIUM;
	ui.mode = MODE_MENU;
	ui.sel_sq = -1;
	pos_start(&ui.pos);
}

int ui_debug_fen(const char *fen, int human_white, int human_black) {
	start_game(human_white, human_black);
	if (!pos_from_fen(&ui.pos, fen)) return 0;
	refresh();
	set_cursor_home();
	return 1;
}

/* ---------------- drawing ---------------- */

typedef struct { uint16_t *fb; int w, h; } canvas_t;

static void fill_rect(canvas_t *c, int x, int y, int w, int h, uint16_t col) {
	int i, j;
	if (x < 0) w += x, x = 0;
	if (y < 0) h += y, y = 0;
	if (x + w > c->w) w = c->w - x;
	if (y + h > c->h) h = c->h - y;
	for (j = 0; j < h; j++) {
		uint16_t *p = c->fb + (y + j) * c->w + x;
		for (i = 0; i < w; i++) p[i] = col;
	}
}

static void draw_text(canvas_t *c, int x, int y, const char *s, uint16_t col) {
	int a, i, j;
	for (; (a = (uint8_t)*s); s++, x += 8) {
		const uint8_t *bm;
		if (a < 0x20 || a > 0x7f) a = '?';
		bm = font_data + (a - 0x20) * 16;
		for (j = 0; j < 16; j++) {
			int yy = y + j, bits = bm[j];
			if (yy < 0 || yy >= c->h) continue;
			for (i = 0; i < 8; i++) {
				int xx = x + i;
				if ((bits << i) & 0x80 && xx >= 0 && xx < c->w)
					c->fb[yy * c->w + xx] = col;
			}
		}
	}
}

static void draw_text_center(canvas_t *c, int y, const char *s, uint16_t col) {
	int len = strlen(s);
	if (len > c->w / 8) len = c->w / 8;
	draw_text(c, (c->w - len * 8) / 2, y, s, col);
}

static void draw_piece(canvas_t *c, int x, int y, int pc) {
	const uint32_t *art = piece_art[PTYPE(pc) - 1];
	uint16_t fill = PSIDE(pc) == WHITE ? RGB(255, 255, 255) : RGB(48, 48, 48);
	uint16_t detail = PSIDE(pc) == WHITE ? RGB(0, 0, 0) : RGB(215, 215, 215);
	int i, j;
	for (j = 0; j < 16; j++) {
		uint32_t row = art[j];
		int yy = y + j;
		if (yy < 0 || yy >= c->h) continue;
		for (i = 0; i < 16; i++, row >>= 2) {
			int v = row & 3, xx = x + i;
			if (!v || xx < 0 || xx >= c->w) continue;
			c->fb[yy * c->w + xx] = v == 1 ? 0 : v == 2 ? fill : detail;
		}
	}
}

static uint16_t darken(uint16_t c) { return (c >> 1) & 0x7bef; }

static void draw_board(canvas_t *c, int x0, int y0) {
	int cx, cy;
	int check_sq = in_check(&ui.pos) ? ui.pos.ksq[ui.pos.side] : -1;
	for (cy = 0; cy < 8; cy++)
	for (cx = 0; cx < 8; cx++) {
		int sq = square_at(cx, cy);
		int x = x0 + cx * 16, y = y0 + cy * 16;
		int light = (SQ_FILE(sq) + SQ_RANK(sq)) & 1;
		uint16_t col = light ? C_LIGHT : C_DARK;
		int pc = ui.pos.sq[sq];
		if (ui.last_move && (sq == (int)M_FROM(ui.last_move) || sq == (int)M_TO(ui.last_move)))
			col = light ? C_LAST_L : C_LAST_D;
		if (sq == ui.sel_sq) col = C_SEL;
		if (sq == check_sq) col = C_CHECK;
		fill_rect(c, x, y, 16, 16, col);
		if (pc) draw_piece(c, x, y, pc);
		if (is_target(sq)) {
			uint16_t d = darken(col);
			if (!pc) {
				fill_rect(c, x + 6, y + 5, 4, 6, d);
				fill_rect(c, x + 5, y + 6, 6, 4, d);
			} else {
				/* corner marks for captures */
				fill_rect(c, x, y, 4, 2, d); fill_rect(c, x, y, 2, 4, d);
				fill_rect(c, x + 12, y, 4, 2, d); fill_rect(c, x + 14, y, 2, 4, d);
				fill_rect(c, x, y + 14, 4, 2, d); fill_rect(c, x, y + 12, 2, 4, d);
				fill_rect(c, x + 12, y + 14, 4, 2, d); fill_rect(c, x + 14, y + 12, 2, 4, d);
			}
		}
	}
	if (ui.mode == MODE_PLAY || ui.mode == MODE_CONFIRM) {
		int x = x0 + ui.cx * 16, y = y0 + ui.cy * 16;
		fill_rect(c, x, y, 16, 2, C_CURSOR);
		fill_rect(c, x, y + 14, 16, 2, C_CURSOR);
		fill_rect(c, x, y, 2, 16, C_CURSOR);
		fill_rect(c, x + 14, y, 2, 16, C_CURSOR);
	}
}

static void status_text(char *buf, uint16_t *bar) {
	static const char *const side_name[2] = { "Oq", "Qora" };
	int side = ui.pos.side;
	*bar = C_BAR;
	switch (ui.status) {
	case ST_MATE:
		sprintf(buf, "Mat! %s yutdi", side_name[side ^ 1]);
		*bar = C_BAR_END; return;
	case ST_STALEMATE: strcpy(buf, "Pat. Durang"); *bar = C_BAR_END; return;
	case ST_DRAW50: strcpy(buf, "Durang (50)"); *bar = C_BAR_END; return;
	case ST_DRAW_MATERIAL: strcpy(buf, "Durang"); *bar = C_BAR_END; return;
	case ST_DRAW_REP: strcpy(buf, "Durang (3x)"); *bar = C_BAR_END; return;
	}
	if (!ui.human[side]) { strcpy(buf, "O'ylayapman..."); return; }
	if (in_check(&ui.pos)) {
		sprintf(buf, "%s shax!", side == WHITE ? "Oqqa" : "Qoraga");
		*bar = C_BAR_CHECK;
		return;
	}
	if (ui.human[side ^ 1]) sprintf(buf, "%s yuradi", side_name[side]);
	else strcpy(buf, "Sizning yurish");
}

static void render_menu(canvas_t *c) {
	static const char *const items[3] = { "Oq bilan o'yna", "Qora bilan o'yna", "2 o'yinchi" };
	char buf[20];
	int i, y;
	fill_rect(c, 0, 0, c->w, c->h, C_MENU_BG);
	fill_rect(c, 0, 0, c->w, 16, C_BAR);
	draw_text_center(c, 0, "SHAXMAT", C_TEXT);
	for (i = 0; i < 6; i++) {
		int x = (c->w - 6 * 18) / 2 + i * 18;
		fill_rect(c, x, 20, 16, 16, (i & 1) ? C_DARK : C_LIGHT);
		draw_piece(c, x, 20, MKPC(i & 1, KING - i));
	}
	y = 44;
	for (i = 0; i < 5; i++, y += 20) {
		const char *s = buf;
		if (i < 3) s = items[i];
		else if (i == 3) sprintf(buf, "Daraja: %s", level_names[ui.level]);
		else s = "Telefonga qayt";
		if (i == ui.menu_sel) fill_rect(c, 0, y, c->w, 18, C_MENU_SEL);
		draw_text_center(c, y + 1, s, i == ui.menu_sel ? C_TEXT : C_DIM);
	}
	fill_rect(c, 0, c->h - 16, c->w, 16, C_BAR);
	draw_text(c, 0, c->h - 16, ui.menu_sel == 3 ? "4/6: o'zgartir" : ui.menu_sel == 4 ? "5: qayta yonish" : "5: boshlash", C_DIM);
}

void ui_render(uint16_t *fb, int w, int h) {
	canvas_t cv = { fb, w, h }, *c = &cv;
	char buf[24];
	uint16_t bar;
	int bx = (w - 128) / 2, by = 16;

	if (ui.mode == MODE_MENU) { render_menu(c); return; }

	status_text(buf, &bar);
	fill_rect(c, 0, 0, w, 16, bar);
	draw_text_center(c, 0, buf, C_TEXT);
	if (bx > 0) { fill_rect(c, 0, 16, bx, 128, C_BAR); fill_rect(c, bx + 128, 16, w - bx - 128, 128, C_BAR); }
	draw_board(c, bx, by);

	fill_rect(c, 0, by + 128, w, h - by - 128, C_BAR);
	if (ui.mode == MODE_PROMO) {
		int i, side = ui.pos.side;
		for (i = 0; i < 4; i++) {
			int x = (w - 4 * 20) / 2 + i * 20;
			fill_rect(c, x, by + 128, 18, 16, i == ui.promo_sel ? C_SEL : C_DIM);
			draw_piece(c, x + 1, by + 128, MKPC(side, promo_types[i]));
		}
	} else if (ui.msg[0]) {
		draw_text_center(c, by + 128, ui.msg, RGB(255, 220, 120));
	} else if (ui.last_str[0]) {
		draw_text_center(c, by + 128, ui.last_str, C_TEXT);
	} else if (!ui.nhist) {
		draw_text_center(c, by + 128, "5: tanlash", C_DIM);
	}
}
