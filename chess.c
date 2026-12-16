/* Simple chess engine: 0x88 board, copy-make, alpha-beta + quiescence.
 * Written for the fpdoom framework on SC6531E feature phones, also builds on PC. */
#include "chess.h"

#include <string.h>

#define MAX_PLY 48
#define INF 30000
#define MATE 29000

static uint32_t zob_pc[16][64];
static uint32_t zob_castle[16];
static uint32_t zob_ep[8];
static uint32_t zob_side;
static uint8_t castle_mask[128];

static const int8_t knight_off[8] = { 33, 31, 18, 14, -33, -31, -18, -14 };
static const int8_t king_off[8] = { 1, -1, 16, -16, 17, 15, -17, -15 };
static const int8_t bishop_off[4] = { 17, 15, -17, -15 };
static const int8_t rook_off[4] = { 16, -16, 1, -1 };

static uint32_t rng_state = 0x12345678;
static uint32_t rng_next(void) {
	uint32_t x = rng_state;
	x ^= x << 13; x ^= x >> 17; x ^= x << 5;
	return rng_state = x;
}

#define SQ64(sq) (((sq) >> 4) * 8 + ((sq) & 7))

void chess_init(void) {
	int i, j;
	rng_state = 0x2545f491;
	for (i = 0; i < 16; i++)
		for (j = 0; j < 64; j++) zob_pc[i][j] = rng_next();
	for (i = 0; i < 16; i++) zob_castle[i] = rng_next();
	for (i = 0; i < 8; i++) zob_ep[i] = rng_next();
	zob_side = rng_next();
	for (i = 0; i < 128; i++) castle_mask[i] = 15;
	castle_mask[SQ(4, 0)] &= ~(CASTLE_WK | CASTLE_WQ);
	castle_mask[SQ(7, 0)] &= ~CASTLE_WK;
	castle_mask[SQ(0, 0)] &= ~CASTLE_WQ;
	castle_mask[SQ(4, 7)] &= ~(CASTLE_BK | CASTLE_BQ);
	castle_mask[SQ(7, 7)] &= ~CASTLE_BK;
	castle_mask[SQ(0, 7)] &= ~CASTLE_BQ;
}

static uint32_t compute_key(const pos_t *p) {
	uint32_t k = 0; int sq;
	for (sq = 0; sq < 128; sq++) {
		if (sq & 0x88) continue;
		if (p->sq[sq]) k ^= zob_pc[p->sq[sq]][SQ64(sq)];
	}
	k ^= zob_castle[p->castle];
	if (p->ep != NO_SQ) k ^= zob_ep[SQ_FILE(p->ep)];
	if (p->side) k ^= zob_side;
	return k;
}

int pos_from_fen(pos_t *p, const char *fen) {
	int file = 0, rank = 7, c;
	memset(p, 0, sizeof(*p));
	p->ep = NO_SQ;
	p->ksq[0] = p->ksq[1] = NO_SQ;
	while ((c = *fen++) && c != ' ') {
		int side = WHITE, type = 0;
		if (c == '/') { rank--; file = 0; continue; }
		if (c >= '1' && c <= '8') { file += c - '0'; continue; }
		if (c >= 'a' && c <= 'z') side = BLACK, c -= 'a' - 'A';
		switch (c) {
		case 'P': type = PAWN; break;
		case 'N': type = KNIGHT; break;
		case 'B': type = BISHOP; break;
		case 'R': type = ROOK; break;
		case 'Q': type = QUEEN; break;
		case 'K': type = KING; break;
		default: return 0;
		}
		if (file > 7 || rank < 0) return 0;
		p->sq[SQ(file, rank)] = MKPC(side, type);
		if (type == KING) p->ksq[side] = SQ(file, rank);
		file++;
	}
	if (p->ksq[0] == NO_SQ || p->ksq[1] == NO_SQ) return 0;
	while (*fen == ' ') fen++;
	p->side = *fen == 'b' ? BLACK : WHITE;
	if (*fen) fen++;
	while (*fen == ' ') fen++;
	while ((c = *fen) && c != ' ') {
		fen++;
		if (c == 'K') p->castle |= CASTLE_WK;
		if (c == 'Q') p->castle |= CASTLE_WQ;
		if (c == 'k') p->castle |= CASTLE_BK;
		if (c == 'q') p->castle |= CASTLE_BQ;
	}
	while (*fen == ' ') fen++;
	if (fen[0] >= 'a' && fen[0] <= 'h' && fen[1] >= '1' && fen[1] <= '8') {
		p->ep = SQ(fen[0] - 'a', fen[1] - '1');
		fen += 2;
	} else if (*fen) fen++;
	p->halfmove = 0; p->fullmove = 1;
	while (*fen == ' ') fen++;
	if (*fen >= '0' && *fen <= '9') {
		int n = 0;
		while (*fen >= '0' && *fen <= '9') n = n * 10 + *fen++ - '0';
		p->halfmove = n;
		while (*fen == ' ') fen++;
		n = 0;
		while (*fen >= '0' && *fen <= '9') n = n * 10 + *fen++ - '0';
		if (n) p->fullmove = n;
	}
	p->key = compute_key(p);
	return 1;
}

