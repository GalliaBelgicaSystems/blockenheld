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
 * BGM tracks (ported from Kaartenheld Game Boy .uge tracks by Jonas Bryan):
 *   - BGM_TITLE:              2-channel NES 2A03 port of "title short.uge" (one-shot on menu entry).
 *   - BGM_VICTORY:            3-channel NES 2A03 port of "victory.uge" (one-shot on win).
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

#define BGM_TYPE_A   0
#define BGM_TYPE_B   1
#define BGM_OFF      2
#define BGM_TITLE    3
#define BGM_VICTORY  4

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

static const unsigned char bgm_btl_ord2[BTL_ORDERS] = { 0, 0, 0, 1, 2, 3, 4 };

/* CH1 Bass (Triangle):
 *   ord 0:    all Bb3
 *   ord 1..3: steps 0..15 = ch1_p1[step>>2] (4 notes), steps 16..31 = Bb3
 *   ord 4..6: steps 0..15 = Fs3, steps 16..31 = ch1_hi[(ord-4)*8 + ((step-16)>>1)] */
static const unsigned char bgm_btl_ch1_p1[4] = { N_Cs4, N_Cs4, N_Gs3, N_C4 };
static const unsigned char bgm_btl_ch1_hi[24] = {
    /* ord 4 (P16) */ N_Gs3, N_Gs3, N_Bb3, N_Bb3, N_Gs3, N_Gs3, N_Bb3, N_Bb3,
    /* ord 5 (P20) */ N_Gs3, N_Gs3, N_Bb3, N_Bb3, N_Gs3, N_Bb3, N_Gs3, N_Bb3,
    /* ord 6 (P24) */ N_Gs3, N_Gs3, N_Bb3, N_Bb3, N_F3,  N_F3,  N_Gs3, N_Bb3
};

/* CH2 Lead (Pulse 2): 5 unique 16-step second halves (steps 16..31);
 * first half (steps 0..15) is silent except orders 1..3 (4:Ds4, 8:F4, 12:Gs3). */
static const unsigned char bgm_btl_ch2[80] = {
    /* 0 (P1 / P5) */
    N_HOLD, N_HOLD, N_D4,   N_HOLD, N_D4,   N_Ds4,  N_F4,   N_D4,
    N_HOLD, N_HOLD, N_D4,   N_HOLD, N_D4,   N_Ds4,  N_F4,   N_Gs4,
    /* 1 (P13) */
    N_HOLD, N_HOLD, N_D4,   N_HOLD, N_D4,   N_Ds4,  N_F4,   N_D4,
    N_HOLD, N_HOLD, N_D4,   N_HOLD, N_Bb3,  N_Cs4,  N_Gs3,  N_Bb3,
    /* 2 (P17) */
    N_Cs4,  N_HOLD, N_HOLD, N_HOLD, N_C4,   N_HOLD, N_HOLD, N_HOLD,
    N_Gs3,  N_HOLD, N_HOLD, N_HOLD, N_F3,   N_HOLD, N_Bb3,  N_HOLD,
    /* 3 (P21) */
    N_Cs4,  N_HOLD, N_HOLD, N_HOLD, N_Bb3,  N_HOLD, N_HOLD, N_HOLD,
    N_Cs4,  N_HOLD, N_HOLD, N_HOLD, N_F4,   N_HOLD, N_Bb3,  N_HOLD,
    /* 4 (P25) */
    N_Cs4,  N_HOLD, N_HOLD, N_HOLD, N_Bb3,  N_HOLD, N_HOLD, N_HOLD,
    N_Ds4,  N_HOLD, N_HOLD, N_HOLD, N_Ds4,  N_HOLD, N_D4,   N_HOLD
};

/* CH3 Harmony (Pulse 1 when SFX idle): 4 full patterns (ord 2..3=0, 4=1, 5=2, 6=3);
 * ord 0 is silent; ord 1 plays pattern 0 second half only (steps 16..31). */
