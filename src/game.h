/*
 * Blockenheld — Shared types, constants, WRAM layout, and cross-bank API.
 * Mapper 1 (MMC1): 64 KB PRG-ROM (Banks 0..2 switchable @ $8000, Bank 3 fixed @ $C000).
 * License: GNU AGPL v3 (see ../LICENSE).
 */
#ifndef GAME_H
#define GAME_H

#include <neslib.h>
#include <stdint.h>
#include <string.h>

#define W 10
#define H 20
#define GRID_SIZE 200
#define EMPTY   0
#define GARBAGE 8

/* Screen / Game States */
#define MODE_SPLASH    0
#define MODE_MENU      1
#define MODE_SOLO      2
#define MODE_VERSUS    3
#define MODE_PAUSE     4
#define MODE_GAMEOVER  5
#define MODE_CREDITS   6
#define MODE_SCORES    7
#define MODE_OPTIONS   8
#define MODE_MANUAL    9
#define MODE_4P_SETUP 10
#define MODE_4P       11

/* Selectable Game Modes (12 total) */
#define GMODE_MARATHON 0
#define GMODE_SPRINT   1
#define GMODE_ULTRA    2
#define GMODE_DIG      3
#define GMODE_CHEESE   4
#define GMODE_MASTER   5
#define GMODE_INVIS    6
#define GMODE_4WIDE    7
#define GMODE_GAUNTLET 8
#define GMODE_MULTI    9
#define GMODE_COUNT    10

/* Multiplayer slot configuration (each of P1..P4 in unified Multiplayer lobby) */
#define SLOT_HUMAN 0
#define SLOT_CPU   1
#define SLOT_OFF   2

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

/* Well origins in nametable tiles (1P/2P 8x8 modes) */
#define SOLO_X   10
#define SOLO_Y    6
#define VS_P1_X   2
#define VS_P2_X  20
#define VS_Y      6

/* SFX & BGM IDs (mirrors src/sfx.h) */
#define SFX_NONE     0
#define SFX_MOVE     1
#define SFX_ROTATE   2
#define SFX_LOCK     3
#define SFX_HARDDROP 4
#define SFX_HOLD     5
#define SFX_CLEAR    6
#define SFX_QUAD     7
#define SFX_GARBAGE  8
#define SFX_MENU     9
#define SFX_ACCEPT   10
#define SFX_BOOT     11
#define SFX_COUNT    12
#define SFX_GO       13

#define BGM_TYPE_A   0
#define BGM_TYPE_B   1
#define BGM_OFF      2
#define BGM_TITLE    3
#define BGM_VICTORY  4
#define BGM_GAMEOVER 5
#define BGM_MIMIC_INTRO 6
#define BGM_MIMIC    7
#define BGM_BOSS     8
#define BGM_CASINO   9
#define BGM_BLKA     10
#define BGM_BLKB     11
#define BGM_BLKC     12

/* Piece IDs & CHR tiles */
#define PIECE_I 0
#define PIECE_J 1
#define PIECE_L 2
#define PIECE_O 3
#define PIECE_S 4
#define PIECE_T 5
#define PIECE_Z 6
#define SH_OFF(t, r) ((unsigned char)(((t) << 4) + ((r) << 2)))

#define APO_DAS            8
#define APO_ARR            2
#define APO_SFR            2
#define APO_LOCK_DELAY     30
#define APO_LOCK_MOVES     15
#define APO_GARBAGE_DELAY  60
#define APO_GARBAGE_GRACE  60
#define APO_CLEAR_FLASH    8