void pos_start(pos_t *p) {
	pos_from_fen(p, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
}

int attacked(const pos_t *p, int sq, int by) {
	const uint8_t *b = p->sq;
	int i, t;
	if (by == WHITE) {
		t = sq - 15; if (!(t & 0x88) && b[t] == MKPC(WHITE, PAWN)) return 1;
		t = sq - 17; if (!(t & 0x88) && b[t] == MKPC(WHITE, PAWN)) return 1;
	} else {
		t = sq + 15; if (!(t & 0x88) && b[t] == MKPC(BLACK, PAWN)) return 1;
		t = sq + 17; if (!(t & 0x88) && b[t] == MKPC(BLACK, PAWN)) return 1;
	}
	for (i = 0; i < 8; i++) {
		t = sq + knight_off[i];
		if (!(t & 0x88) && b[t] == MKPC(by, KNIGHT)) return 1;
		t = sq + king_off[i];
		if (!(t & 0x88) && b[t] == MKPC(by, KING)) return 1;
	}
	for (i = 0; i < 4; i++) {
		int d = bishop_off[i];
		for (t = sq + d; !(t & 0x88); t += d) {
			int pc = b[t];
			if (!pc) continue;
			if (PSIDE(pc) == by && (PTYPE(pc) == BISHOP || PTYPE(pc) == QUEEN)) return 1;
			break;
		}
		d = rook_off[i];
		for (t = sq + d; !(t & 0x88); t += d) {
			int pc = b[t];
			if (!pc) continue;
			if (PSIDE(pc) == by && (PTYPE(pc) == ROOK || PTYPE(pc) == QUEEN)) return 1;
			break;
		}
	}
	return 0;
}

int in_check(const pos_t *p) {
	return attacked(p, p->ksq[p->side], p->side ^ 1);
}

#define ADD(f, t, pr, fl) (list[n++] = MKMOVE(f, t, pr, fl))

int gen_moves(const pos_t *p, move_t *list, int captures_only) {
	const uint8_t *b = p->sq;
	int side = p->side, opp = side ^ 1;
	int n = 0, sq, i, t;
	int dir = side == WHITE ? 16 : -16;
	int start_rank = side == WHITE ? 1 : 6;
	int promo_rank = side == WHITE ? 7 : 0;

	for (sq = 0; sq < 128; sq++) {
		int pc, type;
		if (sq & 0x88) { sq += 7; continue; }
		pc = b[sq];
		if (!pc || PSIDE(pc) != side) continue;
		type = PTYPE(pc);
		if (type == PAWN) {
			t = sq + dir;
			if (!(t & 0x88) && !b[t]) {
				if (SQ_RANK(t) == promo_rank) {
					ADD(sq, t, QUEEN, 0);
					if (!captures_only) {
						ADD(sq, t, ROOK, 0); ADD(sq, t, BISHOP, 0); ADD(sq, t, KNIGHT, 0);
					}
				} else if (!captures_only) {
					ADD(sq, t, 0, 0);
					if (SQ_RANK(sq) == start_rank && !b[t + dir])
						ADD(sq, t + dir, 0, MF_DOUBLE);
				}
			}
			for (i = -1; i <= 1; i += 2) {
				t = sq + dir + i;
				if (t & 0x88) continue;
				if (b[t] && PSIDE(b[t]) == opp) {
					if (SQ_RANK(t) == promo_rank) {
						ADD(sq, t, QUEEN, MF_CAPTURE);
						if (!captures_only) {
							ADD(sq, t, ROOK, MF_CAPTURE); ADD(sq, t, BISHOP, MF_CAPTURE);
							ADD(sq, t, KNIGHT, MF_CAPTURE);
						}
					} else ADD(sq, t, 0, MF_CAPTURE);
				} else if (t == p->ep) {
					ADD(sq, t, 0, MF_CAPTURE | MF_EP);
				}
			}
		} else if (type == KNIGHT || type == KING) {
			const int8_t *off = type == KNIGHT ? knight_off : king_off;
			for (i = 0; i < 8; i++) {
				t = sq + off[i];
				if (t & 0x88) continue;
				if (!b[t]) { if (!captures_only) ADD(sq, t, 0, 0); }
				else if (PSIDE(b[t]) == opp) ADD(sq, t, 0, MF_CAPTURE);
			}
			if (type == KING && !captures_only) {
				int r = side == WHITE ? 0 : 7, e = SQ(4, r);
				int ck = side == WHITE ? CASTLE_WK : CASTLE_BK;
				int cq = side == WHITE ? CASTLE_WQ : CASTLE_BQ;
				if (sq == e && (p->castle & (ck | cq)) && !attacked(p, e, opp)) {
					if ((p->castle & ck) && !b[e + 1] && !b[e + 2] &&
							b[e + 3] == MKPC(side, ROOK) &&
							!attacked(p, e + 1, opp) && !attacked(p, e + 2, opp))
						ADD(e, e + 2, 0, MF_CASTLE);
					if ((p->castle & cq) && !b[e - 1] && !b[e - 2] && !b[e - 3] &&
							b[e - 4] == MKPC(side, ROOK) &&
							!attacked(p, e - 1, opp) && !attacked(p, e - 2, opp))
						ADD(e, e - 2, 0, MF_CASTLE);
				}
			}
		} else {
			const int8_t *off; int nd = 4, j;
			if (type == BISHOP) off = bishop_off;
			else if (type == ROOK) off = rook_off;
			else off = king_off, nd = 8;
			for (j = 0; j < nd; j++) {
				int d = off[j];
				for (t = sq + d; !(t & 0x88); t += d) {
					if (!b[t]) { if (!captures_only) ADD(sq, t, 0, 0); continue; }
					if (PSIDE(b[t]) == opp) ADD(sq, t, 0, MF_CAPTURE);
					break;
				}
			}
		}
	}
	return n;
}
#undef ADD

int make_move(const pos_t *p, move_t m, pos_t *q) {
	int from = M_FROM(m), to = M_TO(m), fl = M_FLAGS(m), promo = M_PROMO(m);
	int side = p->side, pc = p->sq[from], placed, cap;
	uint32_t k = p->key;

	*q = *p;
	if (p->ep != NO_SQ) k ^= zob_ep[SQ_FILE(p->ep)];
	k ^= zob_castle[p->castle];

	q->sq[from] = 0;
	k ^= zob_pc[pc][SQ64(from)];
	if (fl & MF_EP) {
		int csq = to + (side == WHITE ? -16 : 16);
		cap = q->sq[csq];
		q->sq[csq] = 0;
		k ^= zob_pc[cap][SQ64(csq)];
	} else if ((cap = q->sq[to])) {
		k ^= zob_pc[cap][SQ64(to)];
	}
	placed = promo ? MKPC(side, promo) : pc;
	q->sq[to] = placed;
	k ^= zob_pc[placed][SQ64(to)];

	if (fl & MF_CASTLE) {
		int rf, rt, rook = MKPC(side, ROOK);
		if (to > from) rf = from + 3, rt = from + 1;
		else rf = from - 4, rt = from - 1;
		q->sq[rf] = 0; q->sq[rt] = rook;
		k ^= zob_pc[rook][SQ64(rf)] ^ zob_pc[rook][SQ64(rt)];
	}
	if (PTYPE(pc) == KING) q->ksq[side] = to;

	q->castle = p->castle & castle_mask[from] & castle_mask[to];
	k ^= zob_castle[q->castle];
	q->ep = NO_SQ;
	if (fl & MF_DOUBLE) {
		q->ep = (from + to) >> 1;
		k ^= zob_ep[SQ_FILE(q->ep)];
	}
	q->halfmove = (PTYPE(pc) == PAWN || cap) ? 0 : p->halfmove + 1;
	if (side == BLACK) q->fullmove = p->fullmove + 1;
	q->side = side ^ 1;
	k ^= zob_side;
	q->key = k;
	return !attacked(q, q->ksq[side], side ^ 1);
}

int gen_legal(const pos_t *p, move_t *list) {
	move_t tmp[MAX_MOVES]; pos_t q;
	int i, n = gen_moves(p, tmp, 0), k = 0;
	for (i = 0; i < n; i++)
		if (make_move(p, tmp[i], &q)) list[k++] = tmp[i];
	return k;
}

static int insufficient(const pos_t *p) {
	int sq, minors = 0;
	for (sq = 0; sq < 128; sq++) {
		int t;
		if (sq & 0x88) { sq += 7; continue; }
		t = PTYPE(p->sq[sq]);
		if (t == PAWN || t == ROOK || t == QUEEN) return 0;
		if (t == KNIGHT || t == BISHOP) minors++;
	}
	return minors <= 1;
}

int pos_status(const pos_t *p, const uint32_t *hist, int nhist) {
	move_t list[MAX_MOVES];
	int i, reps = 0;
	if (!gen_legal(p, list)) return in_check(p) ? ST_MATE : ST_STALEMATE;
	if (p->halfmove >= 100) return ST_DRAW50;
	if (insufficient(p)) return ST_DRAW_MATERIAL;
	for (i = 0; i < nhist; i++)
		if (hist[i] == p->key) reps++;
	if (reps >= 2) return ST_DRAW_REP;
	return ST_PLAY;
}

void move_str(const pos_t *p, move_t m, char *s) {
	static const char letters[] = " PNBRQK";
	int from = M_FROM(m), to = M_TO(m), fl = M_FLAGS(m);
	int type = PTYPE(p->sq[from]);
	pos_t q; move_t list[MAX_MOVES];
	if (fl & MF_CASTLE) {
		*s++ = 'O'; *s++ = '-'; *s++ = 'O';
		if (to < from) { *s++ = '-'; *s++ = 'O'; }
	} else {
		if (type != PAWN) *s++ = letters[type];
		*s++ = 'a' + SQ_FILE(from); *s++ = '1' + SQ_RANK(from);
		*s++ = (fl & MF_CAPTURE) ? 'x' : '-';
		*s++ = 'a' + SQ_FILE(to); *s++ = '1' + SQ_RANK(to);
		if (M_PROMO(m)) { *s++ = '='; *s++ = letters[M_PROMO(m)]; }
	}
	make_move(p, m, &q);
	if (in_check(&q)) *s++ = gen_legal(&q, list) ? '+' : '#';
	*s = 0;
}

uint32_t perft(const pos_t *p, int depth) {
	move_t list[MAX_MOVES]; pos_t q;
	uint32_t total = 0;
	int i, n;
	if (!depth) return 1;
	n = gen_moves(p, list, 0);
	for (i = 0; i < n; i++)
		if (make_move(p, list[i], &q))
			total += depth == 1 ? 1 : perft(&q, depth - 1);
	return total;
}

/* ---------------- evaluation ---------------- */

static const int16_t piece_val[7] = { 0, 100, 320, 330, 500, 900, 0 };

/* Piece-square tables, a8..h8 first (white's point of view). */
static const int8_t pst[7][64] = {
	{ 0 },
	{ /* pawn */
	  0,  0,  0,  0,  0,  0,  0,  0,
	 50, 50, 50, 50, 50, 50, 50, 50,
	 10, 10, 20, 30, 30, 20, 10, 10,
	  5,  5, 10, 25, 25, 10,  5,  5,
	  0,  0,  0, 20, 20,  0,  0,  0,
	  5, -5,-10,  0,  0,-10, -5,  5,
	  5, 10, 10,-20,-20, 10, 10,  5,
	  0,  0,  0,  0,  0,  0,  0,  0 },
	{ /* knight */
	-50,-40,-30,-30,-30,-30,-40,-50,
	-40,-20,  0,  0,  0,  0,-20,-40,
	-30,  0, 10, 15, 15, 10,  0,-30,
	-30,  5, 15, 20, 20, 15,  5,-30,
	-30,  0, 15, 20, 20, 15,  0,-30,
	-30,  5, 10, 15, 15, 10,  5,-30,
	-40,-20,  0,  5,  5,  0,-20,-40,
	-50,-40,-30,-30,-30,-30,-40,-50 },
	{ /* bishop */
	-20,-10,-10,-10,-10,-10,-10,-20,
	-10,  0,  0,  0,  0,  0,  0,-10,
	-10,  0,  5, 10, 10,  5,  0,-10,
	-10,  5,  5, 10, 10,  5,  5,-10,
	-10,  0, 10, 10, 10, 10,  0,-10,
	-10, 10, 10, 10, 10, 10, 10,-10,
	-10,  5,  0,  0,  0,  0,  5,-10,
	-20,-10,-10,-10,-10,-10,-10,-20 },
	{ /* rook */
	  0,  0,  0,  0,  0,  0,  0,  0,
	  5, 10, 10, 10, 10, 10, 10,  5,
	 -5,  0,  0,  0,  0,  0,  0, -5,
	 -5,  0,  0,  0,  0,  0,  0, -5,
	 -5,  0,  0,  0,  0,  0,  0, -5,
	 -5,  0,  0,  0,  0,  0,  0, -5,
	 -5,  0,  0,  0,  0,  0,  0, -5,
	  0,  0,  0,  5,  5,  0,  0,  0 },
	{ /* queen */
	-20,-10,-10, -5, -5,-10,-10,-20,
	-10,  0,  0,  0,  0,  0,  0,-10,
	-10,  0,  5,  5,  5,  5,  0,-10,
	 -5,  0,  5,  5,  5,  5,  0, -5,
	  0,  0,  5,  5,  5,  5,  0, -5,
	-10,  5,  5,  5,  5,  5,  0,-10,
	-10,  0,  5,  0,  0,  0,  0,-10,
	-20,-10,-10, -5, -5,-10,-10,-20 },
	{ /* king, middle game */
	-30,-40,-40,-50,-50,-40,-40,-30,
	-30,-40,-40,-50,-50,-40,-40,-30,
	-30,-40,-40,-50,-50,-40,-40,-30,
	-30,-40,-40,-50,-50,-40,-40,-30,
	-20,-30,-30,-40,-40,-30,-30,-20,
	-10,-20,-20,-20,-20,-20,-20,-10,
	 20, 20,  0,  0,  0,  0, 20, 20,
	 20, 30, 10,  0,  0, 10, 30, 20 }
};

static const int8_t king_end[64] = {
	-50,-40,-30,-20,-20,-30,-40,-50,
	-30,-20,-10,  0,  0,-10,-20,-30,
	-30,-10, 20, 30, 30, 20,-10,-30,
	-30,-10, 30, 40, 40, 30,-10,-30,
	-30,-10, 30, 40, 40, 30,-10,-30,
	-30,-10, 20, 30, 30, 20,-10,-30,
	-30,-30,  0,  0,  0,  0,-30,-30,
	-50,-30,-30,-30,-30,-30,-30,-50
};

/* index into the tables above for a piece of the given side */
#define PST_IDX(side, sq) ((side) == WHITE ? \
	(7 - SQ_RANK(sq)) * 8 + SQ_FILE(sq) : SQ_RANK(sq) * 8 + SQ_FILE(sq))

