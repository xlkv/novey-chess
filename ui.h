#ifndef UI_H
#define UI_H

#include <stdint.h>

/* key codes as reported by the phone firmware keymap */
#define K_DIAL 0x01
#define K_UP 0x04
#define K_DOWN 0x05
#define K_LEFT 0x06
#define K_RIGHT 0x07
#define K_LSOFT 0x08
#define K_RSOFT 0x09
#define K_CENTER 0x0d
#define K_HASH 0x23
#define K_STAR 0x2a
#define K_0 0x30

#define UI_REDRAW 1
#define UI_EXIT 2

/* provided by the platform */
uint32_t plat_now(void);

void ui_init(uint32_t seed);
int ui_key(int down, int key);   /* returns UI_* flags */
int ui_tick(void);               /* call often; may run the engine */
void ui_render(uint16_t *fb, int w, int h);

/* for tests */
int ui_debug_fen(const char *fen, int human_white, int human_black);

#endif
