/*
 * Blockenheld (Apotris NES Port) — NES 2A03 APU SFX + Chiptune BGM driver.
 * License: GNU AGPL v3 (see ../LICENSE).
 *
 * Channel allocation:
 *   - Pulse 1 ($4000..$4003) + Noise ($400C..$400F): Crisp SFX; plays BGM
 *     harmony (CH3) when SFX is idle and ducks cleanly during SFX.
 *   - Pulse 2 ($4004..$4007): Lead square-wave chiptune melody
 *   - Triangle ($4008..$400B): Punchy staccato bassline (1 octave below Pulse)
 *
 * BGM tracks:
 *   - BGM_TYPE_A ("TYPE A"):  4-channel NES 2A03 arrangement (assets/music/blocken-type-A.rdaw).
 *   - BGM_TYPE_B ("TYPE B"):  4-channel NES 2A03 arrangement (assets/music/blocken-type-B.rdaw).
 *   - BGM_TYPE_C ("TYPE C"):  4-channel NES 2A03 arrangement (assets/music/blocken-type-C.rdaw).
 *   - BGM_TYPE_D ("TYPE D"):  4-channel NES 2A03 port of "casino.uge" by Jonas Bryan.
 *   - BGM_OFF:                Music off (SFX remain active).
 *   - BGM_TITLE:              2-channel NES 2A03 port of "title short.uge" (one-shot on menu entry).
 *   - BGM_VICTORY:            3-channel NES 2A03 port of "victory.uge" (one-shot on win).
 *   - BGM_GAMEOVER:           2-channel NES 2A03 port of "game over.uge" (on loss).
 *
 * SFX ported from Kaartenheld assets/sfx/ & assets/music/:
 *   - SFX_CLEAR   ("sfx hit.uge"):       P1 / 2P line clears
 *   - SFX_QUAD    ("chest opening.uge"): Quad (4-line) clear & Zone burst
 *   - SFX_GARBAGE ("sfx hurt.uge"):      P1 / 2P incoming/rising garbage
 *   - SFX_ACCEPT  ("sfx accept.uge"):    Menu accept / confirm
 */
#ifndef SFX_H
#define SFX_H

#define APU_SQ1_VOL   (*(volatile unsigned char *)0x4000)
#define APU_SQ1_SWEEP (*(volatile unsigned char *)0x4001)
#define APU_SQ1_LO    (*(volatile unsigned char *)0x4002)
#define APU_SQ1_HI    (*(volatile unsigned char *)0x4003)

#define APU_SQ2_VOL   (*(volatile unsigned char *)0x4004)
#define APU_SQ2_SWEEP (*(volatile unsigned char *)0x4005)
#define APU_SQ2_LO    (*(volatile unsigned char *)0x4006)
#define APU_SQ2_HI    (*(volatile unsigned char *)0x4007)

#define APU_TRI_CTRL  (*(volatile unsigned char *)0x4008)
#define APU_TRI_LO    (*(volatile unsigned char *)0x400A)
#define APU_TRI_HI    (*(volatile unsigned char *)0x400B)

#define APU_NOISE_VOL (*(volatile unsigned char *)0x400C)
#define APU_NOISE_LO  (*(volatile unsigned char *)0x400E)
#define APU_NOISE_HI  (*(volatile unsigned char *)0x400F)
#define APU_STATUS    (*(volatile unsigned char *)0x4015)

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

#define BGM_TYPE_A   0      /* "blocken-type-A.rdaw": looping theme (32-row, even steps) */
#define BGM_TYPE_B   1      /* "blocken-type-B.rdaw": looping theme (32-row, even steps) */
#define BGM_TYPE_C   2      /* "blocken-type-C.rdaw": looping theme (32-row, even steps) */
#define BGM_TYPE_D   3      /* "casino.uge": looping theme (64-row, tempo 4) */
#define BGM_OFF      4
#define BGM_TITLE    5
#define BGM_VICTORY  6
#define BGM_GAMEOVER 7

