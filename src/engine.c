/*
 * Blockenheld — Bank 2 Core Apotris Block Engine & SRAM Records.
 * Compiled into MMC1 PRG Bank 2 (--code-name BANK2 --rodata-name BANK2).
 * License: GNU AGPL v3 (see ../LICENSE).
 */
#include "game.h"

extern void __fastcall__ fast_ghost_drop(void);
extern unsigned char __fastcall__ fast_collision(void);
extern unsigned char __fastcall__ fast_lock_and_scan(void);
extern unsigned char zp_clear_rows[4];

#pragma bss-name(push, "ZEROPAGE")
static Player *zp_p;
static const signed char *zp_kp;
#pragma bss-name(pop)

static const signed char srs_kicks_cw[4][5][2] = {
    {{0,0},{-1,0},{-1,-1},{0,2},{-1,2}},
    {{0,0},{1,0},{1,1},{0,-2},{1,-2}},
    {{0,0},{1,0},{1,-1},{0,2},{1,2}},
    {{0,0},{-1,0},{-1,1},{0,-2},{-1,-2}}
};
static const signed char srs_kicks_ccw[4][5][2] = {
    {{0,0},{1,0},{1,-1},{0,2},{1,2}},
    {{0,0},{1,0},{1,1},{0,-2},{1,-2}},
    {{0,0},{-1,0},{-1,-1},{0,2},{-1,2}},
    {{0,0},{-1,0},{-1,1},{0,-2},{-1,-2}}
};
static const signed char srs_kicks_cw_I[4][5][2] = {
    {{0,0},{-2,0},{1,0},{-2,1},{1,-2}},
    {{0,0},{-1,0},{2,0},{-1,-2},{2,1}},
    {{0,0},{2,0},{-1,0},{2,-1},{-1,2}},
    {{0,0},{1,0},{-2,0},{1,2},{-2,-1}}
};
static const signed char srs_kicks_ccw_I[4][5][2] = {
    {{0,0},{-1,0},{2,0},{-1,-2},{2,1}},
    {{0,0},{2,0},{-1,0},{2,-1},{-1,2}},
    {{0,0},{1,0},{-2,0},{1,2},{-2,-1}},
    {{0,0},{-2,0},{1,0},{-2,1},{1,-2}}
};

/* Apotris scoring[][0] (points x level) & scoring[][2] (versus attack lines) */
static const unsigned int line_points[5]      = {0, 100, 300, 500, 800};
static const unsigned char line_attack[5]     = {0, 0,   1,   2,   4};

static const unsigned int tspin_mini_pts[3]   = {100, 200, 400};
static const unsigned char tspin_mini_atk[3]  = {0,   0,   1};

static const unsigned int tspin_full_pts[4]   = {400, 800, 1200, 1600};
static const unsigned char tspin_full_atk[4]  = {0,   2,   4,    6};

static const unsigned int pc_points[5]        = {0, 800, 1200, 1800, 2000};

/* Apotris comboTable[20] (source/tetromino.cpp line 3628) */
static const unsigned char combo_table[20] = {
    0,1,1,2,2,3,3,4,4,4,5,5,5,5,5,5,5,5,5,5
};

/*
 * Apotris gravity[19] (source/tetromino.cpp line 3564) converted to
 * 8.8 fixed-point rows/frame (256 == 1.0G, 5120 == 20.0G).
 * Levels 1..19 (index = level - 1, clamped to 18).
 */
static const unsigned int gravity_fp[19] = {
    4,    /* L1:  0.01667 G (~60f/row) */
    5,    /* L2:  0.02102 G */
    7,    /* L3:  0.02698 G */
    9,    /* L4:  0.03526 G */
    12,   /* L5:  0.04693 G */
    16,   /* L6:  0.06361 G */
    23,   /* L7:  0.08790 G */
    32,   /* L8:  0.12360 G */
    45,   /* L9:  0.17750 G */
    67,   /* L10: 0.25980 G */
    99,   /* L11: 0.38800 G */
    151,  /* L12: 0.59000 G */
    236,  /* L13: 0.92000 G */
    374,  /* L14: 1.46000 G */
    604,  /* L15: 2.36000 G */
    1001, /* L16: 3.91000 G */
    1692, /* L17: 6.61000 G */
    2926, /* L18: 11.4300 G */
    5120  /* L19: 20.0000 G */
};


static void add_score_lvl(Player *p, unsigned int pts) {
    unsigned char lv = p->level;
    while (lv--) p->score += (unsigned long)pts;
}

static void mark_row_dirty(Player *p, unsigned char r) {
    if (r < H) {
        p->dirty_row[r] = 1;
        p->any_dirty = 1;
    }
}

static unsigned char pop_next_piece(void) {
    unsigned char res, h;
    if (zp_p->bag_count == 0) append_bag(zp_p);
    h = zp_p->bag_head;
    res = zp_p->bag[h];
    zp_p->bag_head = (unsigned char)((h + 1) & 15);
    zp_p->bag_count--;
    return res;
}

static void update_ghost_zp(void) {
    zp_grid = zp_p->grid;
    zp_fo_px = zp_p->x;
    zp_fo_py = zp_p->y;
    zp_fo_off = SH_OFF(zp_p->type, zp_p->rot);
    fast_ghost_drop();
    zp_p->ghost_y = zp_fo_py;
}

/* ---------- Persistent High Scores (RAM + Dual-Copy Battery SRAM $6000 / $7F00) ---------- */

static unsigned char rec_calc_cksum(const unsigned char *raw) {
    unsigned char i, s = 0x5Au;
    for (i = 0; i < (unsigned char)(sizeof(Records) - 1); i++) {
        s ^= raw[i];
        s = (unsigned char)(s + 17u);
    }
    return s;
}

static void rec_write_slot(volatile unsigned char *dst, const unsigned char *src) {
    unsigned char i;
    for (i = 0; i < (unsigned char)sizeof(Records); i++) {
        dst[i] = src[i];
    }
}

