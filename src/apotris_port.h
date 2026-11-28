/*
 * Blockenheld — NES port of Apotris core gameplay tables & tuning.
 *
 * Based on Apotris (https://gitea.com/akouzoukos/apotris, https://apotris.com)
 * by akouzoukos and contributors, licensed under GNU AGPL v3.
 *
 * Ported from Apotris (https://gitea.com/akouzoukos/apotris):
 *   - source/tetromino.cpp: tetrominos[7][4], kicks[2][2][4][5][2],
 *     scoring[17][3], comboTable[20], gravity[19] (converted to 8.8 fixed-point)
 *   - include/blockEngine.hpp & source/blockEngine.cpp:
 *     Pieces enum order (I,J,L,O,S,T,Z), Tuning (DAS=8, ARR=2, SFR=2),
 *     lockMoveCounter=15, 30f lock delay, 60f garbage grace timer,
 *     7-bag queue, T-spin 3-corner rule, Perfect Clear, B2B & garbage cancelling.
 *
 * License: GNU AGPL v3 (see ../LICENSE).
 */
#ifndef APOTRIS_PORT_H
#define APOTRIS_PORT_H

/* Native Apotris piece indices (include/blockEngine.hpp) */
#define PIECE_I 0
#define PIECE_J 1
#define PIECE_L 2
#define PIECE_O 3
#define PIECE_S 4
#define PIECE_T 5
#define PIECE_Z 6

/* Apotris tetromino shapes: flat 112-byte tables (28 states x 4 cells)
 * Exported non-static so 6502 fast_oam4 assembly can index directly! */
const unsigned char shape_x_flat[112] = {
    /* 0: I */ 0,1,2,3, 2,2,2,2, 0,1,2,3, 1,1,1,1,
    /* 1: J */ 0,0,1,2, 1,2,1,1, 0,1,2,2, 1,1,0,1,
    /* 2: L */ 2,0,1,2, 1,1,1,2, 0,1,2,0, 0,1,1,1,
    /* 3: O */ 1,2,1,2, 1,2,1,2, 1,2,1,2, 1,2,1,2,
    /* 4: S */ 1,2,0,1, 1,1,2,2, 1,2,0,1, 0,0,1,1,
    /* 5: T */ 1,0,1,2, 1,1,2,1, 0,1,2,1, 1,0,1,1,
    /* 6: Z */ 0,1,1,2, 2,1,2,1, 0,1,1,2, 1,0,1,0
};

const unsigned char shape_y_flat[112] = {
    /* 0: I */ 1,1,1,1, 0,1,2,3, 2,2,2,2, 0,1,2,3,
    /* 1: J */ 0,1,1,1, 0,0,1,2, 1,1,1,2, 0,1,2,2,
    /* 2: L */ 0,1,1,1, 0,1,2,2, 1,1,1,2, 0,0,1,2,
    /* 3: O */ 0,0,1,1, 0,0,1,1, 0,0,1,1, 0,0,1,1,
    /* 4: S */ 0,0,1,1, 0,1,1,2, 1,1,2,2, 0,1,1,2,
    /* 5: T */ 0,1,1,1, 0,1,1,2, 1,1,1,2, 0,1,1,2,
    /* 6: Z */ 0,0,1,1, 0,1,1,2, 1,1,2,2, 0,1,1,2
};

#ifdef APOTRIS_ENGINE_TABLES
/* Byte offset into shape_x_flat/shape_y_flat: ((piece << 2) | rot) << 2 */
static const unsigned char sh_off_tbl[7] = { 0, 16, 32, 48, 64, 80, 96 };
#ifndef SH_OFF
#define SH_OFF(t, r) ((unsigned char)(sh_off_tbl[(t)] + (unsigned char)(((r) & 3) << 2)))
#endif

/*
 * Apotris SRS wall kicks: kicks[is_I][dir: 0=CW, 1=CCW][from_rot][test][dx,dy]
 * Directly from Apotris source/tetromino.cpp lines 3460-3483.
 * Note: Apotris already uses screen coordinates (y+ = down, y- = up),
 * so apply directly as (x + dx, y + dy).
 */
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
#endif /* APOTRIS_ENGINE_TABLES */

/* Apotris default Tuning (include/blockEngine.hpp) */
#define APO_DAS            8   /* frames before auto-repeat */
#define APO_ARR            2   /* frames between auto-repeat steps */
#define APO_SFR            2   /* frames per soft-drop row */
#define APO_LOCK_DELAY    30   /* 0.5s grounded lock delay */
#define APO_LOCK_MOVES    15   /* max grounded move/rotate resets */
#define APO_GARBAGE_DELAY 60   /* 1.0s incoming garbage grace timer */
#define APO_CLEAR_FLASH    8   /* frames to flash cleared rows */

/* Active piece sprite tile + palette mapping (Kaartenheld Red / Blue / Green / Gold / Purple):
 *   Spr Pal 0 (Blue):        Mage Blue(1), Water Blue(2), White(3)  -> I(0x01,p0), J(0x02,p0)
 *   Spr Pal 1 (Wood/Gold):   Wood(1), Card Gold(2), Fire Gold(3)    -> L(0x08,p1), O(0x03,p1), Ghost(0x04,p1)
 *   Spr Pal 2 (Green/Pois):  Poison(1), Forest Grn(2), White(3)     -> S(0x09,p2), T(0x0A,p2)
 *   Spr Pal 3 (Crimson Red): Curtain Red(1), Heart Red(2), White(3) -> Z(0x0B,p3)
 */
const unsigned char piece_spr_tile[7] = { 0x01, 0x02, 0x08, 0x03, 0x09, 0x0A, 0x0B };
const unsigned char piece_spr_pal[7]  = { 0,    0,    1,    1,    2,    2,    3    };

/* BG locked-piece tile indices (Pattern Table 0, 0x80..0x86 = distinct Apotris textures) */
#define TILE_EMPTY     0x00
#define TILE_GRID      0x01
#define TILE_FRM_L     0x02
#define TILE_FRM_R     0x03
#define TILE_FRM_T     0x04
#define TILE_FRM_B     0x05
#define TILE_FRM_TL    0x06
#define TILE_FRM_TR    0x07
#define TILE_FRM_BL    0x08
#define TILE_FRM_BR    0x09
#define TILE_BAR_ET    0x0A
#define TILE_BAR_EM    0x0B
#define TILE_BAR_EB    0x0C
#define TILE_BAR_FT    0x0D
#define TILE_BAR_FM    0x0E
#define TILE_BAR_FB    0x0F
#define TILE_DIVIDER   0x10
#define TILE_CLEAR     0x11
#define TILE_BLK_BASE  0x80
#define TILE_GARBAGE   0x87
#define TILE_SPR_GHOST 0x04
#define TILE_SPR_FLASH 0x06

#endif /* APOTRIS_PORT_H */