static int evaluate(const pos_t *p) {
	int sq, score[2] = { 0, 0 }, nonpawn = 0, bishops[2] = { 0, 0 };
	int side;
	for (sq = 0; sq < 128; sq++) {
		int pc, t, s;
		if (sq & 0x88) { sq += 7; continue; }
		pc = p->sq[sq];
		if (!pc) continue;
		t = PTYPE(pc); s = PSIDE(pc);
		if (t == KING) continue;
		score[s] += piece_val[t] + pst[t][PST_IDX(s, sq)];
		if (t != PAWN) nonpawn += piece_val[t];
		if (t == BISHOP) bishops[s]++;
	}
	for (side = 0; side < 2; side++) {
		int idx = PST_IDX(side, p->ksq[side]);
		score[side] += nonpawn <= 1400 ? king_end[idx] : pst[KING][idx];
		if (bishops[side] >= 2) score[side] += 30;
	}
	sq = score[WHITE] - score[BLACK];
	return p->side == WHITE ? sq : -sq;
}

/* ---------------- search ---------------- */

static pos_t stk[MAX_PLY + 2];
static move_t mlist[MAX_PLY + 1][MAX_MOVES];
static int16_t mord[MAX_PLY + 1][MAX_MOVES];
static move_t killers[MAX_PLY + 1][2];
static uint32_t rep_keys[512 + MAX_PLY + 2];
static int rep_base;
static search_t *cur;
static uint32_t t_start, nodes;
static int aborted;