static unsigned char rec_read_slot(const volatile unsigned char *src) {
    unsigned char i;
    for (i = 0; i < (unsigned char)sizeof(Records); i++) {
        vram_buf[i] = src[i];
    }
    return (vram_buf[0] == 'B' && vram_buf[1] == 'K' && vram_buf[2] == 'H' && vram_buf[3] == '2' &&
            vram_buf[sizeof(Records) - 1] == rec_calc_cksum(vram_buf)) ? 1 : 0;
}

void rec_save_sram_b2(void) {
    const unsigned char *src = (const unsigned char *)&rec;
    rec.magic[0] = 'B'; rec.magic[1] = 'K'; rec.magic[2] = 'H'; rec.magic[3] = '2';
    rec.checksum = rec_calc_cksum(src);
    rec_write_slot(SRAM_RECORDS, src);
    rec_write_slot(SRAM_RECORDS_BAK, src);
}

static void rec_init_opts(void) {
    rec.opt_theme = 0;
    rec.opt_das = APO_DAS;
    rec.opt_arr = APO_ARR;
    rec.opt_ghost = 1;
    rec.opt_allspin = 0;
    rec.opt_zone = 1;
    rec.opt_sets = 0;
    rec.opt_hdcp = 0;
}

void rec_reset_all_b2(void) {
    unsigned char t = rec.opt_theme, d = rec.opt_das, a = rec.opt_arr;
    unsigned char g = rec.opt_ghost, s = rec.opt_allspin, z = rec.opt_zone;
    unsigned char st = rec.opt_sets, h = rec.opt_hdcp;
    memset(&rec, 0, sizeof(Records));
    rec.best_sprint_secs = 0xFFFFu;
    rec.best_dig_secs = 0xFFFFu;
    if (d >= 6 && d <= 12) {
        rec.opt_theme = t; rec.opt_das = d; rec.opt_arr = a;
        rec.opt_ghost = g; rec.opt_allspin = s; rec.opt_zone = z;
        rec.opt_sets = st; rec.opt_hdcp = h;
    } else {
        rec_init_opts();
    }
    rec_save_sram_b2();
}

void rec_load_sram_b2(void) {
    if (rec_read_slot(SRAM_RECORDS)) {
        memcpy(&rec, vram_buf, sizeof(Records));
        if (rec.opt_das < 6 || rec.opt_das > 12) {
            rec_init_opts();
            rec_save_sram_b2();
        } else {
            /* Populate/repair redundant backup copy at $7F00 */
            rec_write_slot(SRAM_RECORDS_BAK, (const unsigned char *)&rec);
        }
    } else if (rec_read_slot(SRAM_RECORDS_BAK)) {
        memcpy(&rec, vram_buf, sizeof(Records));
        if (rec.opt_das < 6 || rec.opt_das > 12) {
            rec_init_opts();
            rec_save_sram_b2();
        } else {
            /* Repair corrupted primary copy at $6000 from valid backup */
            rec_write_slot(SRAM_RECORDS, (const unsigned char *)&rec);
        }
    } else {
        rec.opt_das = 0;
        rec_reset_all_b2();
    }
}

static void calc_pps(void) {
    unsigned long num, den;
    unsigned char res = 0;
    den = (EXT->run_frames < 60UL) ? 60UL : EXT->run_frames;
    /* pps10 = (p1_pieces * 600) / run_frames; 32-bit avoids 16-bit wraparound */
    num = (unsigned long)EXT->p1_pieces * 600UL;
    while (num >= den && res < 99) {
        num -= den;
        res++;
    }
    EXT->pps10 = res;
}

void rec_record_finish_b2(void) {
    unsigned char changed = 0;
    new_record = 0;
    calc_pps();

    if (prev_mode == MODE_SOLO) {
        if (game_mode == GMODE_MARATHON || game_mode == GMODE_MASTER || game_mode == GMODE_INVIS) {
            if (p1.score > rec.best_marathon) {
                rec.best_marathon = p1.score;
                new_record = 1;
            }
            if (p1.lines > rec.best_marathon_lines) {
                rec.best_marathon_lines = p1.lines;
                changed = 1;
            }
        } else if (game_mode == GMODE_SPRINT && solo_result == 1) {
            if (clock_secs < rec.best_sprint_secs) {
                rec.best_sprint_secs = clock_secs;
                new_record = 1;
            }
        } else if (game_mode == GMODE_ULTRA) {
            if (p1.score > rec.best_ultra) {
                rec.best_ultra = p1.score;
                new_record = 1;
            }
        } else if (game_mode == GMODE_DIG && solo_result == 1) {
            if (clock_secs < rec.best_dig_secs) {
                rec.best_dig_secs = clock_secs;
                new_record = 1;
            }
        } else if (game_mode == GMODE_CHEESE) {
            if (p1.lines > rec.best_cheese) {
                rec.best_cheese = p1.lines;
                new_record = 1;
            }
        }
    } else if (game_mode == GMODE_MULTI && prev_mode == MODE_VERSUS) {
        unsigned char s0 = EXT->fp_slot[EXT->mp_2p_idx[0]];
        unsigned char s1 = EXT->fp_slot[EXT->mp_2p_idx[1]];
        if ((s0 == SLOT_HUMAN && s1 == SLOT_CPU) || (s0 == SLOT_CPU && s1 == SLOT_HUMAN)) {
            if (rec.cpu_games < 999u) rec.cpu_games++;
            if (winner >= 1 && winner <= 2 &&
                EXT->fp_slot[EXT->mp_2p_idx[winner - 1]] == SLOT_HUMAN &&
                rec.cpu_wins < 999u) {
                rec.cpu_wins++;
                new_record = 1;
            }
            changed = 1;
        }
    } else if (game_mode == GMODE_GAUNTLET && winner == 1 && EXT->gauntlet_stage >= 3) {
        if (rec.gauntlet_clears < 999u) rec.gauntlet_clears++;
        new_record = 1;
    }

    if (changed || new_record) rec_save_sram_b2();
}


