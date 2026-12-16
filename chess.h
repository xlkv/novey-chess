/* Simple chess engine for feature phones (SC6531E) and PC tests.
 * 0x88 board, copy-make, alpha-beta with quiescence. No floats, no 64-bit math. */
#ifndef CHESS_H
#define CHESS_H

#include <stdint.h>

enum { EMPTY = 0, PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING };
enum { WHITE = 0, BLACK = 1 };

#define MKPC(side, type) ((side) << 3 | (type))
#define PTYPE(p) ((p) & 7)
#define PSIDE(p) ((p) >> 3)
#define SQ(file, rank) ((rank) << 4 | (file))
#define SQ_FILE(sq) ((sq) & 7)
#define SQ_RANK(sq) ((sq) >> 4)
#define NO_SQ 0xff

/* move: from | to << 8 | promo << 16 | flags << 20 */
typedef uint32_t move_t;
#define M_FROM(m) ((int)((m) & 0xff))
#define M_TO(m) ((int)(((m) >> 8) & 0xff))
#define M_PROMO(m) ((int)(((m) >> 16) & 0xf))
#define M_FLAGS(m) ((int)((m) >> 20))
#define MF_CAPTURE 1
#define MF_EP 2
#define MF_CASTLE 4
#define MF_DOUBLE 8
#define MKMOVE(f, t, promo, flags) \
	((move_t)(f) | (move_t)(t) << 8 | (move_t)(promo) << 16 | (move_t)(flags) << 20)

#define CASTLE_WK 1
#define CASTLE_WQ 2
#define CASTLE_BK 4
#define CASTLE_BQ 8

typedef struct {
	uint8_t sq[128];
	uint8_t side, castle, ep;
	uint8_t ksq[2];
	uint16_t halfmove, fullmove;
	uint32_t key;
} pos_t;

#define MAX_MOVES 256

enum {
	ST_PLAY = 0, ST_MATE, ST_STALEMATE, ST_DRAW50, ST_DRAW_MATERIAL, ST_DRAW_REP
};

void chess_init(void);
void pos_start(pos_t *p);
int pos_from_fen(pos_t *p, const char *fen);
int attacked(const pos_t *p, int sq, int by);
int in_check(const pos_t *p);
int gen_moves(const pos_t *p, move_t *list, int captures_only);
int make_move(const pos_t *p, move_t m, pos_t *out); /* 1 if legal */
int gen_legal(const pos_t *p, move_t *list);
int pos_status(const pos_t *p, const uint32_t *hist, int nhist);
void move_str(const pos_t *p, move_t m, char *buf); /* "Ng1-f3", "O-O", "e7-e8=Q" */
uint32_t perft(const pos_t *p, int depth);

typedef struct {
	int max_depth;
	uint32_t time_ms;
	int noise;              /* random score noise at the root (easy level) */
	uint32_t (*now)(void);  /* millisecond timer */
	uint32_t seed;
	/* results */
	int depth, score;
	uint32_t nodes, elapsed;
} search_t;

/* hist: keys of earlier positions in the game (for repetition), oldest first */
move_t search_best(const pos_t *p, const uint32_t *hist, int nhist, search_t *s);

#endif
