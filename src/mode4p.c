/*
 * Blockenheld — Bank 1 4-Player Battle Mode (4x4 Quarter-Tile 10x20 Wells).
 * Compiled into MMC1 PRG Bank 1 (--code-name BANK1 --rodata-name BANK1).
 *
 * Features:
 *   - 4 full 10x20 Apotris wells in a 2x2 quadrant layout (5x10 tiles each)
 *   - Zero OAM sprite flicker: packed 4x4 active & ghost pieces (1-2 sprites/piece)
 *   - Configurable pre-match lobby: Target (ALL / NEXT / RAND), per-slot HUMAN/BOT
 *     fill (P1..P4), CPU Difficulty (EASY/MED/HARD), Start Level (01..15)
 *   - Time-sliced 4-Bot AI in WRAM (BOT4[0..3]) for locked 60.0 FPS!
 *   - NES Four Score & Famicom 4-Player Adapter support via pad_poll4().
 *
 * License: GNU AGPL v3 (see ../LICENSE).
 */
#include "game.h"

#pragma bss-name(push, "ZEROPAGE")
static Player *zp_p4;
static unsigned char zp_i4;
static unsigned char zp_t4;
#pragma bss-name(pop)

/* 2x2 Quadrant coordinates: P1(TL), P2(TR), P3(BL), P4(BR) */
static const unsigned char q_wx[4]    = {   2,  18,   2,  18 }; /* Well interior X (5 tiles) */
static const unsigned char q_wy[4]    = {   4,   4,  18,  18 }; /* Well interior Y (10 tiles) */
static const unsigned char q_wx_px[4] = {  16, 144,  16, 144 }; /* Well interior X in pixels */
static const unsigned char q_wy_px[4] = {  32,  32, 144, 144 }; /* Well interior Y in pixels */
static const unsigned char q_gx[4]    = {   8,  24,   8,  24 }; /* Garbage meter X */
static const unsigned char q_hx[4]    = {  10,  26,  10,  26 }; /* HUD column X (6 tiles) */
static const unsigned char q_hy[4]    = {   3,   3,  17,  17 }; /* Header row Y */

static const char tgt_names[3][6]  = { "ALL  ", "NEXT ", "RAND " };
static const char slot_names[3][6] = { "HUMAN", "CPU  ", "OFF  " };

/* Apotris 8.8 fixed-point gravity table mirrored in Bank 1 for zero-bank-switch idle ticks */
static const unsigned int gravity_4p_b1[19] = {
    4, 5, 7, 9, 12, 16, 23, 32, 45, 67, 99, 151, 236, 374, 604, 1001, 1692, 2926, 5120
};

/* 4x4 packed sprite tile base per piece (PT1 0x80..0xAF) matching flat Kaartenheld colors:
 *   0x80 (color 2): I=Water Blue, L=Card Gold, S=Forest Green, Z=Crimson Red
 *   0x90 (color 1): J=Mage Blue,  T=Poison Purple
 *   0xA0 (color 3): O=Fire Gold
 */
static const unsigned char qspr_base[7] = { 0x80, 0x90, 0x80, 0xA0, 0x80, 0x90, 0x80 };

/* Mini 2x2 quarter-tile masks for NEXT/HOLD preview boxes (row0 L,R; row1 L,R) */
static const unsigned char qmini_tbl[7][4] = {
    { 0x0C, 0x0C, 0x00, 0x00 }, /* I */
    { 0x0D, 0x04, 0x00, 0x00 }, /* J */
    { 0x0C, 0x05, 0x00, 0x00 }, /* L */
    { 0x0A, 0x05, 0x00, 0x00 }, /* O (centered) */
    { 0x0E, 0x01, 0x00, 0x00 }, /* S */
    { 0x0E, 0x04, 0x00, 0x00 }, /* T */
    { 0x0B, 0x04, 0x00, 0x00 }  /* Z */
};

static void fp_begin_screen_off(unsigned char stop_music) {
    if (stop_music) bgm_stop();
    set_vram_update(NULL);
    oam_clear();
    ppu_off();
    pal_bg(palette_bg);
    pal_spr(palette_spr);
    pal_bright(4);
    vram_adr(NAMETABLE_A);
    vram_fill(TILE_BLANK, 32 * 30);
    attr_clear(0);
}

