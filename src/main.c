/*
 * Blockenheld — NES port of Apotris (Kaartenheld Universe)
 * 1P Modes + VS CPU Bot + 2P Local Versus
 *
 * Based on Apotris (https://gitea.com/akouzoukos/apotris, https://apotris.com)
 * by akouzoukos and contributors.
 * Code & Apotris-derived CHR assets: GNU AGPL v3 (see ../LICENSE).
 * Vendored NESLIB (neslib.h / neslib.sinc / display.sinc / crt0.s): zlib.
 *
 * Modes (11 total):
 *   - 1P Solo: Marathon, 40L Sprint, 2M Ultra, Dig Mode, Cheese Dig,
 *              Master 20G, Invisible Phantom, 4-Wide REN Trainer
 *   - VS/Boss: Kaartenheld Dungeon Gauntlet (4-stage Boss Rush),
 *              VS CPU Bot (Easy / Med / Hard), 2P Local Versus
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

#include <neslib.h>
#include <stdint.h>
#include <string.h>
#include "apotris_port.h"
#include "sfx.h"
#include "splash_logo_map.h"

#define W 10
#define H 20
#define GRID_SIZE 200
#define EMPTY   0
#define GARBAGE 8

#define MODE_SPLASH   0
#define MODE_MENU     1
#define MODE_SOLO     2
#define MODE_VERSUS   3
#define MODE_PAUSE    4
#define MODE_GAMEOVER 5
#define MODE_CREDITS  6
#define MODE_SCORES   7
#define MODE_OPTIONS  8
#define MODE_MANUAL   9

#define GMODE_MARATHON 0
#define GMODE_SPRINT   1
#define GMODE_ULTRA    2
#define GMODE_DIG      3
#define GMODE_CHEESE   4
#define GMODE_MASTER   5
#define GMODE_INVIS    6
#define GMODE_4WIDE    7
#define GMODE_GAUNTLET 8
#define GMODE_VS_CPU   9
#define GMODE_VS_2P    10
#define GMODE_COUNT    11

#define SPLASH_FRAMES    150
#define SPRINT_GOAL      40
#define ULTRA_SECS       120
#define DIG_START_ROWS   10
#define COUNTDOWN_START  84

#define CALLOUT_NONE    0
#define CALLOUT_DOUBLE  1
#define CALLOUT_TRIPLE  2
#define CALLOUT_QUAD    3
#define CALLOUT_TSPIN   4
#define CALLOUT_TS_MINI 5
#define CALLOUT_B2B     6
#define CALLOUT_PC      7
#define CALLOUT_SPIN    8
#define CALLOUT_ZONE    9
#define CALLOUT_OCTO    10

/* Well origins in nametable tiles (interior 10x20 area, aligned to 16x16 attr cells!) */
#define SOLO_X   10
#define SOLO_Y    6
#define VS_P1_X   2
#define VS_P2_X  20
#define VS_Y      6

#define GARB_SLOTS   4
#define VRAM_BUF_MAX 96

/* Direct OAM buffer pointer ($0200..$02FF) — avoids slow cc65 oam_spr() pusha calls */
#define OAM_MEM ((unsigned char *)0x0200)

/* Row offset lookup table (exported non-static for 6502 fast_ghost_drop) */
const unsigned char row_off[H] = {
    0, 10, 20, 30, 40, 50, 60, 70, 80, 90,
    100, 110, 120, 130, 140, 150, 160, 170, 180, 190
};

/* Keep ALL hot fields at struct offsets < 128 so 6502 accesses them via single (ptr),y! */
typedef struct {
    signed char x, y, lowest_y, ghost_y;
    unsigned char type, rot, held, can_hold;
    unsigned char level;
    unsigned int lines;
    unsigned long score;
    unsigned int grav_acc;
    unsigned char lock_timer;
    unsigned char lock_moves;
    signed char das_dir;
    unsigned char das_timer;
    unsigned char arr_timer;
    unsigned char sdf_timer;
    signed char combo;
    unsigned char b2b;
    unsigned char last_rot;
    unsigned char last_kick;
    unsigned char over;
    unsigned char clear_timer;
    unsigned char clear_cnt;
    unsigned char garb_total;
    unsigned char dirty_hud;
    unsigned char dirty_garb;
    unsigned char any_dirty;
    unsigned char callout_id;
    unsigned char callout_tmr;
    unsigned char piece_seq;
    unsigned char bag_head;
    unsigned char bag_count;
    unsigned char clear_rows[4];
    unsigned char garb_amt[GARB_SLOTS];
    unsigned char garb_tmr[GARB_SLOTS];
    unsigned char bag[16];
    unsigned char dirty_row[H];
    unsigned char grid[GRID_SIZE];
} Player;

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
unsigned char zp_fo_wx, zp_fo_wy, zp_fo_tile, zp_fo_pal, zp_fo_off;
signed char zp_fo_px, zp_fo_py;
unsigned char *zp_grid;
unsigned char *zp_dirty;
unsigned char zp_vhi, zp_vlo;
static Player *zp_p;
static const signed char *zp_kp;
static const unsigned char *zp_shx;
static const unsigned char *zp_shy;
#pragma data-name(pop)
#pragma bss-name(pop)

unsigned char zp_clear_rows[4];

static Player p1, p2;
unsigned char vram_buf[VRAM_BUF_MAX];
unsigned char vram_len;
/* Share vram_buf[0..63] as attr_buf during ppu_off() screen setup (saves 64B RAM) */
#define attr_buf vram_buf

