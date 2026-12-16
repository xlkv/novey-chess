/* flashboot: starts chess stored in the phone's own flash when a key is
 * held at power-on, otherwise continues to the original firmware.
 * Based on fpdoom's sdboot. Must be position independent: it runs from
 * flash (fw + 0x38d000) at boot and from chip RAM (0x40004000) when tested. */
#include <stdint.h>
#include "common.h"
#include "syscode.h"

#define MEM_REMAP (MEM4(0x205000e0) & 1)
#include "init_sc6531e.h"

#define APP_OFFSET 0x3a2000
#define APP_MAGIC0 0x53454843 /* "CHES" */
#define APP_MAGIC1 0x50504153 /* "SAPP" */

void entry_main(uint32_t load_addr);

static uint32_t timer_ms(void) {
	uint32_t a, b = MEM4(0x8100300c);
	do a = b, b = MEM4(0x8100300c); while (a != b);
	return a;
}

static void wait_ms(uint32_t ms) {
	uint32_t t = timer_ms();
	while (timer_ms() - t < ms);
}

/* same as sdboot's read_key() for SC6531E without a fixed key */
static int read_key(void) {
	keypad_base_t *kpd = KEYPAD_BASE;
	uint32_t tmp = 0x8b0010a8, add = 0x1000, rst;
	int ret = 0;
	MEM4(tmp) = 0x80040; // keypad power on
	rst = tmp + 0x60 - 0xa0;
	MEM4(rst) = 1;
	DELAY(10)
	MEM4(rst + add) = 1;
	tmp += add; // power off

	kpd->int_clr = 0xfff;
	kpd->polarity = 0xffff;
	kpd->clk_divide = 0;
	kpd->debounce = 15;
	kpd->ctrl |= 1; // keypad enable
	wait_ms(20);
	if (kpd->int_raw & 1) ret = kpd->key_status & 0x77;
	kpd->int_clr = 0xfff;
	MEM4(tmp) = 0x40; // keypad power off
	return ret;
}

void entry_main(uint32_t load_addr) {
	uint32_t fw_addr, ram_addr;
	int key;

	MEM4(0x8b0010a8) = 0x8000 | 0x200200; // enable pinmap and timer
	key = read_key();
	key |= load_addr >> 30; // started from chip RAM (test run)
	if (!key) goto end;

	init_sc6531e();
	fw_addr = load_addr & 0xf0000000;
	if (fw_addr >> 30) fw_addr = 1 << 28;
	ram_addr = fw_addr + 0x04000000;
	{
		const uint32_t *hdr = (const uint32_t*)(fw_addr + APP_OFFSET);
		const uint32_t *src = hdr + 4;
		uint32_t *dst = (uint32_t*)ram_addr;
		uint32_t size = hdr[2], sum = 0, i, n;
		if (hdr[0] != APP_MAGIC0 || hdr[1] != APP_MAGIC1) goto end;
		if (!size || size > 0x80000) goto end;
		n = (size + 3) >> 2;
		for (i = 0; i < n; i++) {
			uint32_t v = src[i];
			dst[i] = v;
			sum += v;
		}
		if (sum != hdr[3]) goto end;
		MEM2(CHIPRAM_ADDR + 4) = 0; // argc = 0
		__asm__ __volatile__("mcr p15, #0, %0, c7, c5, #0" :: "r"(0) : "memory"); // invalidate icache
		((void(*)(void))ram_addr)();
	}
end:
	{
		/* load_addr is the address of _start: word 1 keeps the original entry */
		uint32_t old = ((volatile uint32_t*)load_addr)[1];
		if (~old) ((void(*)(void))old)();
	}
	for (;;);
}