static void fp_divider_off(unsigned char x, unsigned char y, unsigned char len) {
    vram_adr(nt_addr(x, y));
    while (len--) vram_put(TILE_DIVIDER);
}

/* ---------- Unified Multiplayer Setup Lobby Screen (2P / 3P / 4P) ---------- */

static const unsigned char fp_setup_attrs[] = {
    6,2,20,2,1,  4,6,24,16,0,  4,20,24,2,1,  4,24,24,4,3,  0xFF
};
static const char fp_setup_texts[] =
    "\x0A\x03" "MULTIPLAYER\0"
    "\x08\x07" "TARGET:\0"
    "\x08\x09" "P1:\0"
    "\x08\x0B" "P2:\0"
    "\x08\x0D" "P3:\0"
    "\x08\x0F" "P4:\0"
    "\x08\x11" "CPU LV:\0"
    "\x08\x13" "LEVEL:\0"
    "\x08\x15" "START MATCH!\0"
    "\x04\x19" "L/R:EDIT  STA:GO B:BACK\0"
    "\xFF";

static unsigned char mp_active_count(void) {
    unsigned char i, cnt = 0;
    for (i = 0; i < 4; i++) {
        if (EXT->fp_slot[i] != SLOT_OFF) cnt++;
    }
    return cnt;
}

static void fp_ensure_defaults(void) {
    if (!EXT->fp_inited) {
        EXT->fp_target = TGT_ALL;
        EXT->fp_slot[0] = SLOT_HUMAN; /* P1: HUMAN */
        EXT->fp_slot[1] = SLOT_HUMAN; /* P2: HUMAN (2P ready; toggle P3/P4 for 3P/4P!) */
        EXT->fp_slot[2] = SLOT_OFF;   /* P3: OFF */
        EXT->fp_slot[3] = SLOT_OFF;   /* P4: OFF */
        EXT->fp_bot_lvl = BOT_MED;
        EXT->fp_wins[0] = 0; EXT->fp_wins[1] = 0;
        EXT->fp_wins[2] = 0; EXT->fp_wins[3] = 0;
        EXT->mp_2p_idx[0] = 0;
        EXT->mp_2p_idx[1] = 1;
        EXT->fp_inited = 1;
    }
}

void setup_4p_setup_b1(void) {
    fp_ensure_defaults();
    fp_begin_screen_off(1);
    draw_attr_list(fp_setup_attrs);
    fp_divider_off(6, 5, 20);
    fp_divider_off(4, 23, 24);
    draw_text_list(fp_setup_texts);
    ppu_on_all();
    EXT->opt_sel = 1; /* Start cursor on P1 so players can configure slots immediately */
    EXT->opt_dirty = 1;
}

static void update_4p_setup_vbuf(void) {
    static const unsigned char sy[8] = { 7, 9, 11, 13, 15, 17, 19, 21 };
    unsigned char i;
    char buf[4];
    if (!EXT->opt_dirty) return;

    if (EXT->opt_dirty == 1) {
        for (i = 0; i < 8; i++) {
            vbuf_str(6, sy[i], (EXT->opt_sel == i) ? "\x12" : " ", 1);
        }
        EXT->opt_dirty = 2;
    } else if (EXT->opt_dirty == 2) {
        if (mp_active_count() <= 2) {
            vbuf_str(17, 7, "2P VS", 5);
        } else {
            vbuf_str(17, 7, tgt_names[EXT->fp_target % 3], 5);
        }
        vbuf_str(17, 9, slot_names[EXT->fp_slot[0] % 3], 5);
        vbuf_str(17, 11, slot_names[EXT->fp_slot[1] % 3], 5);
        EXT->opt_dirty = 3;
    } else {
        vbuf_str(17, 13, slot_names[EXT->fp_slot[2] % 3], 5);
        vbuf_str(17, 15, slot_names[EXT->fp_slot[3] % 3], 5);
        vbuf_str(17, 17, bot_names[EXT->fp_bot_lvl % 3], 4);
        fmt_u16(start_level, buf, 2);
        vbuf_str(17, 19, buf, 2);
        EXT->opt_dirty = 0;
    }
}

