/*
 * EverBlocks Duo (Apotris NES Port) — NES 2A03 APU SFX + Chiptune BGM driver.
 * License: GNU AGPL v3 (see ../LICENSE).
 *
 * Channel allocation (zero conflict between SFX and BGM):
 *   - Pulse 1 ($4000..$4003) + Noise ($400C..$400F): Crisp SFX
 *   - Pulse 2 ($4004..$4007): Lead square-wave chiptune melody
 *   - Triangle ($4008..$400B): Punchy octave bassline (1 octave below period)
 *
 * BGM tracks:
 *   - BGM_TYPE_A: Classic Game Boy-inspired chiptune arrangement of Korobeiniki
 *                 (1861 traditional folk melody, public domain).
 *   - BGM_TYPE_B: Original upbeat retro NES/GB arcade chiptune.
 *   - BGM_OFF:    Music off (SFX remain active).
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

/* Note indices into NTSC 2A03 period table (0 = rest, 255 = sustain) */
#define N_REST 0
#define N_A3   1
#define N_B3   2
#define N_C4   3
#define N_D4   4
#define N_E4   5
#define N_F4   6
#define N_Fs4  7
#define N_G4   8
#define N_Gs4  9
#define N_A4   10
#define N_Bb4  11
#define N_B4   12
#define N_C5   13
#define N_Cs5  14
#define N_D5   15
#define N_E5   16
#define N_F5   17
#define N_G5   18
#define N_Gs5  19
#define N_A5   20
#define N_HOLD 255

static const unsigned int note_period[21] = {
    0,
    0x1FB, /* A3  220.0 Hz */
    0x1C4, /* B3  246.9 Hz */
    0x1AB, /* C4  261.6 Hz */
    0x17C, /* D4  293.7 Hz */
    0x152, /* E4  329.6 Hz */
    0x13F, /* F4  349.2 Hz */
    0x12D, /* F#4 370.0 Hz */
    0x11C, /* G4  392.0 Hz */
    0x10C, /* G#4 415.3 Hz */
    0x0FD, /* A4  440.0 Hz */
    0x0EF, /* Bb4 466.2 Hz */
    0x0E1, /* B4  493.9 Hz */
    0x0D5, /* C5  523.3 Hz */
    0x0C9, /* C#5 554.4 Hz */
    0x0BD, /* D5  587.3 Hz */
    0x0A9, /* E5  659.3 Hz */
    0x09F, /* F5  698.5 Hz */
    0x08E, /* G5  784.0 Hz */
    0x086, /* G#5 830.6 Hz */
    0x07E  /* A5  880.0 Hz */
};

/* BGM TYPE-A: Classic Korobeiniki (1861 folk tune, public domain), 128 eighth-note steps */
#define BGM_A_LEN 128
static const unsigned char bgm_a_lead[BGM_A_LEN] = {
    /* Phrase A (bars 1-4) */
    N_E5, N_HOLD, N_B4, N_C5,   N_D5, N_HOLD, N_C5, N_B4,
    N_A4, N_HOLD, N_A4, N_C5,   N_E5, N_HOLD, N_D5, N_C5,
    N_B4, N_HOLD, N_HOLD, N_C5, N_D5, N_HOLD, N_E5, N_HOLD,
    N_C5, N_HOLD, N_A4, N_HOLD, N_A4, N_HOLD, N_REST, N_REST,
    /* Phrase B (bars 5-8) */
    N_REST, N_D5, N_HOLD, N_F5, N_A5, N_HOLD, N_G5, N_F5,
    N_E5, N_HOLD, N_HOLD, N_C5, N_E5, N_HOLD, N_D5, N_C5,
    N_B4, N_HOLD, N_B4, N_C5,   N_D5, N_HOLD, N_E5, N_HOLD,
    N_C5, N_HOLD, N_A4, N_HOLD, N_A4, N_HOLD, N_REST, N_REST,
    /* Bridge 1 (bars 9-12) */
    N_E5, N_HOLD, N_HOLD, N_HOLD, N_C5, N_HOLD, N_HOLD, N_HOLD,
    N_D5, N_HOLD, N_HOLD, N_HOLD, N_B4, N_HOLD, N_HOLD, N_HOLD,
    N_C5, N_HOLD, N_HOLD, N_HOLD, N_A4, N_HOLD, N_HOLD, N_HOLD,
    N_Gs4, N_HOLD, N_HOLD, N_HOLD, N_B4, N_HOLD, N_REST, N_REST,
    /* Bridge 2 (bars 13-16) */
    N_E5, N_HOLD, N_HOLD, N_HOLD, N_C5, N_HOLD, N_HOLD, N_HOLD,
    N_D5, N_HOLD, N_HOLD, N_HOLD, N_B4, N_HOLD, N_HOLD, N_HOLD,
    N_C5, N_HOLD, N_E5, N_HOLD,   N_A5, N_HOLD, N_HOLD, N_HOLD,
    N_Gs5, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_HOLD, N_REST, N_REST
};