/* Unified NTSC 2A03 chromatic note indices (F3..A5; Triangle sounds 1 oct lower) */
#define N_REST 0
#define N_F3   1
#define N_Fs3  2
#define N_G3   3
#define N_Gs3  4
#define N_A3   5
#define N_Bb3  6
#define N_B3   7
#define N_C4   8
#define N_Cs4  9
#define N_D4   10
#define N_Ds4  11
#define N_E4   12
#define N_F4   13
#define N_Fs4  14
#define N_G4   15
#define N_Gs4  16
#define N_A4   17
#define N_Bb4  18
#define N_B4   19
#define N_C5   20
#define N_Cs5  21
#define N_D5   22
#define N_Ds5  23
#define N_E5   24
#define N_F5   25
#define N_Fs5  26
#define N_G5   27
#define N_Gs5  28
#define N_A5   29
#define N_HOLD 255

#include "sfx_songs.h"   /* generated: Blocken Type A-C + Type D (casino) row tables */

static const unsigned char note_per_lo[30] = {
    0x00, 0x80, 0x5C, 0x3A, 0x1A, 0xFB, 0xDF, 0xC4,
    0xAB, 0x93, 0x7C, 0x67, 0x52, 0x3F, 0x2D, 0x1C,
    0x0C, 0xFD, 0xEF, 0xE1, 0xD5, 0xC9, 0xBD, 0xB3,
    0xA9, 0x9F, 0x96, 0x8E, 0x86, 0x7E
};
static const unsigned char note_per_hi[30] = {
    0x00, 0x02, 0x02, 0x02, 0x02, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

/*
 * BGM_TITLE: "title short.uge" by Jonas Bryan (plays once on title/menu entry).
 * CH1 (50% duty SQ1) + CH2 (25% duty SQ2), tempo 6 (5.5f/step),
 * trigger mask 0xC5 (rows 0,2,6,7 of each 8-row bar) across bars 0..3 (<28), auto-stop.
 */
static const unsigned char bgm_ttl_ch1[4] = { N_Fs4, N_A4, N_B4, N_B3 };
static const unsigned char bgm_ttl_ch2[4] = { N_Cs5, N_D5, N_E5, N_Ds5 };

/*
 * BGM_VICTORY: "victory.uge" by Jonas Bryan (plays once on victory).
 * Tempo 4 (7.5f per even row = 16 steps 0..15):
 *   - CH1 (Pulse 2): 16-step ascending fanfare arpeggio
 *   - CH2 (Pulse 1) + CH3 (Triangle): 3 chord stabs at steps 3, 9, 15.
 */
static const unsigned char bgm_vic_ch1[16] = {
    N_F4,  N_Gs4, N_Bb4, N_Cs5, N_HOLD, N_HOLD,
    N_F4,  N_Gs4, N_Bb4, N_Ds5, N_HOLD, N_HOLD,
    N_Gs4, N_Bb4, N_Ds5, N_D5
};
static const unsigned char bgm_vic_ch2[3] = { N_F4, N_Gs4, N_F5 };
static const unsigned char bgm_vic_ch3[3] = { N_Gs4, N_F4, N_Bb4 };

/*
 * BGM_GAMEOVER: "game over.uge" by Jonas Bryan (plays on loss).
 * Tempo 6 x 4 rows = 22.5f/step, 2 orders x 16 steps (32 steps looping):
 *   - CH3 (Triangle, both orders): somber descending bass (P2)
 *   - CH1 (Pulse 2, order 1): haunting melody at steps 16,24,26,28,30 (P4).
 */
static const unsigned char bgm_go_ch3[16] = {
    N_Bb3,  N_HOLD, N_HOLD, N_F4,   N_E4,   N_HOLD, N_C4,   N_HOLD,
    N_Ds4,  N_HOLD, N_HOLD, N_HOLD, N_Cs4,  N_HOLD, N_C4,   N_HOLD
};
static const unsigned char bgm_go_ch1[8] = {
    N_D5, N_HOLD, N_HOLD, N_HOLD, N_G4, N_Bb4, N_F4, N_C5
};

static unsigned char sfx_id = 0;
static unsigned char sfx_tick = 0;

static unsigned char bgm_track = BGM_TYPE_A;
static unsigned char bgm_playing = 0;
static unsigned char bgm_order = 0;
static unsigned char bgm_step = 0;
static unsigned char bgm_tick = 0;
static unsigned char bgm_lead_env = 0;
static unsigned char bgm_harm_env = 0;
static unsigned char bgm_drum_env = 0;
static unsigned char bgm_fast = 0;

static void sfx_init(void) {
    APU_STATUS = 0x0F; /* Enable Pulse 1, Pulse 2, Triangle, Noise */
    APU_SQ1_VOL = 0x30;
    APU_SQ2_VOL = 0x30;
    APU_TRI_CTRL = 0x00;
    APU_NOISE_VOL = 0x30;
    sfx_id = 0;
    sfx_tick = 0;
    bgm_playing = 0;
    bgm_order = 0;
    bgm_step = 0;
    bgm_tick = 0;
    bgm_lead_env = 0;
    bgm_harm_env = 0;
    bgm_drum_env = 0;
}

static void bgm_pause(unsigned char paused) {
    if (paused) {
        bgm_playing = 0;
        APU_SQ2_VOL = 0x30;
        APU_TRI_CTRL = 0x00;
        if (sfx_id == 0) {
            APU_SQ1_VOL = 0x30;
            bgm_harm_env = 0;
        }
        if (bgm_drum_env != 0 && sfx_id == 0) {
            APU_NOISE_VOL = 0x30;
            bgm_drum_env = 0;
        }
    } else if (bgm_track != BGM_OFF) {
        bgm_playing = 1;
    }
}

static void bgm_stop(void) {
    bgm_pause(1);
    bgm_lead_env = 0;
}

static void bgm_start(unsigned char track) {
    bgm_track = track;
    if (track == BGM_OFF) {
        bgm_stop();
        return;
    }
    if (track >= BGM_TITLE && track <= BGM_GAMEOVER) sfx_id = 0;
    bgm_playing = 1;
    bgm_order = 0;
    bgm_step = 0;
    bgm_tick = 0;
    bgm_lead_env = 0;
    bgm_harm_env = 0;
    bgm_drum_env = 0;
    bgm_fast = 0;
    APU_TRI_CTRL = 0x00;
}
/* Per-channel SFX ownership so piece-move/rotate (Pulse 1) never interrupts
 * BGM drums (Noise), and lock/clear (Noise) never interrupts BGM harmony (Pulse 1). */
static unsigned char sfx_uses_noise(unsigned char id) {
    return (id == SFX_LOCK || id == SFX_HARDDROP || id == SFX_CLEAR || id == SFX_GARBAGE || id == SFX_ACCEPT);
}
static unsigned char sfx_uses_sq1(unsigned char id) {
    return (id != 0 && id != SFX_LOCK && id != SFX_CLEAR && id != SFX_GARBAGE && id != SFX_ACCEPT);
}

static void sfx_trigger(unsigned char id) {
    if (sfx_id != 0 && id < sfx_id && id <= SFX_ROTATE) return;
    if (sfx_id != 0) {
        if (sfx_uses_sq1(sfx_id)) APU_SQ1_VOL = 0x30;
        if (sfx_uses_noise(sfx_id)) APU_NOISE_VOL = 0x30;
    }
    sfx_id = id;
    sfx_tick = 0;
    if (sfx_uses_sq1(id)) bgm_harm_env = 0;    /* Duck BGM harmony on Pulse 1 only */
    if (sfx_uses_noise(id)) bgm_drum_env = 0;  /* Duck BGM drum on Noise only */
}

static void apu_tri_note(unsigned char note) {
    APU_TRI_CTRL = 0xFF;
    APU_TRI_LO = note_per_lo[note];
    APU_TRI_HI = (unsigned char)(note_per_hi[note] | 0x08);
}

static void apu_sq2_note(unsigned char vol, unsigned char note) {
    APU_SQ2_VOL = vol;
    APU_SQ2_SWEEP = 0x08;
    APU_SQ2_LO = note_per_lo[note];
    APU_SQ2_HI = (unsigned char)(note_per_hi[note] | 0x08);
}

static void apu_sq1_note(unsigned char vol, unsigned char note) {
    APU_SQ1_VOL = vol;
    APU_SQ1_SWEEP = 0x08;
    APU_SQ1_LO = note_per_lo[note];
    APU_SQ1_HI = (unsigned char)(note_per_hi[note] | 0x08);
}

/* Note output using the generated (wider-range) period table */
static void sg_note(unsigned char ch, unsigned char vol, unsigned char k) {
    unsigned char hi = (unsigned char)(sg_per_hi[k] | 0x08);
    if (ch == 0) {
        APU_SQ2_VOL = vol; APU_SQ2_SWEEP = 0x08; APU_SQ2_LO = sg_per_lo[k]; APU_SQ2_HI = hi;
    } else if (ch == 1) {
        APU_SQ1_VOL = vol; APU_SQ1_SWEEP = 0x08; APU_SQ1_LO = sg_per_lo[k]; APU_SQ1_HI = hi;
    } else {
        APU_TRI_CTRL = 0xFF; APU_TRI_LO = sg_per_lo[k]; APU_TRI_HI = hi;
    }
}

/* Row lookup in a generated song table (ch: 0 lead, 1 harmony, 2 triangle, 3 noise).
 * Songs 0..2 (Type A/B/C) use 32-row patterns; song 3 (Type D / casino) uses 64-row patterns. */
static unsigned char sg_row(unsigned char s, unsigned char ch) {
    unsigned char n = sg_n_tbl[s];
    unsigned char pat = sg_ord_tbl[s][(unsigned char)(ch * n + bgm_order)];
    unsigned int off = (s == BGM_TYPE_D) ? ((unsigned)pat << 6) : ((unsigned)pat << 5);
    return sg_pat_tbl[s][off + bgm_step];
}

static void bgm_update(void) {
    unsigned char lead, bass, harm, idx;

    if (!bgm_playing || bgm_track == BGM_OFF) return;

    if (bgm_track <= BGM_TYPE_D) {
        /* Type A (32-row, 7.5 f/step), Type B/C (32-row, 9.375 f/step),
         * Type D / casino (64-row, tempo 4 = 3.75 f/step). */
        if (bgm_tick == 0) {
            unsigned char sg = bgm_track;
            lead = sg_row(sg, 0);
            if (lead == 255) {
                bgm_lead_env = 0;
                APU_SQ2_VOL = 0x30;
            } else if (lead != 0) {
                if (bgm_track == BGM_TYPE_D) {
                    /* hUGE instr 1 (vol 11, slow decay): 25% duty, HW envelope ~0.9 s */
                    sg_note(0, 0x4D, (unsigned char)(lead - 1));
                    bgm_lead_env = 0;
                } else {
                    /* RetroDAW NES 2A03 Lead (Pulse 2, 25% duty, balanced vol 7, never ducked by SFX) */
                    sg_note(0, 0x77, (unsigned char)(lead - 1));
                    bgm_lead_env = (bgm_track == BGM_TYPE_A) ? 24 : (bgm_track == BGM_TYPE_B) ? 34 : 40;
                }
            }
            harm = sg_row(sg, 1);
            if (harm != 0 && harm != 255 && !sfx_uses_sq1(sfx_id)) {
                if (bgm_track == BGM_TYPE_D) {   /* hUGE instr 14: short plucked bass */
                    sg_note(1, 0xB8, (unsigned char)(harm - 1));
                    bgm_harm_env = 10;
                } else if (bgm_track == BGM_TYPE_A) {
                    /* Supporting counter-melody / stabs: 50% duty, vol 5 */
                    sg_note(1, 0xB5, (unsigned char)(harm - 1));
                    bgm_harm_env = 12;
                } else if (bgm_track == BGM_TYPE_B) {
                    /* Soft shimmering 12.5% duty ostinato underneath lead: vol 4, 4f gate */
                    sg_note(1, 0x34, (unsigned char)(harm - 1));
                    bgm_harm_env = 4;
                } else {
                    /* Gentle 50% duty offbeat harmony pulse: vol 4 */
                    sg_note(1, 0xB4, (unsigned char)(harm - 1));
                    bgm_harm_env = 7;
                }
            }
            bass = sg_row(sg, 2);
            if (bass == 255) APU_TRI_CTRL = 0x00;
            else if (bass != 0) sg_note(2, 0, (unsigned char)(bass - 1));
            idx = sg_row(sg, 3);
            if (idx != 0 && !sfx_uses_noise(sfx_id)) {
                if (bgm_track == BGM_TYPE_D) {
                    if (idx == 1)      { APU_NOISE_VOL = 0x3A; APU_NOISE_LO = 0x0D; bgm_drum_env = 4; }
                    else if (idx == 3) { APU_NOISE_VOL = 0x32; APU_NOISE_LO = 0x01; bgm_drum_env = 2; } /* soft hi-hat */
                    else               { APU_NOISE_VOL = 0x38; APU_NOISE_LO = 0x06; bgm_drum_env = 5; }
                } else {
                    /* Balanced NES drums that stay cleanly underneath SFX_LOCK / SFX_MOVE */
                    if (idx == 1)      { APU_NOISE_VOL = 0x37; APU_NOISE_LO = 0x0E; bgm_drum_env = 3; }
                    else if (idx == 3) { APU_NOISE_VOL = 0x32; APU_NOISE_LO = 0x01; bgm_drum_env = 2; }
                    else               { APU_NOISE_VOL = 0x36; APU_NOISE_LO = 0x06; bgm_drum_env = 4; }
                }
                APU_NOISE_HI = 0x08;
            }
            bgm_step++;
            if (bgm_step >= ((sg == BGM_TYPE_D) ? 64 : 32)) {
                bgm_step = 0;
                bgm_order++;
                if (bgm_order >= sg_n_tbl[sg]) bgm_order = 0;
            }
        }
    } else if (bgm_track == BGM_TITLE) {
        if (bgm_tick == 0) {
            idx = (unsigned char)(bgm_step & 7);
            if (bgm_step < 28 && (idx == 0 || idx == 2 || idx >= 6)) {
                idx = (unsigned char)(bgm_step >> 3);
                apu_sq2_note(0x79, bgm_ttl_ch2[idx]);
                bgm_lead_env = 15;
                if (sfx_id == 0) {
                    apu_sq1_note(0xB8, bgm_ttl_ch1[idx]);
                    bgm_harm_env = 15;
                }
            }
            bgm_step++;
            if (bgm_step >= 36) {
                bgm_stop();
                return;
            }
        }
    } else if (bgm_track == BGM_VICTORY) {
        if (bgm_tick == 0) {
            if (bgm_step == 6 || bgm_step == 12 || bgm_step == 19) {
                APU_TRI_CTRL = 0x00;
            }
            if (bgm_step < 16) {
                lead = bgm_vic_ch1[bgm_step];
                if (lead != N_HOLD) {
                    apu_sq2_note(0x79, lead);
                    bgm_lead_env = 14;
                }
                if (bgm_step == 3 || bgm_step == 9 || bgm_step == 15) {
                    bgm_lead_env = 28;
                    if (sfx_id == 0) {
                        apu_sq1_note(0x78, bgm_vic_ch2[bgm_order]);
                        bgm_harm_env = 28;
                    }
                    apu_tri_note(bgm_vic_ch3[bgm_order]);
                    bgm_order++;
                }
            } else if (bgm_step >= 22) {
                bgm_stop();
                return;
            }
            bgm_step++;
        }
    } else if (bgm_track == BGM_GAMEOVER) {
        if (bgm_tick == 0) {
            bass = bgm_go_ch3[bgm_step & 15];
            if (bass != N_HOLD) apu_tri_note(bass);
            if (bgm_step >= 16 && (bgm_step & 1) == 0) {
                lead = bgm_go_ch1[(bgm_step - 16) >> 1];
                if (lead != N_HOLD) {
                    apu_sq2_note(0x78, lead);
                    bgm_lead_env = 22;
                }
            }
            bgm_step = (unsigned char)((bgm_step + 1) & 31);
        }
    }

    if (bgm_lead_env != 0) {
        bgm_lead_env--;
        if (bgm_lead_env == 5) APU_SQ2_VOL = 0x74;
        else if (bgm_lead_env == 0) APU_SQ2_VOL = 0x30;
    }

    if (bgm_harm_env != 0) {
        if (sfx_uses_sq1(sfx_id)) {
            bgm_harm_env = 0;
        } else {
            bgm_harm_env--;
            if (bgm_harm_env == 8) APU_SQ1_VOL = 0xB4;
            else if (bgm_harm_env == 3) APU_SQ1_VOL = 0xB2;
            else if (bgm_harm_env == 0) APU_SQ1_VOL = 0x30;
        }
    }

    if (bgm_drum_env != 0) {
        if (sfx_uses_noise(sfx_id)) {
            bgm_drum_env = 0;
        } else {
            bgm_drum_env--;
            if (bgm_drum_env == 0) APU_NOISE_VOL = 0x30;
        }
    }

    bgm_tick++;
    {
        unsigned char lim;
        if (bgm_track == BGM_TYPE_A) lim = (unsigned char)(((bgm_step & 1) ? 8 : 7) - (bgm_fast ? 1 : 0));
        else if (bgm_track == BGM_TYPE_D) lim = (unsigned char)((((bgm_step & 3) == 3) ? 3 : 4) - (bgm_fast ? 1 : 0));
        else if (bgm_track <= BGM_TYPE_C) lim = (unsigned char)((((0xA4 >> (bgm_step & 7)) & 1) ? 10 : 9) - (bgm_fast ? 1 : 0));
        else if (bgm_track == BGM_TITLE) lim = (unsigned char)((bgm_step & 1) ? 6 : 5);
        else if (bgm_track == BGM_GAMEOVER) lim = (unsigned char)((bgm_step & 1) ? 23 : 22);
        else lim = (unsigned char)((bgm_step & 1) ? 8 : 7);
        if (bgm_tick >= lim) bgm_tick = 0;
    }
}

/* Unified SFX table: {tick, vol (0=end), lo, hi (0xFF=Noise; end: lo=1 mutes Noise)}
 * Includes Kaartenheld assets/sfx/{sfx hit, sfx hurt, sfx accept}.uge */
static const unsigned char sfx_seq[] = {
    /* 0: SFX_MOVE */
    0, 0x74, 0xD0, 0x00,  2, 0, 0, 0,
    /* 8: SFX_ROTATE */
    0, 0xB6, 0xB0, 0x00,  2, 0xB4, 0x80, 0x00,  4, 0, 0, 0,
    /* 20: SFX_LOCK (Noise) */
    0, 0x35, 0x0B, 0xFF,  3, 0, 1, 0,
    /* 28: SFX_HOLD */
    0, 0xB6, 0x20, 0x01,  3, 0xB5, 0xC0, 0x00,  6, 0, 0, 0,
    /* 40: SFX_CLEAR (Kaartenheld sfx hit.uge, Noise) */
    0, 0x3B, 0x07, 0xFF,  1, 0x39, 0x0E, 0xFF,  2, 0x38, 0x0C, 0xFF,
    3, 0x36, 0x0F, 0xFF,  4, 0x34, 0x0F, 0xFF,  7, 0x32, 0x0F, 0xFF, 11, 0, 1, 0,
    /* 68: SFX_QUAD (Kaartenheld chest opening.uge: B4 -> F#5 -> B5, 25% duty) */
    0, 0x7B, 0xE1, 0x00,  6, 0x7B, 0x96, 0x00, 12, 0x7B, 0x70, 0x00,
    19, 0x77, 0x70, 0x00, 26, 0x73, 0x70, 0x00, 33, 0, 0, 0,
    /* 92: SFX_GARBAGE (Kaartenheld sfx hurt.uge, Noise) */
    0, 0x39, 0x04, 0xFF,  2, 0x35, 0x04, 0xFF,  3, 0x39, 0x85, 0xFF,
    6, 0x35, 0x85, 0xFF,  9, 0x32, 0x85, 0xFF, 12, 0, 1, 0,
    /* 116: SFX_MENU (cursor tick) */
    0, 0xB6, 0xA0, 0x00,  3, 0, 0, 0,
    /* 124: SFX_ACCEPT (Kaartenheld sfx accept.uge, Noise) */
    0, 0x39, 0x84, 0xFF,  3, 0x35, 0x84, 0xFF,  6, 0x39, 0x83, 0xFF,  9, 0, 1, 0,
    /* 140: SFX_BOOT */
    0, 0xB7, 0x00, 0x01,  6, 0xB8, 0x80, 0x00, 14, 0xB4, 0x80, 0x00, 20, 0, 0, 0,
    /* 156: SFX_COUNT */
    0, 0xB7, 0x52, 0x01,  5, 0, 0, 0,
    /* 164: SFX_GO */
    0, 0xB9, 0xA9, 0x00,  5, 0xB8, 0x7E, 0x00, 12, 0, 0, 0
};
static const unsigned char sfx_off[14] = {
    0xFF, 0, 8, 20, 0xFF, 28, 40, 68, 92, 116, 124, 140, 156, 164
};

static void sfx_update(void) {
    unsigned char p, t, v, hi;

    bgm_update();

    if (sfx_id == 0) return;

    if (sfx_id <= SFX_GO && sfx_off[sfx_id] != 0xFF) {
        p = sfx_off[sfx_id];
        for (;;) {
            t = sfx_seq[p];
            v = sfx_seq[p + 1];
            if (v == 0) {
                if (sfx_tick >= t) {
                    if (sfx_seq[p + 2]) APU_NOISE_VOL = 0x30;
                    else APU_SQ1_VOL = 0x30;
                    sfx_id = 0;
                }
                break;
            }
            if (sfx_tick == t) {
                hi = sfx_seq[p + 3];
                if (hi == 0xFF) {
                    APU_NOISE_VOL = v;
                    APU_NOISE_LO = sfx_seq[p + 2];
                    APU_NOISE_HI = 0x08;
                } else {
                    APU_SQ1_VOL = v;
                    APU_SQ1_SWEEP = 0x08;
                    APU_SQ1_LO = sfx_seq[p + 2];
                    APU_SQ1_HI = (unsigned char)(hi | 0x08);
                }
                break;
            }
            p += 4;
        }
    } else if (sfx_id == SFX_HARDDROP) {
        if (sfx_tick == 0) {
            APU_SQ1_VOL = 0x77; APU_SQ1_SWEEP = 0x08; APU_SQ1_LO = 0x20; APU_SQ1_HI = 0x0A;
            APU_NOISE_VOL = 0x38; APU_NOISE_LO = 0x0C; APU_NOISE_HI = 0x08;
        } else if (sfx_tick == 2) {
            APU_SQ1_VOL = 0x74; APU_SQ1_LO = 0x20; APU_SQ1_HI = 0x0B;
            APU_NOISE_VOL = 0x34;
        } else if (sfx_tick >= 5) {
            APU_SQ1_VOL = 0x30;
            APU_NOISE_VOL = 0x30;
            sfx_id = 0;
        }
    } else {
        sfx_id = 0;
    }

    if (sfx_id != 0) sfx_tick++;
}

#endif /* SFX_H */