static void mp_cycle_slot(unsigned char idx, unsigned char right) {
    unsigned char cur = EXT->fp_slot[idx];
    unsigned char act = mp_active_count();
    /* Keep at least 2 active players: if only 2 are active and this slot is active, toggle HUMAN/CPU */
    if (act <= 2 && cur != SLOT_OFF) {
        EXT->fp_slot[idx] = (cur == SLOT_HUMAN) ? SLOT_CPU : SLOT_HUMAN;
    } else {
        EXT->fp_slot[idx] = step_wrap(cur, 2, right);
    }
}

void step_4p_setup_b1(void) {
    unsigned char pr1 = (unsigned char)(pad1 & (unsigned char)~old1);
    if (pr1 & (PAD_UP | PAD_DOWN)) {
        EXT->opt_sel = step_wrap(EXT->opt_sel, 7, (pr1 & PAD_DOWN) ? 1 : 0);
        EXT->opt_dirty = 1;
        sfx_trigger(SFX_MENU);
    } else if (pr1 & (PAD_LEFT | PAD_RIGHT)) {
        unsigned char r = (pr1 & PAD_RIGHT) ? 1 : 0;
        switch (EXT->opt_sel) {
            case 0:
                if (mp_active_count() >= 3) EXT->fp_target = step_wrap(EXT->fp_target, 2, r);
                break;
            case 1: mp_cycle_slot(0, r); break;
            case 2: mp_cycle_slot(1, r); break;
            case 3: mp_cycle_slot(2, r); break;
            case 4: mp_cycle_slot(3, r); break;
            case 5: EXT->fp_bot_lvl = step_wrap(EXT->fp_bot_lvl, 2, r); break;
            case 6: start_level = (unsigned char)(1 + step_wrap((unsigned char)(start_level - 1), 14, r)); break;
        }
        EXT->opt_dirty = 1;
        sfx_trigger(SFX_MENU);
    } else if ((pr1 & PAD_START) || ((pr1 & PAD_A) && EXT->opt_sel == 7)) {
        unsigned char act = mp_active_count();
        EXT->fp_wins[0] = 0; EXT->fp_wins[1] = 0;
        EXT->fp_wins[2] = 0; EXT->fp_wins[3] = 0;
        wins1 = 0; wins2 = 0;
        EXT->match_over = 0;
        sfx_trigger(SFX_ACCEPT);
        if (act <= 2) {
            unsigned char i, n = 0;
            for (i = 0; i < 4 && n < 2; i++) {
                if (EXT->fp_slot[i] != SLOT_OFF) {
                    EXT->mp_2p_idx[n] = i;
                    n++;
                }
            }
            bot_level = EXT->fp_bot_lvl;
            start_game();
        } else {
            start_4p_game_b1();
        }
        return;
    } else if (pr1 & PAD_B) {
        go_menu_sfx();
        return;
    }
    update_4p_setup_vbuf();
}

/* ---------- 4P 2x2 Quadrant Screen Setup ---------- */

