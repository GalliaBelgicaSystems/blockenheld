/*
 * Blockenheld — Bank 0 Audio Driver Wrapper (wraps src/sfx.h).
 * Compiled into MMC1 PRG Bank 0 (--code-name BANK0 --rodata-name BANK0).
 * License: GNU AGPL v3 (see ../LICENSE).
 */
#include "sfx.h"

void sfx_init_b0(void) { sfx_init(); }
void sfx_trigger_b0(unsigned char id) { sfx_trigger(id); }
void bgm_start_b0(unsigned char track) { bgm_start(track); }
void bgm_pause_b0(unsigned char paused) { bgm_pause(paused); }
void bgm_stop_b0(void) { bgm_stop(); }
void bgm_set_fast_b0(unsigned char fast) { bgm_fast = fast; }
void sfx_update_b0(void) { sfx_update(); }
