#include <stdio.h>
#include <time.h>
#include "chess.h"
static uint32_t now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000 + t.tv_nsec / 1000000; }
int main(void) {
	static const struct { const char *fen; int depth; uint32_t expect; } tests[] = {
		{ "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", 4, 197281 },
		{ "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 3, 97862 },
		{ "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 5, 674624 },
		{ "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 4, 422333 },
		{ "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", 3, 62379 },
	};
	int i, fail = 0;
	chess_init();
	for (i = 0; i < 5; i++) {
		pos_t p; uint32_t n, t0 = now_ms();
		pos_from_fen(&p, tests[i].fen);
		n = perft(&p, tests[i].depth);
		printf("%s perft(%d) = %u (expect %u) %ums\n", n == tests[i].expect ? "OK  " : "FAIL", tests[i].depth, n, tests[i].expect, now_ms() - t0);
		if (n != tests[i].expect) fail = 1;
	}
	{
		pos_t p; search_t s = { 0 }; move_t m; char buf[16];
		pos_start(&p);
		s.max_depth = 64; s.time_ms = 1500; s.now = now_ms; s.seed = 1;
		m = search_best(&p, NULL, 0, &s);
		move_str(&p, m, buf);
		printf("start: best %s depth %d score %d nodes %u in %ums\n", buf, s.depth, s.score, s.nodes, s.elapsed);
		/* mate in 1: white Qh5xf7# style test (scholar's mate) */
		pos_from_fen(&p, "r1bqkbnr/pppp1ppp/2n5/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 4 4");
		m = search_best(&p, NULL, 0, &s);
		move_str(&p, m, buf);
		printf("mate1: best %s (expect Qh5xf7#) depth %d score %d\n", buf, s.depth, s.score);
		pos_from_fen(&p, "6k1/5ppp/8/8/8/8/8/R5K1 w - - 0 1");
		m = search_best(&p, NULL, 0, &s);
		move_str(&p, m, buf);
		printf("backrank: best %s (expect Ra1-a8#) score %d\n", buf, s.score);
	}
	return fail;
}
