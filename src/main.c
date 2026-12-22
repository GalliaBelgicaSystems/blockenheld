/*
 * Blockenheld — NES port of Apotris (Kaartenheld Universe)
 * 1P Modes + Kaartenheld Gauntlet + Unified 2P-4P Multiplayer
 *
 * Based on Apotris (https://gitea.com/akouzoukos/apotris, https://apotris.com)
 * by akouzoukos and contributors.
 * Code & Apotris-derived CHR assets: GNU AGPL v3 (see ../LICENSE).
 * Vendored NESLIB (neslib.h / neslib.sinc / crt0.s): zlib.
 *
 * Modes (10 total):
 *   - 1P Solo: Marathon, 40L Sprint, 2M Ultra, Dig Mode, Cheese Dig,
 *              Master 20G, Invisible Phantom, 4-Wide REN Trainer
 *   - VS/Boss: Kaartenheld Dungeon Gauntlet (4-stage Boss Rush),
 *              Unified Multiplayer (2P-4P: P1-P4 HUMAN / CPU / OFF)
 *
 * Controls (Player 1 = Pad 1, Player 2 = Pad 2):
 *   Left / Right : Move (Apotris DAS=8, ARR=2)
 *   Down         : Soft Drop (Apotris SFR=2, +1 pt/row)
 *   Up           : Hard Drop (+2 pts/row)
 *   A            : Rotate Clockwise (SRS 5-point wall kicks)
 *   B            : Rotate Counter-Clockwise (SRS 5-point wall kicks)
 *   SELECT       : Hold / Swap tetromino
 *   START        : Pause / Confirm
 */

#include "game.h"
#include "apotris_port.h"

/* Row offset lookup table (exported non-static for 6502 fast_ghost_drop) */
const unsigned char row_off[H] = {
    0, 10, 20, 30, 40, 50, 60, 70, 80, 90,
    100, 110, 120, 130, 140, 150, 160, 170, 180, 190
};

/* Direct tile mapping LUT for cell value 0..8 (exported for 6502 fast_flush_row) */
const unsigned char cell_to_tile[9] = {
    TILE_WELL_GRID,
    TILE_BLK_BASE + 0, TILE_BLK_BASE + 1, TILE_BLK_BASE + 2, TILE_BLK_BASE + 3,
    TILE_BLK_BASE + 4, TILE_BLK_BASE + 5, TILE_BLK_BASE + 6,
    TILE_BLK_GARB
};

/* 6502 assembly fast helpers (defined in crt0.s) */
extern void __fastcall__ fast_oam4(void);
extern void __fastcall__ fast_ghost_drop(void);
extern void __fastcall__ fast_flush_row(void);
extern unsigned char __fastcall__ fast_collision(void);
extern unsigned char __fastcall__ fast_lock_and_scan(void);

#pragma bss-name(push, "ZEROPAGE")
#pragma data-name(push, "ZEROPAGE")
unsigned char oam_off;
unsigned char oam_id;
static unsigned char prev_oam_id;
unsigned char zp_fo_wx, zp_fo_wy, zp_fo_tile, zp_fo_pal, zp_fo_off;
signed char zp_fo_px, zp_fo_py;
unsigned char *zp_grid;
unsigned char *zp_dirty;
unsigned char zp_vhi, zp_vlo;
static Player *zp_p;
#pragma data-name(pop)
#pragma bss-name(pop)

unsigned char zp_clear_rows[4];

unsigned char vram_buf[VRAM_BUF_MAX];
unsigned char vram_len;

unsigned char cur_bank = 0;
unsigned char mode = MODE_SPLASH;
unsigned char prev_mode = MODE_SOLO;
unsigned char game_mode = GMODE_MARATHON;
unsigned char splash_timer = 0;
unsigned char menu_choice = 0;
unsigned char start_level = 1;
unsigned char bgm_choice = BGM_TYPE_A;
unsigned char bot_level = BOT_MED;
unsigned char pad1, pad2, old1, old2;
unsigned char frame_cnt;
unsigned char winner;
unsigned char solo_result;
unsigned char new_record;
unsigned char wins1, wins2;
unsigned char menu_dirty;
unsigned char countdown_tmr;
unsigned char clock_sub;
unsigned int  clock_secs;
unsigned char dig_left;

/* 16-bit xorshift PRNG with Apotris-style input entropy mixing */
static unsigned int rng_state = 0xACE1u;

/* ---------- MMC1 Bank Switching & Safe Audio Trampolines (Fixed Bank 3) ---------- */

void bank_switch(unsigned char b) {
    if (b != cur_bank) {
        cur_bank = b;
        mmc1_set_bank(b);
    }
}

void sfx_init(void) {
    unsigned char prev = cur_bank;
    bank_switch(0); sfx_init_b0(); bank_switch(prev);
}
void sfx_trigger(unsigned char id) {
    unsigned char prev = cur_bank;
    bank_switch(0); sfx_trigger_b0(id); bank_switch(prev);
}
void bgm_start(unsigned char track) {
    unsigned char prev = cur_bank;
    bank_switch(0); bgm_start_b0(track); bank_switch(prev);
}
/* Menu MUSIC choice (0 BATTLE, 1 OPENING, 2 OFF, 3 MIMIC, 4 BOSS, 5 CASINO, 6 TYPE A, 7 TYPE B, 8 TYPE C) -> BGM track.
 * Gauntlet overrides it: STG1/STG2 = battle, STG3 = Mimic (intro + loop), BOSS = boss theme. */
unsigned char gauntlet_bgm(void) {
    static const unsigned char tr[9] = {
        BGM_TYPE_A, BGM_TYPE_B, BGM_OFF, BGM_MIMIC_INTRO, BGM_BOSS, BGM_CASINO,
        BGM_BLKA, BGM_BLKB, BGM_BLKC
    };
    if (bgm_choice == 2) return BGM_OFF;
    if (game_mode == GMODE_GAUNTLET) {
        unsigned char st = (unsigned char)(EXT->gauntlet_stage & 3);
        if (st == 2) return BGM_MIMIC_INTRO;
        if (st == 3) return BGM_BOSS;
        return BGM_TYPE_A;
    }
    return tr[bgm_choice];
}
void bgm_pause(unsigned char paused) {
    unsigned char prev = cur_bank;
    bank_switch(0); bgm_pause_b0(paused); bank_switch(prev);
}
void bgm_stop(void) {
    unsigned char prev = cur_bank;
    bank_switch(0); bgm_stop_b0(); bank_switch(prev);
}
void bgm_set_fast(unsigned char fast) {
    unsigned char prev = cur_bank;
    bank_switch(0); bgm_set_fast_b0(fast); bank_switch(prev);
}
void sfx_update(void) {
    unsigned char prev = cur_bank;
    bank_switch(0); sfx_update_b0(); bank_switch(prev);
}

