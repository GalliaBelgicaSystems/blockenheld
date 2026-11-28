/*
 * EverBlocks Duo (Apotris NES Port) — NES 2A03 APU SFX + Chiptune BGM driver.
 * License: GNU AGPL v3 (see ../LICENSE).
 *
 * Channel allocation:
 *   - Pulse 1 ($4000..$4003) + Noise ($400C..$400F): Crisp SFX; plays BGM
 *     harmony (CH3) when SFX is idle and ducks cleanly during SFX.
 *   - Pulse 2 ($4004..$4007): Lead square-wave chiptune melody
 *   - Triangle ($4008..$400B): Punchy staccato bassline (1 octave below Pulse)
 *
 * BGM tracks (both ported from Kaartenheld Game Boy .uge tracks by Jonas Bryan):
 *   - BGM_TYPE_A ("BATTLE"):  3-channel NES 2A03 port of "Battle BGM.uge".
 *   - BGM_TYPE_B ("OPENING"): 4-channel NES 2A03 port of "opening more.uge"
 *                             (Pulse 2 lead, Pulse 1 counter-melody, Triangle
 *                             bass swell, Noise hi-hat rhythm).
 *   - BGM_OFF:                Music off (SFX remain active).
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
#define SFX_GAMEOVER 10
#define SFX_BOOT     11
#define SFX_COUNT    12
#define SFX_GO       13
#define SFX_WIN      14

#define BGM_TYPE_A   0
#define BGM_TYPE_B   1
#define BGM_OFF      2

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
 * BGM TYPE-A: "Battle BGM.uge" by Jonas Bryan (ported from Game Boy hUGETracker).
 * 7 orders x 32 steps (224 steps total, ~35.5 s loop at ~160 BPM).
 */
#define BTL_ORDERS 7

static const unsigned char bgm_btl_ord1[BTL_ORDERS] = { 0, 1, 1, 1, 2, 3, 4 };
static const unsigned char bgm_btl_ord2[BTL_ORDERS] = { 0, 1, 1, 2, 3, 4, 5 };
static const unsigned char bgm_btl_ord3[BTL_ORDERS] = { 0, 1, 2, 2, 3, 4, 5 };

/* CH1 Bass (Triangle): 5 unique patterns x 16 entries (each plays 2 staccato steps) */
static const unsigned char bgm_btl_ch1[80] = {
    /* 0 (P0) */
    N_Bb3, N_Bb3, N_Bb3, N_Bb3, N_Bb3, N_Bb3, N_Bb3, N_Bb3,
    N_Bb3, N_Bb3, N_Bb3, N_Bb3, N_Bb3, N_Bb3, N_Bb3, N_Bb3,
    /* 1 (P4) */
    N_Cs4, N_Cs4, N_Cs4, N_Cs4, N_Gs3, N_Gs3, N_C4,  N_C4,
    N_Bb3, N_Bb3, N_Bb3, N_Bb3, N_Bb3, N_Bb3, N_Bb3, N_Bb3,
    /* 2 (P16) */
    N_Fs3, N_Fs3, N_Fs3, N_Fs3, N_Fs3, N_Fs3, N_Fs3, N_Fs3,
    N_Gs3, N_Gs3, N_Bb3, N_Bb3, N_Gs3, N_Gs3, N_Bb3, N_Bb3,
    /* 3 (P20) */
    N_Fs3, N_Fs3, N_Fs3, N_Fs3, N_Fs3, N_Fs3, N_Fs3, N_Fs3,
    N_Gs3, N_Gs3, N_Bb3, N_Bb3, N_Gs3, N_Bb3, N_Gs3, N_Bb3,
    /* 4 (P24) */
    N_Fs3, N_Fs3, N_Fs3, N_Fs3, N_Fs3, N_Fs3, N_Fs3, N_Fs3,
    N_Gs3, N_Gs3, N_Bb3, N_Bb3, N_F3,  N_F3,  N_Gs3, N_Bb3
};