/* Count remaining garbage rows in a player's well (used for Dig Mode) */
static unsigned char count_garbage_rows(Player *p) {
    unsigned char r, x, cnt = 0;
    for (r = 0; r < H; r++) {
        unsigned char ro = row_off[r];
        for (x = 0; x < W; x++) {
            if (p->grid[ro + x] == GARBAGE) { cnt++; break; }
        }
    }
    return cnt;
}

/* Fill bottom rows with messy garbage (Dig / Cheese / 2P Handicap) */
static void fill_dig_garbage(Player *p, unsigned char rows) {
    unsigned char r, x, hole, prev_hole = 255;
    for (r = (unsigned char)(H - rows); r < H; r++) {
        unsigned char ro = row_off[r];
        do {
            hole = rnd8(W);
        } while (hole == prev_hole);
        prev_hole = hole;
        for (x = 0; x < W; x++) {
            p->grid[ro + x] = (x == hole) ? EMPTY : GARBAGE;
        }
    }
    dig_left = rows;
}

static void shift_well_up(unsigned char *g) {
    zp_grid = g;
    fast_shift_up(1);
}

/* Push 1 messy garbage row up from bottom (Cheese Dig survival) */
static void push_messy_row(Player *p) {
    unsigned char x, hole = rnd8(W);
    for (x = 0; x < W; x++) if (p->grid[x] != EMPTY) p->over = 1;
    shift_well_up(p->grid);
    for (x = 0; x < W; x++) p->grid[row_off[H - 1] + x] = (x == hole) ? EMPTY : GARBAGE;
    sfx_trigger(SFX_GARBAGE);
}

/* Fill outer columns 0..2 and 7..9 for 4-Wide Combo Trainer */
static void fill_4wide_walls(Player *p) {
    unsigned char r, ro;
    for (r = 0; r < H; r++) {
        ro = row_off[r];
        p->grid[ro + 0] = GARBAGE; p->grid[ro + 1] = GARBAGE; p->grid[ro + 2] = GARBAGE;
        p->grid[ro + 7] = GARBAGE; p->grid[ro + 8] = GARBAGE; p->grid[ro + 9] = GARBAGE;
    }
}

/* Check if top 4 rows have blocks -> Danger / Panic state (fast 40-byte scan on lock!) */
static void update_danger_state(void) {
    unsigned char i, d = 0;
    if (mode == MODE_4P) return;
    if (game_mode != GMODE_4WIDE) {
        for (i = 0; i < 40; i++) {
            if (p1.grid[i] != EMPTY) { d = 1; break; }
            if (mode == MODE_VERSUS && p2.grid[i] != EMPTY) { d = 1; break; }
        }
    }
    EXT->danger = d;
    bgm_set_fast(d);
}

/* Release stacked Zone rows (Tetris Effect Zone burst!) */
void zone_release_b2(void) {
    unsigned char zl = EXT->zone_lines;
    unsigned char r;
    EXT->zone_tmr = 0;
    EXT->zone_lines = 0;
    if (zl == 0) {
        p1.dirty_hud = 1;
        return;
    }
    for (r = (unsigned char)(H - 1); r >= zl; r--) {
        memcpy(&p1.grid[row_off[r]], &p1.grid[row_off[r - zl]], W);
    }
    for (r = 0; r < zl; r++) {
        memset(&p1.grid[row_off[r]], EMPTY, W);
    }
    mark_all_rows_dirty(&p1);
    p1.lines += zl;
    add_score_lvl(&p1, (unsigned int)zl * 400u);
    p1.callout_id = (zl >= 8) ? CALLOUT_OCTO : CALLOUT_ZONE;
    p1.callout_tmr = 90;
    p1.over = 0;
    p1.dirty_hud = 1;
    EXT->shake_tmr = 10;
    sfx_trigger(SFX_QUAD);
    update_danger_state();
}

/* ---------- Core Apotris Block Engine ---------- */

static unsigned char try_rotate(unsigned char cw);

static void spawn_piece(void) {
    unsigned char t = pop_next_piece();
    unsigned char ip = EXT->irs_pad;
    signed char py;

    /* IHS (Initial Hold System): hold SELECT on spawn to pre-swap */
    if ((ip & PAD_SELECT) && zp_p->can_hold) {
        if (zp_p->held == 255) {
            zp_p->held = t;
            t = pop_next_piece();
        } else {
            unsigned char tmp = zp_p->held;
            zp_p->held = t;
            t = tmp;
        }
        zp_p->can_hold = 0;
        sfx_trigger(SFX_HOLD);
    } else {
        zp_p->can_hold = 1;
    }

    py = (t == PIECE_I) ? -1 : 0;
    zp_p->type = t;
    zp_p->rot = 0;
    zp_p->x = 3;
    zp_p->y = py;
    zp_p->lowest_y = py;
    zp_p->grav_acc = 0;
    zp_p->lock_timer = 0;
    zp_p->lock_moves = APO_LOCK_MOVES;
    zp_p->last_rot = 0;
    zp_p->last_kick = 0;
    zp_p->piece_seq++;
    zp_p->dirty_hud = 1;

    /* IRS (Initial Rotation System): hold A/B on spawn to pre-rotate */
    if (ip & PAD_A) try_rotate(1);
    else if (ip & PAD_B) try_rotate(0);

    zp_grid = zp_p->grid;
    zp_fo_off = SH_OFF(zp_p->type, zp_p->rot);
    zp_fo_px = zp_p->x;
    zp_fo_py = zp_p->y;
    if (fast_collision()) {
        zp_fo_py = (signed char)(zp_p->y - 1);
        if (!fast_collision()) {
            zp_p->y = zp_fo_py;
        } else {
            zp_p->over = 1;
            return;
        }
    }
    fast_ghost_drop();
    zp_p->ghost_y = zp_fo_py;
}