Player *const fp_ptrs[4] = {
    (Player *)(0x6100u + 0u * sizeof(Player)),
    (Player *)(0x6100u + 1u * sizeof(Player)),
    (Player *)(0x6100u + 2u * sizeof(Player)),
    (Player *)(0x6100u + 3u * sizeof(Player))
};
BotState *const bot_ptrs[4] = {
    (BotState *)(0x6600u + 0u * sizeof(BotState)),
    (BotState *)(0x6600u + 1u * sizeof(BotState)),
    (BotState *)(0x6600u + 2u * sizeof(BotState)),
    (BotState *)(0x6600u + 3u * sizeof(BotState))
};

/* Verified 28-state packed 4x4 OAM table for fast_qpiece_oam in crt0.s (Fixed Bank 3) */
const unsigned char qspr_tbl[28 * 6] = {
    /* 0..3: I */
     0, 4,0x03,  8, 4,0x03,   8, 0,0x05,  8, 8,0x05,   0, 8,0x03,  8, 8,0x03,   4, 0,0x05,  4, 8,0x05,
    /* 4..7: J */
     0, 0,0x0D,  8, 0,0x04,   4, 0,0x07,  4, 8,0x01,   0, 4,0x03,  8, 4,0x05,   0, 0,0x0A,  0, 8,0x03,
    /* 8..11: L */
     0, 0,0x0C,  8, 0,0x05,   4, 0,0x05,  4, 8,0x03,   0, 4,0x07,  8, 4,0x01,   0, 0,0x0B,  0, 8,0x02,
    /* 12..15: O */
     4, 0,0x0F,  4, 0,0x00,   4, 0,0x0F,  4, 0,0x00,   4, 0,0x0F,  4, 0,0x00,   4, 0,0x0F,  4, 0,0x00,
    /* 16..19: S */
     0, 0,0x0E,  8, 0,0x01,   4, 0,0x0D,  4, 8,0x02,   0, 4,0x0E,  8, 4,0x01,   0, 0,0x0D,  0, 8,0x02,
    /* 20..23: T */
     0, 0,0x0E,  8, 0,0x04,   4, 0,0x0D,  4, 8,0x01,   0, 4,0x0B,  8, 4,0x01,   0, 0,0x0E,  0, 8,0x02,
    /* 24..27: Z */
     0, 0,0x0B,  8, 0,0x04,   4, 0,0x0E,  4, 8,0x01,   0, 4,0x0B,  8, 4,0x04,   0, 0,0x0E,  0, 8,0x01
};

/* Studio boot splash palette: White bg, Red bracket, Blue bracket, Black text */
const unsigned char palette_splash[16] = {
    0x30, 0x16, 0x12, 0x0F,
    0x30, 0x16, 0x12, 0x0F,
    0x30, 0x16, 0x12, 0x0F,
    0x30, 0x16, 0x12, 0x0F
};

/* 4 Kaartenheld Biome Palettes (Parchment, Forest, Castle, Dungeon — 16 B each!) */
const unsigned char palette_themes[4][16] = {
    /* 0: PARCHMNT — warm parchment cream, espresso/wood/gold, crimson, obsidian + wood/card-gold well */
    { 0x37, 0x07, 0x17, 0x27,  0x37, 0x06, 0x16, 0x27,  0x37, 0x0F, 0x17, 0x27,  0x37, 0x0A, 0x1A, 0x27 },
    /* 1: FOREST   — pale moss leaf, wood/gold, fire crimson, obsidian + forest/leaf-green well */
    { 0x3A, 0x07, 0x17, 0x27,  0x3A, 0x06, 0x16, 0x27,  0x3A, 0x0F, 0x0A, 0x2A,  0x3A, 0x0A, 0x1A, 0x28 },
    /* 2: CASTLE   — castle stone light, charcoal/stone/gold, royal curtain, obsidian + mage/water-blue well */
    { 0x30, 0x0F, 0x00, 0x27,  0x30, 0x06, 0x16, 0x27,  0x30, 0x0F, 0x12, 0x21,  0x30, 0x02, 0x12, 0x27 },
    /* 3: DUNGEON  — dark underground obsidian, bone ivory ink, wood/gold, underground bronze/gold well */
    { 0x0F, 0x37, 0x17, 0x27,  0x0F, 0x26, 0x16, 0x27,  0x0F, 0x0F, 0x07, 0x27,  0x0F, 0x2A, 0x1A, 0x38 }
};

/* Sprite Palettes tuned directly to Kaartenheld palette.txt Red / Blue / Green / Gold / Purple */
const unsigned char palette_spr[16] = {
    0x37, 0x12, 0x21, 0x30,
    0x37, 0x17, 0x27, 0x38,
    0x37, 0x14, 0x1A, 0x30,
    0x37, 0x06, 0x16, 0x30
};

const char callout_str[11][7] = {
    "      ",
    "DOUBLE",
    "TRIPLE",
    "QUAD! ",
    "T-SPIN",
    "T-MINI",
    "B2B!! ",
    "P.CLR!",
    "SPIN! ",
    "ZONE!!",
    "OCTO!!"
};

const char gmode_names[GMODE_COUNT][11] = {
    "MARATHON  ",
    "40L SPRINT",
    "2M ULTRA  ",
    "DIG MODE  ",
    "CHEESE DIG",
    "MASTER 20G",
    "INVISIBLE ",
    "4-WIDE REN",
    "GAUNTLET  ",
    "MULTIPLAY "
};

const char solo_headers[8][19] = {
    "BLOCKENHELD - SOLO",
    "40-LINE SPRINT    ",
    "2-MINUTE ULTRA    ",
    "DIG GARBAGE MODE  ",
    "ENDLESS CHEESE DIG",
    "MASTER 20G MODE   ",
    "INVISIBLE PHANTOM ",
    "4-WIDE COMBO TRAIN"
};

const char bgm_names[9][8] = {
    "BATTLE ",
    "OPENING",
    "OFF    ",
    "MIMIC  ",
    "BOSS   ",
    "CASINO ",
    "TYPE A ",
    "TYPE B ",
    "TYPE C "
};

const char bot_names[3][5] = {
    "EASY",
    "MED ",
    "HARD"
};

const char theme_names[4][9] = {
    "PARCHMNT",
    "FOREST  ",
    "CASTLE  ",
    "DUNGEON "
};

/* Kaartenheld Dungeon Gauntlet: 4 monsters (Slime -> Kobold -> Mimic -> Boss) */
const char boss_tag[4][4] = { "SLM", "KOB", "MIM", "BOS" };
const char boss_stage_lbl[4][5] = { "STG1", "STG2", "STG3", "BOSS" };
const unsigned char boss_ai[4]    = { 0, 1, 1, 2 };
const unsigned char boss_delay[4] = { 70, 55, 40, 30 };
const unsigned char boss_messy[4] = { 0, 0, 1, 1 };
const unsigned char set_goals[3]  = { 1, 3, 5 };