static void draw_4p_quad_off(unsigned char idx) {
    unsigned char wx = q_wx[idx];
    unsigned char wy = q_wy[idx];
    unsigned char gx = q_gx[idx];
    unsigned char hx = q_hx[idx];
    unsigned char hy = q_hy[idx];
    unsigned char r;
    char lbl[7];

    if (EXT->fp_slot[idx] == SLOT_OFF) {
        lbl[0] = 'P';
        lbl[1] = (char)('1' + idx);
        lbl[2] = ' ';
        lbl[3] = 'O';
        lbl[4] = 'F';
        lbl[5] = 'F';
        lbl[6] = 0;
        text_off((unsigned char)(wx + 2), (unsigned char)(wy + 4), lbl);
        return;
    }

    /* Well + uniform frame (Pal 2 across cols wx-2..wx+5 so L/R/T/B frame matches 100%) */
    attr_rect((unsigned char)(wx - 2), (unsigned char)(wy - 1), 8, 13, 2);
    /* Garbage bar (cols gx..gx+1, rows wy..wy+9 -> Pal 1 crimson) */
    attr_rect(gx, wy, 2, 10, 1);
    /* HUD column (cols hx..hx+5) */
    attr_rect(hx, (unsigned char)(hy - 1), 6, 2, 1);  /* Header P1 W:0 (Pal 1 crimson) */
    attr_rect(hx, (unsigned char)(wy + 0), 6, 2, 3);  /* NEXT label (Pal 3 green) */
    attr_rect(hx, (unsigned char)(wy + 2), 2, 2, 2);  /* Mini NEXT 2x2 box (Pal 2) */
    attr_rect(hx, (unsigned char)(wy + 4), 6, 2, 3);  /* HOLD label (Pal 3 green) */
    attr_rect(hx, (unsigned char)(wy + 6), 2, 2, 2);  /* Mini HOLD 2x2 box (Pal 2) */
    attr_rect(hx, (unsigned char)(wy + 8), 6, 2, 0);  /* Lines & status (Pal 0 ink) */

    /* Carved well frame (5x10 interior = 10x20 quarter-cells) */
    put_off((unsigned char)(wx - 1), (unsigned char)(wy - 1), TILE_FRM_TL);
    vram_fill(TILE_FRM_T, 5);
    vram_put(TILE_FRM_TR);
    for (r = 0; r < 10; r++) {
        put_off((unsigned char)(wx - 1), (unsigned char)(wy + r), TILE_FRM_L);
        vram_fill(TILE_QTILE_BASE, 5);
        vram_put(TILE_FRM_R);
    }
    put_off((unsigned char)(wx - 1), (unsigned char)(wy + 10), TILE_FRM_BL);
    vram_fill(TILE_FRM_B, 5);
    vram_put(TILE_FRM_BR);

    /* 10-tile-tall crimson garbage bar */
    put_off(gx, wy, TILE_BAR_ET);
    for (r = 1; r < 9; r++) put_off(gx, (unsigned char)(wy + r), TILE_BAR_EM);
    put_off(gx, (unsigned char)(wy + 9), TILE_BAR_EB);

    /* Header & labels (5 chars -> clean 1-tile right margin on P2/P4!) */
    lbl[0] = (EXT->fp_slot[idx] == SLOT_CPU) ? 'C' : 'P';
    lbl[1] = (char)('1' + idx);
    lbl[2] = ':';
    lbl[3] = (char)('0' + (EXT->fp_wins[idx] / 10));
    lbl[4] = (char)('0' + (EXT->fp_wins[idx] % 10));
    lbl[5] = 0;
    text_off(hx, hy, lbl);
    text_off(hx, (unsigned char)(wy + 1), "NEXT");
    text_off(hx, (unsigned char)(wy + 5), "HOLD");
    text_off(hx, (unsigned char)(wy + 8), "L:000");
    text_off(hx, (unsigned char)(wy + 9), (EXT->fp_slot[idx] == SLOT_CPU) ? "CPU  " : "HUM  ");
}

static void setup_4p_screen(void) {
    unsigned char i;
    fp_begin_screen_off(0);

    for (i = 0; i < 4; i++) draw_4p_quad_off(i);

    /* Center strip between top & bottom quadrants (y=15, cols 8..15 & 24..31 -> Pal 1, zero bleed!) */
    attr_rect(8, 14, 8, 2, 1);
    attr_rect(24, 14, 8, 2, 1);
    text_off(8, 15, "TGT:");
    text_off(12, 15, tgt_names[EXT->fp_target % 3]);
    text_off(24, 15, (mp_active_count() == 3) ? "3P MODE" : "4P MODE");

    attr_flush_off();
    ppu_on_all();
}

/* ---------- 4P Live 4x4 Quarter-Tile Rendering (Locked 60.0 FPS) ---------- */

/* Direct fast VRAM write for 2x2 mini preview box (~450 cycles vs ~3,500!) */
static void queue_4p_mini(unsigned char tx, unsigned char ty, unsigned char type) {
    unsigned char *dst = &vram_buf[vram_len];
    unsigned char b0, b1, b2, b3;
    if ((unsigned char)(vram_len + 10) >= (VRAM_BUF_MAX - 1)) return;
    if (type < 7) {
        const unsigned char *q = qmini_tbl[type];
        b0 = (unsigned char)(TILE_QTILE_BASE | q[0]);
        b1 = (unsigned char)(TILE_QTILE_BASE | q[1]);
        b2 = (unsigned char)(TILE_QTILE_BASE | q[2]);
        b3 = (unsigned char)(TILE_QTILE_BASE | q[3]);
    } else {
        b0 = TILE_QTILE_BASE; b1 = TILE_QTILE_BASE;
        b2 = TILE_QTILE_BASE; b3 = TILE_QTILE_BASE;
    }
    dst[0] = (unsigned char)(nt_row_hi[ty] | NT_UPD_HORZ);
    dst[1] = (unsigned char)(nt_row_lo[ty] | tx);
    dst[2] = 2; dst[3] = b0; dst[4] = b1;
    ty++;
    dst[5] = (unsigned char)(nt_row_hi[ty] | NT_UPD_HORZ);
    dst[6] = (unsigned char)(nt_row_lo[ty] | tx);
    dst[7] = 2; dst[8] = b2; dst[9] = b3;
    vram_len = (unsigned char)(vram_len + 10);
}