void init_player_b2(Player *p, unsigned char lvl) {
    memset(p, 0, sizeof(Player));
    if (lvl < 1) lvl = 1;
    if (lvl > 19) lvl = 19;
    p->level = lvl;
    p->held = 255;
    p->combo = -1;
    append_bag(p);
    append_bag(p);
    if (p == &p1) {
        if (game_mode == GMODE_DIG || game_mode == GMODE_CHEESE) {
            fill_dig_garbage(p, DIG_START_ROWS);
        } else if (game_mode == GMODE_4WIDE) {
            fill_4wide_walls(p);
            /* Seed classic 3-cell residual at bottom of 4-wide channel */
            p->grid[row_off[H - 1] + 3] = 1;
            p->grid[row_off[H - 1] + 4] = 1;
            p->grid[row_off[H - 1] + 5] = 1;
        } else if (game_mode == GMODE_MULTI && mode != MODE_4P && rec.opt_hdcp > 0 &&
                   EXT->fp_slot[EXT->mp_2p_idx[0]] == SLOT_HUMAN &&
                   EXT->fp_slot[EXT->mp_2p_idx[1]] == SLOT_HUMAN) {
            fill_dig_garbage(p, rec.opt_hdcp);
        }
    }
    EXT->irs_pad = 0;
    zp_p = p;
    spawn_piece();
    mark_all_rows_dirty(p);
    p->dirty_hud = 1;
    p->dirty_garb = 1;
}

static unsigned char is_vs_player_human(Player *p) {
    if (game_mode == GMODE_MULTI) {
        return (EXT->fp_slot[EXT->mp_2p_idx[(p == &p1) ? 0 : 1]] == SLOT_HUMAN) ? 1 : 0;
    }
    return (p == &p1) ? 1 : 0;
}

static void sfx_zp_human(unsigned char id) {
    if (mode == MODE_4P) {
        if (EXT->fp_slot[EXT->fp_cur_idx] == SLOT_HUMAN) sfx_trigger(id);
    } else if (is_vs_player_human(zp_p)) {
        sfx_trigger(id);
    }
}

static void on_ground_move(void) {
    if (zp_p->y == zp_p->ghost_y) {
        if (zp_p->lock_moves > 0) {
            zp_p->lock_moves--;
            zp_p->lock_timer = 0;
        }
    }
}

static unsigned char try_shift(signed char dx) {
    signed char nx = (signed char)(zp_p->x + dx);
    zp_grid = zp_p->grid;
    zp_fo_off = SH_OFF(zp_p->type, zp_p->rot);
    zp_fo_px = nx;
    zp_fo_py = zp_p->y;
    if (!fast_collision()) {
        zp_p->x = nx;
        zp_p->last_rot = 0;
        sfx_zp_human(SFX_MOVE);
        return 1;
    }
    return 0;
}

/* Apotris SRS rotation with exact 5-point wall kicks (y+ = down, zero-multiply ZP fast path) */
static unsigned char try_rotate(unsigned char cw) {
    static const unsigned char kick_off[4] = { 0, 10, 20, 30 };
    unsigned char rot = zp_p->rot & 3;
    unsigned char nr = cw ? (unsigned char)((rot + 1) & 3)
                          : (unsigned char)((rot + 3) & 3);
    unsigned char t = zp_p->type;
    unsigned char i, k;
    signed char px, py;

    if (t == PIECE_O) {
        zp_p->rot = nr;
        zp_p->last_rot = 1;
        sfx_zp_human(SFX_ROTATE);
        return 1;
    }

    k = kick_off[rot];
    if (t == PIECE_I) {
        zp_kp = (cw ? &srs_kicks_cw_I[0][0][0] : &srs_kicks_ccw_I[0][0][0]) + k;
    } else {
        zp_kp = (cw ? &srs_kicks_cw[0][0][0] : &srs_kicks_ccw[0][0][0]) + k;
    }

    px = zp_p->x;
    py = zp_p->y;
    zp_grid = zp_p->grid;
    zp_fo_off = SH_OFF(t, nr);
    k = 0;
    for (i = 0; i < 5; i++) {
        zp_fo_px = (signed char)(px + zp_kp[k]);
        zp_fo_py = (signed char)(py + zp_kp[k + 1]);
        k = (unsigned char)(k + 2);
        if (!fast_collision()) {
            zp_p->x = zp_fo_px;
            zp_p->y = zp_fo_py;
            zp_p->rot = nr;
            zp_p->last_rot = 1;
            zp_p->last_kick = i;
            if (zp_fo_py > zp_p->lowest_y) {
                zp_p->lowest_y = zp_fo_py;
                zp_p->lock_moves = APO_LOCK_MOVES;
            }
            sfx_zp_human(SFX_ROTATE);
            return 1;
        }
    }
    return 0;
}

static void hold_piece(void) {
    unsigned char tmp;
    if (!zp_p->can_hold) return;
    if (zp_p->held == 255) {
        zp_p->held = zp_p->type;
        /* Clear PAD_SELECT so spawn_piece() doesn't re-trigger IHS and swap back */
        EXT->irs_pad &= (unsigned char)~PAD_SELECT;
        spawn_piece();
    } else {
        tmp = zp_p->type;
        zp_p->type = zp_p->held;
        zp_p->held = tmp;
        zp_p->rot = 0;
        zp_p->x = 3;
        zp_p->y = (zp_p->type == PIECE_I) ? -1 : 0;
        zp_p->lowest_y = zp_p->y;
        zp_p->grav_acc = 0;
        zp_p->lock_timer = 0;
        zp_p->lock_moves = APO_LOCK_MOVES;
        zp_p->last_rot = 0;
        zp_p->last_kick = 0;
        zp_p->piece_seq++;
        update_ghost_zp();
    }
    zp_p->can_hold = 0;
    zp_p->dirty_hud = 1;
    sfx_trigger(SFX_HOLD);
}