/* ---------- Nametable & Attribute Helpers ---------- */

const unsigned char nt_row_hi[30] = {
    0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,
    0x21,0x21,0x21,0x21,0x21,0x21,0x21,0x21,
    0x22,0x22,0x22,0x22,0x22,0x22,0x22,0x22,
    0x23,0x23,0x23,0x23,0x23,0x23
};
const unsigned char nt_row_lo[30] = {
    0x00,0x20,0x40,0x60,0x80,0xA0,0xC0,0xE0,
    0x00,0x20,0x40,0x60,0x80,0xA0,0xC0,0xE0,
    0x00,0x20,0x40,0x60,0x80,0xA0,0xC0,0xE0,
    0x00,0x20,0x40,0x60,0x80,0xA0
};

unsigned int nt_addr(unsigned char x, unsigned char y) {
    return (((unsigned int)nt_row_hi[y]) << 8) | (unsigned int)(unsigned char)(nt_row_lo[y] | x);
}

void attr_clear(unsigned char pal) {
    unsigned char v = (unsigned char)(pal | (pal << 2) | (pal << 4) | (pal << 6));
    memset(attr_buf, v, 64);
}

void attr_set_quad(unsigned char tx, unsigned char ty, unsigned char pal) {
    unsigned char qx = (unsigned char)(tx >> 1);
    unsigned char qy = (unsigned char)(ty >> 1);
    unsigned char idx = (unsigned char)(((qy >> 1) << 3) | (qx >> 1));
    unsigned char sh = (unsigned char)(((qy & 1) << 2) | ((qx & 1) << 1));
    unsigned char mask = (unsigned char)(~(3u << sh));
    if (idx < 64) {
        attr_buf[idx] = (unsigned char)((attr_buf[idx] & mask) | ((pal & 3u) << sh));
    }
}

void attr_rect(unsigned char x, unsigned char y, unsigned char w, unsigned char h, unsigned char pal) {
    unsigned char tx, ty;
    for (ty = y; ty < (unsigned char)(y + h); ty += 2) {
        for (tx = x; tx < (unsigned char)(x + w); tx += 2) {
            attr_set_quad(tx, ty, pal);
        }
    }
}

void attr_flush_off(void) {
    vram_adr(0x23C0);
    vram_write(attr_buf, 64);
}

void put_off(unsigned char x, unsigned char y, unsigned char tile) {
    vram_adr(nt_addr(x, y));
    vram_put(tile);
}

void text_off(unsigned char x, unsigned char y, const char *s) {
    vram_adr(nt_addr(x, y));
    while (*s) vram_put((unsigned char)*s++);
}

void draw_attr_list(const unsigned char *p) {
    while (*p != 0xFF) {
        attr_rect(p[0], p[1], p[2], p[3], p[4]);
        p += 5;
    }
    attr_flush_off();
}

void draw_text_list(const char *s) {
    const unsigned char *p = (const unsigned char *)s;
    while (*p != 0xFF) {
        unsigned char x = *p++;
        unsigned char y = *p++;
        text_off(x, y, (const char *)p);
        while (*p++) {}
    }
}

/* ---------- VBlank VRAM Buffer Helpers (Flicker-Free) ---------- */

void vbuf_reset(void) {
    vram_len = 0;
    vram_buf[0] = NT_UPD_EOF;
}

void vbuf_commit(void) {
    vram_buf[vram_len] = NT_UPD_EOF;
    set_vram_update(vram_buf);
}

unsigned char vbuf_horz(unsigned char x, unsigned char y, const unsigned char *data, unsigned char len) {
    unsigned char i;
    unsigned char *dst;
    if ((unsigned char)(vram_len + 3 + len) >= (VRAM_BUF_MAX - 1)) return 0;
    dst = &vram_buf[vram_len];
    *dst++ = (unsigned char)(nt_row_hi[y] | NT_UPD_HORZ);
    *dst++ = (unsigned char)(nt_row_lo[y] | x);
    *dst++ = len;
    for (i = 0; i < len; i++) {
        *dst++ = data[i];
    }
    vram_len = (unsigned char)(vram_len + 3 + len);
    return 1;
}

unsigned char vbuf_str(unsigned char x, unsigned char y, const char *s, unsigned char len) {
    return vbuf_horz(x, y, (const unsigned char *)s, len);
}

unsigned char vbuf_vert(unsigned char x, unsigned char y, const unsigned char *data, unsigned char len) {
    unsigned char i;
    unsigned char *dst;
    if ((unsigned char)(vram_len + 3 + len) >= (VRAM_BUF_MAX - 1)) return 0;
    dst = &vram_buf[vram_len];
    *dst++ = (unsigned char)(nt_row_hi[y] | NT_UPD_VERT);
    *dst++ = (unsigned char)(nt_row_lo[y] | x);
    *dst++ = len;
    for (i = 0; i < len; i++) {
        *dst++ = data[i];
    }
    vram_len = (unsigned char)(vram_len + 3 + len);
    return 1;
}

void mark_all_rows_dirty(Player *p) {
    memset(p->dirty_row, 1, H);
    p->any_dirty = 1;
}

/* Fast subtraction-based decimal formatting (no 6502 software /10 or %10!) */
static const unsigned long pow10_u32[6] = {
    100000ul, 10000ul, 1000ul, 100ul, 10ul, 1ul
};
static const unsigned int pow10_u16[4] = {
    1000u, 100u, 10u, 1u
};

void fmt_u32(unsigned long val, char *out, unsigned char digits) {
    unsigned char i, d, start = (unsigned char)(6 - digits);
    unsigned long p;
    for (i = 0; i < digits; i++) {
        p = pow10_u32[start + i];
        d = 0;
        while (val >= p) {
            val -= p;
            d++;
        }
        out[i] = (char)('0' + d);
    }
}

void fmt_u16(unsigned int val, char *out, unsigned char digits) {
    unsigned char i, d, start = (unsigned char)(4 - digits);
    unsigned int p;
    for (i = 0; i < digits; i++) {
        p = pow10_u16[start + i];
        d = 0;
        while (val >= p) {
            val -= p;
            d++;
        }
        out[i] = (char)('0' + d);
    }
}

void fmt_time(unsigned int total_secs, char *out) {
    unsigned char mins = 0;
    while (total_secs >= 60u && mins < 99) {
        total_secs -= 60u;
        mins++;
    }
    fmt_u16(mins, out, 2);
    out[2] = ':';
    fmt_u16(total_secs, out + 3, 2);
}

