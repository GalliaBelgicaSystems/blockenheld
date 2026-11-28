/*
 * Blockenheld — Bank 1 Ultra-fast O(1) Incremental 6502 CPU Bot (2P & 4P).
 * Compiled into MMC1 PRG Bank 1 (--code-name BANK1 --rodata-name RODATA1).
 *
 * Uses 6502 assembly fast_bot_scan (~700 cyc) & fast_bot_eval (~820 cyc) in
 * Fixed Bank 3 + direct-RAM working BotState (cur_bot) -> locked 60.0 FPS
 * even with 4 simultaneous HARD Bots!
 *
 * Inspired by Apotris source/bot.cpp (GNU AGPL v3, see ../LICENSE).
 */
#include "game.h"

/* Non-static so Fixed Bank 3 asm helpers (_fast_bot_scan / _fast_bot_eval) access directly */
BotState cur_bot;
unsigned char bot_col_tmp[W];
unsigned char bot_cxs[4];
unsigned char bot_cys[4];

static unsigned char cur_bot_idx = 255;

static void bot_select(unsigned char idx) {
    if (cur_bot_idx == idx) return;
    if (cur_bot_idx < 4) {
        zp_grid = (unsigned char *)bot_ptrs[cur_bot_idx];
        fast_bot_copy(0);
    }
    zp_grid = (unsigned char *)bot_ptrs[idx];
    fast_bot_copy(1);
    cur_bot_idx = idx;
}

static unsigned char bot_coll_x(Player *p, signed char nx) {
    zp_grid   = p->grid;
    zp_fo_px  = nx;
    zp_fo_py  = p->y;
    zp_fo_off = SH_OFF(p->type, p->rot);
    return fast_collision();
}

static unsigned char bot_max_rots(unsigned char type) {
    if (type == PIECE_O) return 1;
    if (type == PIECE_I || type == PIECE_S || type == PIECE_Z) return 2;
    return 4;
}

static void bot_init_one(unsigned char idx) {
    BotState *b = bot_ptrs[idx];
    b->phase = BOT_IDLE;
    b->move_tick = 0;
    b->last_seq = 255;
    b->scan_row = 0;
    if (cur_bot_idx == idx) cur_bot_idx = 255;
}

/* Scan 4 rows of p->grid per frame via 6502 fast_bot_scan (~700 cycles!) */
static unsigned char bot_scan_step(Player *p) {
    if (cur_bot.scan_row == 0) {
        memset(cur_bot.top_y, H, W);
    }
    zp_grid = &p->grid[row_off[cur_bot.scan_row]];
    fast_bot_scan(cur_bot.scan_row);
    cur_bot.scan_row = (unsigned char)(cur_bot.scan_row + 4);
    return (cur_bot.scan_row >= H) ? 1 : 0;
}

static unsigned char bot_step_cur(Player *p, unsigned char lvl, unsigned char allow_think, unsigned char max_budget) {
    unsigned char steps, max_r, delay;

    if (p->over || p->clear_timer > 0) return 0;

    if (p->piece_seq != cur_bot.last_seq) {
        cur_bot.last_seq = p->piece_seq;
        cur_bot.phase = BOT_SCAN;
        cur_bot.scan_row = 0;
        cur_bot.cur_rot = 0;
        cur_bot.cur_x = -2;
        cur_bot.best_rot = 0;
        cur_bot.best_x = p->x;
        cur_bot.best_score = -31000;
        cur_bot.move_tick = 0;
        return 0;
    }

    if (cur_bot.phase == BOT_SCAN) {
        if (!allow_think) return 0;
        if (bot_scan_step(p)) cur_bot.phase = BOT_THINK;
        return 0;
    }

    if (cur_bot.phase == BOT_THINK) {
        unsigned char budget;
        if (!allow_think) return 0;
        budget = (lvl == BOT_HARD && max_budget > 1) ? 2 : 1;
        max_r = bot_max_rots(p->type);
        for (steps = 0; steps < budget; steps++) {
            signed int sc;
            zp_fo_off = SH_OFF(p->type, cur_bot.cur_rot);
            zp_fo_wx  = (unsigned char)(cur_bot.cur_x + 2);
            sc = fast_bot_eval();
            if (lvl == BOT_EASY && sc > -29000) {
                sc += (signed int)((signed char)(rnd8(24)) - 12);
            }
            if (sc > cur_bot.best_score) {
                cur_bot.best_score = sc;
                cur_bot.best_rot = cur_bot.cur_rot;
                cur_bot.best_x = cur_bot.cur_x;
            }
            cur_bot.cur_x++;
            if (cur_bot.cur_x > 9) {
                cur_bot.cur_x = -2;
                cur_bot.cur_rot++;
                if (cur_bot.cur_rot >= max_r) {
                    cur_bot.phase = BOT_ACT;
                    cur_bot.move_tick = 0;
                    break;
                }
            }
        }
        return 0;
    }

    delay = (lvl == BOT_EASY) ? 10 : ((lvl == BOT_MED) ? 4 : 1);
    if (cur_bot.move_tick > 0) {
        cur_bot.move_tick--;
        return 0;
    }
    cur_bot.move_tick = delay;

    if (p->rot != cur_bot.best_rot) {
        return PAD_A;
    }
    if (p->x < cur_bot.best_x) {
        if (bot_coll_x(p, (signed char)(p->x + 1))) return PAD_UP;
        return PAD_RIGHT;
    }
    if (p->x > cur_bot.best_x) {
        if (bot_coll_x(p, (signed char)(p->x - 1))) return PAD_UP;
        return PAD_LEFT;
    }

    if (lvl == BOT_EASY && p->y < (signed char)(p->ghost_y - 3)) {
        cur_bot.move_tick = 1;
        return PAD_DOWN;
    }
    return PAD_UP;
}

void bot_reset_b1(void) {
    bot_init_one(1);
}

unsigned char bot_get_pad_b1(Player *p) {
    bot_select(1);
    return bot_step_cur(p, bot_level, 1, 2);
}

void bot4_reset_b1(void) {
    unsigned char i;
    cur_bot_idx = 255;
    for (i = 0; i < 4; i++) bot_init_one(i);
}

unsigned char bot4_get_pad_b1(unsigned char idx, Player *p, unsigned char allow_think) {
    /* Fast O(1) bypass before copy when bot doesn't need to think or act this frame */
    if (cur_bot_idx != idx) {
        BotState *b = bot_ptrs[idx];
        if (p->piece_seq == b->last_seq) {
            if (!allow_think && (b->phase == BOT_SCAN || b->phase == BOT_THINK)) {
                return 0;
            }
            if (b->phase == BOT_ACT && b->move_tick > 0) {
                b->move_tick--;
                return 0;
            }
        }
    }
    bot_select(idx);
    return bot_step_cur(p, EXT->fp_bot_lvl, allow_think, 1);
}