/* Apotris 3-corner T-Spin detection: returns 0=none, 1=mini, 2=full */
static unsigned char check_tspin(Player *p) {
    static const signed char corners[4][2] = {{0,0}, {2,0}, {2,2}, {0,2}};
    unsigned char occ = 0;
    unsigned char front = 0;
    unsigned char i;
    signed char cx, cy;

    if (p->type != PIECE_T || !p->last_rot) return 0;

    for (i = 0; i < 4; i++) {
        unsigned char filled = 0;
        cx = (signed char)(p->x + corners[i][0]);
        cy = (signed char)(p->y + corners[i][1]);
        if (cx < 0 || cx >= W || cy >= H) filled = 1;
        else if (cy >= 0 && p->grid[row_off[(unsigned char)cy] + (unsigned char)cx] != EMPTY) filled = 1;

        if (filled) {
            occ++;
            if (i == p->rot || i == ((p->rot + 1) & 3)) front++;
        }
    }
    if (occ < 3) return 0;
    if (front == 2 || p->last_kick == 4) return 2;
    return 1;
}

/* All-Spin immobile check (Tetr.io / Apotris style): returns 1 if piece cannot move in any direction */
static unsigned char is_immobile_spin(void) {
    signed char px = zp_p->x, py = zp_p->y;
    if (zp_p->type == PIECE_O || !zp_p->last_rot) return 0;
    zp_grid = zp_p->grid;
    zp_fo_off = SH_OFF(zp_p->type, zp_p->rot);
    zp_fo_px = px; zp_fo_py = (signed char)(py - 1); if (!fast_collision()) return 0;
    zp_fo_px = px; zp_fo_py = (signed char)(py + 1); if (!fast_collision()) return 0;
    zp_fo_px = (signed char)(px - 1); zp_fo_py = py; if (!fast_collision()) return 0;
    zp_fo_px = (signed char)(px + 1); zp_fo_py = py; if (!fast_collision()) return 0;
    return 1;
}

static void recalc_garb(Player *p) {
    unsigned char i, tot = 0;
    for (i = 0; i < GARB_SLOTS; i++) {
        unsigned char sum = (unsigned char)(tot + p->garb_amt[i]);
        tot = (sum > 20) ? 20 : sum;
    }
    p->garb_total = tot;
    p->dirty_garb = 1;
}

static unsigned char is_4p_human(Player *p) {
    unsigned char k;
    for (k = 0; k < 4; k++) {
        if (p == fp_ptrs[k]) return (EXT->fp_slot[k] == SLOT_HUMAN) ? 1 : 0;
    }
    return 0;
}

/* Queue incoming garbage (Apotris 60-frame grace timer, or Boss stage timer in Gauntlet) */
void queue_garbage_b2(Player *target, unsigned char amt) {
    unsigned char i;
    unsigned char delay = (game_mode == GMODE_GAUNTLET && target == &p1)
                        ? boss_delay[EXT->gauntlet_stage & 3] : APO_GARBAGE_DELAY;
    if (amt == 0) return;
    for (i = 0; i < GARB_SLOTS; i++) {
        if (target->garb_amt[i] == 0) {
            target->garb_amt[i] = amt;
            target->garb_tmr[i] = delay;
            break;
        }
    }
    if (i == GARB_SLOTS) {
        unsigned char sum = (unsigned char)(target->garb_amt[GARB_SLOTS - 1] + amt);
        target->garb_amt[GARB_SLOTS - 1] = (sum > 20) ? 20 : sum;
    }
    recalc_garb(target);
    if (mode == MODE_4P) {
        if (is_4p_human(target)) sfx_trigger(SFX_GARBAGE);
    } else if (is_vs_player_human(target)) {
        sfx_trigger(SFX_GARBAGE);
    }
}

static unsigned char cancel_garbage(Player *p, unsigned char atk) {
    unsigned char i;
    for (i = 0; i < GARB_SLOTS && atk > 0; i++) {
        if (p->garb_amt[i] == 0) continue;
        if (atk >= p->garb_amt[i]) {
            atk = (unsigned char)(atk - p->garb_amt[i]);
            p->garb_amt[i] = 0;
            p->garb_tmr[i] = 0;
        } else {
            p->garb_amt[i] = (unsigned char)(p->garb_amt[i] - atk);
            atk = 0;
        }
    }
    recalc_garb(p);
    return atk;
}

static void apply_ready_garbage_zp(void) {
    unsigned char i, r, hole, total = 0;
    unsigned char holes[8];
    unsigned char messy;

    /* Fast check via ZP pointers before touching the well */
    zp_grid  = zp_p->garb_amt;
    zp_dirty = zp_p->garb_tmr;
    if (!((zp_grid[0] && !zp_dirty[0]) || (zp_grid[1] && !zp_dirty[1]) ||
          (zp_grid[2] && !zp_dirty[2]) || (zp_grid[3] && !zp_dirty[3]))) {
        return;
    }

    messy = (game_mode == GMODE_GAUNTLET && zp_p == &p1) ? boss_messy[EXT->gauntlet_stage & 3] : 0;

    /* Gather up to 8 ready garbage rows, then shift the entire well up ONCE! */
    for (i = 0; i < GARB_SLOTS && total < 8; i++) {
        if (zp_grid[i] == 0 || zp_dirty[i] > 0) continue;
        hole = rnd8(W);
        while (zp_grid[i] > 0 && total < 8) {
            if (messy) hole = rnd8(W);
            holes[total] = hole;
            total++;
            zp_grid[i]--;
        }
    }
    if (total > 0) {
        zp_grid = zp_p->grid;
        if (fast_shift_up(total)) zp_p->over = 1;
        for (r = 0; r < total; r++) {
            zp_grid[(unsigned char)(row_off[(unsigned char)(H - total + r)] + holes[r])] = EMPTY;
        }
        recalc_garb(zp_p);
        mark_all_rows_dirty(zp_p);
        EXT->shake_tmr = 5;
        if (mode == MODE_4P) {
            if (EXT->fp_slot[EXT->fp_cur_idx] == SLOT_HUMAN) sfx_trigger(SFX_GARBAGE);
        } else if (is_vs_player_human(zp_p)) {
            sfx_trigger(SFX_GARBAGE);
        }
    }
}