static unsigned char mode = MODE_SPLASH;
static unsigned char prev_mode = MODE_SOLO;
static unsigned char game_mode = GMODE_MARATHON;
static unsigned char splash_timer = 0;
static unsigned char menu_choice = 0; /* 0=Mode, 1=Lvl/Bot, 2=Music, 3=Start, 4=Scores, 5=Credits */
static unsigned char start_level = 1;
static unsigned char bgm_choice = BGM_TYPE_A;
static unsigned char pad1, pad2, old1, old2;
static unsigned char frame_cnt;
static unsigned char winner;
static unsigned char solo_result; /* 0=loss, 1=CLEAR!, 2=TIME UP! */
static unsigned char new_record;
static unsigned char wins1, wins2;
static unsigned char menu_dirty;
static unsigned char countdown_tmr;
static unsigned char clock_sub;   /* 0..59 frames */
static unsigned int  clock_secs;  /* elapsed or remaining seconds */
static unsigned char dig_left;

/* Persistent High Scores + Handling Options (mirrored to battery SRAM $6000) */
typedef struct {
    unsigned char magic[4]; /* 'B','K','H','2' */
    unsigned long best_marathon;
    unsigned int  best_marathon_lines;
    unsigned int  best_sprint_secs; /* 0xFFFF = none */
    unsigned long best_ultra;
    unsigned int  best_dig_secs;    /* 0xFFFF = none */
    unsigned int  cpu_wins;
    unsigned int  cpu_games;
    unsigned int  best_cheese;
    unsigned int  gauntlet_clears;
    unsigned char opt_theme;   /* 0=Parchment, 1=Forest, 2=Castle, 3=Dungeon */
    unsigned char opt_das;     /* 6..12 frames (default 8) */
    unsigned char opt_arr;     /* 1..3 frames (default 2) */
    unsigned char opt_ghost;   /* 0=OFF, 1=ON */
    unsigned char opt_allspin; /* 0=OFF, 1=ON */
    unsigned char opt_zone;    /* 0=OFF, 1=ON */
    unsigned char opt_sets;    /* 0=FT1, 1=FT3, 2=FT5 */
    unsigned char opt_hdcp;    /* 0..6 P1 starting garbage rows in 2P VS */
    unsigned char checksum;
} Records;

/* Extended runtime state placed in WRAM $6080 (zero internal RAM cost!) */
typedef struct {
    unsigned char shake_tmr;
    unsigned char danger;
    unsigned char opt_sel;
    unsigned char opt_dirty;
    unsigned char zone_meter;     /* 0..16 */
    unsigned char zone_tmr;       /* >0 while Zone active */
    unsigned char zone_lines;     /* stacked rows in Zone */
    unsigned char gauntlet_stage; /* 0=SLIME, 1=GOBLIN, 2=MIMIC, 3=BOSS */
    unsigned char match_over;     /* 1 = set winner or gauntlet complete */
    unsigned int  run_frames;
    unsigned int  p1_pieces;
    unsigned char pps10;          /* PPS * 10 (e.g. 24 -> "2.4") */
    unsigned char best_combo;
    unsigned char irs_pad;        /* current controller state for IRS/IHS */
} ExtState;

#define SRAM_RECORDS ((volatile unsigned char *)0x6000)
#define EXT          ((ExtState *)0x6080)
#define REC          (*(Records *)0x6040)
#define rec          REC

/* 16-bit xorshift PRNG with Apotris-style input entropy mixing */
static unsigned int rng_state = 0xACE1u;

/* Studio boot splash palette: White bg, Red bracket, Blue bracket, Black text */
static const unsigned char palette_splash[16] = {
    0x30, 0x16, 0x12, 0x0F,
    0x30, 0x16, 0x12, 0x0F,
    0x30, 0x16, 0x12, 0x0F,
    0x30, 0x16, 0x12, 0x0F
};

/* 4 Kaartenheld Biome Palettes (Parchment, Forest, Castle, Dungeon — 16 B each!) */
static const unsigned char palette_themes[4][16] = {
    /* 0: PARCHMNT — warm parchment cream, espresso/wood/gold, crimson, obsidian + wood/card-gold well */
    { 0x37, 0x07, 0x17, 0x27,  0x37, 0x06, 0x16, 0x27,  0x37, 0x0F, 0x17, 0x27,  0x37, 0x0A, 0x1A, 0x27 },
    /* 1: FOREST   — pale moss leaf, wood/gold, fire crimson, obsidian + forest/leaf-green well */
    { 0x3A, 0x07, 0x17, 0x27,  0x3A, 0x06, 0x16, 0x27,  0x3A, 0x0F, 0x0A, 0x2A,  0x3A, 0x0A, 0x1A, 0x28 },
    /* 2: CASTLE   — castle stone light, charcoal/stone/gold, royal curtain, obsidian + mage/water-blue well */
    { 0x30, 0x0F, 0x00, 0x27,  0x30, 0x06, 0x16, 0x27,  0x30, 0x0F, 0x12, 0x21,  0x30, 0x02, 0x12, 0x27 },
    /* 3: DUNGEON  — dark underground obsidian, bone ivory ink, wood/gold, underground bronze/gold well */
    { 0x0F, 0x37, 0x17, 0x27,  0x0F, 0x26, 0x16, 0x27,  0x0F, 0x0F, 0x07, 0x27,  0x0F, 0x2A, 0x1A, 0x38 }
};
#define palette_bg (palette_themes[rec.opt_theme & 3])

/* Sprite Palettes tuned directly to Kaartenheld palette.txt Red / Blue / Green / Gold / Purple:
 * Pal 0 (Blue):        Mage Blue(J=0x12), Water Blue(I=0x21), White(0x30)
 * Pal 1 (Wood/Gold):   Wood/Ghost(0x17), Card Gold(L=0x27), Fire Gold(O=0x38)
 * Pal 2 (Green/Pois):  Poison Purple(T=0x14), Forest/Slime Green(S=0x1A), White(0x30)
 * Pal 3 (Crimson Red): Curtain Dark Red(0x06), Heart/Goblin Red(Z=0x16), White(0x30)
 */