/* Bank 2 Core Engine & SRAM Records trampolines (Fixed Bank 3 -> Bank 2) */
static void rec_save_sram(void) { unsigned char p = cur_bank; bank_switch(2); rec_save_sram_b2(); bank_switch(p); }
static void rec_reset_all(void) { unsigned char p = cur_bank; bank_switch(2); rec_reset_all_b2(); bank_switch(p); }
static void rec_load_sram(void) { unsigned char p = cur_bank; bank_switch(2); rec_load_sram_b2(); bank_switch(p); }
static void rec_record_finish(void) { unsigned char p = cur_bank; bank_switch(2); rec_record_finish_b2(); bank_switch(p); }
static void zone_release(void) { unsigned char p = cur_bank; bank_switch(2); zone_release_b2(); bank_switch(p); }
void init_player(Player *p, unsigned char lvl) { unsigned char b = cur_bank; bank_switch(2); init_player_b2(p, lvl); bank_switch(b); }
void queue_garbage(Player *target, unsigned char amt) { unsigned char b = cur_bank; bank_switch(2); queue_garbage_b2(target, amt); bank_switch(b); }
void update_player(Player *p, unsigned char pad, unsigned char old, unsigned char player_no) { unsigned char b = cur_bank; bank_switch(2); update_player_b2(p, pad, old, player_no); bank_switch(b); }

/* ---------- PRNG & 7-Bag Queue (Apotris BAG_7) ---------- */

void seed_entropy(unsigned char input) {
    rng_state ^= ((unsigned int)input << 8) ^ (unsigned int)frame_cnt ^ 0x5A3Cu;
    if (rng_state == 0) rng_state = 0xACE1u;
}

/* Fast multiply-free PRNG returning 0..n-1 (n <= 24) */
unsigned char rnd8(unsigned char n) {
    unsigned char lo;
    unsigned int x = rng_state;
    if (x == 0) x = 0xACE1u;
    x ^= x << 7;
    x ^= x >> 9;
    x ^= x << 8;
    rng_state = x;
    lo = (unsigned char)(x & 0x1Fu);
    while (lo >= n) lo = (unsigned char)(lo - n);
    return lo;
}

void append_bag(Player *p) {
    unsigned char tmp[7];
    unsigned char i, j, t, idx;
    for (i = 0; i < 7; i++) tmp[i] = i;
    for (i = 6; i > 0; i--) {
        j = rnd8((unsigned char)(i + 1));
        t = tmp[i]; tmp[i] = tmp[j]; tmp[j] = t;
    }
    idx = (unsigned char)((p->bag_head + p->bag_count) & 15);
    for (i = 0; i < 7; i++) {
        p->bag[idx] = tmp[i];
        idx = (unsigned char)((idx + 1) & 15);
    }
    p->bag_count = (unsigned char)(p->bag_count + 7);
}

/* ---------- Ultra-Fast 6502 Collision & Ghost Cache ---------- */

unsigned char collision(Player *p, signed char px, signed char py, unsigned char rot) {
    zp_fo_off = SH_OFF(p->type, rot);
    zp_grid = p->grid;
    zp_fo_px = px;
    zp_fo_py = py;
    return fast_collision();
}

/* Bank 1 Bot trampolines (keeps Bank 3 small!) */
static void bot_reset(void) {
    unsigned char prev = cur_bank;
    bank_switch(1); bot_reset_b1(); bank_switch(prev);
}
static unsigned char bot_get_pad_slot(unsigned char idx, Player *p) {
    unsigned char res;
    unsigned char prev = cur_bank;
    bank_switch(1); res = bot_get_pad_slot_b1(idx, p); bank_switch(prev);
    return res;
}
static unsigned char bot_get_pad(Player *p) {
    return bot_get_pad_slot(1, p);
}


/* ---------- Live Incremental VBlank Rendering (1P/2P) ---------- */

/* Flush dirty well rows via 6502 fast_flush_row (~316 cycles/row!) */
static void flush_dirty_rows(Player *p, unsigned char wx, unsigned char wy, unsigned char max_rows) {
    unsigned char r, x, c, ny, sent = 0, still_dirty = 0;
    unsigned char *dst;

    if (!p->any_dirty) return;

    for (r = 0; r < H; r++) {
        if (!p->dirty_row[r]) continue;
        if (sent >= max_rows || (unsigned char)(vram_len + 13) >= (VRAM_BUF_MAX - 1)) {
            still_dirty = 1;
            break;
        }

        ny = (unsigned char)(wy + r);
        zp_vhi = (unsigned char)(nt_row_hi[ny] | NT_UPD_HORZ);
        zp_vlo = (unsigned char)(nt_row_lo[ny] | wx);

        c = 0;
        if (p->clear_timer > 0) {
            for (x = 0; x < p->clear_cnt; x++) {
                if (p->clear_rows[x] == r) { c = 1; break; }
            }
        }

        if (c) {
            unsigned char ft = (p->clear_timer & 2) ? TILE_CLEAR_FL : TILE_BLANK;
            dst = &vram_buf[vram_len];
            *dst++ = zp_vhi;
            *dst++ = zp_vlo;
            *dst++ = W;
            for (x = 0; x < W; x++) *dst++ = ft;
            vram_len = (unsigned char)(vram_len + 13);
            still_dirty = 1;
        } else if (mode == MODE_SOLO && game_mode == GMODE_INVIS && p->clear_timer == 0) {
            dst = &vram_buf[vram_len];
            *dst++ = zp_vhi;
            *dst++ = zp_vlo;
            *dst++ = W;
            for (x = 0; x < W; x++) *dst++ = TILE_WELL_GRID;
            vram_len = (unsigned char)(vram_len + 13);
            p->dirty_row[r] = 0;
        } else {
            zp_grid = &p->grid[row_off[r]];
            if (p->over) {
                for (x = 0; x < W; x++) {
                    if (zp_grid[x] != EMPTY) zp_grid[x] = GARBAGE;
                }
            }
            fast_flush_row();
            p->dirty_row[r] = 0;
        }
        sent++;
    }
    if (!still_dirty) p->any_dirty = 0;
}

/* ---------- Ultra-Fast 6502 Assembly OAM Sprite Drawing (~300 cycles/player!) ---------- */

static void draw_player_sprites(Player *p, unsigned char wx, unsigned char wy) {
    unsigned char t;

    zp_p = p;
    if (zp_p->over || zp_p->clear_timer > 0) return;

    t = zp_p->type;
    zp_fo_wx = wx;
    zp_fo_wy = wy;
    zp_fo_px = zp_p->x;
    zp_fo_py = zp_p->y;
    zp_fo_off = SH_OFF(t, zp_p->rot);
    zp_fo_tile = (zp_p->lock_timer > 18 && (zp_p->lock_timer & 4)) ? TILE_SPR_FLASH : piece_spr_tile[t];
    zp_fo_pal = piece_spr_pal[t];
    fast_oam4();

    if (rec.opt_ghost && zp_p->ghost_y > zp_p->y) {
        zp_fo_py = zp_p->ghost_y;
        zp_fo_tile = TILE_SPR_GHOST;
        zp_fo_pal = 1;
        fast_oam4();
    }
}