static void finish_line_clear(Player *p) {
    zp_grid  = p->grid;
    zp_dirty = p->clear_rows;
    fast_collapse_rows(p->clear_cnt);
    p->clear_cnt = 0;
    if (mode == MODE_SOLO && game_mode == GMODE_4WIDE) {
        fill_4wide_walls(p);
    }
    mark_all_rows_dirty(p);

    /* Check solo mode victory / survival rules (Sprint / Dig / Cheese Dig) */
    if (mode == MODE_SOLO) {
        if (game_mode == GMODE_SPRINT && p->lines >= SPRINT_GOAL) {
            solo_result = 1;
            p->over = 1;
            p->dirty_hud = 1;
            return;
        }
        if (game_mode == GMODE_DIG) {
            dig_left = count_garbage_rows(p);
            p->dirty_hud = 1;
            if (dig_left == 0) {
                solo_result = 1;
                p->over = 1;
                return;
            }
        } else if (game_mode == GMODE_CHEESE) {
            while (count_garbage_rows(p) < 4 && !p->over) {
                push_messy_row(p);
            }
            dig_left = count_garbage_rows(p);
            p->dirty_hud = 1;
            if (p->over) return;
        }
    }
    update_danger_state();
    zp_p = p;
    spawn_piece();
}

static void lock_piece(unsigned char player_no) {
    unsigned char i, x, y, tspin, cleared, allspin = 0;
    unsigned char was_b2b, is_diff, atk, pc;
    unsigned int base_pts;

    if (player_no == 1 && EXT->p1_pieces < 65535u) EXT->p1_pieces++;

    tspin = (zp_p->type == PIECE_T && zp_p->last_rot) ? check_tspin(zp_p) : 0;
    if (tspin == 0 && rec.opt_allspin && zp_p->last_rot) {
        allspin = is_immobile_spin();
    }

    zp_grid = zp_p->grid;
    zp_dirty = zp_p->dirty_row;
    zp_fo_px = zp_p->x;
    zp_fo_py = zp_p->y;
    zp_fo_off = SH_OFF(zp_p->type, zp_p->rot);
    zp_fo_tile = (unsigned char)(zp_p->type + 1);
    cleared = fast_lock_and_scan();
    if (cleared == 0xFF) {
        if (mode == MODE_SOLO && EXT->zone_tmr > 0) {
            zone_release_b2();
            if (!zp_p->over) spawn_piece();
            return;
        }
        zp_p->over = 1;
        return;
    }
    zp_p->any_dirty = 1;

    /* Active Zone mode (Solo): sink completed rows to bottom as stacked Zone rows! */
    if (cleared > 0 && mode == MODE_SOLO && EXT->zone_tmr > 0) {
        unsigned char wy = H - 1;
        for (y = H; y > 0; y--) {
            unsigned char row = (unsigned char)(y - 1);
            unsigned char skip = 0;
            for (i = 0; i < cleared; i++) if (zp_clear_rows[i] == row) skip = 1;
            if (!skip) {
                if (wy != row) memcpy(&zp_grid[row_off[wy]], &zp_grid[row_off[row]], W);
                wy--;
            }
        }
        while (1) {
            memset(&zp_grid[row_off[wy]], EMPTY, W);
            if (wy == 0) break;
            wy--;
        }
        /* Rows 0..cleared-1 were just zeroed above, so shifting up by <= cleared
         * rows can never push a live block above the top of the well. */
        for (i = 0; i < cleared && EXT->zone_lines < 16; i++) {
            shift_well_up(zp_grid);
            EXT->zone_lines++;
        }
        mark_all_rows_dirty(zp_p);
        zp_p->dirty_hud = 1;
        sfx_trigger((cleared >= 4) ? SFX_QUAD : SFX_CLEAR);
        spawn_piece();
        return;
    }

    /* 95% fast path: no lines cleared */
    if (cleared == 0) {
        if (tspin != 0) {
            if (tspin == 2) {
                if (mode == MODE_SOLO) add_score_lvl(zp_p, tspin_full_pts[0]);
                zp_p->callout_id = CALLOUT_TSPIN;
            } else {
                if (mode == MODE_SOLO) add_score_lvl(zp_p, tspin_mini_pts[0]);
                zp_p->callout_id = CALLOUT_TS_MINI;
            }
            zp_p->callout_tmr = 50;
            zp_p->dirty_hud = 1;
        }
        zp_p->combo = -1;
        sfx_zp_human(SFX_LOCK);
        if ((mode == MODE_VERSUS || mode == MODE_4P) && zp_p->garb_total > 0) apply_ready_garbage_zp();
        update_danger_state();
        if (!zp_p->over) spawn_piece();
        return;
    }

    is_diff = 0; atk = 0; pc = (game_mode == GMODE_4WIDE) ? 0 : 1; base_pts = 0;
    for (i = 0; i < cleared; i++) zp_p->clear_rows[i] = zp_clear_rows[i];
    /* Scan bottom-up so non-PC clears exit on row 19 in ~150 cycles instead of 12,000! */
    for (y = H; y > 0 && pc; y--) {
        unsigned char row = (unsigned char)(y - 1);
        unsigned char skip = 0;
        unsigned char ro = row_off[row];
        for (i = 0; i < cleared; i++) if (zp_clear_rows[i] == row) skip = 1;
        if (skip) continue;
        for (x = 0; x < W; x++) {
            if (zp_grid[ro + x] != EMPTY) { pc = 0; break; }
        }
    }

    was_b2b = zp_p->b2b;

    if (tspin == 2) {
        base_pts = tspin_full_pts[cleared];
        atk = tspin_full_atk[cleared];
        is_diff = 1;
        zp_p->callout_id = CALLOUT_TSPIN;
    } else if (tspin == 1) {
        unsigned char idx = (cleared > 2) ? 2 : cleared;
        base_pts = tspin_mini_pts[idx];
        atk = tspin_mini_atk[idx];
        is_diff = 1;
        zp_p->callout_id = CALLOUT_TS_MINI;
    } else if (allspin) {
        base_pts = (unsigned int)(line_points[cleared] + 300u);
        atk = (unsigned char)(line_attack[cleared] + 1);
        is_diff = 1;
        zp_p->callout_id = CALLOUT_SPIN;
    } else {
        base_pts = line_points[cleared];
        atk = line_attack[cleared];
        is_diff = (cleared == 4) ? 1 : 0;
        if (cleared == 4) zp_p->callout_id = CALLOUT_QUAD;
        else if (cleared == 3) zp_p->callout_id = CALLOUT_TRIPLE;
        else if (cleared == 2) zp_p->callout_id = CALLOUT_DOUBLE;
    }

    if (is_diff && was_b2b) {
        base_pts += (base_pts >> 1);
        atk++;
        zp_p->callout_id = CALLOUT_B2B;
    }
    zp_p->b2b = is_diff ? 1 : 0;

    zp_p->combo++;
    if (zp_p->combo > 19) zp_p->combo = 19;
    if (zp_p->combo > 0) {
        base_pts += (unsigned int)zp_p->combo * 50u;
        atk = (unsigned char)(atk + combo_table[(unsigned char)zp_p->combo]);
        if (player_no == 1 && (unsigned char)zp_p->combo > EXT->best_combo) {
            EXT->best_combo = (unsigned char)zp_p->combo;
        }
    }

    if (pc) {
        base_pts += pc_points[cleared];
        atk = (unsigned char)(atk + 10);
        zp_p->callout_id = CALLOUT_PC;
    }

    if (mode == MODE_SOLO) {
        add_score_lvl(zp_p, base_pts);
        if (rec.opt_zone && game_mode != GMODE_4WIDE) {
            unsigned char zm = (unsigned char)(EXT->zone_meter + (cleared << 1));
            EXT->zone_meter = (zm > 16) ? 16 : zm;
        }
    }
    zp_p->lines += cleared;
    if (game_mode == GMODE_MARATHON || game_mode == GMODE_MASTER || game_mode == GMODE_INVIS ||
        mode == MODE_VERSUS || mode == MODE_4P) {
        unsigned char new_lvl = (unsigned char)(start_level + (unsigned char)(zp_p->lines / 10u));
        if (new_lvl > 19) new_lvl = 19;
        if (new_lvl > zp_p->level) zp_p->level = new_lvl;
    }
    if (mode != MODE_4P) zp_p->callout_tmr = 75;
    zp_p->dirty_hud = 1;

    if ((mode == MODE_VERSUS || mode == MODE_4P) && atk > 0) {
        atk = cancel_garbage(zp_p, atk);
        if (atk > 0) {
            if (mode == MODE_4P) EXT->fp_pending_atk = atk;
            else queue_garbage_b2((player_no == 1) ? &p2 : &p1, atk);
        }
    }

    if (is_diff || pc) EXT->shake_tmr = 6;

    zp_p->clear_cnt = cleared;
    zp_p->clear_timer = APO_CLEAR_FLASH;
    for (i = 0; i < cleared; i++) {
        mark_row_dirty(zp_p, zp_p->clear_rows[i]);
    }
    sfx_zp_human((cleared >= 4) ? SFX_QUAD : SFX_CLEAR);
}

