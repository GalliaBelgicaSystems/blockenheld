/*
 * Blockenheld — Bank 0 UI Screens & 1P/2P HUD Rendering.
 * Compiled into MMC1 PRG Bank 0 (--code-name BANK0 --rodata-name BANK0).
 * License: GNU AGPL v3 (see ../LICENSE).
 */
#include "game.h"
#include "splash_logo_map.h"

static void draw_well_frame_off(unsigned char wx, unsigned char wy) {
    unsigned char r;
    put_off((unsigned char)(wx - 1), (unsigned char)(wy - 1), TILE_FRM_TL);
    vram_fill(TILE_FRM_T, W);
    vram_put(TILE_FRM_TR);
    for (r = 0; r < H; r++) {
        put_off((unsigned char)(wx - 1), (unsigned char)(wy + r), TILE_FRM_L);
        vram_fill(TILE_WELL_GRID, W);
        vram_put(TILE_FRM_R);
    }
    put_off((unsigned char)(wx - 1), (unsigned char)(wy + H), TILE_FRM_BL);
    vram_fill(TILE_FRM_B, W);
    vram_put(TILE_FRM_BR);
}

static void draw_garb_meter_off(unsigned char gx, unsigned char gy) {
    unsigned char r;
    put_off(gx, gy, TILE_BAR_ET);
    for (r = 1; r < H - 1; r++) put_off(gx, (unsigned char)(gy + r), TILE_BAR_EM);
    put_off(gx, (unsigned char)(gy + H - 1), TILE_BAR_EB);
}

void setup_splash_screen(void) {
    unsigned char r;
    bgm_stop_b0();
    set_vram_update(NULL);
    oam_clear();
    ppu_off();

    pal_bg(palette_splash);
    pal_spr(palette_splash);
    pal_bright(0);

    vram_adr(NAMETABLE_A);
    vram_fill(TILE_BLANK, 32 * 30);

    attr_clear(0);
    attr_flush_off();

    for (r = 0; r < SPLASH_LOGO_H; r++) {
        vram_adr(nt_addr(SPLASH_LOGO_X, (unsigned char)(SPLASH_LOGO_Y + r)));
        vram_write(&splash_logo_map[r * SPLASH_LOGO_W], SPLASH_LOGO_W);
    }

    ppu_on_all();
    splash_timer = 0;
}