static unsigned char is_clear_row(Player *p, unsigned char r) {
    unsigned char i;
    if (p->clear_timer == 0) return 0;
    for (i = 0; i < p->clear_cnt; i++) {
        if (p->clear_rows[i] == r) return 1;
    }
    return 0;
}

/* Flush up to max_trows quarter-tile rows via 6502 fast_flush_qrow (~260 cycles/row!) */
static unsigned char flush_4p_well(unsigned char idx, unsigned char max_trows) {
    unsigned char tr, tc, r0, r1, ny, sent = 0, still = 0;
    unsigned char buf[5];

    zp_p4 = fp_ptrs[idx];
    if (!zp_p4->any_dirty) return 0;
    zp_dirty = zp_p4->dirty_row;

    for (tr = 0; tr < 10; tr++) {
        r0 = (unsigned char)(tr << 1);
        r1 = (unsigned char)(r0 + 1);
        if (!zp_dirty[r0] && !zp_dirty[r1]) continue;
        if (sent >= max_trows || (unsigned char)(vram_len + 8) >= (VRAM_BUF_MAX - 1)) {
            still = 1;
            break;
        }
        {
            unsigned char fl0 = is_clear_row(zp_p4, r0);
            unsigned char fl1 = is_clear_row(zp_p4, r1);
            ny = (unsigned char)(q_wy[idx] + tr);
            if ((fl0 || fl1) && (zp_p4->clear_timer & 2)) {
                unsigned char ft = (fl0 && fl1) ? TILE_QFLASH_ALL : (fl0 ? TILE_QFLASH_TOP : TILE_QFLASH_BOT);
                for (tc = 0; tc < 5; tc++) buf[tc] = ft;
                vbuf_horz(q_wx[idx], ny, buf, 5);
                still = 1;
            } else {
                zp_vhi = (unsigned char)(nt_row_hi[ny] | NT_UPD_HORZ);
                zp_vlo = (unsigned char)(nt_row_lo[ny] | q_wx[idx]);
                zp_grid = &zp_p4->grid[row_off[r0]];
                if (zp_p4->over) {
                    for (tc = 0; tc < 20; tc++) {
                        if (zp_grid[tc] != EMPTY) zp_grid[tc] = GARBAGE;
                    }
                }
                fast_flush_qrow();
                if (fl0 || fl1) still = 1;
                else { zp_dirty[r0] = 0; zp_dirty[r1] = 0; }
            }
            sent++;
        }
    }
    if (!still) zp_p4->any_dirty = 0;
    return sent;
}

static void flush_4p_garb(unsigned char idx) {
    Player *p = fp_ptrs[idx];
    unsigned char col[10];
    unsigned char r, filled;
    if (!p->dirty_garb || vram_len > 48) return;

    filled = (unsigned char)((p->garb_total + 1) >> 1);
    if (filled > 10) filled = 10;
    for (r = 0; r < 10; r++) {
        unsigned char is_f = ((unsigned char)(9 - r) < filled) ? 1 : 0;
        if (r == 0) col[r] = is_f ? TILE_BAR_FT : TILE_BAR_ET;
        else if (r == 9) col[r] = is_f ? TILE_BAR_FB : TILE_BAR_EB;
        else col[r] = is_f ? TILE_BAR_FM : TILE_BAR_EM;
    }
    if (vbuf_vert(q_gx[idx], q_wy[idx], col, 10)) p->dirty_garb = 0;
}