#define TILE_BLANK      0x00
#define TILE_WELL_GRID  0x01
#define TILE_FRM_L      0x02
#define TILE_FRM_R      0x03
#define TILE_FRM_T      0x04
#define TILE_FRM_B      0x05
#define TILE_FRM_TL     0x06
#define TILE_FRM_TR     0x07
#define TILE_FRM_BL     0x08
#define TILE_FRM_BR     0x09
#define TILE_BAR_ET     0x0A
#define TILE_BAR_EM     0x0B
#define TILE_BAR_EB     0x0C
#define TILE_BAR_FT     0x0D
#define TILE_BAR_FM     0x0E
#define TILE_BAR_FB     0x0F
#define TILE_DIVIDER    0x10
#define TILE_CLEAR_FL   0x11
#define TILE_CURSOR     0x12
#define TILE_BLK_BASE   0x80
#define TILE_BLK_GARB   0x87
#define TILE_QTILE_BASE 0xD0
#define TILE_QGARB_BASE 0xE0
#define TILE_QFLASH_TOP 0xF0
#define TILE_QFLASH_BOT 0xF1
#define TILE_QFLASH_ALL 0xF2

#define TILE_SPR_GHOST  0x04
#define TILE_SPR_FLASH  0x06

/* 4P Garbage Target Rules */
#define TGT_ALL   0
#define TGT_NEXT  1
#define TGT_RAND  2

#define GARB_SLOTS   4
#define VRAM_BUF_MAX 96
#define OAM_MEM ((unsigned char *)0x0200)

/* Bot constants */
#define BOT_EASY  0
#define BOT_MED   1
#define BOT_HARD  2
#define BOT_IDLE  0
#define BOT_SCAN  1
#define BOT_THINK 2
#define BOT_ACT   3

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

/* Extended runtime state + 4P Battle config/state in WRAM $6080 */
typedef struct {
    unsigned char shake_tmr;
    unsigned char danger;
    unsigned char opt_sel;
    unsigned char opt_dirty;
    unsigned char zone_meter;     /* 0..16 */
    unsigned char zone_tmr;       /* >0 while Zone active */
    unsigned char zone_lines;     /* stacked rows in Zone */
    unsigned char gauntlet_stage; /* 0=SLIME, 1=KOBOLD, 2=MIMIC, 3=BOSS */
    unsigned char match_over;     /* 1 = set winner or gauntlet complete */
    unsigned long run_frames;
    unsigned int  p1_pieces;
    unsigned char pps10;          /* PPS * 10 */
    unsigned char best_combo;
    unsigned char irs_pad;        /* current controller state for IRS/IHS */
    /* Unified Multiplayer (2P/3P/4P) configuration & state */
    unsigned char fp_target;      /* 0=ALL, 1=NEXT, 2=RAND */
    unsigned char fp_slot[4];     /* 0=HUMAN, 1=CPU, 2=OFF */
    unsigned char fp_bot_lvl;     /* 0=EASY, 1=MED, 2=HARD */
    unsigned char fp_wins[4];     /* round wins P1..P4 */
    unsigned char fp_pads[4];     /* current frame controller state */
    unsigned char fp_olds[4];     /* previous frame controller state */
    unsigned char fp_flush_turn;  /* 0..3 round-robin VRAM flush */
    unsigned char fp_bot_turn;    /* 0..3 round-robin AI think */
    unsigned char fp_cur_idx;     /* 0..3 active player in update_player */
    unsigned char fp_pending_atk; /* outgoing garbage from lock_piece */
    unsigned char fp_inited;      /* 1 once default Multiplayer setup initialized */
    unsigned char mp_2p_idx[2];   /* active slot indices (0..3) in 2P full-size VS */
} ExtState;

/* Per-bot incremental AI state (4 instances in WRAM $6600) */
typedef struct {
    unsigned char phase;
    unsigned char cur_rot;
    signed char   cur_x;
    unsigned char best_rot;
    signed char   best_x;
    signed int    best_score;
    unsigned char move_tick;
    unsigned char last_seq;
    unsigned char scan_row;
    unsigned char top_y[W];
    unsigned char row_cnt[H];
} BotState;

/* WRAM ($6000-$7FFF) memory map */
#define SRAM_RECORDS     ((volatile unsigned char *)0x6000) /* Primary checksummed save slot */
#define SRAM_RECORDS_BAK ((volatile unsigned char *)0x7F00) /* Redundant backup save slot */
#define REC              (*(Records *)0x6040)
#define rec          REC
#define EXT          ((ExtState *)0x6080)
#define FP_P         ((Player *)0x6100)     /* 4 x 287 B = 1,148 B ($6100..$657B) */
#define p1           (FP_P[0])
#define p2           (FP_P[1])
#define BOT4         ((BotState *)0x6600)   /* 4 x 40 B  =   160 B ($6600..$669F) */

