/*
 * EverBlocks Duo (Apotris NES Port) — Direct NES 2A03 APU SFX driver.
 * License: GNU AGPL v3 (see ../LICENSE).
 *
 * Original lightweight register-level NES APU SFX (Pulse 1 + Noise).
 * Replaces Apotris's GBA/PC WAV/VGM audio which cannot run on NES hardware.
 */
#ifndef SFX_H
#define SFX_H

#define APU_SQ1_VOL   (*(volatile unsigned char *)0x4000)
#define APU_SQ1_SWEEP (*(volatile unsigned char *)0x4001)
#define APU_SQ1_LO    (*(volatile unsigned char *)0x4002)
#define APU_SQ1_HI    (*(volatile unsigned char *)0x4003)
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

static unsigned char sfx_id = 0;
static unsigned char sfx_tick = 0;

static void sfx_init(void) {
    APU_STATUS = 0x09; /* Enable Pulse 1 + Noise */
    APU_SQ1_VOL = 0x30;
    APU_NOISE_VOL = 0x30;
    sfx_id = 0;
    sfx_tick = 0;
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

static void sfx_update(void) {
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

        default:
            sfx_id = 0;
            break;
    }

    if (sfx_id != 0) sfx_tick++;
}

#endif /* SFX_H */