static const unsigned char bgm_btl_ch3[64] = {
    /* 0 (P10 / P6 hi) */
    N_Gs4,  N_HOLD, N_Gs4,  N_HOLD, N_Ds4,  N_HOLD, N_C4,   N_HOLD,
    N_F4,   N_HOLD, N_F4,   N_HOLD, N_F4,   N_HOLD, N_F4,   N_HOLD,
    /* 1 (P18) */
    N_Fs3,  N_HOLD, N_Fs3,  N_HOLD, N_Fs3,  N_HOLD, N_Fs3,  N_HOLD,
    N_Gs3,  N_HOLD, N_Gs3,  N_HOLD, N_Bb3,  N_HOLD, N_Bb3,  N_Fs3,
    /* 2 (P22) */
    N_Fs3,  N_HOLD, N_Fs3,  N_HOLD, N_Fs3,  N_HOLD, N_Fs3,  N_HOLD,
    N_Gs3,  N_HOLD, N_Gs3,  N_HOLD, N_Bb3,  N_HOLD, N_Cs4,  N_Fs3,
    /* 3 (P26) */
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
        if (bgm_harm_env != 0 && sfx_id == 0) {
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
    if (track >= BGM_TITLE) sfx_id = 0;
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

static void bgm_update(void) {
    unsigned char lead, bass, harm, idx;

    if (!bgm_playing || bgm_track == BGM_OFF) return;

    if (bgm_track == BGM_TYPE_A) {
        /* Battle BGM.uge (3 channels, 9.5 frames/step ≈ 64 Hz x 10 ticks) */
        if (bgm_tick == 0) {
            if (bgm_order < 4) {
                bass = (bgm_order != 0 && bgm_step < 16) ? bgm_btl_ch1_p1[bgm_step >> 2] : N_Bb3;
            } else {
                bass = (bgm_step < 16) ? N_Fs3
                     : bgm_btl_ch1_hi[(unsigned char)(((bgm_order - 4) << 3) | ((bgm_step - 16) >> 1))];
            }
            apu_tri_note(bass);

            if (bgm_step >= 16) {
                idx = (unsigned char)((bgm_btl_ord2[bgm_order] << 4) | (bgm_step & 15));
                lead = bgm_btl_ch2[idx];
            } else if (bgm_order >= 1 && bgm_order <= 3) {
                if (bgm_step == 4) lead = N_Ds4;
                else if (bgm_step == 8) lead = N_F4;
                else if (bgm_step == 12) lead = N_Gs3;
                else lead = N_HOLD;
            } else {
                lead = N_HOLD;
            }
            if (lead != N_HOLD) {
                apu_sq2_note(0x77, lead); /* 25% duty, vol 7 */
                bgm_lead_env = 30;
            }

            if ((bgm_step & 1) == 0 && sfx_id == 0 && bgm_order != 0 && (bgm_order != 1 || bgm_step >= 16)) {
                idx = (bgm_order < 4) ? 0 : (unsigned char)(bgm_order - 3);
                harm = bgm_btl_ch3[(unsigned char)((idx << 4) | (bgm_step >> 1))];
                if (harm != N_HOLD) {
                    apu_sq1_note(0xB5, harm); /* 50% duty, vol 5 */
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
        {
            unsigned char lim = (unsigned char)(((bgm_step & 1) ? 10 : 9) - (bgm_fast ? 2 : 0));
            if (bgm_tick >= lim) bgm_tick = 0;
        }
        return;
    }

    if (bgm_track == BGM_TITLE) {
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
    } else if (bgm_tick == 0) {
        /* BGM TYPE-B ("OPENING"): opening more.uge (7.5 frames/step = 8 ticks @ 64 Hz) */
        if ((bgm_step & 1) == 0) {
            idx = (unsigned char)(bgm_step >> 1);
            lead = bgm_open_ch1[idx & 15];
            if (lead != N_HOLD) {
                apu_sq2_note(0x77, lead); /* 25% duty, vol 7 (GB ins 5) */
                bgm_lead_env = 15;
            }

            if (sfx_id == 0) {
                harm = bgm_open_ch2[idx];
                if (harm != N_HOLD) {
                    apu_sq1_note(0xB6, harm); /* 50% duty, vol 6 (GB ins 6 / ins 12) */
                    bgm_harm_env = (idx >= 27) ? 26 : 15;
                }
            }

            /* CH3 bass swell in P6 (steps 54, 58, 62) + cut on loop (step 0) */
            if (bgm_step == 0) {
                APU_TRI_CTRL = 0x00;
            } else if (bgm_step == 54) {
                apu_tri_note(N_Bb3);
            } else if (bgm_step == 58) {
                apu_tri_note(N_F3);
            } else if (bgm_step == 62) {
                apu_tri_note(N_C4);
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
    {
        unsigned char lim = (bgm_track == BGM_TITLE)
            ? (unsigned char)((bgm_step & 1) ? 6 : 5)
            : (unsigned char)(((bgm_step & 1) ? 8 : 7) - (bgm_fast ? 1 : 0));
        if (bgm_tick >= lim) bgm_tick = 0;
    }
}

/* Table-driven Pulse 1 SFX sequences: {tick, duty_vol (0=end), per_lo, per_hi} */
static const unsigned char sfx_tone_seq[] = {
    /* 0: SFX_MOVE */
    0, 0x74, 0xD0, 0x00,  2, 0, 0, 0,
    /* 8: SFX_ROTATE */
    0, 0xB6, 0xB0, 0x00,  2, 0xB4, 0x80, 0x00,  4, 0, 0, 0,
    /* 20: SFX_HOLD */
    0, 0xB6, 0x20, 0x01,  3, 0xB5, 0xC0, 0x00,  6, 0, 0, 0,
    /* 32: SFX_CLEAR */
    0, 0xB8, 0x10, 0x01,  4, 0xB8, 0xD8, 0x00,  8, 0xB6, 0xA0, 0x00,  13, 0, 0, 0,
    /* 48: SFX_QUAD */
    0, 0xB9, 0x10, 0x01,  4, 0xB9, 0xD8, 0x00,  8, 0xB9, 0xA0, 0x00,
    12, 0xB8, 0x88, 0x00, 18, 0xB4, 0x88, 0x00, 22, 0, 0, 0,
    /* 72: SFX_MENU */
    0, 0xB6, 0xA0, 0x00,  3, 0, 0, 0,
    /* 80: SFX_GAMEOVER */
    0, 0xB8, 0x60, 0x01,  8, 0xB7, 0xC0, 0x01, 16, 0xB6, 0x40, 0x02,  26, 0, 0, 0,
    /* 96: SFX_BOOT */
    0, 0xB7, 0x00, 0x01,  6, 0xB8, 0x80, 0x00, 14, 0xB4, 0x80, 0x00,  20, 0, 0, 0,
    /* 112: SFX_COUNT */
    0, 0xB7, 0x52, 0x01,  5, 0, 0, 0,
    /* 120: SFX_GO */
    0, 0xB9, 0xA9, 0x00,  5, 0xB8, 0x7E, 0x00, 12, 0, 0, 0
};
static const unsigned char sfx_tone_off[14] = {
    0xFF, 0, 8, 0xFF, 0xFF, 20, 32, 48, 0xFF, 72, 80, 96, 112, 120
};

static void sfx_update(void) {
    unsigned char p, t, v;

    bgm_update();

    if (sfx_id == 0) return;

    if (sfx_id <= SFX_GO && sfx_tone_off[sfx_id] != 0xFF) {
        p = sfx_tone_off[sfx_id];
        for (;;) {
            t = sfx_tone_seq[p];
            v = sfx_tone_seq[p + 1];
            if (v == 0) {
                if (sfx_tick >= t) {
                    APU_SQ1_VOL = 0x30;
                    sfx_id = 0;
                }
                break;
            }
            if (sfx_tick == t) {
                APU_SQ1_VOL = v;
                APU_SQ1_SWEEP = 0x08;
                APU_SQ1_LO = sfx_tone_seq[p + 2];
                APU_SQ1_HI = (unsigned char)(sfx_tone_seq[p + 3] | 0x08);
                break;
            }
            p += 4;
        }
    } else if (sfx_id == SFX_LOCK) {
        if (sfx_tick == 0) {
            APU_NOISE_VOL = 0x35;
            APU_NOISE_LO = 0x0B;
            APU_NOISE_HI = 0x08;
        } else if (sfx_tick >= 3) {
            APU_NOISE_VOL = 0x30;
            sfx_id = 0;
        }
    } else if (sfx_id == SFX_HARDDROP) {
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
    } else if (sfx_id == SFX_GARBAGE) {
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
    } else {
        sfx_id = 0;
    }

    if (sfx_id != 0) sfx_tick++;
}

#endif /* SFX_H */