extern Player *const fp_ptrs[4];
extern BotState *const bot_ptrs[4];
extern const unsigned char row_off[H];
extern const unsigned char shape_x_flat[112];
extern const unsigned char shape_y_flat[112];
extern const unsigned char cell_to_tile[9];
extern const unsigned char piece_spr_tile[7];
extern const unsigned char piece_spr_pal[7];
extern const unsigned char palette_splash[16];
extern const unsigned char palette_themes[4][16];
extern const unsigned char palette_spr[16];
extern const char callout_str[11][7];
extern const char gmode_names[GMODE_COUNT][11];
extern const char solo_headers[8][19];
extern const char bgm_names[9][8];
extern const char bot_names[3][5];
extern const char theme_names[4][9];
extern const char boss_tag[4][4];
extern const char boss_stage_lbl[4][5];
extern const unsigned char boss_ai[4];
extern const unsigned char boss_delay[4];
extern const unsigned char boss_messy[4];
extern const unsigned char set_goals[3];
extern const unsigned char nt_row_hi[30];
extern const unsigned char nt_row_lo[30];

#define palette_bg (palette_themes[rec.opt_theme & 3])

extern unsigned char oam_id;
extern unsigned char zp_fo_wx, zp_fo_wy, zp_fo_tile, zp_fo_pal, zp_fo_off;
extern signed char zp_fo_px, zp_fo_py;
extern unsigned char *zp_grid;
extern unsigned char *zp_dirty;
extern unsigned char zp_vhi, zp_vlo;
#pragma zpsym("oam_id")
#pragma zpsym("zp_fo_wx")
#pragma zpsym("zp_fo_wy")
#pragma zpsym("zp_fo_tile")
#pragma zpsym("zp_fo_pal")
#pragma zpsym("zp_fo_off")
#pragma zpsym("zp_fo_px")
#pragma zpsym("zp_fo_py")
#pragma zpsym("zp_grid")
#pragma zpsym("zp_dirty")
#pragma zpsym("zp_vhi")
#pragma zpsym("zp_vlo")

extern unsigned char vram_buf[VRAM_BUF_MAX];
extern unsigned char vram_len;
#define attr_buf vram_buf

extern unsigned char cur_bank;
extern unsigned char mode;
extern unsigned char prev_mode;
extern unsigned char game_mode;
extern unsigned char splash_timer;
extern unsigned char menu_choice;
extern unsigned char start_level;
extern unsigned char bgm_choice;
unsigned char gauntlet_bgm(void);
extern unsigned char bot_level;
extern unsigned char pad1, pad2, old1, old2;
extern unsigned char frame_cnt;
extern unsigned char winner;
extern unsigned char solo_result;
extern unsigned char new_record;
extern unsigned char wins1, wins2;
extern unsigned char menu_dirty;
extern unsigned char countdown_tmr;
extern unsigned char clock_sub;
extern unsigned int  clock_secs;
extern unsigned char dig_left;

extern void __fastcall__ fast_qpiece_oam(void);
extern void __fastcall__ fast_qpiece_pair(unsigned char opt_ghost);
extern void __fastcall__ fast_flush_qrow(void);
extern unsigned char __fastcall__ fast_collision(void);
extern unsigned char __fastcall__ fast_shift_up(unsigned char rows);
extern void __fastcall__ fast_collapse_rows(unsigned char clear_cnt);
extern void __fastcall__ fast_bot_scan(unsigned char start_row);
extern signed int __fastcall__ fast_bot_eval(void);
extern unsigned char __fastcall__ fast_bot_think_step(unsigned char max_r);
extern unsigned char __fastcall__ fast_bot_act(unsigned char lvl);
extern void __fastcall__ fast_bot_copy(unsigned char load);