static void check_time(void) {
	if ((nodes & 1023) == 0 && cur->now) {
		if (cur->now() - t_start >= cur->time_ms) aborted = 1;
	}
}

static int is_repetition(int ply) {
	const pos_t *p = &stk[ply];
	int i, n = rep_base + ply, lim = n - p->halfmove;
	if (lim < 0) lim = 0;
	for (i = n - 2; i >= lim; i -= 2)
		if (rep_keys[i] == p->key) return 1;
	return 0;
}

static void score_moves(int ply, int n, move_t best) {
	const pos_t *p = &stk[ply];
	int i;
	for (i = 0; i < n; i++) {
		move_t m = mlist[ply][i];
		int from = M_FROM(m), to = M_TO(m), sc;
		int pc = p->sq[from], t = PTYPE(pc);
		if (m == best) sc = 30000;
		else if (M_FLAGS(m) & MF_CAPTURE) {
			int victim = (M_FLAGS(m) & MF_EP) ? PAWN : PTYPE(p->sq[to]);
			sc = 20000 + piece_val[victim] - t;
		} else if (M_PROMO(m)) sc = 19000 + piece_val[M_PROMO(m)];
		else if (m == killers[ply][0]) sc = 18000;
		else if (m == killers[ply][1]) sc = 17999;
		else {
			int s = PSIDE(pc);
			sc = pst[t][PST_IDX(s, to)] - pst[t][PST_IDX(s, from)];
		}
		mord[ply][i] = sc;
	}
}