static const unsigned char bgm_a_bass[BGM_A_LEN] = {
    /* Driving Game Boy-style octave bass (1 step per 8th note) */
    N_E4, N_E5, N_E4, N_E5,   N_E4, N_E5, N_E4, N_E5,
    N_A3, N_A4, N_A3, N_A4,   N_A3, N_A4, N_A3, N_A4,
    N_Gs4, N_E4, N_Gs4, N_E4, N_Gs4, N_E4, N_Gs4, N_E4,
    N_A3, N_E4, N_A4, N_E4,   N_A3, N_B3, N_C4, N_E4,

    N_D4, N_A4, N_D4, N_A4,   N_D4, N_A4, N_D4, N_A4,
    N_C4, N_A4, N_C4, N_A4,   N_C4, N_A4, N_C4, N_A4,
    N_B3, N_E4, N_Gs4, N_E4,  N_B3, N_E4, N_Gs4, N_E4,
    N_A3, N_E4, N_A4, N_E4,   N_A3, N_E4, N_A3, N_REST,

    N_E4, N_B3, N_E4, N_B3,   N_C4, N_A3, N_C4, N_A3,
    N_D4, N_B3, N_D4, N_B3,   N_Gs4, N_E4, N_Gs4, N_E4,
    N_C4, N_A3, N_C4, N_A3,   N_A3, N_E4, N_A3, N_E4,
    N_Gs4, N_E4, N_Gs4, N_E4, N_B3, N_E4, N_Gs4, N_E4,

    N_E4, N_B3, N_E4, N_B3,   N_C4, N_A3, N_C4, N_A3,
    N_D4, N_B3, N_D4, N_B3,   N_Gs4, N_E4, N_Gs4, N_E4,
    N_A3, N_E4, N_C4, N_E4,   N_A3, N_E4, N_A4, N_E4,
    N_Gs4, N_E4, N_Gs4, N_E4, N_Gs4, N_E4, N_B3, N_REST
};

/* BGM TYPE-B: Original lively NES/GB arcade chiptune in D minor, 64 eighth-note steps */
#define BGM_B_LEN 64
static const unsigned char bgm_b_lead[BGM_B_LEN] = {
    N_D5, N_A4, N_D5, N_E5,   N_F5, N_HOLD, N_E5, N_D5,
    N_C5, N_G4, N_C5, N_D5,   N_E5, N_HOLD, N_D5, N_C5,
    N_Bb4, N_F4, N_Bb4, N_C5, N_D5, N_HOLD, N_C5, N_Bb4,
    N_A4, N_HOLD, N_Cs5, N_HOLD, N_E5, N_HOLD, N_REST, N_REST,

    N_F5, N_HOLD, N_E5, N_D5, N_A5, N_HOLD, N_G5, N_F5,
    N_E5, N_HOLD, N_D5, N_C5, N_G5, N_HOLD, N_F5, N_E5,
    N_D5, N_E5, N_F5, N_D5,   N_E5, N_HOLD, N_Cs5, N_HOLD,
    N_D5, N_HOLD, N_A4, N_HOLD, N_D5, N_HOLD, N_REST, N_REST
};

static const unsigned char bgm_b_bass[BGM_B_LEN] = {
    N_D4, N_A4, N_D4, N_A4,   N_D4, N_A4, N_D4, N_A4,
    N_C4, N_G4, N_C4, N_G4,   N_C4, N_G4, N_C4, N_G4,
    N_Bb4, N_F4, N_Bb4, N_F4, N_Bb4, N_F4, N_Bb4, N_F4,
    N_A3, N_E4, N_A4, N_E4,   N_A3, N_Cs5, N_E4, N_REST,

    N_D4, N_A4, N_F4, N_A4,   N_D4, N_A4, N_F4, N_A4,
    N_C4, N_G4, N_E4, N_G4,   N_C4, N_G4, N_E4, N_G4,
    N_Bb4, N_F4, N_G4, N_D4,  N_A3, N_E4, N_A4, N_E4,
    N_D4, N_A4, N_D4, N_A4,   N_D4, N_A4, N_D4, N_REST
};