/* Fixed-Bank 3 functions callable from any bank */
void bank_switch(unsigned char b);
void sfx_init(void);
void sfx_trigger(unsigned char id);
void bgm_start(unsigned char track);
void bgm_pause(unsigned char paused);
void bgm_stop(void);
void bgm_set_fast(unsigned char fast);
void sfx_update(void);

unsigned int nt_addr(unsigned char x, unsigned char y);
void attr_clear(unsigned char pal);
void attr_set_quad(unsigned char tx, unsigned char ty, unsigned char pal);
void attr_rect(unsigned char x, unsigned char y, unsigned char w, unsigned char h, unsigned char pal);
void attr_flush_off(void);
void put_off(unsigned char x, unsigned char y, unsigned char tile);
void text_off(unsigned char x, unsigned char y, const char *s);
void draw_attr_list(const unsigned char *p);
void draw_text_list(const char *s);
void vbuf_reset(void);
void vbuf_commit(void);
unsigned char vbuf_horz(unsigned char x, unsigned char y, const unsigned char *data, unsigned char len);
unsigned char vbuf_str(unsigned char x, unsigned char y, const char *s, unsigned char len);
unsigned char vbuf_vert(unsigned char x, unsigned char y, const unsigned char *data, unsigned char len);
void fmt_u32(unsigned long val, char *out, unsigned char digits);
void fmt_u16(unsigned int val, char *out, unsigned char digits);
void fmt_time(unsigned int total_secs, char *out);
unsigned char step_wrap(unsigned char v, unsigned char maxv, unsigned char right);
void seed_entropy(unsigned char input);
unsigned char rnd8(unsigned char n);
unsigned char collision(Player *p, signed char px, signed char py, unsigned char rot);
void init_player(Player *p, unsigned char lvl);
void append_bag(Player *p);
void update_player(Player *p, unsigned char pad, unsigned char old, unsigned char player_no);
void queue_garbage(Player *target, unsigned char amt);
void mark_all_rows_dirty(Player *p);
void draw_sprite_banner(unsigned char sx, unsigned char sy, const char *s, unsigned char pal);
void update_border_pal(void);
void go_menu_sfx(void);
void start_game(void);

/* Bank 0 functions (src/sfx.c & src/screens.c) */
void sfx_init_b0(void);
void sfx_trigger_b0(unsigned char id);
void bgm_start_b0(unsigned char track);
void bgm_pause_b0(unsigned char paused);
void bgm_stop_b0(void);
void bgm_set_fast_b0(unsigned char fast);
void sfx_update_b0(void);

void setup_splash_screen(void);
void setup_menu_screen(void);
void update_menu_vbuf(void);
void setup_options_screen(void);
void update_options_vbuf(void);
void setup_manual_screen(void);
void setup_scores_screen(void);
void setup_credits_screen(void);
void setup_solo_screen(void);
void setup_versus_screen(void);
void flush_solo_hud(void);
void flush_versus_garb(Player *p, unsigned char gx);
void flush_versus_hud(void);
void draw_menu_nav_hints(unsigned char y1);

/* Bank 1 functions (src/bot.c & src/mode4p.c) */
void bot_reset_b1(void);
unsigned char bot_get_pad_slot_b1(unsigned char idx, Player *p);
unsigned char bot_get_pad_b1(Player *p);
void bot4_reset_b1(void);
unsigned char bot4_think_tick_b1(unsigned char budget);
unsigned char bot4_act_pad_b1(unsigned char idx, Player *p);

void setup_4p_setup_b1(void);
void step_4p_setup_b1(void);
void start_4p_game_b1(void);
void step_4p_game_b1(void);
void draw_4p_frame_b1(void);
void flush_4p_gameover_b1(void);

/* Bank 2 functions (src/engine.c) */
void rec_save_sram_b2(void);
void rec_reset_all_b2(void);
void rec_load_sram_b2(void);
void rec_record_finish_b2(void);
void zone_release_b2(void);
void init_player_b2(Player *p, unsigned char lvl);
void queue_garbage_b2(Player *target, unsigned char amt);
void update_player_b2(Player *p, unsigned char pad, unsigned char old, unsigned char player_no);

#endif /* GAME_H */