static move_t pick_next(int ply, int n, int i) {
	int j, best = i;
	move_t m; int16_t o;
	for (j = i + 1; j < n; j++)
		if (mord[ply][j] > mord[ply][best]) best = j;
	m = mlist[ply][best]; mlist[ply][best] = mlist[ply][i]; mlist[ply][i] = m;
	o = mord[ply][best]; mord[ply][best] = mord[ply][i]; mord[ply][i] = o;
	return m;
}

static int quiesce(int ply, int alpha, int beta) {
	pos_t *p = &stk[ply];
	int stand, n, i;
	nodes++; check_time();
	if (aborted) return 0;
	stand = evaluate(p);
	if (stand >= beta) return stand;
	if (stand > alpha) alpha = stand;
	if (ply >= MAX_PLY) return stand;
	n = gen_moves(p, mlist[ply], 1);
	score_moves(ply, n, 0);
	for (i = 0; i < n; i++) {
		move_t m = pick_next(ply, n, i);
		int score;
		if (!make_move(p, m, &stk[ply + 1])) continue;
		score = -quiesce(ply + 1, -beta, -alpha);
		if (aborted) return 0;
		if (score >= beta) return score;
		if (score > alpha) alpha = score;
	}
	return alpha;
}

static int negamax(int ply, int depth, int alpha, int beta) {
	pos_t *p = &stk[ply];
	int n, i, legal = 0, best = -INF, chk;
	nodes++; check_time();
	if (aborted) return 0;
	if (p->halfmove >= 100 || is_repetition(ply)) return 0;
	chk = in_check(p);
	if (chk && ply < MAX_PLY - 4) depth++;
	if (depth <= 0) return quiesce(ply, alpha, beta);
	if (ply >= MAX_PLY) return evaluate(p);
	rep_keys[rep_base + ply] = p->key;

	n = gen_moves(p, mlist[ply], 0);
	score_moves(ply, n, 0);
	for (i = 0; i < n; i++) {
		move_t m = pick_next(ply, n, i);
		int score;
		if (!make_move(p, m, &stk[ply + 1])) continue;
		legal++;
		score = -negamax(ply + 1, depth - 1, -beta, -alpha);
		if (aborted) return 0;
		if (score > best) best = score;
		if (score > alpha) {
			alpha = score;
			if (alpha >= beta) {
				if (!(M_FLAGS(m) & MF_CAPTURE) && !M_PROMO(m) && killers[ply][0] != m) {
					killers[ply][1] = killers[ply][0];
					killers[ply][0] = m;
				}
				break;
			}
		}
	}
	if (!legal) return chk ? -MATE + ply : 0;
	return best;
}