/* CH2 Lead (Pulse 2): 6 unique patterns x 32 steps */
static const unsigned char bgm_btl_ch2[192] = {
    /* 0 (P1) */
    N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD,
    N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD,
    N_HOLD, N_HOLD, N_D4,   N_HOLD, N_D4,   N_Ds4,  N_F4,   N_D4,
    N_HOLD, N_HOLD, N_D4,   N_HOLD, N_D4,   N_Ds4,  N_F4,   N_Gs4,
    /* 1 (P5) */
    N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_Ds4,  N_HOLD, N_HOLD, N_HOLD,
    N_F4,   N_HOLD, N_HOLD, N_HOLD, N_Gs3,  N_HOLD, N_HOLD, N_HOLD,
    N_HOLD, N_HOLD, N_D4,   N_HOLD, N_D4,   N_Ds4,  N_F4,   N_D4,
    N_HOLD, N_HOLD, N_D4,   N_HOLD, N_D4,   N_Ds4,  N_F4,   N_Gs4,
    /* 2 (P13) */
    N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_Ds4,  N_HOLD, N_HOLD, N_HOLD,
    N_F4,   N_HOLD, N_HOLD, N_HOLD, N_Gs3,  N_HOLD, N_HOLD, N_HOLD,
    N_HOLD, N_HOLD, N_D4,   N_HOLD, N_D4,   N_Ds4,  N_F4,   N_D4,
    N_HOLD, N_HOLD, N_D4,   N_HOLD, N_Bb3,  N_Cs4,  N_Gs3,  N_Bb3,
    /* 3 (P17) */
    N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD,
    N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD,
    N_Cs4,  N_HOLD, N_HOLD, N_HOLD, N_C4,   N_HOLD, N_HOLD, N_HOLD,
    N_Gs3,  N_HOLD, N_HOLD, N_HOLD, N_F3,   N_HOLD, N_Bb3,  N_HOLD,
    /* 4 (P21) */
    N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD,
    N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD,
    N_Cs4,  N_HOLD, N_HOLD, N_HOLD, N_Bb3,  N_HOLD, N_HOLD, N_HOLD,
    N_Cs4,  N_HOLD, N_HOLD, N_HOLD, N_F4,   N_HOLD, N_Bb3,  N_HOLD,
    /* 5 (P25) */
    N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD,
    N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD,
    N_Cs4,  N_HOLD, N_HOLD, N_HOLD, N_Bb3,  N_HOLD, N_HOLD, N_HOLD,
    N_Ds4,  N_HOLD, N_HOLD, N_HOLD, N_Ds4,  N_HOLD, N_D4,   N_HOLD
};

/* CH3 Harmony (Pulse 1 when SFX idle): 6 unique patterns x 16 entries (even steps) */
static const unsigned char bgm_btl_ch3[96] = {
    /* 0 (P2) */
    N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD,
    N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD,
    /* 1 (P6) */
    N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD,
    N_F4,   N_HOLD, N_F4,   N_HOLD, N_F4,   N_HOLD, N_F4,   N_HOLD,
    /* 2 (P10) */
    N_Gs4,  N_HOLD, N_Gs4,  N_HOLD, N_Ds4,  N_HOLD, N_C4,   N_HOLD,
    N_F4,   N_HOLD, N_F4,   N_HOLD, N_F4,   N_HOLD, N_F4,   N_HOLD,
    /* 3 (P18) */
    N_Fs3,  N_HOLD, N_Fs3,  N_HOLD, N_Fs3,  N_HOLD, N_Fs3,  N_HOLD,
    N_Gs3,  N_HOLD, N_Gs3,  N_HOLD, N_Bb3,  N_HOLD, N_Bb3,  N_Fs3,
    /* 4 (P22) */
    N_Fs3,  N_HOLD, N_Fs3,  N_HOLD, N_Fs3,  N_HOLD, N_Fs3,  N_HOLD,
    N_Gs3,  N_HOLD, N_Gs3,  N_HOLD, N_Bb3,  N_HOLD, N_Cs4,  N_Fs3,
    /* 5 (P26) */
    N_Fs3,  N_HOLD, N_Fs3,  N_HOLD, N_Fs3,  N_HOLD, N_Fs3,  N_HOLD,
    N_Gs3,  N_HOLD, N_Gs3,  N_HOLD, N_Gs3,  N_HOLD, N_Gs3,  N_Bb3
};