static const unsigned char palette_spr[16] = {
    0x37, 0x12, 0x21, 0x30,
    0x37, 0x17, 0x27, 0x38,
    0x37, 0x14, 0x1A, 0x30,
    0x37, 0x06, 0x16, 0x30
};

static const char callout_str[11][7] = {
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

static const char gmode_names[GMODE_COUNT][11] = {
    "MARATHON  ",
    "40L SPRINT",
    "2M ULTRA  ",
    "DIG MODE  ",
    "CHEESE DIG",
    "MASTER 20G",
    "INVISIBLE ",
    "4-WIDE REN",
    "GAUNTLET  ",
    "VS CPU BOT",
    "2P VERSUS "
};

static const char solo_headers[8][19] = {
    "BLOCKENHELD - SOLO",
    "40-LINE SPRINT    ",
    "2-MINUTE ULTRA    ",
    "DIG GARBAGE MODE  ",
    "ENDLESS CHEESE DIG",
    "MASTER 20G MODE   ",
    "INVISIBLE PHANTOM ",
    "4-WIDE COMBO TRAIN"
};

static const char bgm_names[3][8] = {
    "BATTLE ",
    "OPENING",
    "OFF    "
};

static const char bot_names[3][5] = {
    "EASY",
    "MED ",
    "HARD"
};

static const char theme_names[4][9] = {
    "PARCHMNT",
    "FOREST  ",
    "CASTLE  ",
    "DUNGEON "
};

/* Kaartenheld Dungeon Gauntlet: 4 monsters (Slime -> Goblin -> Mimic -> Boss) */
static const char boss_tag[4][4] = { "SLM", "GOB", "MIM", "BOS" };
static const char boss_stage_lbl[4][5] = { "STG1", "STG2", "STG3", "BOSS" };
static const unsigned char boss_ai[4]    = { 0, 1, 1, 2 }; /* EASY, MED, MED, HARD */
static const unsigned char boss_delay[4] = { 70, 55, 40, 30 };
static const unsigned char boss_messy[4] = { 0, 0, 1, 1 };
static const unsigned char set_goals[3]  = { 1, 3, 5 };

/* ---------- Nametable & Attribute Helpers ---------- */

/* Nametable row base address LUTs (eliminates 16-bit y << 5 shifts on 6502) */
static const unsigned char nt_row_hi[30] = {
    0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,
    0x21,0x21,0x21,0x21,0x21,0x21,0x21,0x21,
    0x22,0x22,0x22,0x22,0x22,0x22,0x22,0x22,
    0x23,0x23,0x23,0x23,0x23,0x23
};
static const unsigned char nt_row_lo[30] = {
    0x00,0x20,0x40,0x60,0x80,0xA0,0xC0,0xE0,
    0x00,0x20,0x40,0x60,0x80,0xA0,0xC0,0xE0,
    0x00,0x20,0x40,0x60,0x80,0xA0,0xC0,0xE0,
    0x00,0x20,0x40,0x60,0x80,0xA0
};

static unsigned int nt_addr(unsigned char x, unsigned char y) {
    return (((unsigned int)nt_row_hi[y]) << 8) | (unsigned int)(unsigned char)(nt_row_lo[y] | x);
}

static void attr_clear(unsigned char pal) {
    unsigned char v = (unsigned char)(pal | (pal << 2) | (pal << 4) | (pal << 6));
    memset(attr_buf, v, 64);
}

static void attr_set_quad(unsigned char tx, unsigned char ty, unsigned char pal) {
    unsigned char qx = (unsigned char)(tx >> 1);
    unsigned char qy = (unsigned char)(ty >> 1);
    unsigned char idx = (unsigned char)(((qy >> 1) << 3) | (qx >> 1));
    unsigned char sh = (unsigned char)(((qy & 1) << 2) | ((qx & 1) << 1));
    unsigned char mask = (unsigned char)(~(3u << sh));
    if (idx < 64) {
        attr_buf[idx] = (unsigned char)((attr_buf[idx] & mask) | ((pal & 3u) << sh));
    }
}

static void attr_rect(unsigned char x, unsigned char y, unsigned char w, unsigned char h, unsigned char pal) {
    unsigned char tx, ty;
    for (ty = y; ty < (unsigned char)(y + h); ty += 2) {
        for (tx = x; tx < (unsigned char)(x + w); tx += 2) {
            attr_set_quad(tx, ty, pal);
        }
    }
}

static void attr_flush_off(void) {
    vram_adr(0x23C0);
    vram_write(attr_buf, 64);
}

static void put_off(unsigned char x, unsigned char y, unsigned char tile) {
    vram_adr(nt_addr(x, y));
    vram_put(tile);
}

static void text_off(unsigned char x, unsigned char y, const char *s) {
    vram_adr(nt_addr(x, y));
    while (*s) vram_put((unsigned char)*s++);
}

static void draw_attr_list(const unsigned char *p) {
    while (*p != 0xFF) {
        attr_rect(p[0], p[1], p[2], p[3], p[4]);
        p += 5;
    }
    attr_flush_off();
}

static void draw_text_list(const char *s) {
    const unsigned char *p = (const unsigned char *)s;
    while (*p != 0xFF) {
        unsigned char x = *p++;
        unsigned char y = *p++;
        text_off(x, y, (const char *)p);
        while (*p++) {}
    }
}

static void add_score_lvl(Player *p, unsigned int pts) {
    unsigned char lv = p->level;
    while (lv--) p->score += (unsigned long)pts;
}

/* ---------- VBlank VRAM Buffer Helpers (Flicker-Free) ---------- */

static void vbuf_reset(void) {
    vram_len = 0;
    vram_buf[0] = NT_UPD_EOF;
}

static void vbuf_commit(void) {
    vram_buf[vram_len] = NT_UPD_EOF;
    set_vram_update(vram_buf);
}

static unsigned char vbuf_horz(unsigned char x, unsigned char y, const unsigned char *data, unsigned char len) {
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

static unsigned char vbuf_str(unsigned char x, unsigned char y, const char *s, unsigned char len) {
    return vbuf_horz(x, y, (const unsigned char *)s, len);
}

static unsigned char vbuf_vert(unsigned char x, unsigned char y, const unsigned char *data, unsigned char len) {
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

static void mark_row_dirty(Player *p, unsigned char r) {
    if (r < H) {
        p->dirty_row[r] = 1;
        p->any_dirty = 1;
    }
}

static void mark_all_rows_dirty(Player *p) {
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

static void fmt_u32(unsigned long val, char *out, unsigned char digits) {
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

static void fmt_u16(unsigned int val, char *out, unsigned char digits) {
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

static void fmt_time(unsigned int total_secs, char *out) {
    unsigned char mins = 0;
    while (total_secs >= 60u && mins < 99) {
        total_secs -= 60u;
        mins++;
    }
    fmt_u16(mins, out, 2);
    out[2] = ':';
    fmt_u16(total_secs, out + 3, 2);
}

/* ---------- Persistent High Scores (RAM + Battery SRAM $6000) ---------- */

static unsigned char rec_calc_cksum(const unsigned char *raw) {
    unsigned char i, s = 0x5Au;
    for (i = 0; i < (unsigned char)(sizeof(Records) - 1); i++) {
        s ^= raw[i];
        s = (unsigned char)(s + 17u);
    }
    return s;
}

static void rec_save_sram(void) {
    unsigned char i;
    const unsigned char *src = (const unsigned char *)&rec;
    rec.magic[0] = 'B'; rec.magic[1] = 'K'; rec.magic[2] = 'H'; rec.magic[3] = '2';
    rec.checksum = rec_calc_cksum(src);
    for (i = 0; i < (unsigned char)sizeof(Records); i++) {
        SRAM_RECORDS[i] = src[i];
    }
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

static void rec_reset_all(void) {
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
    rec_save_sram();
}

static void rec_load_sram(void) {
    unsigned char i;
    for (i = 0; i < (unsigned char)sizeof(Records); i++) {
        vram_buf[i] = SRAM_RECORDS[i];
    }
    if (vram_buf[0] == 'B' && vram_buf[1] == 'K' && vram_buf[2] == 'H' && vram_buf[3] == '2' &&
        vram_buf[sizeof(Records) - 1] == rec_calc_cksum(vram_buf)) {
        memcpy(&rec, vram_buf, sizeof(Records));
        if (rec.opt_das < 6 || rec.opt_das > 12) rec_init_opts();
    } else {
        rec.opt_das = 0;
        rec_reset_all();
    }
}

static void calc_pps(void) {
    unsigned int num, den;
    unsigned char res = 0;
    den = (EXT->run_frames < 60u) ? 60u : EXT->run_frames;
    /* pps10 = (p1_pieces * 600) / run_frames; scale down by 8 to keep 16-bit */
    num = (unsigned int)(EXT->p1_pieces * 75u);
    den = (unsigned int)(den >> 3);
    if (den == 0) den = 1;
    while (num >= den && res < 99) {
        num -= den;
        res++;
    }
    EXT->pps10 = res;
}

static void rec_record_finish(void) {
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
    } else if (game_mode == GMODE_VS_CPU) {
        if (rec.cpu_games < 999u) rec.cpu_games++;
        if (winner == 1 && rec.cpu_wins < 999u) {
            rec.cpu_wins++;
            new_record = 1;
        }
        changed = 1;
    } else if (game_mode == GMODE_GAUNTLET && winner == 1 && EXT->gauntlet_stage >= 3) {
        if (rec.gauntlet_clears < 999u) rec.gauntlet_clears++;
        new_record = 1;
    }

    if (changed || new_record) rec_save_sram();
}

/* ---------- PRNG & 7-Bag Queue (Apotris BAG_7) ---------- */

static void seed_entropy(unsigned char input) {
    rng_state ^= ((unsigned int)input << 8) ^ (unsigned int)frame_cnt ^ 0x5A3Cu;
    if (rng_state == 0) rng_state = 0xACE1u;
}

/* Fast multiply-free PRNG returning 0..n-1 (n <= 24) */
static unsigned char rnd8(unsigned char n) {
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

static void append_bag(Player *p) {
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

/* O(1) circular 16-slot bag pop via ZP zp_p — NEVER shuffles on lock frame! */
static unsigned char pop_next_piece(void) {
    unsigned char res, h;
    if (zp_p->bag_count == 0) append_bag(zp_p);
    h = zp_p->bag_head;
    res = zp_p->bag[h];
    zp_p->bag_head = (unsigned char)((h + 1) & 15);
    zp_p->bag_count--;
    return res;
}

/* ---------- Ultra-Fast 6502 Collision & Ghost Cache ---------- */

static unsigned char collision(Player *p, signed char px, signed char py, unsigned char rot) {
    zp_fo_off = SH_OFF(p->type, rot);
    zp_grid = p->grid;
    zp_fo_px = px;
    zp_fo_py = py;
    return fast_collision();
}

static void update_ghost_zp(void) {
    zp_grid = zp_p->grid;
    zp_fo_px = zp_p->x;
    zp_fo_py = zp_p->y;
    zp_fo_off = SH_OFF(zp_p->type, zp_p->rot);
    fast_ghost_drop();
    zp_p->ghost_y = zp_fo_py;
}

/* Include CPU Bot right after collision() and row_off[] */
#include "bot.h"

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
    unsigned char r;
    for (r = 0; r < H - 1; r++) {
        memcpy(&g[row_off[r]], &g[row_off[r + 1]], W);
    }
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
    if (game_mode != GMODE_4WIDE) {
        for (i = 0; i < 40; i++) {
            if (p1.grid[i] != EMPTY) { d = 1; break; }
            if (mode == MODE_VERSUS && p2.grid[i] != EMPTY) { d = 1; break; }
        }
    }
    EXT->danger = d;
    bgm_fast = d;
}

/* Release stacked Zone rows (Tetris Effect Zone burst!) */
static void zone_release(void) {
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

static void init_player(Player *p, unsigned char lvl) {
    memset(p, 0, sizeof(Player));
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
        } else if (game_mode == GMODE_VS_2P && rec.opt_hdcp > 0) {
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

static void sfx_zp_human(unsigned char id) {
    if (zp_p == &p1 || game_mode == GMODE_VS_2P) sfx_trigger(id);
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

/* Queue incoming garbage (Apotris 60-frame grace timer, or Boss stage timer in Gauntlet) */
static void queue_garbage(Player *target, unsigned char amt) {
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
    if (target == &p1 || game_mode == GMODE_VS_2P) sfx_trigger(SFX_GARBAGE);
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

static void apply_ready_garbage(Player *p) {
    unsigned char i, x, hole;
    unsigned char raised = 0;
    unsigned char messy = (game_mode == GMODE_GAUNTLET && p == &p1) ? boss_messy[EXT->gauntlet_stage & 3] : 0;

    for (i = 0; i < GARB_SLOTS && raised < 8; i++) {
        if (p->garb_amt[i] == 0 || p->garb_tmr[i] > 0) continue;
        hole = rnd8(W);
        while (p->garb_amt[i] > 0 && raised < 8) {
            if (messy) hole = rnd8(W);
            for (x = 0; x < W; x++) {
                if (p->grid[x] != EMPTY) p->over = 1;
            }
            shift_well_up(p->grid);
            for (x = 0; x < W; x++) {
                p->grid[row_off[H - 1] + x] = (x == hole) ? EMPTY : GARBAGE;
            }
            p->garb_amt[i]--;
            raised++;
        }
    }
    if (raised > 0) {
        recalc_garb(p);
        mark_all_rows_dirty(p);
        EXT->shake_tmr = 5;
        if (p == &p1 || game_mode == GMODE_VS_2P) sfx_trigger(SFX_GARBAGE);
    }
}

static void finish_line_clear(Player *p) {
    unsigned char r, y, write_y;
    unsigned char is_clear;
    write_y = H - 1;
    for (y = H; y > 0; y--) {
        unsigned char row = (unsigned char)(y - 1);
        is_clear = 0;
        for (r = 0; r < p->clear_cnt; r++) {
            if (p->clear_rows[r] == row) { is_clear = 1; break; }
        }
        if (!is_clear) {
            if (write_y != row) {
                memcpy(&p->grid[row_off[write_y]], &p->grid[row_off[row]], W);
            }
            write_y--;
        }
    }
    while (1) {
        memset(&p->grid[row_off[write_y]], EMPTY, W);
        if (write_y == 0) break;
        write_y--;
    }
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

    if (player_no == 1 && EXT->p1_pieces < 9999u) EXT->p1_pieces++;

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
            zone_release();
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
        for (i = 0; i < cleared && EXT->zone_lines < 16; i++) {
            shift_well_up(zp_grid);
            memset(&zp_grid[row_off[H - 1]], GARBAGE, W);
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
        if (mode == MODE_VERSUS && zp_p->garb_total > 0) apply_ready_garbage(zp_p);
        update_danger_state();
        if (!zp_p->over) spawn_piece();
        return;
    }

    is_diff = 0; atk = 0; pc = (game_mode == GMODE_4WIDE) ? 0 : 1; base_pts = 0;
    for (i = 0; i < cleared; i++) zp_p->clear_rows[i] = zp_clear_rows[i];
    for (y = 0; y < H && pc; y++) {
        unsigned char skip = 0;
        unsigned char ro = row_off[y];
        for (i = 0; i < cleared; i++) if (zp_clear_rows[i] == y) skip = 1;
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
    if (game_mode == GMODE_MARATHON || game_mode == GMODE_MASTER || game_mode == GMODE_INVIS || mode == MODE_VERSUS) {
        unsigned char new_lvl = (unsigned char)(start_level + (unsigned char)(zp_p->lines / 10u));
        if (new_lvl > 19) new_lvl = 19;
        if (new_lvl > zp_p->level) zp_p->level = new_lvl;
    }
    zp_p->callout_tmr = 75;
    zp_p->dirty_hud = 1;

    if (mode == MODE_VERSUS && atk > 0) {
        Player *other = (player_no == 1) ? &p2 : &p1;
        atk = cancel_garbage(zp_p, atk);
        if (atk > 0) queue_garbage(other, atk);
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

static void update_player(Player *p, unsigned char pad, unsigned char old, unsigned char player_no) {
    unsigned char pressed = (unsigned char)(pad & (unsigned char)~old);
    unsigned char i, lvl_idx;
    unsigned int g;

    zp_p = p;
    if (zp_p->over) return;
    EXT->irs_pad = (player_no == 1 || game_mode == GMODE_VS_2P) ? pad : 0;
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

    if (mode == MODE_VERSUS && zp_p->garb_total > 0) {
        for (i = 0; i < GARB_SLOTS; i++) {
            if (zp_p->garb_amt[i] > 0 && zp_p->garb_tmr[i] > 0) {
                zp_p->garb_tmr[i]--;
            }
        }
    }

    if (zp_p->clear_timer > 0) {
        zp_p->clear_timer--;
        if (zp_p->clear_timer == 0) {
            finish_line_clear(zp_p);
        }
        return;
    }

    /* Horizontal movement (DAS=8 / ARR=2) + Rotation: coalesce update_ghost() to 1 call/frame! */
    {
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
    }

    /* Hold: SELECT */
    if (pressed & PAD_SELECT) hold_piece();

    /* Hard Drop: UP */
    if (pressed & PAD_UP) {
        hard_drop(player_no);
        return;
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
        lvl_idx = (zp_p->level > 19) ? 18 : (unsigned char)((zp_p->level > 0) ? (zp_p->level - 1) : 0);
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
    if (zp_p->y == zp_p->ghost_y && !(mode == MODE_SOLO && EXT->zone_tmr > 0)) {
        unsigned char lock_lim = (mode == MODE_SOLO && game_mode == GMODE_MASTER)
                               ? ((zp_p->level >= 15) ? 15 : (unsigned char)(30 - zp_p->level))
                               : APO_LOCK_DELAY;
        zp_p->lock_timer++;
        if (zp_p->lock_timer >= lock_lim) {
            lock_piece(player_no);
        }
    } else {
        zp_p->lock_timer = 0;
    }
}

/* ---------- Static Screen Drawing (PPU Off on Transitions Only) ---------- */

static void draw_well_frame_off(unsigned char wx, unsigned char wy) {
    unsigned char r;
    put_off((unsigned char)(wx - 1), (unsigned char)(wy - 1), TILE_FRM_TL);
    vram_fill(TILE_FRM_T, W);
    vram_put(TILE_FRM_TR);
    for (r = 0; r < H; r++) {
        put_off((unsigned char)(wx - 1), (unsigned char)(wy + r), TILE_FRM_L);
        vram_fill(TILE_GRID, W);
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

static void setup_splash_screen(void) {
    unsigned char r;
    bgm_stop();
    set_vram_update(NULL);
    oam_clear();
    ppu_off();

    pal_bg(palette_splash);
    pal_spr(palette_splash);
    pal_bright(0);

    vram_adr(NAMETABLE_A);
    vram_fill(TILE_EMPTY, 32 * 30);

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
    if (stop_bgm) bgm_stop();
    set_vram_update(NULL);
    oam_clear();
    ppu_off();
    pal_bg(palette_bg);
    pal_spr(palette_spr);
    pal_bright(4);
    vram_adr(NAMETABLE_A);
    vram_fill(TILE_EMPTY, 32 * 30);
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

static void setup_menu_screen(void) {
    begin_screen_off(1);
    draw_attr_list(menu_attrs);
    draw_divider_off(6, 7, 20);
    draw_divider_off(4, 20, 24);
    draw_text_list(menu_texts);
    ppu_on_all();
    menu_dirty = 1;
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

static void setup_options_screen(void) {
    begin_screen_off(1);
    draw_attr_list(options_attrs);
    draw_divider_off(6, 5, 20);
    draw_divider_off(4, 23, 24);
    draw_text_list(options_texts);
    ppu_on_all();
    EXT->opt_dirty = 1;
}

static void update_options_vbuf(void) {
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
    "\x04\x04" "4/6 VS & GAUNTLET (9-11)\0"
    "\x02\x07" "9. KAARTENHELD GAUNTLET\0"
    "\x05\x08" "4-STAGE BOSS RUSH:\0"
    "\x05\x0A" "STG1 SLM: EASY / CLEAN\0"
    "\x05\x0B" "STG2 GOB: MED  / CLEAN\0"
    "\x05\x0C" "STG3 MIM: MED  / MESSY\0"
    "\x05\x0D" "BOSS BOS: HARD / MESSY\0"
    "\x02\x0F" "10. VS CPU BOT\0"
    "\x06\x10" "EASY/MED/HARD + SETS\0"
    "\x02\x12" "11. 2P LOCAL VERSUS\0"
    "\x06\x13" "2 PADS + FT1/3/5+HDCP\0"
    "\x02\x16" "GAUNT: START ADVANCES FOE\0"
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

static void setup_manual_screen(void) {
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

static void setup_scores_screen(void) {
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

static void setup_credits_screen(void) {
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

static void setup_solo_screen(void) {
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
    "\x0F\x08" "P1\0"
    "\x02\x1B" "P1 L:000\0"
    "\xFF";

static void setup_versus_screen(void) {
    begin_screen_off(0);
    draw_attr_list(versus_attrs);
    draw_text_list(versus_texts);

    if (game_mode == GMODE_GAUNTLET) text_off(14, 1, boss_stage_lbl[EXT->gauntlet_stage & 3]);
    else text_off(15, 1, "VS");

    draw_well_frame_off(VS_P1_X, VS_Y);
    draw_well_frame_off(VS_P2_X, VS_Y);
    draw_garb_meter_off(13, VS_Y);
    draw_garb_meter_off(18, VS_Y);

    if (game_mode == GMODE_GAUNTLET) {
        text_off(14, 11, boss_tag[EXT->gauntlet_stage & 3]);
        text_off(19, 27, boss_tag[EXT->gauntlet_stage & 3]);
        text_off(23, 27, "L:000");
    } else {
        text_off(15, 11, (game_mode == GMODE_VS_CPU) ? "AI" : "P2");
        text_off(20, 27, (game_mode == GMODE_VS_CPU) ? "AI L:000" : "P2 L:000");
    }

    ppu_on_all();
}

/* ---------- Live Incremental VBlank Rendering ---------- */

/* Direct tile mapping LUT for cell value 0..8 (exported for 6502 fast_flush_row) */
const unsigned char cell_to_tile[9] = {
    TILE_GRID,
    TILE_BLK_BASE + 0, TILE_BLK_BASE + 1, TILE_BLK_BASE + 2, TILE_BLK_BASE + 3,
    TILE_BLK_BASE + 4, TILE_BLK_BASE + 5, TILE_BLK_BASE + 6,
    TILE_GARBAGE
};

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
            unsigned char ft = (p->clear_timer & 2) ? TILE_CLEAR : TILE_EMPTY;
            dst = &vram_buf[vram_len];
            *dst++ = zp_vhi;
            *dst++ = zp_vlo;
            *dst++ = W;
            for (x = 0; x < W; x++) *dst++ = ft;
            vram_len = (unsigned char)(vram_len + 13);
            still_dirty = 1;
        } else if (mode == MODE_SOLO && game_mode == GMODE_INVIS && p->clear_timer == 0) {
            /* Invisible Phantom mode: locked blocks hide behind TILE_GRID until cleared */
            dst = &vram_buf[vram_len];
            *dst++ = zp_vhi;
            *dst++ = zp_vlo;
            *dst++ = W;
            for (x = 0; x < W; x++) *dst++ = TILE_GRID;
            vram_len = (unsigned char)(vram_len + 13);
            p->dirty_row[r] = 0;
        } else {
            zp_grid = &p->grid[row_off[r]];
            fast_flush_row();
            p->dirty_row[r] = 0;
        }
        sent++;
    }
    if (!still_dirty) p->any_dirty = 0;
}

static unsigned char queue_mini_piece(unsigned char tx, unsigned char ty, unsigned char type) {
    unsigned char buf[2][4];
    unsigned char i;
    memset(buf, TILE_EMPTY, 8);
    if (type < 7) {
        unsigned char tile = (unsigned char)(TILE_BLK_BASE + type);
        unsigned char sh = sh_off_tbl[type];
        zp_shx = &shape_x_flat[sh];
        zp_shy = &shape_y_flat[sh];
        for (i = 0; i < 4; i++) {
            unsigned char cx = zp_shx[i];
            unsigned char cy = zp_shy[i];
            if (cy < 2 && cx < 4) buf[cy][cx] = tile;
        }
    }
    if (!vbuf_horz(tx, ty, buf[0], 4)) return 0;
    if (!vbuf_horz(tx, (unsigned char)(ty + 1), buf[1], 4)) return 0;
    return 1;
}

static void flush_solo_hud(void) {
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

static void flush_versus_garb(Player *p, unsigned char gx) {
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

static void flush_versus_hud(void) {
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

    /* Draw ghost piece when enabled in Options and piece is above floor */
    if (rec.opt_ghost && zp_p->ghost_y > zp_p->y) {
        zp_fo_py = zp_p->ghost_y;
        zp_fo_tile = TILE_SPR_GHOST;
        zp_fo_pal = 1;
        fast_oam4();
    }
}

/* Draw sprite overlay string directly into OAM (keep <= 8 non-space chars per line!) */
static void draw_sprite_banner(unsigned char sx, unsigned char sy, const char *s, unsigned char pal) {
    unsigned char oid = oam_id;
    while (*s) {
        if (*s != ' ') {
            OAM_MEM[oid]     = sy;
            OAM_MEM[oid + 1] = (unsigned char)*s;
            OAM_MEM[oid + 2] = pal;
            OAM_MEM[oid + 3] = sx;
            oid = (unsigned char)(oid + 4);
        }
        sx = (unsigned char)(sx + 8);
        s++;
    }
    oam_id = oid;
}

/* ---------- Mode Transitions ---------- */

static void start_game(void) {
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
    }
    bgm_stop();
    bgm_fast = 0;
    bot_reset();

    init_player(&p1, start_level);
    init_player(&p2, start_level);
    if (is_vs) {
        mode = MODE_VERSUS;
        prev_mode = MODE_VERSUS;
        setup_versus_screen();
    } else {
        mode = MODE_SOLO;
        prev_mode = MODE_SOLO;
        setup_solo_screen();
    }
}

static void update_menu_vbuf(void) {
    static const unsigned char menu_y[8] = { 9, 11, 13, 15, 16, 17, 18, 19 };
    unsigned char i;
    char num[4];
    if (!menu_dirty) return;
    /* Kaartenheld pointing-hand cursor (TILE_CURSOR = 0x12) */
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
    } else {
        vbuf_str(8, 11, "LEVEL: ", 7);
        fmt_u16(start_level, num, 2);
        num[2] = ' '; num[3] = ' ';
        vbuf_str(15, 11, num, 4);
    }

    vbuf_str(15, 13, bgm_names[bgm_choice], 7);
    menu_dirty = 0;
}

static unsigned char step_wrap(unsigned char v, unsigned char maxv, unsigned char right) {
    if (right) return (v >= maxv) ? 0 : (unsigned char)(v + 1);
    return (v == 0) ? maxv : (unsigned char)(v - 1);
}

static void draw_menu_nav_hints(unsigned char y1) {
    draw_sprite_banner(96, y1, "STA:PLAY", 0);
    draw_sprite_banner(96, (unsigned char)(y1 + 16), "SEL:MENU", 3);
}

static void go_menu_sfx(void) {
    mode = MODE_MENU;
    setup_menu_screen();
    sfx_trigger(SFX_ACCEPT);
}

static void update_border_pal(void) {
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

        pad1 = pad_poll(0);
        pad2 = pad_poll(1);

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
                    if (game_mode == GMODE_VS_CPU) bot_level = step_wrap(bot_level, 2, right);
                    else if (game_mode == GMODE_GAUNTLET) EXT->gauntlet_stage = step_wrap(EXT->gauntlet_stage, 3, right);
                    else start_level = (unsigned char)(1 + step_wrap((unsigned char)(start_level - 1), 14, right));
                } else {
                    bgm_choice = step_wrap(bgm_choice, 2, right);
                }
                menu_dirty = 1;
                sfx_trigger(SFX_MENU);
            } else if (pr1 & (PAD_START | PAD_A)) {
                if (menu_choice < 4) {
                    start_game();
                } else {
                    EXT->opt_sel = 0;
                    if (menu_choice == 4)      { mode = MODE_OPTIONS; setup_options_screen(); }
                    else if (menu_choice == 5) { mode = MODE_MANUAL;  setup_manual_screen(); }
                    else if (menu_choice == 6) { mode = MODE_SCORES;  setup_scores_screen(); }
                    else                       { mode = MODE_CREDITS; setup_credits_screen(); }
                }
                sfx_trigger(SFX_ACCEPT);
            }
            if (mode == MODE_MENU) {
                update_menu_vbuf();
            }
        } else if (mode == MODE_MANUAL) {
            unsigned char pr1 = (unsigned char)(pad1 & (unsigned char)~old1);
            if (pr1 & (PAD_LEFT | PAD_RIGHT | PAD_A)) {
                EXT->opt_sel = step_wrap(EXT->opt_sel, 5, (pr1 & PAD_LEFT) ? 0 : 1);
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
                update_options_vbuf();
            }
        } else if (mode == MODE_SCORES) {
            unsigned char pr1 = (unsigned char)(pad1 & (unsigned char)~old1);
            if ((pad1 & PAD_SELECT) && (pr1 & PAD_B)) {
                rec_reset_all();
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

            if (countdown_tmr > 0) {
                if (countdown_tmr == 75 || countdown_tmr == 55 || countdown_tmr == 35) {
                    sfx_trigger(SFX_COUNT);
                } else if (countdown_tmr == 15) {
                    sfx_trigger(SFX_GO);
                    bgm_start(bgm_choice);
                }
                countdown_tmr--;
            } else if ((pad1 & PAD_SELECT) && (pr1 & PAD_START)) {
                /* Instant Quick-Restart (SELECT + START) */
                start_game();
                sfx_trigger(SFX_MENU);
                continue;
            } else if ((pr1 & PAD_START) || (game_mode == GMODE_VS_2P && (pr2 & PAD_START))) {
                prev_mode = mode;
                mode = MODE_PAUSE;
                bgm_pause(1);
                sfx_trigger(SFX_MENU);
            } else {
                if (EXT->run_frames < 60000u) EXT->run_frames++;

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

                {
                    unsigned char p1_seq = p1.piece_seq;
                    unsigned char p2_seq = p2.piece_seq;
                    update_player(&p1, pad1, old1, 1);
                    if (mode == MODE_VERSUS) {
                        if (game_mode == GMODE_VS_CPU || game_mode == GMODE_GAUNTLET) {
                            /* Never stack bot AI with P1 lock or idle bag refill on the same frame */
                            if (p1.piece_seq != p1_seq || p1.bag_count <= 7 || p2.bag_count <= 7) {
                                pad2 = 0;
                            } else {
                                pad2 = bot_get_pad(&p2);
                            }
                        }
                        update_player(&p2, pad2, old2, 2);
                    }
                    /* If a player just spawned/locked this frame, defer VRAM row flush 1 frame
                     * so lock + spawn + row flush never stack on the same VBlank! */
                    if (p1.piece_seq != p1_seq || p2.piece_seq != p2_seq) {
                        vram_len = 1; /* skip row/HUD flush this frame only (reset below!) */
                    }
                }

                if (p1.over || (mode == MODE_VERSUS && p2.over)) {
                    prev_mode = mode;
                    bgm_stop();
                    bgm_fast = 0;
                    EXT->danger = 0;
                    EXT->zone_tmr = 0;
                    update_border_pal();
                    if (mode == MODE_VERSUS) {
                        unsigned char goal = set_goals[rec.opt_sets % 3];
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
                        bgm_start((winner == 1 || (game_mode == GMODE_VS_2P && winner == 2)) ? BGM_VICTORY : BGM_GAMEOVER);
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
            if ((pr1 & PAD_START) || (game_mode == GMODE_VS_2P && (pr2 & PAD_START))) {
                mode = prev_mode;
                bgm_pause(0);
                sfx_trigger(SFX_ACCEPT);
            } else if (pr1 & PAD_SELECT) {
                go_menu_sfx();
            } else {
                draw_sprite_banner(104, 95,  "PAUSED",   1);
                draw_menu_nav_hints(111);
            }
        } else if (mode == MODE_GAMEOVER) {
            unsigned char pr1 = (unsigned char)(pad1 & (unsigned char)~old1);
            if (prev_mode == MODE_VERSUS) {
                flush_versus_hud();
            } else {
                flush_solo_hud();
            }
            if (pr1 & PAD_START) {
                if (game_mode == GMODE_GAUNTLET && winner == 1 && !EXT->match_over) {
                    EXT->gauntlet_stage++;
                }
                start_game();
            } else if (pr1 & PAD_SELECT) {
                go_menu_sfx();
            } else {
                char pps_s[8];
                if (prev_mode == MODE_SOLO) {
                    if (solo_result == 1)      draw_sprite_banner(104, 79, "CLEAR!",   2);
                    else if (solo_result == 2) draw_sprite_banner(96,  79, "TIME UP!", 1);
                    else                       draw_sprite_banner(96,  79, "GAMEOVER", 3);
                } else if (game_mode == GMODE_GAUNTLET) {
                    if (winner == 1 && EXT->match_over) draw_sprite_banner(96, 79, "DUNGEON!", 2);
                    else if (winner == 1)               draw_sprite_banner(96, 79, "NEXT FOE", 2);
                    else                                draw_sprite_banner(96, 79, "DEFEATED", 3);
                } else if (winner == 1) {
                    draw_sprite_banner(96, 79, EXT->match_over ? "P1 CHAMP" : "P1 WINS!", 2);
                } else if (winner == 2) {
                    const char *w2 = (game_mode == GMODE_VS_CPU)
                        ? (EXT->match_over ? "AI CHAMP" : "AI WINS!")
                        : (EXT->match_over ? "P2 CHAMP" : "P2 WINS!");
                    draw_sprite_banner(96, 79, w2, 0);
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
                draw_menu_nav_hints(127);
            }
        }

        oam_hide_rest(oam_id);
        vbuf_commit();
        old1 = pad1;
        old2 = pad2;
    }
}
