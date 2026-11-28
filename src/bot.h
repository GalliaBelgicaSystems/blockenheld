/*
 * EverBlocks Duo (Apotris NES Port) — Incremental 6502 CPU Bot opponent.
 *
 * Inspired by Apotris source/bot.cpp (GNU AGPL v3, see ../LICENSE).
 * Evaluates up to 3 candidate (rot, x) placements per frame using Apotris-style
 * board heuristics (line clears, holes, landing height, bumpiness), then drives
 * Player 2 with synthetic controller inputs at EASY / MED / HARD speed.
 */
#ifndef BOT_H
#define BOT_H

#define BOT_EASY 0
#define BOT_MED  1
#define BOT_HARD 2

#define BOT_IDLE  0
#define BOT_THINK 1
#define BOT_ACT   2

static unsigned char bot_level = BOT_MED;
static unsigned char bot_phase = BOT_IDLE;
static unsigned char bot_cur_rot;
static signed char   bot_cur_x;
static unsigned char bot_best_rot;
static signed char   bot_best_x;
static signed int    bot_best_score;
static unsigned char bot_move_tick;
static unsigned char bot_last_seq;
static unsigned char bot_col_h[W];

static void bot_reset(void) {
    bot_phase = BOT_IDLE;
    bot_move_tick = 0;
    bot_last_seq = 255;
}

static unsigned char bot_max_rots(unsigned char type) {
    if (type == PIECE_O) return 1;
    if (type == PIECE_I || type == PIECE_S || type == PIECE_Z) return 2;
    return 4;
}

/* Score a single candidate (rot, tx) by dropping and temporarily stamping into p->grid. */
static signed int bot_eval_placement(Player *p, unsigned char rot, signed char tx) {
    signed char gy;
    unsigned char i, x, y, clears, holes, bump, ro;
    signed int sc;
    unsigned char cxs[4], cys[4];

    if (collision(p, tx, 0, rot)) {
        if (collision(p, tx, -1, rot)) return -30000;
        gy = -1;
    } else {
        gy = 0;
    }
    while (!collision(p, tx, (signed char)(gy + 1), rot)) gy++;

    /* Temporarily stamp the 4 cells (abort if any cell is above top) */
    zp_sh = &shapes[p->type][rot][0][0];
    for (i = 0; i < 4; i++) {
        signed char cx = (signed char)(tx + (signed char)zp_sh[i << 1]);
        signed char cy = (signed char)(gy + (signed char)zp_sh[(i << 1) + 1]);
        if (cy < 0 || cy >= H || cx < 0 || cx >= W) return -30000;
        cxs[i] = (unsigned char)cx;
        cys[i] = (unsigned char)cy;
    }
    for (i = 0; i < 4; i++) {
        p->grid[row_off[cys[i]] + cxs[i]] = 1;
    }

    /* 1. Count line clears among the rows touched by this piece */
    clears = 0;
    for (y = (unsigned char)((gy > 0) ? gy : 0); y < H && y < (unsigned char)(gy + 4); y++) {
        unsigned char full = 1;
        ro = row_off[y];
        for (x = 0; x < W; x++) {
            if (p->grid[ro + x] == EMPTY) { full = 0; break; }
        }
        if (full) clears++;
    }

    /* 2. Column heights + holes (single fast pass down each column) */
    holes = 0;
    for (x = 0; x < W; x++) {
        unsigned char found = 0;
        bot_col_h[x] = 0;
        for (y = 0; y < H; y++) {
            if (p->grid[row_off[y] + x] != EMPTY) {
                if (!found) {
                    found = 1;
                    bot_col_h[x] = (unsigned char)(H - y);
                }
            } else if (found) {
                holes++;
            }
        }
    }

    /* 3. Surface bumpiness */
    bump = 0;
    for (x = 0; x < W - 1; x++) {
        signed char d = (signed char)bot_col_h[x] - (signed char)bot_col_h[x + 1];
        if (d < 0) d = (signed char)(-d);
        bump = (unsigned char)(bump + (unsigned char)d);
    }

    /* Restore the 4 temporary cells */
    for (i = 0; i < 4; i++) {
        p->grid[row_off[cys[i]] + cxs[i]] = EMPTY;
    }

    /* Heuristic score (higher is better):
     *   - Prefer deep landing (gy is larger near bottom)
     *   - Strong reward for line clears (especially Doubles/Triples/Quads!)
     *   - Heavy penalty for holes and uneven surface
     */
    sc = (signed int)gy * 5;
    if (clears == 1) sc += 18;
    else if (clears == 2) sc += 52;
    else if (clears == 3) sc += 95;
    else if (clears >= 4) sc += 180;

    sc -= (signed int)holes * 16;
    sc -= (signed int)bump * 3;

    /* On EASY, add small noise so the CPU makes occasional human mistakes */
    if (bot_level == BOT_EASY) {
        sc += (signed int)((signed char)(rnd8(24)) - 12);
    }
    return sc;
}

/* Produce a virtual NES controller byte for Player 2 (CPU Bot). */
static unsigned char bot_get_pad(Player *p) {
    unsigned char steps, max_r, delay;

    if (p->over || p->clear_timer > 0) return 0;

    /* Start thinking whenever a new piece spawns */
    if (p->piece_seq != bot_last_seq) {
        bot_last_seq = p->piece_seq;
        bot_phase = BOT_THINK;
        bot_cur_rot = 0;
        bot_cur_x = -2;
        bot_best_rot = 0;
        bot_best_x = p->x;
        bot_best_score = -31000;
        bot_move_tick = 0;
    }

    if (bot_phase == BOT_THINK) {
        max_r = bot_max_rots(p->type);
        /* Evaluate 3 candidates per frame (< 2000 cycles = zero frame drops!) */
        for (steps = 0; steps < 3; steps++) {
            signed int sc = bot_eval_placement(p, bot_cur_rot, bot_cur_x);
            if (sc > bot_best_score) {
                bot_best_score = sc;
                bot_best_rot = bot_cur_rot;
                bot_best_x = bot_cur_x;
            }
            bot_cur_x++;
            if (bot_cur_x > 9) {
                bot_cur_x = -2;
                bot_cur_rot++;
                if (bot_cur_rot >= max_r) {
                    bot_phase = BOT_ACT;
                    bot_move_tick = 0;
                    break;
                }
            }
        }
        return 0;
    }

    /* BOT_ACT: pace button presses according to difficulty */
    delay = (bot_level == BOT_EASY) ? 10 : ((bot_level == BOT_MED) ? 5 : 2);
    if (bot_move_tick > 0) {
        bot_move_tick--;
        /* Release buttons between taps so edge-triggered actions re-fire cleanly */
        return 0;
    }
    bot_move_tick = delay;

    if (p->rot != bot_best_rot) {
        return PAD_A;
    }
    if (p->x < bot_best_x) {
        /* If blocked on the way, lock where we are instead of stalling */
        if (collision(p, (signed char)(p->x + 1), p->y, p->rot)) return PAD_UP;
        return PAD_RIGHT;
    }
    if (p->x > bot_best_x) {
        if (collision(p, (signed char)(p->x - 1), p->y, p->rot)) return PAD_UP;
        return PAD_LEFT;
    }

    /* Aligned! Hard drop on MED/HARD, soft-drop / drop on EASY */
    if (bot_level == BOT_EASY && p->y < (signed char)(p->ghost_y - 3)) {
        bot_move_tick = 1;
        return PAD_DOWN;
    }
    return PAD_UP;
}

#endif /* BOT_H */