static void hard_drop(unsigned char player_no) {
    signed char gy = zp_p->ghost_y;
    signed char py = zp_p->y;
    zp_p->y = gy;
    if (gy > py) {
        if (mode == MODE_SOLO) {
            zp_p->score += (unsigned long)((unsigned int)(unsigned char)(gy - py) << 1);
            zp_p->dirty_hud = 1;
        }
        zp_p->last_rot = 0;
    }
    sfx_zp_human(SFX_HARDDROP);
    lock_piece(player_no);
}

void update_player_b2(Player *p, unsigned char pad, unsigned char old, unsigned char player_no) {
    unsigned char pressed = (unsigned char)(pad & (unsigned char)~old);
    unsigned char lvl_idx;
    unsigned int g;

    zp_p = p;
    if (zp_p->over) return;
    if (mode == MODE_4P) {
        EXT->irs_pad = (EXT->fp_slot[EXT->fp_cur_idx] == SLOT_HUMAN) ? pad : 0;
    } else {
        EXT->irs_pad = is_vs_player_human(zp_p) ? pad : 0;
    }
    if (pressed && player_no == 1) seed_entropy(pad);

    /* Zone activation (Solo): SELECT + DOWN when meter >= 8 */
    if (mode == MODE_SOLO && player_no == 1 && rec.opt_zone &&
        EXT->zone_tmr == 0 && EXT->zone_meter >= 8 &&
        (pad & PAD_SELECT) && (pressed & PAD_DOWN)) {
        EXT->zone_tmr = (unsigned char)(EXT->zone_meter * 15u);
        EXT->zone_meter = 0;
        EXT->zone_lines = 0;
        EXT->shake_tmr = 5;
        zp_p->dirty_hud = 1;
        sfx_trigger(SFX_GO);
        return;
    }

    if (zp_p->callout_tmr > 0) {
        zp_p->callout_tmr--;
        if (zp_p->callout_tmr == 0) {
            zp_p->callout_id = CALLOUT_NONE;
            zp_p->dirty_hud = 1;
        }
    }

    if ((mode == MODE_VERSUS || mode == MODE_4P) && zp_p->garb_total > 0) {
        zp_grid  = zp_p->garb_amt;
        zp_dirty = zp_p->garb_tmr;
        if (zp_grid[0] && zp_dirty[0]) zp_dirty[0]--;
        if (zp_grid[1] && zp_dirty[1]) zp_dirty[1]--;
        if (zp_grid[2] && zp_dirty[2]) zp_dirty[2]--;
        if (zp_grid[3] && zp_dirty[3]) zp_dirty[3]--;
    }

    if (zp_p->clear_timer > 0) {
        zp_p->clear_timer--;
        if (zp_p->clear_timer == 0) {
            finish_line_clear(zp_p);
        }
        return;
    }

    /* Fast path when no buttons pressed/held: skip DAS/rotate/hold/drop checks (~600 cyc saved/player!) */
    if (pad || old) {
        unsigned char moved = 0;
        signed char dir = 0;
        if (pad & PAD_LEFT) dir = -1;
        else if (pad & PAD_RIGHT) dir = 1;

        if (pressed & PAD_LEFT) {
            moved |= try_shift(-1);
            zp_p->das_dir = -1; zp_p->das_timer = 0; zp_p->arr_timer = 0;
        } else if (pressed & PAD_RIGHT) {
            moved |= try_shift(1);
            zp_p->das_dir = 1; zp_p->das_timer = 0; zp_p->arr_timer = 0;
        } else if (dir == 0) {
            zp_p->das_dir = 0; zp_p->das_timer = 0; zp_p->arr_timer = 0;
        } else if (dir == zp_p->das_dir) {
            if (zp_p->das_timer < rec.opt_das) {
                zp_p->das_timer++;
            } else {
                zp_p->arr_timer++;
                if (zp_p->arr_timer >= rec.opt_arr) {
                    zp_p->arr_timer = 0;
                    moved |= try_shift(dir);
                }
            }
        } else {
            zp_p->das_dir = dir; zp_p->das_timer = 0; zp_p->arr_timer = 0;
        }

        /* Rotation: A = CW, B = CCW */
        if (pressed & PAD_A) moved |= try_rotate(1);
        if (pressed & PAD_B) moved |= try_rotate(0);

        if (moved) {
            update_ghost_zp();
            on_ground_move();
        }

        /* Hold: SELECT */
        if (pressed & PAD_SELECT) hold_piece();

        /* Hard Drop: UP */
        if (pressed & PAD_UP) {
            hard_drop(player_no);
            return;
        }
    } else if (zp_p->das_dir != 0) {
        zp_p->das_dir = 0; zp_p->das_timer = 0; zp_p->arr_timer = 0;
    }

    /* Gravity & Soft Drop (DOWN) — frozen during active Zone, instant 20G in Master mode */
    if (pad & PAD_DOWN) {
        zp_p->sdf_timer++;
        if (zp_p->sdf_timer >= APO_SFR) {
            zp_p->sdf_timer = 0;
            if (zp_p->y < zp_p->ghost_y) {
                zp_p->y++;
                zp_p->last_rot = 0;
                if (mode == MODE_SOLO) {
                    zp_p->score += 1ul;
                    zp_p->dirty_hud = 1;
                }
                if (zp_p->y > zp_p->lowest_y) {
                    zp_p->lowest_y = zp_p->y;
                    zp_p->lock_moves = APO_LOCK_MOVES;
                }
                zp_p->lock_timer = 0;
            }
        }
    } else if (mode == MODE_SOLO && EXT->zone_tmr > 0) {
        zp_p->sdf_timer = 0;
        zp_p->grav_acc = 0;
    } else if (mode == MODE_SOLO && game_mode == GMODE_MASTER) {
        zp_p->sdf_timer = 0;
        if (zp_p->y < zp_p->ghost_y) {
            zp_p->y = zp_p->ghost_y;
            zp_p->last_rot = 0;
            if (zp_p->y > zp_p->lowest_y) {
                zp_p->lowest_y = zp_p->y;
                zp_p->lock_moves = APO_LOCK_MOVES;
            }
        }
    } else {
        zp_p->sdf_timer = 0;
        lvl_idx = (unsigned char)(zp_p->level - 1);
        g = gravity_fp[lvl_idx];
        zp_p->grav_acc += g;
        while (zp_p->grav_acc >= 256u) {
            zp_p->grav_acc -= 256u;
            if (zp_p->y < zp_p->ghost_y) {
                zp_p->y++;
                zp_p->last_rot = 0;
                if (zp_p->y > zp_p->lowest_y) {
                    zp_p->lowest_y = zp_p->y;
                    zp_p->lock_moves = APO_LOCK_MOVES;
                }
                zp_p->lock_timer = 0;
            } else {
                zp_p->grav_acc = 0;
                break;
            }
        }
    }

    /* Grounded Lock Delay: paused in Zone; shrinks 30f->15f in Master 20G */
    if (zp_p->y == zp_p->ghost_y) {
        if (mode == MODE_SOLO) {
            if (EXT->zone_tmr == 0) {
                unsigned char lock_lim = (game_mode == GMODE_MASTER)
                                       ? ((zp_p->level >= 15) ? 15 : (unsigned char)(30 - zp_p->level))
                                       : APO_LOCK_DELAY;
                zp_p->lock_timer++;
                if (zp_p->lock_timer >= lock_lim) lock_piece(player_no);
            }
        } else {
            zp_p->lock_timer++;
            if (zp_p->lock_timer >= APO_LOCK_DELAY) lock_piece(player_no);
        }
    } else {
        zp_p->lock_timer = 0;
    }
}