static void flush_4p_hud(unsigned char idx) {
    Player *p = fp_ptrs[idx];
    char num[6];
    unsigned char hx = q_hx[idx];
    unsigned char wy = q_wy[idx];
    if (!p->dirty_hud || vram_len > 40) return;

    if (p->dirty_hud == 1) {
        queue_4p_mini(hx, (unsigned char)(wy + 2), p->bag[p->bag_head]);
        p->dirty_hud = 2;
    } else if (p->dirty_hud == 2) {
        queue_4p_mini(hx, (unsigned char)(wy + 6), p->held);
        p->dirty_hud = 3;
    } else {
        fmt_u16(p->lines, num, 3);
        vbuf_str((unsigned char)(hx + 2), (unsigned char)(wy + 8), num, 3);
        if (p->over) vbuf_str(hx, (unsigned char)(wy + 9), "KO!  ", 5);
        p->dirty_hud = 0;
    }
}

void draw_4p_frame_b1(void) {
    for (zp_i4 = 0; zp_i4 < 4; zp_i4++) {
        zp_p4 = fp_ptrs[zp_i4];
        if (zp_p4->over || zp_p4->clear_timer > 0) continue;
        zp_t4 = zp_p4->type;
        zp_grid = (unsigned char *)zp_p4;
        zp_fo_wx = q_wx_px[zp_i4];
        zp_fo_wy = q_wy_px[zp_i4];
        zp_fo_tile = (zp_p4->lock_timer > 18 && (zp_p4->lock_timer & 4)) ? 0xA0 : qspr_base[zp_t4];
        zp_fo_pal = piece_spr_pal[zp_t4];
        fast_qpiece_pair(rec.opt_ghost);
    }
}

/* ---------- 4P Garbage Targeting (ALL / NEXT / RAND) ---------- */

/* Fast local garbage queue in Bank 1 (avoids 3x cross-bank trampolines on TGT_ALL!) */
static void fp_queue_garb(unsigned char target, unsigned char amt) {
    Player *p = fp_ptrs[target];
    unsigned char i, sum;
    for (i = 0; i < GARB_SLOTS; i++) {
        if (p->garb_amt[i] == 0) {
            p->garb_amt[i] = amt;
            p->garb_tmr[i] = APO_GARBAGE_DELAY;
            break;
        }
    }
    if (i == GARB_SLOTS) {
        sum = (unsigned char)(p->garb_amt[GARB_SLOTS - 1] + amt);
        p->garb_amt[GARB_SLOTS - 1] = (sum > 20) ? 20 : sum;
    }
    sum = (unsigned char)(p->garb_total + amt);
    p->garb_total = (sum > 20) ? 20 : sum;
    p->dirty_garb = 1;
    if (EXT->fp_slot[target] == SLOT_HUMAN) sfx_trigger(SFX_GARBAGE);
}

static void send_4p_garbage(unsigned char attacker, unsigned char atk) {
    unsigned char j, target;
    if (atk == 0) return;

    if (EXT->fp_target == TGT_ALL) {
        for (j = 0; j < 4; j++) {
            if (j != attacker && !fp_ptrs[j]->over) fp_queue_garb(j, atk);
        }
    } else if (EXT->fp_target == TGT_NEXT) {
        for (j = 1; j <= 3; j++) {
            target = (unsigned char)((attacker + j) & 3);
            if (!fp_ptrs[target]->over) {
                fp_queue_garb(target, atk);
                break;
            }
        }
    } else {
        unsigned char alive[3];
        unsigned char cnt = 0;
        for (j = 0; j < 4; j++) {
            if (j != attacker && !fp_ptrs[j]->over) {
                alive[cnt] = j;
                cnt++;
            }
        }
        if (cnt > 0) {
            target = alive[rnd8(cnt)];
            fp_queue_garb(target, atk);
        }
    }
}

/* ---------- 4P Match Lifecycle & Per-Frame Update ---------- */