static unsigned char sfx_id = 0;
static unsigned char sfx_tick = 0;

static unsigned char bgm_track = BGM_TYPE_A;
static unsigned char bgm_playing = 0;
static unsigned char bgm_step = 0;
static unsigned char bgm_tick = 0;
static unsigned char bgm_lead_env = 0;

static void sfx_init(void) {
    APU_STATUS = 0x0F; /* Enable Pulse 1, Pulse 2, Triangle, Noise */
    APU_SQ1_VOL = 0x30;
    APU_SQ2_VOL = 0x30;
    APU_TRI_CTRL = 0x00;
    APU_NOISE_VOL = 0x30;
    sfx_id = 0;
    sfx_tick = 0;
    bgm_playing = 0;
    bgm_step = 0;
    bgm_tick = 0;
}

static void bgm_stop(void) {
    bgm_playing = 0;
    APU_SQ2_VOL = 0x30;
    APU_TRI_CTRL = 0x00;
}

static void bgm_start(unsigned char track) {
    bgm_track = track;
    if (track == BGM_OFF) {
        bgm_stop();
        return;
    }
    bgm_playing = 1;
    bgm_step = 0;
    bgm_tick = 0;
    bgm_lead_env = 0;
}

static void bgm_pause(unsigned char paused) {
    if (bgm_track == BGM_OFF) return;
    if (paused) {
        bgm_playing = 0;
        APU_SQ2_VOL = 0x30;
        APU_TRI_CTRL = 0x00;
    } else {
        bgm_playing = 1;
    }
}

/* Higher id has priority over simple movement ticks. */
static void sfx_trigger(unsigned char id) {
    if (sfx_id != 0 && id < sfx_id && id <= SFX_ROTATE) return;
    sfx_id = id;
    sfx_tick = 0;
}

static void sfx_play_tone(unsigned char duty_vol, unsigned int period) {
    APU_SQ1_VOL = duty_vol;
    APU_SQ1_SWEEP = 0x08;
    APU_SQ1_LO = (unsigned char)(period & 0xFF);
    APU_SQ1_HI = (unsigned char)(((period >> 8) & 0x07) | 0x08);
}

static void bgm_update(void) {
    unsigned char lead, bass;
    unsigned int per;

    if (!bgm_playing || bgm_track == BGM_OFF) return;

    if (bgm_tick == 0) {
        if (bgm_track == BGM_TYPE_A) {
            lead = bgm_a_lead[bgm_step];
            bass = bgm_a_bass[bgm_step];
            bgm_step++;
            if (bgm_step >= BGM_A_LEN) bgm_step = 0;
        } else {
            lead = bgm_b_lead[bgm_step];
            bass = bgm_b_bass[bgm_step];
            bgm_step++;
            if (bgm_step >= BGM_B_LEN) bgm_step = 0;
        }

        /* Pulse 2 lead note (25% duty, crisp Game Boy square feel) */
        if (lead == N_REST) {
            APU_SQ2_VOL = 0x30;
            bgm_lead_env = 0;
        } else if (lead != N_HOLD) {
            per = note_period[lead];
            APU_SQ2_VOL = 0x76; /* 25% duty, vol 6 */
            APU_SQ2_SWEEP = 0x08;
            APU_SQ2_LO = (unsigned char)(per & 0xFF);
            APU_SQ2_HI = (unsigned char)(((per >> 8) & 0x07) | 0x08);
            bgm_lead_env = 6;
        }

        /* Triangle bass note */
        if (bass == N_REST) {
            APU_TRI_CTRL = 0x00;
        } else if (bass != N_HOLD) {
            per = note_period[bass];
            APU_TRI_CTRL = 0xFF; /* continuous linear counter */
            APU_TRI_LO = (unsigned char)(per & 0xFF);
            APU_TRI_HI = (unsigned char)(((per >> 8) & 0x07) | 0x08);
        }
    } else if (bgm_tick == 6 && bgm_lead_env > 3) {
        /* Gentle staccato/decay on Pulse 2 so repeated notes articulate cleanly */
        bgm_lead_env = 3;
        APU_SQ2_VOL = 0x73;
    }

    bgm_tick++;
    /* 9 frames per 8th note (~166 BPM) for TYPE-A, 8 frames (~187 BPM) for TYPE-B */
    if (bgm_tick >= ((bgm_track == BGM_TYPE_A) ? 9 : 8)) {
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