void draw_sprite_banner(unsigned char sx, unsigned char sy, const char *s, unsigned char pal) {
    zp_grid = (unsigned char *)s;
    zp_fo_wx = sx;
    zp_fo_wy = sy;
    zp_fo_pal = pal;
    zp_fo_off = 0;
    while (zp_grid[zp_fo_off]) {
        zp_fo_tile = zp_grid[zp_fo_off];
        if (zp_fo_tile != ' ') {
            OAM_MEM[oam_id]     = zp_fo_wy;
            OAM_MEM[oam_id + 1] = zp_fo_tile;
            OAM_MEM[oam_id + 2] = zp_fo_pal;
            OAM_MEM[oam_id + 3] = zp_fo_wx;
            oam_id = (unsigned char)(oam_id + 4);
        }
        zp_fo_wx = (unsigned char)(zp_fo_wx + 8);
        zp_fo_off++;
    }
}

static void step_active_players(void) {
    unsigned char p1_seq = fp_ptrs[0]->piece_seq;
    unsigned char p2_seq = fp_ptrs[1]->piece_seq;
    unsigned char p1_in = pad1, p1_old = old1;
    unsigned char p2_in = pad2, p2_old = old2;
    unsigned char cpu1 = 0, cpu2 = 0;

    if (mode == MODE_VERSUS) {
        if (game_mode == GMODE_MULTI) {
            if (EXT->fp_slot[EXT->mp_2p_idx[0]] == SLOT_CPU) cpu1 = 1;
            if (EXT->fp_slot[EXT->mp_2p_idx[1]] == SLOT_CPU) cpu2 = 1;
        } else {
            cpu2 = 1; /* GMODE_GAUNTLET */
        }
    }

    if (cpu1) {
        if (fp_ptrs[0]->bag_count <= 7 || fp_ptrs[1]->bag_count <= 7 || (cpu2 && (frame_cnt & 1))) {
            p1_in = 0;
        } else {
            p1_in = bot_get_pad_slot(0, fp_ptrs[0]);
        }
        p1_old = 0;
    }
    update_player(fp_ptrs[0], p1_in, p1_old, 1);

    if (mode == MODE_VERSUS) {
        if (cpu2) {
            /* Never stack bot AI with P1 lock, dual-CPU think, or idle bag refill */
            if (fp_ptrs[0]->piece_seq != p1_seq || fp_ptrs[0]->bag_count <= 7 ||
                fp_ptrs[1]->bag_count <= 7 || (cpu1 && !(frame_cnt & 1))) {
                p2_in = 0;
            } else {
                p2_in = bot_get_pad(fp_ptrs[1]);
            }
            p2_old = 0;
        }
        update_player(fp_ptrs[1], p2_in, p2_old, 2);
    }

    /* If a player just spawned/locked this frame, defer VRAM row flush 1 frame
     * so lock + spawn + row flush never stack on the same VBlank! */
    if (fp_ptrs[0]->piece_seq != p1_seq || fp_ptrs[1]->piece_seq != p2_seq) {
        vram_len = 1; /* skip row/HUD flush this frame only (reset below!) */
    }
}

/* ---------- Mode Transitions ---------- */

void start_game(void) {
    unsigned char prev_b = cur_bank;
    unsigned char is_vs = (game_mode >= GMODE_GAUNTLET) ? 1 : 0;
    seed_entropy((unsigned char)(pad1 ^ frame_cnt));
    solo_result = 0;
    clock_sub = 0;
    clock_secs = (game_mode == GMODE_ULTRA) ? ULTRA_SECS : 0u;
    countdown_tmr = COUNTDOWN_START;
    EXT->shake_tmr = 0;
    EXT->danger = 0;
    EXT->zone_meter = 0;
    EXT->zone_tmr = 0;
    EXT->zone_lines = 0;
    EXT->run_frames = 0;
    EXT->p1_pieces = 0;
    EXT->pps10 = 0;
    EXT->best_combo = 0;
    if (EXT->match_over) {
        EXT->match_over = 0;
        wins1 = 0;
        wins2 = 0;
        EXT->gauntlet_stage = 0;
    }
    if (game_mode == GMODE_GAUNTLET) {
        bot_level = boss_ai[EXT->gauntlet_stage & 3];
    } else if (game_mode == GMODE_MULTI) {
        bot_level = EXT->fp_bot_lvl;
    }
    bgm_stop();
    bgm_set_fast(0);
    bot_reset();

    init_player(&p1, start_level);
    init_player(&p2, start_level);
    bank_switch(0);
    if (is_vs) {
        mode = MODE_VERSUS;
        prev_mode = MODE_VERSUS;
        setup_versus_screen();
    } else {
        mode = MODE_SOLO;
        prev_mode = MODE_SOLO;
        setup_solo_screen();
    }
    bank_switch(prev_b);
}

unsigned char step_wrap(unsigned char v, unsigned char maxv, unsigned char right) {
    if (right) return (v >= maxv) ? 0 : (unsigned char)(v + 1);
    return (v == 0) ? maxv : (unsigned char)(v - 1);
}

void go_menu_sfx(void) {
    unsigned char prev = cur_bank;
    mode = MODE_MENU;
    bank_switch(0);
    setup_menu_screen();
    sfx_trigger_b0(SFX_ACCEPT);
    bank_switch(prev);
}

void update_border_pal(void) {
    unsigned char c2 = ((rec.opt_theme & 3) == 2) ? 0x00 : 0x17;
    unsigned char c3 = 0x27;
    if (EXT->zone_tmr != 0) {
        if (frame_cnt & ((EXT->zone_tmr < 45) ? 2 : 4)) {
            c2 = 0x38; c3 = 0x30;
        } else {
            c2 = 0x27; c3 = 0x38;
        }
    } else if (EXT->danger && (frame_cnt & 8)) {
        c2 = 0x16;
    }
    pal_col(2, c2);
    pal_col(3, c3);
}

/* ---------- Main Entry Point ---------- */

