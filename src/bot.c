/*
 * Blockenheld — Bank 1 Simultaneous 6502 CPU Bot AI (2P & 4P).
 * Compiled into MMC1 PRG Bank 1 (--code-name BANK1 --rodata-name RODATA1).
 *
 * Uses 6502 assembly fast_bot_scan (10 rows/frame), fast_bot_think_step (batch
 * 3-4 evals/frame in asm), and zero-copy direct BOT_ACT so ALL 4 bots think in
 * ~0.13s/piece and move/rotate/drop genuinely simultaneously at locked 60.0 FPS!
 *
 * Inspired by Apotris source/bot.cpp (GNU AGPL v3, see ../LICENSE).
 */
#include "game.h"

/* Non-static so Fixed Bank 3 asm helpers access directly */
BotState cur_bot;
unsigned char bot_col_tmp[W];
unsigned char bot_cxs[4];
unsigned char bot_cys[4];

static unsigned char cur_bot_idx = 255;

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

static void bot_begin_scan_cur(Player *p) {
    cur_bot.last_seq   = p->piece_seq;
    cur_bot.phase      = BOT_SCAN;
    cur_bot.scan_row   = 0;
    cur_bot.cur_rot    = 0;
    cur_bot.cur_x      = -2;
    cur_bot.best_rot   = 0;
    cur_bot.best_x     = p->x;
    cur_bot.best_score = -31000;
    cur_bot.move_tick  = 0;
}

/* Advance cur_bot by 1 frame of scanning (10 rows) or thinking (budget valid evals).
 * Returns 1 when phase reaches BOT_ACT. */
static unsigned char bot_think_cur(Player *p, unsigned char lvl, unsigned char budget) {
    if (cur_bot.phase == BOT_SCAN) {
        if (cur_bot.scan_row == 0) {
            memset(cur_bot.top_y, H, W);
        }
        zp_grid = &p->grid[row_off[cur_bot.scan_row]];
        fast_bot_scan(cur_bot.scan_row);
        cur_bot.scan_row = (unsigned char)(cur_bot.scan_row + 10);
        if (cur_bot.scan_row >= H) cur_bot.phase = BOT_THINK;
        return 0;
    }
    if (cur_bot.phase == BOT_THINK) {
        zp_fo_tile = p->type;
        zp_fo_pal  = budget;
        if (fast_bot_think_step(bot_max_rots(p->type))) {
            if (lvl == BOT_EASY && rnd8(4) == 0) {
                signed char nx = (signed char)(cur_bot.best_x + (rnd8(2) ? 1 : -1));
                if (nx >= 0 && nx <= 7) cur_bot.best_x = nx;
            }
            return 1;
        }
    }
    return 0;
}

/* Direct zero-copy 6502 BOT_ACT button driver (~85 cycles/bot -> all 4 act simultaneously!) */
static unsigned char bot_drive_act(BotState *b, Player *p, unsigned char lvl) {
    zp_grid  = (unsigned char *)p;
    zp_dirty = (unsigned char *)b;
    return fast_bot_act(lvl);
}

/* ---------- 2P VS CPU / Dungeon Gauntlet / 2P Multiplayer Bots ---------- */

void bot_reset_b1(void) {
    bot_init_one(0);
    bot_init_one(1);
}

unsigned char bot_get_pad_slot_b1(unsigned char idx, Player *p) {
    unsigned char lvl = (game_mode == GMODE_MULTI) ? EXT->fp_bot_lvl : bot_level;
    if (p->over || p->clear_timer > 0) return 0;
    if (cur_bot_idx != idx) {
        if (cur_bot_idx < 4) {
            zp_grid = (unsigned char *)bot_ptrs[cur_bot_idx];
            fast_bot_copy(0);
        }
        zp_grid = (unsigned char *)bot_ptrs[idx];
        fast_bot_copy(1);
        cur_bot_idx = idx;
    }
    if (p->piece_seq != cur_bot.last_seq) {
        bot_begin_scan_cur(p);
        return 0;
    }
    if (cur_bot.phase == BOT_SCAN || cur_bot.phase == BOT_THINK) {
        bot_think_cur(p, lvl, (lvl == BOT_HARD) ? 4 : 3);
        return 0;
    }
    return bot_drive_act(&cur_bot, p, lvl);
}

unsigned char bot_get_pad_b1(Player *p) {
    return bot_get_pad_slot_b1(1, p);
}

/* ---------- 4P Simultaneous Multi-Bot AI ---------- */

void bot4_reset_b1(void) {
    unsigned char i;
    cur_bot_idx = 255;
    for (i = 0; i < 4; i++) bot_init_one(i);
}

/* Advance the single pinned thinking bot by 1 fast burst (~8 frames/piece total!),
 * writing its target (best_rot, best_x, BOT_ACT) back to BOT4[idx] immediately on finish. */
unsigned char bot4_think_tick_b1(unsigned char budget) {
    unsigned char k, idx;
    Player *p;

    /* Validate currently pinned bot */
    if (cur_bot_idx < 4) {
        p = fp_ptrs[cur_bot_idx];
        if (EXT->fp_slot[cur_bot_idx] != SLOT_CPU || p->over || p->clear_timer > 0 || p->piece_seq != cur_bot.last_seq) {
            cur_bot_idx = 255;
        }
    }

    /* If idle, claim the next alive bot needing a placement (round-robin fair!) */
    if (cur_bot_idx >= 4) {
        for (k = 0; k < 4; k++) {
            BotState *b;
            idx = (unsigned char)((EXT->fp_bot_turn + k) & 3);
            if (EXT->fp_slot[idx] != SLOT_CPU) continue;
            p = fp_ptrs[idx];
            if (p->over || p->clear_timer > 0 || p->bag_count <= 7) continue;
            b = bot_ptrs[idx];
            if (p->piece_seq != b->last_seq || b->phase != BOT_ACT) {
                zp_grid = (unsigned char *)b;
                fast_bot_copy(1);
                cur_bot_idx = idx;
                if (p->piece_seq != cur_bot.last_seq || cur_bot.phase == BOT_IDLE) {
                    bot_begin_scan_cur(p);
                }
                EXT->fp_bot_turn = (unsigned char)((idx + 1) & 3);
                break;
            }
        }
        if (cur_bot_idx >= 4) return 0;
    }

    p = fp_ptrs[cur_bot_idx];
    if (bot_think_cur(p, EXT->fp_bot_lvl, budget)) {
        /* Stagger initial move_tick by bot index so 4 bots spread inputs across frames smoothly! */
        cur_bot.move_tick = cur_bot_idx;
        zp_grid = (unsigned char *)bot_ptrs[cur_bot_idx];
        fast_bot_copy(0);
        cur_bot_idx = 255;
    }
    return 1;
}

/* Zero-copy simultaneous actuator called for EVERY alive bot on EVERY frame! */
unsigned char bot4_act_pad_b1(unsigned char idx, Player *p) {
    return bot_drive_act(bot_ptrs[idx], p, EXT->fp_bot_lvl);
}