static void begin_screen_off(unsigned char stop_bgm) {
    if (stop_bgm) bgm_stop_b0();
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

static void draw_divider_off(unsigned char x, unsigned char y, unsigned char len) {
    vram_adr(nt_addr(x, y));
    while (len--) vram_put(TILE_DIVIDER);
}

static void put_u16_off(unsigned char x, unsigned char y, unsigned int v, unsigned char d) {
    char b[6];
    fmt_u16(v, b, d);
    b[d] = 0;
    text_off(x, y, b);
}

static void put_time_off(unsigned char x, unsigned char y, unsigned int s) {
    char b[6];
    if (s == 0xFFFFu) { text_off(x, y, "--:--"); return; }
    fmt_time(s, b);
    b[5] = 0;
    text_off(x, y, b);
}

static const unsigned char menu_attrs[] = {
    6,2,20,2,1,  6,4,20,2,3,  4,8,24,12,0,  4,20,24,4,3,  4,26,24,2,1,  0xFF
};
static const char menu_texts[] =
    "\x0A\x03" "BLOCKENHELD\0"
    "\x07\x05" "A KAARTENHELD TALE\0"
    "\x08\x09" "MODE:  MARATHON\0"
    "\x08\x0B" "LEVEL: 01\0"
    "\x08\x0D" "MUSIC: BATTLE\0"
    "\x08\x0F" "START GAME\0"
    "\x08\x10" "OPTIONS\0"
    "\x08\x11" "INSTRUCTIONS\0"
    "\x08\x12" "HIGH SCORES\0"
    "\x08\x13" "CREDITS\0"
    "\x05\x15" "L/R:MOVE   DN:SOFT\0"
    "\x05\x16" "UP:DROP    A/B:ROT\0"
    "\x05\x17" "SEL:HOLD  STA:PAUSE\0"
    "\x05\x1A" "GALLIA BELGICA SYSTEMS\0"
    "\xFF";

void setup_menu_screen(void) {
    begin_screen_off(1);
    draw_attr_list(menu_attrs);
    draw_divider_off(6, 7, 20);
    draw_divider_off(4, 20, 24);
    draw_text_list(menu_texts);
    ppu_on_all();
    menu_dirty = 1;
}

void update_menu_vbuf(void) {
    static const unsigned char menu_y[8] = { 9, 11, 13, 15, 16, 17, 18, 19 };
    unsigned char i;
    char num[4];
    if (!menu_dirty) return;
    for (i = 0; i < 8; i++) {
        vbuf_str(6, menu_y[i], (menu_choice == i) ? "\x12" : " ", 1);
    }

    vbuf_str(15, 9, gmode_names[game_mode], 10);

    if (game_mode == GMODE_VS_CPU) {
        vbuf_str(8, 11, "BOT:   ", 7);
        vbuf_str(15, 11, bot_names[bot_level], 4);
    } else if (game_mode == GMODE_GAUNTLET) {
        vbuf_str(8, 11, "STAGE: ", 7);
        vbuf_str(15, 11, boss_stage_lbl[EXT->gauntlet_stage & 3], 4);
    } else if (game_mode == GMODE_MULTI) {
        vbuf_str(8, 11, "SETUP: ", 7);
        vbuf_str(15, 11, "2-4P", 4);
    } else {
        vbuf_str(8, 11, "LEVEL: ", 7);
        fmt_u16(start_level, num, 2);
        num[2] = ' '; num[3] = ' ';
        vbuf_str(15, 11, num, 4);
    }

    vbuf_str(15, 13, bgm_names[bgm_choice], 7);
    menu_dirty = 0;
}

static const unsigned char options_attrs[] = {
    6,2,20,2,1,  4,6,24,16,0,  4,24,24,4,3,  0xFF
};
static const char options_texts[] =
    "\x0C\x03" "OPTIONS\0"
    "\x08\x07" "THEME:\0"
    "\x08\x09" "DAS:\0"
    "\x08\x0B" "ARR:\0"
    "\x08\x0D" "GHOST:\0"
    "\x08\x0F" "ALLSPIN:\0"
    "\x08\x11" "ZONE:\0"
    "\x08\x13" "VS SETS:\0"
    "\x08\x15" "VS HDCP:\0"
    "\x05\x19" "L/R:EDIT  STA/B:BACK\0"
    "\xFF";

void setup_options_screen(void) {
    begin_screen_off(1);
    draw_attr_list(options_attrs);
    draw_divider_off(6, 5, 20);
    draw_divider_off(4, 23, 24);
    draw_text_list(options_texts);
    ppu_on_all();
    EXT->opt_dirty = 1;
}

void update_options_vbuf(void) {
    static const unsigned char opt_y[8] = { 7, 9, 11, 13, 15, 17, 19, 21 };
    unsigned char i;
    char buf[4];
    if (!EXT->opt_dirty) return;

    if (EXT->opt_dirty == 1) {
        for (i = 0; i < 8; i++) {
            vbuf_str(6, opt_y[i], (EXT->opt_sel == i) ? "\x12" : " ", 1);
        }
        vbuf_str(17, 7, theme_names[rec.opt_theme & 3], 8);
        fmt_u16(rec.opt_das, buf, 2);
        vbuf_str(17, 9, buf, 2);
        fmt_u16(rec.opt_arr, buf, 1);
        vbuf_str(17, 11, buf, 1);
        EXT->opt_dirty = 2;
    } else {
        vbuf_str(17, 13, rec.opt_ghost   ? "ON " : "OFF", 3);
        vbuf_str(17, 15, rec.opt_allspin ? "ON " : "OFF", 3);
        vbuf_str(17, 17, rec.opt_zone    ? "ON " : "OFF", 3);
        buf[0] = 'F'; buf[1] = 'T'; buf[2] = (char)('0' + set_goals[rec.opt_sets % 3]);
        vbuf_str(17, 19, buf, 3);
        buf[0] = (char)('0' + rec.opt_hdcp); buf[1] = 'R';
        vbuf_str(17, 21, buf, 2);
        EXT->opt_dirty = 0;
    }
}

static const unsigned char manual_attrs[] = {
    6,2,20,2,1,  2,4,28,2,3,  2,6,28,18,0,  2,24,28,4,3,  0xFF
};
static const char man_p0[] =
    "\x04\x04" "1/6 CONTROLS\0"
    "\x02\x07" "L/R    : MOVE (DAS/ARR)\0"
    "\x02\x09" "DOWN   : SOFT DROP (+1/R)\0"
    "\x02\x0B" "UP     : HARD DROP (+2/R)\0"
    "\x02\x0D" "A / B  : ROT CW/CCW (IRS)\0"
    "\x02\x0F" "SELECT : HOLD SWAP  (IHS)\0"
    "\x02\x11" "SEL+DN : ZONE MODE (>=50%)\0"
    "\x02\x13" "SEL+STA: QUICK-RESTART\0"
    "\x02\x15" "START  : PAUSE / CONFIRM\0"
    "\x02\x17" "PAUSE  : STA=PLAY SEL=MENU\0"
    "\xFF";
static const char man_p1[] =
    "\x04\x04" "2/6 SOLO MODES (1-4)\0"
    "\x02\x07" "1. MARATHON\0"
    "\x05\x08" "ENDLESS LV 1-19 TO 20G\0"
    "\x02\x0A" "2. 40L SPRINT\0"
    "\x05\x0B" "CLEAR 40 LINES FASTEST\0"
    "\x02\x0D" "3. 2M ULTRA\0"
    "\x05\x0E" "2-MINUTE SCORE ATTACK\0"
    "\x02\x10" "4. DIG MODE\0"
    "\x05\x11" "CLEAR 10 GARBAGE ROWS\0"
    "\x02\x14" "ALL 4 SAVE RECORDS IN\0"
    "\x02\x15" "HIGH SCORES (BATTERY SRAM)\0"
    "\xFF";
static const char man_p2[] =
    "\x04\x04" "3/6 SOLO MODES (5-8)\0"
    "\x02\x07" "5. CHEESE DIG\0"
    "\x05\x08" "ENDLESS MESSY GARBAGE\0"
    "\x02\x0A" "6. MASTER 20G\0"
    "\x05\x0B" "20G + LOCK 30F->15F\0"
    "\x02\x0D" "7. INVISIBLE PHANTOM\0"
    "\x05\x0E" "BLOCKS HIDE WHEN LOCKED\0"
    "\x02\x10" "8. 4-WIDE REN TRAINER\0"
    "\x05\x11" "CENTER 4-COL COMBO WELL\0"
    "\x02\x14" "5 SAVES BEST LINES;\0"
    "\x02\x15" "6 & 7 SHARE MARATHON BEST\0"
    "\xFF";
static const char man_p3[] =
    "\x03\x04" "4/6 VS, GAUNTLET & MP\0"
    "\x02\x07" "9. KAARTENHELD GAUNTLET\0"
    "\x05\x08" "4-STAGE BOSS RUSH:\0"
    "\x05\x09" "SLM->GOB->MIM->BOSS\0"
    "\x02\x0B" "10. VS CPU BOT\0"
    "\x06\x0C" "EASY/MED/HARD + SETS\0"
    "\x02\x0E" "11. MULTIPLAYER (2P-4P)\0"
    "\x05\x0F" "P1-P4: HUMAN / CPU / OFF\0"
    "\x05\x10" "2 ACTIVE = FULL 2P VS\0"
    "\x05\x11" "3-4 ACTIVE = QUAD BATTLE\0"
    "\x05\x12" "TGT: ALL / NEXT / RAND\0"
    "\x02\x16" "4P SUPPORTS 4-SCORE & FC!\0"
    "\xFF";
static const char man_p4[] =
    "\x04\x04" "5/6 ZONE & MECHANICS\0"
    "\x02\x07" "ZONE (SOLO, SEL+DN >=50%):\0"
    "\x03\x08" "FREEZES GRAV & STACKS\0"
    "\x03\x09" "ROWS FOR ZONE/OCTO BURST\0"
    "\x02\x0B" "IRS & IHS:\0"
    "\x03\x0C" "HOLD A/B OR SEL ON SPAWN\0"
    "\x02\x0E" "SPINS (T-SPIN & ALL-SPIN):\0"
    "\x03\x0F" "3-CORNER T OR IMMOBILE\0"
    "\x02\x11" "GAME FEEL & DANGER:\0"
    "\x03\x12" "SHAKE, PANIC BPM + BORDER\0"
    "\x02\x14" "RUN STATS:\0"
    "\x03\x15" "GAMEOVER SHOWS PPS:X.X\0"
    "\xFF";
static const char man_p5[] =
    "\x04\x04" "6/6 OPTIONS & SCORES\0"
    "\x02\x07" "OPTIONS (SAVED TO SRAM):\0"
    "\x03\x09" "THEME: PARCHMNT / FOREST\0"
    "\x0A\x0A" "CASTLE / DUNGEON\0"
    "\x03\x0C" "DAS (06-12) & ARR (1-3)\0"
    "\x03\x0E" "GHOST / ALLSPIN / ZONE\0"
    "\x03\x10" "VS SETS: FT1 / FT3 / FT5\0"
    "\x03\x12" "VS HDCP: 0R-6R P1 GARB\0"
    "\x02\x14" "MUSIC: BATTLE / OPENING\0"
    "\x02\x16" "HIGH SCORES: SEL+B RESETS\0"
    "\xFF";
static const char *const man_pages[6] = {
    man_p0, man_p1, man_p2, man_p3, man_p4, man_p5
};

void setup_manual_screen(void) {
    begin_screen_off(1);
    draw_attr_list(manual_attrs);
    text_off(10, 2, "INSTRUCTIONS");
    draw_divider_off(4, 5, 24);
    draw_text_list(man_pages[EXT->opt_sel % 6]);
    draw_divider_off(4, 24, 24);
    text_off(4, 26, "L/R/A:PAGE   STA/B:BACK");
    ppu_on_all();
}

static const unsigned char scores_attrs[] = {
    6,2,20,2,1,  2,6,28,16,0,  2,10,28,2,3,  2,16,28,2,3,  2,24,28,4,1,  0xFF
};
static const char scores_texts[] =
    "\x0A\x03" "HIGH SCORES\0"
    "\x04\x07" "1P MARATHON\0"
    "\x06\x08" "SCR:\0"
    "\x12\x08" "L:\0"
    "\x04\x0A" "40-LINE SPRINT\0"
    "\x06\x0B" "BEST TIME:\0"
    "\x04\x0D" "2-MINUTE ULTRA\0"
    "\x06\x0E" "BEST SCR:\0"
    "\x04\x10" "DIG GARBAGE MODE\0"
    "\x06\x11" "BEST TIME:\0"
    "\x04\x13" "CPU:\0"
    "\x0B\x13" "/\0"
    "\x11\x13" "GAUNT:\0"
    "\x04\x15" "CHEESE BEST:\0"
    "\x08\x19" "SEL+B: RESET\0"
    "\x07\x1B" "START/A:  BACK\0"
    "\xFF";

void setup_scores_screen(void) {
    char buf[8];
    begin_screen_off(1);
    draw_attr_list(scores_attrs);
    draw_divider_off(6, 5, 20);
    draw_text_list(scores_texts);

    fmt_u32(rec.best_marathon, buf, 6); buf[6] = 0;
    text_off(10, 8, buf);
    put_u16_off(20, 8, rec.best_marathon_lines, 4);
    put_time_off(17, 11, rec.best_sprint_secs);
    fmt_u32(rec.best_ultra, buf, 6); buf[6] = 0;
    text_off(17, 14, buf);
    put_time_off(17, 17, rec.best_dig_secs);
    put_u16_off(8, 19, rec.cpu_wins, 3);
    put_u16_off(12, 19, rec.cpu_games, 3);
    put_u16_off(23, 19, rec.gauntlet_clears, 3);
    put_u16_off(17, 21, rec.best_cheese, 4);

    draw_divider_off(4, 23, 24);
    ppu_on_all();
}

static const unsigned char credits_attrs[] = {
    6,2,20,2,1,  4,6,24,4,0,  2,10,28,6,1,  2,16,28,8,3,  6,24,20,4,0,  0xFF
};
static const char credits_texts[] =
    "\x0C\x03" "CREDITS\0"
    "\x0A\x07" "BLOCKENHELD\0"
    "\x05\x08" "GALLIA BELGICA SYSTEMS\0"
    "\x08\x0A" "BASED ON APOTRIS\0"
    "\x04\x0B" "BY AKOUZOUKOS & CONTRIBS\0"
    "\x0A\x0C" "APOTRIS.COM\0"
    "\x04\x0E" "GAMEPLAY & BLOCK SPRITES\0"
    "\x04\x0F" "PORTED UNDER GNU AGPL V3\0"
    "\x05\x11" "ART BY FLORENT BERAULT\0"
    "\x06\x12" "MUSIC BY JONAS BRYAN\0"
    "\x05\x13" "CODE:  BRUNO RODRIGUES\0"
    "\x05\x15" "NESLIB BY SHIRU / CLBR\0"
    "\x09\x16" "(ZLIB LICENSE)\0"
    "\x08\x19" "PRESS ANY BUTTON\0"
    "\xFF";

void setup_credits_screen(void) {
    begin_screen_off(1);
    draw_attr_list(credits_attrs);
    draw_divider_off(6, 5, 20);
    draw_text_list(credits_texts);
    ppu_on_all();
}

static const unsigned char solo_attrs[] = {
    6,2,20,2,1,  10,6,10,20,2,  2,4,6,2,3,  22,4,6,2,3,
    2,6,6,4,2,   22,6,6,12,2,   2,22,6,2,1,  0xFF
};
static const char solo_texts[] =
    "\x02\x05" "HOLD\0"
    "\x02\x0C" "SCORE\0"
    "\x02\x12" "LEVEL\0"
    "\x17\x05" "NEXT\0"
    "\xFF";

void setup_solo_screen(void) {
    begin_screen_off(0);
    draw_attr_list(solo_attrs);

    text_off(7, 2, solo_headers[game_mode]);
    draw_well_frame_off(SOLO_X, SOLO_Y);
    draw_text_list(solo_texts);

    if (game_mode == GMODE_SPRINT) text_off(2, 15, "LEFT ");
    else if (game_mode == GMODE_DIG) text_off(2, 15, "GARB ");
    else text_off(2, 15, "LINES");

    if (game_mode == GMODE_MARATHON || game_mode == GMODE_4WIDE ||
        game_mode == GMODE_MASTER || game_mode == GMODE_INVIS) {
        text_off(22, 20, "COMBO");
    } else {
        text_off(23, 20, "TIME ");
    }
    if (rec.opt_zone && game_mode != GMODE_4WIDE) {
        text_off(22, 23, "ZONE");
    }

    ppu_on_all();
}

static const unsigned char versus_attrs[] = {
    2,0,10,2,3,  20,0,10,2,3,  14,0,4,2,1,   2,2,10,2,2,
    20,2,10,2,2, 2,6,10,20,2,  20,6,10,20,2, 12,6,8,20,1,  0xFF
};
static const char versus_texts[] =
    "\x02\x01" "HOLD\0"
    "\x08\x01" "NEXT\0"
    "\x14\x01" "HOLD\0"
    "\x1A\x01" "NEXT\0"
    "\x05\x1B" "L:000\0"
    "\xFF";

void setup_versus_screen(void) {
    char t0[3], t1[3];
    begin_screen_off(0);
    draw_attr_list(versus_attrs);
    draw_text_list(versus_texts);

    if (game_mode == GMODE_GAUNTLET) text_off(14, 1, boss_stage_lbl[EXT->gauntlet_stage & 3]);
    else text_off(15, 1, "VS");

    draw_well_frame_off(VS_P1_X, VS_Y);
    draw_well_frame_off(VS_P2_X, VS_Y);
    draw_garb_meter_off(13, VS_Y);
    draw_garb_meter_off(18, VS_Y);

    if (game_mode == GMODE_MULTI) {
        unsigned char s0 = EXT->mp_2p_idx[0];
        unsigned char s1 = EXT->mp_2p_idx[1];
        t0[0] = (EXT->fp_slot[s0] == SLOT_CPU) ? 'C' : 'P';
        t0[1] = (char)('1' + s0);
        t0[2] = 0;
        t1[0] = (EXT->fp_slot[s1] == SLOT_CPU) ? 'C' : 'P';
        t1[1] = (char)('1' + s1);
        t1[2] = 0;
        text_off(15, 8, t0);
        text_off(2, 27, t0);
        text_off(15, 11, t1);
        text_off(20, 27, t1);
        text_off(23, 27, "L:000");
    } else if (game_mode == GMODE_GAUNTLET) {
        text_off(15, 8, "P1");
        text_off(2, 27, "P1");
        text_off(14, 11, boss_tag[EXT->gauntlet_stage & 3]);
        text_off(19, 27, boss_tag[EXT->gauntlet_stage & 3]);
        text_off(23, 27, "L:000");
    } else {
        text_off(15, 8, "P1");
        text_off(2, 27, "P1");
        text_off(15, 11, "AI");
        text_off(20, 27, "AI L:000");
    }

    ppu_on_all();
}

static unsigned char queue_mini_piece(unsigned char tx, unsigned char ty, unsigned char type) {
    unsigned char buf[2][4];
    unsigned char i;
    memset(buf, TILE_BLANK, 8);
    if (type < 7) {
        unsigned char tile = (unsigned char)(TILE_BLK_BASE + type);
        unsigned char sh = (unsigned char)(type << 4);
        const unsigned char *shx = &shape_x_flat[sh];
        const unsigned char *shy = &shape_y_flat[sh];
        for (i = 0; i < 4; i++) {
            unsigned char cx = shx[i];
            unsigned char cy = shy[i];
            if (cy < 2 && cx < 4) buf[cy][cx] = tile;
        }
    }
    if (!vbuf_horz(tx, ty, buf[0], 4)) return 0;
    if (!vbuf_horz(tx, (unsigned char)(ty + 1), buf[1], 4)) return 0;
    return 1;
}

void flush_solo_hud(void) {
    char num[8];
    if (!p1.dirty_hud) return;
    if (vram_len > 0) return;

    if (p1.dirty_hud == 1) {
        fmt_u32(p1.score, num, 6);
        vbuf_str(2, 13, num, 6);

        if (game_mode == GMODE_SPRINT) {
            unsigned int rem = (p1.lines >= SPRINT_GOAL) ? 0u : (unsigned int)(SPRINT_GOAL - p1.lines);
            fmt_u16(rem, num, 4);
        } else if (game_mode == GMODE_DIG) {
            fmt_u16(dig_left, num, 4);
        } else {
            fmt_u16(p1.lines, num, 4);
        }
        vbuf_str(2, 16, num, 4);
        p1.dirty_hud = 2;
    } else if (p1.dirty_hud == 2) {
        fmt_u16(p1.level, num, 2);
        vbuf_str(2, 19, num, 2);

        vbuf_str(2, 22, callout_str[p1.callout_id], 6);

        if (game_mode == GMODE_MARATHON || game_mode == GMODE_4WIDE ||
            game_mode == GMODE_MASTER || game_mode == GMODE_INVIS) {
            if (p1.combo > 0) {
                num[0] = 'x';
                fmt_u16((unsigned int)p1.combo, num + 1, 2);
                vbuf_str(23, 21, num, 3);
            } else {
                vbuf_str(22, 21, "     ", 5);
            }
        } else {
            fmt_time(clock_secs, num);
            vbuf_str(22, 21, num, 5);
        }
        if (rec.opt_zone && game_mode != GMODE_4WIDE) {
            if (EXT->zone_tmr > 0) {
                vbuf_str(22, 24, "ACTV!", 5);
            } else if (EXT->zone_meter >= 8) {
                vbuf_str(22, 24, "RDY! ", 5);
            } else {
                fmt_u16((unsigned int)EXT->zone_meter * 6u, num, 2);
                num[2] = '%'; num[3] = ' '; num[4] = ' ';
                vbuf_str(22, 24, num, 5);
            }
        }
        p1.dirty_hud = 3;
    } else if (p1.dirty_hud == 3) {
        queue_mini_piece(2, 7, p1.held);
        queue_mini_piece(23, 7, p1.bag[p1.bag_head]);
        p1.dirty_hud = 4;
    } else {
        queue_mini_piece(23, 11, p1.bag[(p1.bag_head + 1) & 15]);
        queue_mini_piece(23, 15, p1.bag[(p1.bag_head + 2) & 15]);
        p1.dirty_hud = 0;
    }
}

void flush_versus_garb(Player *p, unsigned char gx) {
    unsigned char col[H];
    unsigned char r, filled;
    if (!p->dirty_garb) return;
    if (vram_len > 40) return;

    filled = p->garb_total;
    if (filled > H) filled = H;
    for (r = 0; r < H; r++) {
        unsigned char from_bot = (unsigned char)(H - 1 - r);
        unsigned char is_f = (from_bot < filled) ? 1 : 0;
        if (r == 0) col[r] = is_f ? TILE_BAR_FT : TILE_BAR_ET;
        else if (r == H - 1) col[r] = is_f ? TILE_BAR_FB : TILE_BAR_EB;
        else col[r] = is_f ? TILE_BAR_FM : TILE_BAR_EM;
    }
    if (vbuf_vert(gx, VS_Y, col, H)) {
        p->dirty_garb = 0;
    }
}

void flush_versus_hud(void) {
    char num[6];
    if (vram_len > 0) return;
    if (p1.dirty_hud == 1) {
        queue_mini_piece(2, 2, p1.held);
        p1.dirty_hud = 2;
        return;
    }
    if (p1.dirty_hud == 2) {
        queue_mini_piece(8, 2, p1.bag[p1.bag_head]);
        p1.dirty_hud = 3;
        return;
    }
    if (p1.dirty_hud == 3) {
        fmt_u16(p1.lines, num, 3);
        vbuf_str(7, 27, num, 3);
        fmt_u16(wins1, num, 2);
        vbuf_str(15, 9, num, 2);
        p1.dirty_hud = 0;
        return;
    }
    if (p2.dirty_hud == 1) {
        queue_mini_piece(20, 2, p2.held);
        p2.dirty_hud = 2;
        return;
    }
    if (p2.dirty_hud == 2) {
        queue_mini_piece(26, 2, p2.bag[p2.bag_head]);
        p2.dirty_hud = 3;
        return;
    }
    if (p2.dirty_hud == 3) {
        fmt_u16(p2.lines, num, 3);
        vbuf_str(25, 27, num, 3);
        fmt_u16(wins2, num, 2);
        vbuf_str(15, 12, num, 2);
        p2.dirty_hud = 0;
    }
}

void draw_menu_nav_hints(unsigned char y1) {
    draw_sprite_banner(96, y1, "STA:PLAY", 0);
    draw_sprite_banner(96, (unsigned char)(y1 + 16), "SEL:MENU", 3);
}