void main(void) {
    bank_bg(0);
    bank_spr(1);
    pal_bg(palette_bg);
    pal_spr(palette_spr);
    sfx_init();

    wins1 = 0;
    wins2 = 0;
    memset(EXT, 0, sizeof(ExtState));
    rec_load_sram();
    pal_bg(palette_bg);
    mode = MODE_SPLASH;
    bank_switch(0);
    setup_splash_screen();

    while (1) {
        ppu_wait_nmi();
        frame_cnt++;
        /* Hardware PPU Y-scroll impact shake (zero CPU cost!) */
        if (EXT->shake_tmr > 0) {
            EXT->shake_tmr--;
            scroll(0, (EXT->shake_tmr & 1) ? 2 : 0);
        } else {
            scroll(0, 0);
        }
        /* Well border FX: fast golden glow/blink in Zone, or crimson pulse in Danger */
        if (mode == MODE_SOLO || mode == MODE_VERSUS) {
            update_border_pal();
        }
        sfx_update();

        set_vram_update(NULL);
        vbuf_reset();
        oam_id = 0;

        if (mode != MODE_4P) {
            if (mode == MODE_VERSUS && game_mode == GMODE_MULTI) {
                unsigned char pi;
                for (pi = 0; pi < 4; pi++) EXT->fp_olds[pi] = EXT->fp_pads[pi];
                pad_poll4(EXT->fp_pads);
                pad1 = EXT->fp_pads[EXT->mp_2p_idx[0]];
                pad2 = EXT->fp_pads[EXT->mp_2p_idx[1]];
            } else {
                pad1 = pad_poll(0);
                pad2 = pad_poll(1);
            }
        }

        if (mode == MODE_SPLASH) {
            unsigned char pr1 = (unsigned char)(pad1 & (unsigned char)~old1);
            unsigned char pr2 = (unsigned char)(pad2 & (unsigned char)~old2);
            splash_timer++;

            if (splash_timer <= 16) {
                pal_bright((unsigned char)(splash_timer >> 2));
                if (splash_timer == 16) sfx_trigger(SFX_BOOT);
            } else if (splash_timer >= (SPLASH_FRAMES - 16)) {
                unsigned char rem = (unsigned char)(SPLASH_FRAMES - splash_timer);
                pal_bright((unsigned char)(rem >> 2));
            } else {
                pal_bright(4);
            }

            if (splash_timer >= SPLASH_FRAMES ||
                (splash_timer > 12 && ((pr1 & (PAD_START | PAD_A)) || (pr2 & (PAD_START | PAD_A))))) {
                mode = MODE_MENU;
                bank_switch(0);
                setup_menu_screen();
                bgm_start(BGM_TITLE);
            }
        } else if (mode == MODE_MENU) {
            unsigned char pr1 = (unsigned char)(pad1 & (unsigned char)~old1);
            if (pr1 & (PAD_UP | PAD_DOWN)) {
                menu_choice = step_wrap(menu_choice, 7, (pr1 & PAD_DOWN) ? 1 : 0);
                menu_dirty = 1;
                sfx_trigger(SFX_MENU);
            } else if ((pr1 & (PAD_LEFT | PAD_RIGHT)) && menu_choice < 3) {
                unsigned char right = (pr1 & PAD_RIGHT) ? 1 : 0;
                if (menu_choice == 0) {
                    game_mode = step_wrap(game_mode, GMODE_COUNT - 1, right);
                    wins1 = 0; wins2 = 0;
                    EXT->gauntlet_stage = 0;
                    EXT->match_over = 0;
                } else if (menu_choice == 1) {
                    if (game_mode == GMODE_GAUNTLET) EXT->gauntlet_stage = step_wrap(EXT->gauntlet_stage, 3, right);
                    else if (game_mode != GMODE_MULTI) start_level = (unsigned char)(1 + step_wrap((unsigned char)(start_level - 1), 14, right));
                } else {
                    bgm_choice = step_wrap(bgm_choice, 8, right);
                }
                menu_dirty = 1;
                sfx_trigger(SFX_MENU);
            } else if (pr1 & (PAD_START | PAD_A)) {
                if (menu_choice < 4) {
                    if (game_mode == GMODE_MULTI) {
                        mode = MODE_4P_SETUP;
                        bank_switch(1);
                        setup_4p_setup_b1();
                    } else {
                        start_game();
                    }
                } else {
                    EXT->opt_sel = 0;
                    bank_switch(0);
                    if (menu_choice == 4)      { mode = MODE_OPTIONS; setup_options_screen(); }
                    else if (menu_choice == 5) { mode = MODE_MANUAL;  setup_manual_screen(); }
                    else if (menu_choice == 6) { mode = MODE_SCORES;  setup_scores_screen(); }
                    else                       { mode = MODE_CREDITS; setup_credits_screen(); }
                }
                sfx_trigger(SFX_ACCEPT);
            }
            if (mode == MODE_MENU) {
                bank_switch(0);
                update_menu_vbuf();
            }
        } else if (mode == MODE_4P_SETUP) {
            bank_switch(1);
            step_4p_setup_b1();
        } else if (mode == MODE_4P) {
            bank_switch(1);
            step_4p_game_b1();
        } else if (mode == MODE_MANUAL) {
            unsigned char pr1 = (unsigned char)(pad1 & (unsigned char)~old1);
            if (pr1 & (PAD_LEFT | PAD_RIGHT | PAD_A)) {
                EXT->opt_sel = step_wrap(EXT->opt_sel, 5, (pr1 & PAD_LEFT) ? 0 : 1);
                bank_switch(0);
                setup_manual_screen();
                sfx_trigger(SFX_MENU);
            } else if (pr1 & (PAD_START | PAD_B | PAD_SELECT)) {
                go_menu_sfx();
            }
        } else if (mode == MODE_OPTIONS) {
            unsigned char pr1 = (unsigned char)(pad1 & (unsigned char)~old1);
            if (pr1 & (PAD_UP | PAD_DOWN)) {
                EXT->opt_sel = step_wrap(EXT->opt_sel, 7, (pr1 & PAD_DOWN) ? 1 : 0);
                EXT->opt_dirty = 1;
                sfx_trigger(SFX_MENU);
            } else if (pr1 & (PAD_LEFT | PAD_RIGHT)) {
                unsigned char r = (pr1 & PAD_RIGHT) ? 1 : 0;
                switch (EXT->opt_sel) {
                    case 0:
                        rec.opt_theme = step_wrap(rec.opt_theme, 3, r);
                        pal_bg(palette_bg);
                        break;
                    case 1:
                        rec.opt_das = (unsigned char)(6 + step_wrap((unsigned char)(rec.opt_das - 6), 6, r));
                        break;
                    case 2:
                        rec.opt_arr = (unsigned char)(1 + step_wrap((unsigned char)(rec.opt_arr - 1), 2, r));
                        break;
                    case 3: rec.opt_ghost   ^= 1; break;
                    case 4: rec.opt_allspin ^= 1; break;
                    case 5: rec.opt_zone    ^= 1; break;
                    case 6: rec.opt_sets = step_wrap(rec.opt_sets, 2, r); break;
                    case 7: rec.opt_hdcp = step_wrap(rec.opt_hdcp, 6, r); break;
                }
                rec_save_sram();
                EXT->opt_dirty = 1;
                sfx_trigger(SFX_MENU);
            } else if (pr1 & (PAD_START | PAD_B | PAD_A)) {
                go_menu_sfx();
            }
            if (mode == MODE_OPTIONS) {
                bank_switch(0);
                update_options_vbuf();
            }
        } else if (mode == MODE_SCORES) {
            unsigned char pr1 = (unsigned char)(pad1 & (unsigned char)~old1);
            if ((pad1 & PAD_SELECT) && (pr1 & PAD_B)) {
                rec_reset_all();
                bank_switch(0);
                setup_scores_screen();
                sfx_trigger(SFX_ACCEPT);
            } else if (pr1 & (PAD_START | PAD_A | PAD_B)) {
                go_menu_sfx();
            }
        } else if (mode == MODE_CREDITS) {
            unsigned char pr1 = (unsigned char)(pad1 & (unsigned char)~old1);
            unsigned char pr2 = (unsigned char)(pad2 & (unsigned char)~old2);
            if ((pr1 & (PAD_START | PAD_A | PAD_B | PAD_SELECT)) ||
                (pr2 & (PAD_START | PAD_A | PAD_B | PAD_SELECT))) {
                go_menu_sfx();
            }
        } else if (mode == MODE_SOLO || mode == MODE_VERSUS) {
            unsigned char pr1 = (unsigned char)(pad1 & (unsigned char)~old1);
            unsigned char pr2 = (unsigned char)(pad2 & (unsigned char)~old2);
            unsigned char pr0 = (mode == MODE_VERSUS && game_mode == GMODE_MULTI)
                              ? (unsigned char)(EXT->fp_pads[0] & (unsigned char)~EXT->fp_olds[0])
                              : pr1;
            unsigned char p0_cur = (mode == MODE_VERSUS && game_mode == GMODE_MULTI) ? EXT->fp_pads[0] : pad1;

            if (countdown_tmr > 0) {
                if (countdown_tmr == 75 || countdown_tmr == 55 || countdown_tmr == 35) {
                    sfx_trigger(SFX_COUNT);
                } else if (countdown_tmr == 15) {
                    sfx_trigger(SFX_GO);
                    bgm_start(gauntlet_bgm());
                }
                countdown_tmr--;
            } else if ((p0_cur & PAD_SELECT) && (pr0 & PAD_START)) {
                /* Instant Quick-Restart (SELECT + START) */
                start_game();
                sfx_trigger(SFX_MENU);
                continue;
            } else if ((pr0 & PAD_START) || (pr1 & PAD_START) ||
                       (game_mode == GMODE_MULTI && (pr2 & PAD_START))) {
                prev_mode = mode;
                mode = MODE_PAUSE;
                bgm_pause(1);
                sfx_trigger(SFX_MENU);
            } else {
                if (EXT->run_frames < 0xFFFFFFFFUL) EXT->run_frames++;

                /* Active Zone countdown in Solo */
                if (mode == MODE_SOLO && EXT->zone_tmr > 0) {
                    EXT->zone_tmr--;
                    if (EXT->zone_tmr == 0) {
                        zone_release();
                    }
                }

                /* Solo timer for Sprint / Ultra / Dig / Cheese */
                if (mode == MODE_SOLO && (game_mode == GMODE_SPRINT || game_mode == GMODE_ULTRA ||
                                          game_mode == GMODE_DIG || game_mode == GMODE_CHEESE)) {
                    clock_sub++;
                    if (clock_sub >= 60) {
                        clock_sub = 0;
                        if (game_mode == GMODE_ULTRA) {
                            if (clock_secs > 0) clock_secs--;
                            p1.dirty_hud = 1;
                            if (clock_secs == 0) {
                                solo_result = 2; /* TIME UP! */
                                p1.over = 1;
                            }
                        } else {
                            if (clock_secs < 5999u) clock_secs++;
                            p1.dirty_hud = 1;
                        }
                    }
                }

                step_active_players();

                if (p1.over || (mode == MODE_VERSUS && p2.over)) {
                    prev_mode = mode;
                    bgm_stop();
                    bgm_set_fast(0);
                    EXT->danger = 0;
                    EXT->zone_tmr = 0;
                    update_border_pal();
                    if (mode == MODE_VERSUS) {
                        unsigned char goal = set_goals[rec.opt_sets % 3];
                        unsigned char vic = 0;
                        if (p1.over) { p1.clear_timer = 0; mark_all_rows_dirty(&p1); }
                        if (p2.over) { p2.clear_timer = 0; mark_all_rows_dirty(&p2); }
                        if (p1.over && p2.over) {
                            winner = 0;
                        } else if (p1.over) {
                            winner = 2;
                            if (wins2 < 99) wins2++;
                        } else {
                            winner = 1;
                            if (wins1 < 99) wins1++;
                        }
                        if (game_mode == GMODE_GAUNTLET) {
                            if (winner == 1 && EXT->gauntlet_stage >= 3) EXT->match_over = 1;
                            else if (winner == 2) EXT->match_over = 1;
                        } else if (goal > 1 && (wins1 >= goal || wins2 >= goal)) {
                            EXT->match_over = 1;
                        }
                        p1.dirty_hud = 1;
                        p2.dirty_hud = 1;
                        if (game_mode == GMODE_MULTI) {
                            if (winner >= 1 && winner <= 2) {
                                unsigned char ws = EXT->mp_2p_idx[winner - 1];
                                unsigned char os = EXT->mp_2p_idx[2 - winner];
                                vic = (EXT->fp_slot[ws] == SLOT_HUMAN || EXT->fp_slot[os] == SLOT_CPU) ? 1 : 0;
                            }
                        } else {
                            vic = (winner == 1) ? 1 : 0;
                        }
                        bgm_start(vic ? BGM_VICTORY : BGM_GAMEOVER);
                    } else {
                        winner = 0;
                        bgm_start((solo_result != 0) ? BGM_VICTORY : BGM_GAMEOVER);
                    }
                    rec_record_finish();
                    mode = MODE_GAMEOVER;
                }
            }

            if (vram_len == 1) {
                /* Deferred flush + bag refill on lock/spawn frame to stay locked at 60.0 FPS */
                vram_len = 0;
            } else {
                bank_switch(0);
                if (prev_mode == MODE_SOLO) {
                    flush_dirty_rows(&p1, SOLO_X, SOLO_Y, 2);
                    flush_solo_hud();
                } else {
                    if (frame_cnt & 1) {
                        flush_dirty_rows(&p2, VS_P2_X, VS_Y, 2);
                        flush_versus_garb(&p2, 18);
                    } else {
                        flush_dirty_rows(&p1, VS_P1_X, VS_Y, 2);
                        flush_versus_garb(&p1, 13);
                    }
                    flush_versus_hud();
                }

                /* Refill 7-bag only on completely idle frames (zero lock/flush spikes!) */
                if (vram_len == 0 && countdown_tmr == 0) {
                    if (p1.bag_count <= 7) append_bag(&p1);
                    else if (mode == MODE_VERSUS && p2.bag_count <= 7) append_bag(&p2);
                }
            }

            if (countdown_tmr == 0) {
                if (mode == MODE_SOLO) {
                    draw_player_sprites(&p1, SOLO_X, SOLO_Y);
                } else if (mode == MODE_VERSUS) {
                    if (frame_cnt & 1) {
                        draw_player_sprites(&p2, VS_P2_X, VS_Y);
                        draw_player_sprites(&p1, VS_P1_X, VS_Y);
                    } else {
                        draw_player_sprites(&p1, VS_P1_X, VS_Y);
                        draw_player_sprites(&p2, VS_P2_X, VS_Y);
                    }
                }
            }

            /* 3 - 2 - 1 - GO! sprite banner (centered over Solo well or Versus center) */
            if (countdown_tmr > 0) {
                unsigned char cx1 = (mode == MODE_SOLO) ? 116 : 124;
                unsigned char cx3 = (mode == MODE_SOLO) ? 108 : 116;
                if (countdown_tmr > 55)      draw_sprite_banner(cx1, 111, "3",   3);
                else if (countdown_tmr > 35) draw_sprite_banner(cx1, 111, "2",   1);
                else if (countdown_tmr > 15) draw_sprite_banner(cx1, 111, "1",   0);
                else                         draw_sprite_banner(cx3, 111, "GO!", 2);
            }
        } else if (mode == MODE_PAUSE) {
            unsigned char pr1 = (unsigned char)(pad1 & (unsigned char)~old1);
            unsigned char pr2 = (unsigned char)(pad2 & (unsigned char)~old2);
            if ((pr1 & PAD_START) || ((game_mode == GMODE_MULTI || prev_mode == MODE_4P) && (pr2 & PAD_START))) {
                mode = prev_mode;
                bgm_pause(0);
                sfx_trigger(SFX_ACCEPT);
            } else if (pr1 & PAD_SELECT) {
                go_menu_sfx();
            } else {
                draw_sprite_banner(104, 95,  "PAUSED",   1);
                bank_switch(0);
                draw_menu_nav_hints(111);
            }
        } else if (mode == MODE_GAMEOVER) {
            unsigned char pr1 = (unsigned char)(pad1 & (unsigned char)~old1);
            if (prev_mode == MODE_VERSUS) {
                bank_switch(0);
                flush_versus_hud();
                if (frame_cnt & 1) flush_dirty_rows(&p2, VS_P2_X, VS_Y, 2);
                else flush_dirty_rows(&p1, VS_P1_X, VS_Y, 2);
            } else if (prev_mode == MODE_SOLO) {
                bank_switch(0);
                flush_solo_hud();
            } else if (prev_mode == MODE_4P) {
                bank_switch(1);
                flush_4p_gameover_b1();
            }
            if (pr1 & PAD_START) {
                if (prev_mode == MODE_4P) {
                    bank_switch(1);
                    start_4p_game_b1();
                } else {
                    if (game_mode == GMODE_GAUNTLET && winner == 1 && !EXT->match_over) {
                        EXT->gauntlet_stage++;
                    }
                    start_game();
                }
            } else if (pr1 & PAD_SELECT) {
                go_menu_sfx();
            } else {
                char pps_s[9];
                if (prev_mode == MODE_4P) {
                    if (winner >= 1 && winner <= 4) {
                        unsigned char wi = (unsigned char)(winner - 1);
                        pps_s[0] = (EXT->fp_slot[wi] == SLOT_CPU) ? 'C' : 'P';
                        pps_s[1] = (char)('0' + winner);
                        pps_s[2] = ' ';
                        if (EXT->match_over) {
                            pps_s[3]='C'; pps_s[4]='H'; pps_s[5]='A'; pps_s[6]='M'; pps_s[7]='P';
                        } else {
                            pps_s[3]='W'; pps_s[4]='I'; pps_s[5]='N'; pps_s[6]='S'; pps_s[7]='!';
                        }
                        pps_s[8] = 0;
                        draw_sprite_banner(96, 87, pps_s, 2);
                    } else {
                        draw_sprite_banner(104, 87, "DRAW!!", 1);
                    }
                    bank_switch(0);
                    draw_menu_nav_hints(111);
                } else {
                    if (prev_mode == MODE_SOLO) {
                        if (solo_result == 1)      draw_sprite_banner(104, 79, "CLEAR!",   2);
                        else if (solo_result == 2) draw_sprite_banner(96,  79, "TIME UP!", 1);
                        else                       draw_sprite_banner(96,  79, "GAMEOVER", 3);
                    } else if (game_mode == GMODE_GAUNTLET) {
                        if (winner == 1 && EXT->match_over) draw_sprite_banner(96, 79, "DUNGEON!", 2);
                        else if (winner == 1)               draw_sprite_banner(96, 79, "NEXT FOE", 2);
                        else                                draw_sprite_banner(96, 79, "DEFEATED", 3);
                    } else if (game_mode == GMODE_MULTI) {
                        if (winner >= 1 && winner <= 2) {
                            unsigned char ws = EXT->mp_2p_idx[winner - 1];
                            pps_s[0] = (EXT->fp_slot[ws] == SLOT_CPU) ? 'C' : 'P';
                            pps_s[1] = (char)('1' + ws);
                            pps_s[2] = ' ';
                            if (EXT->match_over) {
                                pps_s[3]='C'; pps_s[4]='H'; pps_s[5]='A'; pps_s[6]='M'; pps_s[7]='P';
                            } else {
                                pps_s[3]='W'; pps_s[4]='I'; pps_s[5]='N'; pps_s[6]='S'; pps_s[7]='!';
                            }
                            pps_s[8] = 0;
                            draw_sprite_banner(96, 79, pps_s, (winner == 1) ? 2 : 0);
                        } else {
                            draw_sprite_banner(104, 79, "DRAW!!", 1);
                        }
                    } else if (winner == 1) {
                        draw_sprite_banner(96, 79, EXT->match_over ? "P1 CHAMP" : "P1 WINS!", 2);
                    } else if (winner == 2) {
                        draw_sprite_banner(96, 79, EXT->match_over ? "AI CHAMP" : "AI WINS!", 0);
                    } else {
                        draw_sprite_banner(104, 79, "DRAW!!", 1);
                    }
                    if (new_record) {
                        draw_sprite_banner(96, 95, "NEWBEST!", 2);
                    }
                    pps_s[0] = 'P'; pps_s[1] = 'P'; pps_s[2] = 'S'; pps_s[3] = ':';
                    pps_s[4] = (char)('0' + (EXT->pps10 / 10));
                    pps_s[5] = '.';
                    pps_s[6] = (char)('0' + (EXT->pps10 % 10));
                    pps_s[7] = 0;
                    draw_sprite_banner(100, 111, pps_s, 0);
                    bank_switch(0);
                    draw_menu_nav_hints(127);
                }
            }
        }

        /* Only hide OAM slots that were visible last frame (~600 cycles saved/frame in 4P) */
        if (oam_id < prev_oam_id) {
            unsigned char oi = oam_id;
            while (oi < prev_oam_id) {
                OAM_MEM[oi] = 0xFF;
                oi = (unsigned char)(oi + 4);
            }
        }
        prev_oam_id = oam_id;
        vbuf_commit();
        old1 = pad1;
        old2 = pad2;
    }
}