move_t search_best(const pos_t *root, const uint32_t *hist, int nhist, search_t *s) {
	move_t best_move = 0, iter_best;
	static move_t root_moves[MAX_MOVES];
	static int root_scores[MAX_MOVES];
	int n, i, depth;

	cur = s; nodes = 0; aborted = 0;
	t_start = s->now ? s->now() : 0;
	rng_state = s->seed | 1;
	if (nhist > 512) hist += nhist - 512, nhist = 512;
	memcpy(rep_keys, hist, nhist * sizeof(uint32_t));
	rep_base = nhist;
	memset(killers, 0, sizeof(killers));

	stk[0] = *root;
	n = gen_legal(root, root_moves);
	if (!n) return 0;
	/* shuffle so that equal moves are chosen with some variety */
	for (i = n - 1; i > 0; i--) {
		int j = rng_next() % (i + 1);
		move_t t = root_moves[i]; root_moves[i] = root_moves[j]; root_moves[j] = t;
	}
	best_move = root_moves[0];
	s->depth = 0; s->score = 0;
	if (n == 1) { s->elapsed = 0; s->nodes = 0; return best_move; }

	rep_keys[rep_base] = root->key;
	for (depth = 1; depth <= s->max_depth; depth++) {
		int alpha = -INF, beta = INF, score;
		int iter_score = -INF;
		iter_best = 0;
		for (i = 0; i < n; i++) {
			move_t m = root_moves[i];
			make_move(root, m, &stk[1]);
			if (s->noise) {
				score = -negamax(1, depth - 1, -INF, INF);
				if (!aborted) score += (int)(rng_next() % (2 * s->noise + 1)) - s->noise;
			} else {
				score = -negamax(1, depth - 1, -beta, -alpha);
			}
			if (aborted) break;
			root_scores[i] = score;
			if (score > iter_score) {
				iter_score = score; iter_best = m;
				if (!s->noise && score > alpha) alpha = score;
			}
		}
		if (aborted) {
			/* The previous best move is searched first, so the best of the
			 * fully searched moves of this deeper iteration is at least as good. */
			if (iter_best && i > 0) best_move = iter_best;
			break;
		}
		best_move = iter_best;
		s->depth = depth; s->score = iter_score;
		/* order root moves: best first, then by score of this iteration */
		{
			int a, b;
			for (a = 0; a < n; a++) {
				if (root_moves[a] == best_move) root_scores[a] = INF;
			}
			for (a = 1; a < n; a++) {
				move_t mv = root_moves[a]; int sc = root_scores[a];
				for (b = a - 1; b >= 0 && root_scores[b] < sc; b--) {
					root_moves[b + 1] = root_moves[b]; root_scores[b + 1] = root_scores[b];
				}
				root_moves[b + 1] = mv; root_scores[b + 1] = sc;
			}
		}
		if (iter_score > MATE - 100 || iter_score < -MATE + 100) break;
		if (s->now && (s->now() - t_start) * 2 > s->time_ms) break;
	}
	s->nodes = nodes;
	s->elapsed = s->now ? s->now() - t_start : 0;
	return best_move;
}