/*
 * BGM TYPE-B: "opening more.uge" by Jonas Bryan (ported from Game Boy hUGETracker).
 * 2 orders x 32 steps = 64 steps at tempo 4 (8 ticks @ 64 Hz = 7.5 NTSC frames/step):
 *   - CH1 (Pulse 2, 25% duty): 16 even-step pattern (P0 repeated across both orders)
 *   - CH2 (Pulse 1, 50% duty, ducks for SFX): 32 even-step call-and-response (P1 + P5)
 *   - CH3 (Triangle): bass swell on steps 54 (Bb2), 58 (F2), 62 (C3), cut at step 0
 *   - CH4 (Noise, ducks for SFX): hi-hat ticks on even steps (except 0) + step 47 fill.
 */
static const unsigned char bgm_open_ch1[16] = {
    N_G3,   N_C4,   N_HOLD, N_HOLD, N_D4,   N_E4,   N_HOLD, N_HOLD,
    N_F4,   N_G4,   N_HOLD, N_E4,   N_HOLD, N_D4,   N_HOLD, N_C4
};
static const unsigned char bgm_open_ch2[32] = {
    /* Order 0 (P1) */
    N_HOLD, N_HOLD, N_G3,   N_C4,   N_HOLD, N_HOLD, N_G4,   N_E4,
    N_HOLD, N_HOLD, N_Bb3,  N_HOLD, N_Bb3,  N_HOLD, N_Bb3,  N_C4,
    /* Order 1 (P5) */
    N_HOLD, N_HOLD, N_G3,   N_C4,   N_HOLD, N_HOLD, N_Ds4,  N_Bb3,
    N_HOLD, N_HOLD, N_Bb3,  N_Ds4,  N_HOLD, N_D4,   N_HOLD, N_C4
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

static void bgm_stop(void) {
    bgm_playing = 0;
    APU_SQ2_VOL = 0x30;
    APU_TRI_CTRL = 0x00;
    if (bgm_harm_env != 0 && sfx_id == 0) {
        APU_SQ1_VOL = 0x30;
    }
    if (bgm_drum_env != 0 && sfx_id == 0) {
        APU_NOISE_VOL = 0x30;
    }
    bgm_lead_env = 0;
    bgm_harm_env = 0;
    bgm_drum_env = 0;
}

static void bgm_start(unsigned char track) {
    bgm_track = track;
    if (track == BGM_OFF) {
        bgm_stop();
        return;
    }
    bgm_playing = 1;
    bgm_order = 0;
    bgm_step = 0;
    bgm_tick = 0;
    bgm_lead_env = 0;
    bgm_harm_env = 0;
    bgm_drum_env = 0;
    APU_TRI_CTRL = 0x00;
}

static void bgm_pause(unsigned char paused) {
    if (bgm_track == BGM_OFF) return;
    if (paused) {
        bgm_playing = 0;
        APU_SQ2_VOL = 0x30;
        APU_TRI_CTRL = 0x00;
        if (bgm_harm_env != 0 && sfx_id == 0) {
            APU_SQ1_VOL = 0x30;
            bgm_harm_env = 0;
        }
        if (bgm_drum_env != 0 && sfx_id == 0) {
            APU_NOISE_VOL = 0x30;
            bgm_drum_env = 0;
        }
    } else {
        bgm_playing = 1;
    }
}

/* Higher id has priority over simple movement ticks. */
static void sfx_trigger(unsigned char id) {
    if (sfx_id != 0 && id < sfx_id && id <= SFX_ROTATE) return;
    sfx_id = id;
    sfx_tick = 0;
    bgm_harm_env = 0; /* Duck BGM CH3 harmony on Pulse 1 */
    bgm_drum_env = 0; /* Duck BGM CH4 drum on Noise */
}

static void sfx_play_tone(unsigned char duty_vol, unsigned int period) {
    APU_SQ1_VOL = duty_vol;
    APU_SQ1_SWEEP = 0x08;
    APU_SQ1_LO = (unsigned char)(period & 0xFF);
    APU_SQ1_HI = (unsigned char)(((period >> 8) & 0x07) | 0x08);
}

static void bgm_update(void) {
    unsigned char lead, bass, harm, idx;

    if (!bgm_playing || bgm_track == BGM_OFF) return;

    if (bgm_track == BGM_TYPE_A) {
        /* Battle BGM.uge (3 channels, 9.5 frames/step ≈ 64 Hz x 10 ticks) */
        if (bgm_tick == 0) {
            idx = (unsigned char)((bgm_btl_ord1[bgm_order] << 4) | (bgm_step >> 1));
            bass = bgm_btl_ch1[idx];
            APU_TRI_CTRL = 0xFF;
            APU_TRI_LO = note_per_lo[bass];
            APU_TRI_HI = (unsigned char)(note_per_hi[bass] | 0x08);

            idx = (unsigned char)((bgm_btl_ord2[bgm_order] << 5) | bgm_step);
            lead = bgm_btl_ch2[idx];
            if (lead != N_HOLD) {
                APU_SQ2_VOL = 0x77; /* 25% duty, vol 7 */
                APU_SQ2_SWEEP = 0x08;
                APU_SQ2_LO = note_per_lo[lead];
                APU_SQ2_HI = (unsigned char)(note_per_hi[lead] | 0x08);
                bgm_lead_env = 30;
            }

            if ((bgm_step & 1) == 0 && sfx_id == 0) {
                idx = (unsigned char)((bgm_btl_ord3[bgm_order] << 4) | (bgm_step >> 1));
                harm = bgm_btl_ch3[idx];
                if (harm != N_HOLD) {
                    APU_SQ1_VOL = 0xB5; /* 50% duty, vol 5 */
                    APU_SQ1_SWEEP = 0x08;
                    APU_SQ1_LO = note_per_lo[harm];
                    APU_SQ1_HI = (unsigned char)(note_per_hi[harm] | 0x08);
                    bgm_harm_env = 34;
                }
            }

            bgm_step++;
            if (bgm_step >= 32) {
                bgm_step = 0;
                bgm_order++;
                if (bgm_order >= BTL_ORDERS) bgm_order = 0;
            }
        } else if (bgm_tick == 5) {
            /* Crisp staccato bass cutoff matching GB NR11 length=48 */
            APU_TRI_CTRL = 0x00;
        }

        if (bgm_lead_env != 0) {
            bgm_lead_env--;
            if (bgm_lead_env == 12) APU_SQ2_VOL = 0x75;
            else if (bgm_lead_env == 6) APU_SQ2_VOL = 0x73;
            else if (bgm_lead_env == 0) APU_SQ2_VOL = 0x30;
        }
        if (bgm_harm_env != 0) {
            if (sfx_id != 0) {
                bgm_harm_env = 0;
            } else {
                bgm_harm_env--;
                if (bgm_harm_env == 14) APU_SQ1_VOL = 0xB3;
                else if (bgm_harm_env == 6) APU_SQ1_VOL = 0xB2;
                else if (bgm_harm_env == 0) APU_SQ1_VOL = 0x30;
            }
        }

        bgm_tick++;
        if (bgm_tick >= ((bgm_step & 1) ? 10 : 9)) {
            bgm_tick = 0;
        }
        return;
    }

    /* BGM TYPE-B ("OPENING"): opening more.uge (7.5 frames/step = 8 ticks @ 64 Hz) */
    if (bgm_tick == 0) {
        if ((bgm_step & 1) == 0) {
            idx = (unsigned char)(bgm_step >> 1);
            lead = bgm_open_ch1[idx & 15];
            if (lead != N_HOLD) {
                APU_SQ2_VOL = 0x77; /* 25% duty, vol 7 (GB ins 5) */
                APU_SQ2_SWEEP = 0x08;
                APU_SQ2_LO = note_per_lo[lead];
                APU_SQ2_HI = (unsigned char)(note_per_hi[lead] | 0x08);
                bgm_lead_env = 15;
            }

            if (sfx_id == 0) {
                harm = bgm_open_ch2[idx];
                if (harm != N_HOLD) {
                    APU_SQ1_VOL = 0xB6; /* 50% duty, vol 6 (GB ins 6 / ins 12) */
                    APU_SQ1_SWEEP = 0x08;
                    APU_SQ1_LO = note_per_lo[harm];
                    APU_SQ1_HI = (unsigned char)(note_per_hi[harm] | 0x08);
                    bgm_harm_env = (idx >= 27) ? 26 : 15;
                }
            }

            /* CH3 bass swell in P6 (steps 54, 58, 62) + cut on loop (step 0) */
            if (bgm_step == 0) {
                APU_TRI_CTRL = 0x00;
            } else if (bgm_step == 54) {
                APU_TRI_CTRL = 0xFF;
                APU_TRI_LO = note_per_lo[N_Bb3];
                APU_TRI_HI = (unsigned char)(note_per_hi[N_Bb3] | 0x08);
            } else if (bgm_step == 58) {
                APU_TRI_CTRL = 0xFF;
                APU_TRI_LO = note_per_lo[N_F3];
                APU_TRI_HI = (unsigned char)(note_per_hi[N_F3] | 0x08);
            } else if (bgm_step == 62) {
                APU_TRI_CTRL = 0xFF;
                APU_TRI_LO = note_per_lo[N_C4];
                APU_TRI_HI = (unsigned char)(note_per_hi[N_C4] | 0x08);
            }
        }

        /* CH4 crisp hi-hat rhythm (even steps except 0, plus syncopated step 47) */
        if (sfx_id == 0 && (((bgm_step & 1) == 0 && bgm_step != 0) || bgm_step == 47)) {
            APU_NOISE_VOL = 0x33;
            APU_NOISE_LO = 0x02;
            APU_NOISE_HI = 0x08;
            bgm_drum_env = 2;
        }

        bgm_step = (unsigned char)((bgm_step + 1) & 63);
    }

    if (bgm_lead_env != 0) {
        bgm_lead_env--;
        if (bgm_lead_env == 5) APU_SQ2_VOL = 0x74;
        else if (bgm_lead_env == 0) APU_SQ2_VOL = 0x30;
    }

    if (bgm_harm_env != 0) {
        if (sfx_id != 0) {
            bgm_harm_env = 0;
        } else {
            bgm_harm_env--;
            if (bgm_harm_env == 8) APU_SQ1_VOL = 0xB4;
            else if (bgm_harm_env == 3) APU_SQ1_VOL = 0xB2;
            else if (bgm_harm_env == 0) APU_SQ1_VOL = 0x30;
        }
    }

    if (bgm_drum_env != 0) {
        if (sfx_id != 0) {
            bgm_drum_env = 0;
        } else {
            bgm_drum_env--;
            if (bgm_drum_env == 0) APU_NOISE_VOL = 0x30;
        }
    }

    bgm_tick++;
    if (bgm_tick >= ((bgm_step & 1) ? 8 : 7)) {
        bgm_tick = 0;
    }
}

static void sfx_update(void) {
    bgm_update();

    if (sfx_id == 0) return;

    switch (sfx_id) {
        case SFX_MOVE:
            if (sfx_tick == 0) sfx_play_tone(0x74, 0x00D0);
            else if (sfx_tick >= 2) { APU_SQ1_VOL = 0x30; sfx_id = 0; }
            break;

        case SFX_ROTATE:
            if (sfx_tick == 0) sfx_play_tone(0xB6, 0x00B0);
            else if (sfx_tick == 2) sfx_play_tone(0xB4, 0x0080);
            else if (sfx_tick >= 4) { APU_SQ1_VOL = 0x30; sfx_id = 0; }
            break;

        case SFX_LOCK:
            if (sfx_tick == 0) {
                APU_NOISE_VOL = 0x35;
                APU_NOISE_LO = 0x0B;
                APU_NOISE_HI = 0x08;
            } else if (sfx_tick >= 3) {
                APU_NOISE_VOL = 0x30;
                sfx_id = 0;
            }
            break;

        case SFX_HARDDROP:
            if (sfx_tick == 0) {
                sfx_play_tone(0x77, 0x0220);
                APU_NOISE_VOL = 0x38;
                APU_NOISE_LO = 0x0C;
                APU_NOISE_HI = 0x08;
            } else if (sfx_tick == 2) {
                sfx_play_tone(0x74, 0x0320);
                APU_NOISE_VOL = 0x34;
            } else if (sfx_tick >= 5) {
                APU_SQ1_VOL = 0x30;
                APU_NOISE_VOL = 0x30;
                sfx_id = 0;
            }
            break;

        case SFX_HOLD:
            if (sfx_tick == 0) sfx_play_tone(0xB6, 0x0120);
            else if (sfx_tick == 3) sfx_play_tone(0xB5, 0x00C0);
            else if (sfx_tick >= 6) { APU_SQ1_VOL = 0x30; sfx_id = 0; }
            break;

        case SFX_CLEAR:
            if (sfx_tick == 0) sfx_play_tone(0xB8, 0x0110);
            else if (sfx_tick == 4) sfx_play_tone(0xB8, 0x00D8);
            else if (sfx_tick == 8) sfx_play_tone(0xB6, 0x00A0);
            else if (sfx_tick >= 13) { APU_SQ1_VOL = 0x30; sfx_id = 0; }
            break;

        case SFX_QUAD:
            if (sfx_tick == 0) sfx_play_tone(0xB9, 0x0110);
            else if (sfx_tick == 4) sfx_play_tone(0xB9, 0x00D8);
            else if (sfx_tick == 8) sfx_play_tone(0xB9, 0x00A0);
            else if (sfx_tick == 12) sfx_play_tone(0xB8, 0x0088);
            else if (sfx_tick == 18) sfx_play_tone(0xB4, 0x0088);
            else if (sfx_tick >= 22) { APU_SQ1_VOL = 0x30; sfx_id = 0; }
            break;

        case SFX_GARBAGE:
            if (sfx_tick == 0) {
                APU_NOISE_VOL = 0x39;
                APU_NOISE_LO = 0x0E;
                APU_NOISE_HI = 0x10;
            } else if (sfx_tick == 5) {
                APU_NOISE_VOL = 0x35;
                APU_NOISE_LO = 0x0D;
            } else if (sfx_tick >= 10) {
                APU_NOISE_VOL = 0x30;
                sfx_id = 0;
            }
            break;

        case SFX_MENU:
            if (sfx_tick == 0) sfx_play_tone(0xB6, 0x00A0);
            else if (sfx_tick >= 3) { APU_SQ1_VOL = 0x30; sfx_id = 0; }
            break;

        case SFX_GAMEOVER:
            if (sfx_tick == 0) sfx_play_tone(0xB8, 0x0160);
            else if (sfx_tick == 8) sfx_play_tone(0xB7, 0x01C0);
            else if (sfx_tick == 16) sfx_play_tone(0xB6, 0x0240);
            else if (sfx_tick >= 26) { APU_SQ1_VOL = 0x30; sfx_id = 0; }
            break;

        case SFX_BOOT:
            if (sfx_tick == 0) sfx_play_tone(0xB7, 0x0100);
            else if (sfx_tick == 6) sfx_play_tone(0xB8, 0x0080);
            else if (sfx_tick == 14) sfx_play_tone(0xB4, 0x0080);
            else if (sfx_tick >= 20) { APU_SQ1_VOL = 0x30; sfx_id = 0; }
            break;

        case SFX_COUNT:
            if (sfx_tick == 0) sfx_play_tone(0xB7, 0x0152);
            else if (sfx_tick >= 5) { APU_SQ1_VOL = 0x30; sfx_id = 0; }
            break;

        case SFX_GO:
            if (sfx_tick == 0) sfx_play_tone(0xB9, 0x00A9);
            else if (sfx_tick == 5) sfx_play_tone(0xB8, 0x007E);
            else if (sfx_tick >= 12) { APU_SQ1_VOL = 0x30; sfx_id = 0; }
            break;

        case SFX_WIN:
            if (sfx_tick == 0) sfx_play_tone(0xB9, 0x00FD);
            else if (sfx_tick == 5) sfx_play_tone(0xB9, 0x00D5);
            else if (sfx_tick == 10) sfx_play_tone(0xB9, 0x00A9);
            else if (sfx_tick == 15) sfx_play_tone(0xB9, 0x007E);
            else if (sfx_tick >= 25) { APU_SQ1_VOL = 0x30; sfx_id = 0; }
            break;

        default:
            sfx_id = 0;
            break;
    }

    if (sfx_id != 0) sfx_tick++;
}

#endif /* SFX_H */