void start_4p_game_b1(void) {
    unsigned char i;
    fp_ensure_defaults();
    seed_entropy((unsigned char)(pad1 ^ frame_cnt));
    countdown_tmr = COUNTDOWN_START;
    EXT->shake_tmr = 0;
    EXT->danger = 0;
    EXT->zone_tmr = 0;
    EXT->fp_flush_turn = 0;
    EXT->fp_bot_turn = 0;
    EXT->fp_pending_atk = 0;
    if (EXT->match_over) {
        EXT->match_over = 0;
        for (i = 0; i < 4; i++) EXT->fp_wins[i] = 0;
    }
    bgm_stop();
    bgm_set_fast(0);
    bot4_reset_b1();

    for (i = 0; i < 4; i++) {
        if (EXT->fp_slot[i] == SLOT_OFF) {
            memset(fp_ptrs[i], 0, sizeof(Player));
            fp_ptrs[i]->over = 1;
        } else {
            init_player(fp_ptrs[i], start_level);
        }
        EXT->fp_pads[i] = 0;
        EXT->fp_olds[i] = 0;
    }
    mode = MODE_4P;
    prev_mode = MODE_4P;
    setup_4p_screen();
}

void step_4p_game_b1(void) {
    unsigned char i, alive, last_alive, any_lock = 0, moved_cnt = 0;
    unsigned char goal = set_goals[rec.opt_sets % 3];

    /* Poll all 4 controllers (Four Score / Famicom 4P Adapter) */
    for (i = 0; i < 4; i++) EXT->fp_olds[i] = EXT->fp_pads[i];
    pad_poll4(EXT->fp_pads);
    pad1 = EXT->fp_pads[0];
    pad2 = EXT->fp_pads[1];

    if (countdown_tmr > 0) {
        if (countdown_tmr == 75 || countdown_tmr == 55 || countdown_tmr == 35) {
            sfx_trigger(SFX_COUNT);
        } else if (countdown_tmr == 15) {
            sfx_trigger(SFX_GO);
            bgm_start(gauntlet_bgm());
        }
        countdown_tmr--;
    } else if ((EXT->fp_pads[0] & PAD_SELECT) &&
               ((EXT->fp_pads[0] & (unsigned char)~EXT->fp_olds[0]) & PAD_START)) {
        start_4p_game_b1();
        sfx_trigger(SFX_MENU);
        return;
    } else {
        /* Single merged loop: pause check + bot/human update + alive count! */
        alive = 0;
        last_alive = 0;
        for (i = 0; i < 4; i++) {
            unsigned char p_in, p_old, seq_before, clr_before;
            if ((EXT->fp_slot[i] == SLOT_HUMAN || i == 0) &&
                ((EXT->fp_pads[i] & (unsigned char)~EXT->fp_olds[i]) & PAD_START)) {
                prev_mode = MODE_4P;
                mode = MODE_PAUSE;
                bgm_pause(1);
                sfx_trigger(SFX_MENU);
                return;
            }
            zp_p4 = fp_ptrs[i];
            if (zp_p4->over) continue;

            EXT->fp_cur_idx = i;
            EXT->fp_pending_atk = 0;
            seq_before = zp_p4->piece_seq;
            clr_before = zp_p4->clear_timer;

            /* Never stack a line-clear collapse or gravity lock with another lock or move! */
            if (any_lock || moved_cnt >= 1) {
                if (clr_before == 1) {
                    alive++;
                    last_alive = (unsigned char)(i + 1);
                    continue;
                }
                if (zp_p4->lock_timer >= (APO_LOCK_DELAY - 1)) {
                    zp_p4->lock_timer = (APO_LOCK_DELAY - 2);
                }
            }

            if (EXT->fp_slot[i] == SLOT_CPU) {
                /* ALL 4 bots act simultaneously! Only defer a 3rd same-16ms move or move+drop by 1 frame (16ms). */
                p_in = bot4_act_pad_b1(i, zp_p4);
                if (p_in && (any_lock ||
                             (moved_cnt >= 1 && p_in == PAD_UP) ||
                             (moved_cnt >= 2))) {
                    p_in = 0;
                    bot_ptrs[i]->move_tick = 0;
                }
                if (p_in) moved_cnt++;
                p_old = 0;
            } else {
                p_in = EXT->fp_pads[i];
                p_old = EXT->fp_olds[i];
                if (p_in & (unsigned char)~p_old) moved_cnt++;
            }

            if (!p_in && !p_old && !clr_before && zp_p4->y < zp_p4->ghost_y && !zp_p4->das_dir) {
                unsigned int ng = zp_p4->grav_acc + gravity_4p_b1[(unsigned char)(zp_p4->level - 1)];
                if (ng < 256u) {
                    zp_p4->grav_acc = ng;
                    if (zp_p4->garb_total > 0) {
                        zp_grid  = zp_p4->garb_amt;
                        zp_dirty = zp_p4->garb_tmr;
                        if (zp_grid[0] && zp_dirty[0]) zp_dirty[0]--;
                        if (zp_grid[1] && zp_dirty[1]) zp_dirty[1]--;
                        if (zp_grid[2] && zp_dirty[2]) zp_dirty[2]--;
                        if (zp_grid[3] && zp_dirty[3]) zp_dirty[3]--;
                    }
                    alive++;
                    last_alive = (unsigned char)(i + 1);
                    continue;
                }
            }

            update_player(zp_p4, p_in, p_old, (unsigned char)(i + 1));
            if (zp_p4->piece_seq != seq_before || zp_p4->clear_timer != clr_before || zp_p4->over) any_lock = 1;
            if (EXT->fp_pending_atk > 0) {
                send_4p_garbage(i, EXT->fp_pending_atk);
                EXT->fp_pending_atk = 0;
            }
            if (zp_p4->over) {
                zp_p4->clear_timer = 0;
                mark_all_rows_dirty(zp_p4);
                zp_p4->dirty_hud = 3;
            } else {
                alive++;
                last_alive = (unsigned char)(i + 1);
            }
        }

        if (alive <= 1) {
            prev_mode = MODE_4P;
            bgm_stop();
            bgm_set_fast(0);
            EXT->danger = 0;
            update_border_pal();
            winner = (alive == 1) ? last_alive : 0;
            if (winner >= 1 && winner <= 4) {
                unsigned char wi = (unsigned char)(winner - 1);
                if (EXT->fp_wins[wi] < 99) EXT->fp_wins[wi]++;
                if (goal > 1 && EXT->fp_wins[wi] >= goal) EXT->match_over = 1;
                bgm_start(BGM_VICTORY);
            } else {
                bgm_start(BGM_GAMEOVER);
            }
            mode = MODE_GAMEOVER;
            return;
        }
    }

    /* Adaptive CPU budget for locked 60.0 FPS with 4 simultaneous bots */
    if (!any_lock) {
        unsigned char fl_sent = 0, did_think = 0;
        if (countdown_tmr == 0 && moved_cnt < 2) {
            did_think = bot4_think_tick_b1((moved_cnt == 0) ? 3 : 1);
        }

        if (moved_cnt < 2 && !(moved_cnt == 1 && did_think)) {
            for (i = 0; i < 4; i++) {
                unsigned char idx = (unsigned char)((EXT->fp_flush_turn + i) & 3);
                if (fp_ptrs[idx]->any_dirty) {
                    fl_sent = flush_4p_well(idx, 1);
                    if (fl_sent) break;
                }
            }
            if (fl_sent == 0) {
                unsigned char hidx = EXT->fp_flush_turn;
                if (fp_ptrs[hidx]->dirty_garb) flush_4p_garb(hidx);
                else if (fp_ptrs[hidx]->dirty_hud) flush_4p_hud(hidx);
            }
            EXT->fp_flush_turn = (unsigned char)((EXT->fp_flush_turn + 1) & 3);
        }

        if (!did_think && moved_cnt == 0 && vram_len == 0 && countdown_tmr == 0) {
            for (i = 0; i < 4; i++) {
                if (!fp_ptrs[i]->over && fp_ptrs[i]->bag_count <= 7) {
                    append_bag(fp_ptrs[i]);
                    break;
                }
            }
        }
    }

    /* Draw packed 4x4 active & ghost OAM sprites */
    draw_4p_frame_b1();
    if (countdown_tmr > 0) {
        if (countdown_tmr > 55) draw_sprite_banner(124, 124, "3", 1);
        else if (countdown_tmr > 35) draw_sprite_banner(124, 124, "2", 1);
        else if (countdown_tmr > 15) draw_sprite_banner(124, 124, "1", 1);
        else draw_sprite_banner(116, 124, "GO!", 2);
    }
}

void flush_4p_gameover_b1(void) {
    unsigned char i;
    for (i = 0; i < 4; i++) {
        if (fp_ptrs[i]->any_dirty) {
            if (flush_4p_well(i, 2)) return;
        }
    }
    for (i = 0; i < 4; i++) {
        if (fp_ptrs[i]->dirty_hud) {
            flush_4p_hud(i);
            return;
        }
    }
}
