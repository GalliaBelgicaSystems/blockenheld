-- Comprehensive Headless Regression & 60.0 FPS Verification Suite for Blockenheld (NES)
-- Runs in headless FCEUX (`make test`) and verifies:
--   1. Main Menu rendering (pointing-hand cursor tile 0x12 & divider tile 0x10 visibly drawn)
--   2. First-Hold bug regression (empty hold slot holds active piece without IHS double-swap)
--   3. 32-bit PPS calculation (50-min marathon: 5000 pieces / 180000 frames -> 1.6 PPS)
--   4. Dual-copy battery SRAM ($6000 primary / $7F00 backup) corruption recovery & repair
--   5. Locked 60.0 FPS in 4P Battle with 4 simultaneous HARD Bots (0 lag frames / 3600 frames)
--
-- Usage:
--   QT_QPA_PLATFORM=xcb SDL_AUDIODRIVER=dummy LIBGL_ALWAYS_SOFTWARE=1 \
--     xvfb-run -a fceux --sound 0 --loadlua tools/verify_rom.lua build/Blockenheld.nes

emu.speedmode("maximum")

-- Fixed WRAM addresses from src/game.h
local ADDR_SRAM_PRI  = 0x6000
local ADDR_REC_LIVE  = 0x6040
local ADDR_SRAM_BAK  = 0x7F00
local OFF_OPT_THEME  = 26

local ADDR_EXT       = 0x6080
local OFF_RUN_FRAMES = 9   -- unsigned long (4 bytes)
local OFF_P1_PIECES  = 13  -- unsigned int  (2 bytes)
local OFF_PPS10      = 15  -- unsigned char
local OFF_FP_IS_BOT  = 19  -- unsigned char[4]
local OFF_FP_BOT_LV  = 23  -- unsigned char (2 = HARD)

local ADDR_FP_P_BASE = 0x6100
local PLAYER_STRIDE  = 287
local OFF_TYPE       = 4   -- Player.type
local OFF_HELD       = 6   -- Player.held (255 = empty)
local OFF_CAN_HOLD   = 7   -- Player.can_hold
local OFF_OVER       = 27  -- Player.over
local OFF_PIECE_SEQ  = 36  -- Player.piece_seq
local OFF_BAG_HEAD   = 37  -- Player.bag_head
local OFF_BAG        = 51  -- Player.bag[16] (39 + 4 clear_rows + 4 garb_amt + 4 garb_tmr)

local MEASURE_FRAMES = 3600 -- 60 full seconds of 4-HARD-bot gameplay

local function log(s)
    io.stdout:write(s .. "\n")
    io.stdout:flush()
end

local function check(cond, msg)
    if not cond then
        log("FAIL: " .. msg)
        os.exit(1)
    end
end

local function step_n(n, btn)
    for _ = 1, n do
        joypad.set(1, btn and { [btn] = true } or {})
        emu.frameadvance()
    end
end

local function tap(btn, wait)
    step_n(3, btn)
    step_n(wait or 12)
end

local function read_magic(base)
    return string.char(
        memory.readbyte(base),
        memory.readbyte(base + 1),
        memory.readbyte(base + 2),
        memory.readbyte(base + 3)
    )
end

local function chr_tile_nonzero_bytes(tile_idx)
    local base = tile_idx * 16
    local cnt = 0
    for i = 0, 15 do
        if ppu.readbyte(base + i) ~= 0 then cnt = cnt + 1 end
    end
    return cnt
end

-- ============================================================================
-- Test 1: Boot & Main Menu Rendering (nametable + CHR + palette verification)
-- ============================================================================
step_n(25)
tap("start", 25) -- Splash -> Main Menu

local nt_cur  = ppu.readbyte(0x2000 + 9 * 32 + 6)   -- TILE_CURSOR (0x12) at (6, 9)
local nt_div1 = ppu.readbyte(0x2000 + 7 * 32 + 10)  -- TILE_DIVIDER (0x10) row 7
local nt_div2 = ppu.readbyte(0x2000 + 20 * 32 + 10) -- TILE_DIVIDER (0x10) row 20
local chr_cur = chr_tile_nonzero_bytes(0x12)
local chr_div = chr_tile_nonzero_bytes(0x10)
local pal0_bg = ppu.readbyte(0x3F00)
local pal0_c1 = ppu.readbyte(0x3F01)
log(string.format("[1/7] MENU RENDER: NT(cur=$%02X, div1=$%02X, div2=$%02X) CHR(cur=%dB, div=%dB) PAL0=($%02X,$%02X)",
    nt_cur, nt_div1, nt_div2, chr_cur, chr_div, pal0_bg, pal0_c1))
check(nt_cur == 0x12 and nt_div1 == 0x10 and nt_div2 == 0x10, "Menu cursor/divider missing from nametable!")
check(chr_cur > 0 and chr_div > 0, "Menu cursor/divider CHR tiles are blank!")
check(pal0_bg ~= pal0_c1, "Menu BG palette 0 ink color matches background!")

-- ============================================================================
-- Test 2: Dual-copy battery SRAM ($6000 primary + $7F00 backup) recovery
-- ============================================================================
local m1, m2 = read_magic(ADDR_SRAM_PRI), read_magic(ADDR_SRAM_BAK)
check(m1 == "BKH2" and m2 == "BKH2", string.format("Expected BKH2 in both SRAM slots, got %s/%s", m1, m2))

-- Navigate to Options (menu_choice 4), toggle THEME once
tap("down"); tap("down"); tap("down"); tap("down")
tap("start", 25)
local theme_before = memory.readbyte(ADDR_SRAM_PRI + OFF_OPT_THEME)
tap("right", 20)
local theme_exp = (theme_before + 1) % 4
local t_pri = memory.readbyte(ADDR_SRAM_PRI + OFF_OPT_THEME)
local t_bak = memory.readbyte(ADDR_SRAM_BAK + OFF_OPT_THEME)
check(t_pri == theme_exp and t_bak == theme_exp, "SRAM dual-write failed")

-- Corrupt primary slot $6000 and soft-reset -> must recover from $7F00 and repair $6000
memory.writebyte(ADDR_SRAM_PRI, 0xFF)
memory.writebyte(ADDR_SRAM_PRI + OFF_OPT_THEME, (theme_exp + 2) % 4)
emu.softreset()
step_n(30)
local m1_rec = read_magic(ADDR_SRAM_PRI)
local t_pri_rec = memory.readbyte(ADDR_SRAM_PRI + OFF_OPT_THEME)
local t_live_rec = memory.readbyte(ADDR_REC_LIVE + OFF_OPT_THEME)
log(string.format("[2/7] DUAL SRAM: recovered magic=%s primary_theme=%d live_theme=%d (expected=%d)",
    m1_rec, t_pri_rec, t_live_rec, theme_exp))
check(m1_rec == "BKH2" and t_pri_rec == theme_exp and t_live_rec == theme_exp, "SRAM backup recovery failed")

-- ============================================================================
-- Test 3: First-Hold bug regression (empty hold slot must NOT IHS-swap back)
-- ============================================================================
tap("start", 25) -- Splash -> Main Menu (MARATHON selected)
tap("start", 95) -- Start Marathon + wait out 3-2-1-GO! countdown

local init_type = memory.readbyte(ADDR_FP_P_BASE + OFF_TYPE)
local init_held = memory.readbyte(ADDR_FP_P_BASE + OFF_HELD)
local init_lvl  = memory.readbyte(ADDR_FP_P_BASE + 8)
local init_head = memory.readbyte(ADDR_FP_P_BASE + OFF_BAG_HEAD)
local init_next0 = memory.readbyte(ADDR_FP_P_BASE + OFF_BAG + init_head)
check(init_lvl >= 1 and init_lvl <= 19, "Invalid initial level: " .. tostring(init_lvl))
check(init_held == 255, "Expected empty hold slot (255) at start of Marathon")

-- Hold SELECT for 5 frames (simulating human press; previously triggered IHS double-swap!)
step_n(5, "select")
step_n(5)

local after_type = memory.readbyte(ADDR_FP_P_BASE + OFF_TYPE)
local after_held = memory.readbyte(ADDR_FP_P_BASE + OFF_HELD)
local after_can  = memory.readbyte(ADDR_FP_P_BASE + OFF_CAN_HOLD)
log(string.format("[3/7] FIRST HOLD: init=(type=%d,next0=%d) -> after=(type=%d,held=%d,can_hold=%d)",
    init_type, init_next0, after_type, after_held, after_can))
check(after_held == init_type, string.format("First Hold bug: held=%d, expected %d", after_held, init_type))
check(after_type == init_next0, string.format("First Hold bug: active=%d, expected %d", after_type, init_next0))
check(after_can == 0, "Expected can_hold=0 after holding")

-- Pressing SELECT again on the same piece must be a no-op
tap("select", 8)
check(memory.readbyte(ADDR_FP_P_BASE + OFF_TYPE) == after_type and
      memory.readbyte(ADDR_FP_P_BASE + OFF_HELD) == after_held,
      "Second Hold on same piece should be ignored")

-- ============================================================================
-- Test 4: 32-bit PPS overflow regression (5000 pieces / 180000 frames = 1.6 PPS)
-- ============================================================================
local rf = 180000 -- 50 minutes (exceeded old 60000-frame cap)
memory.writebyte(ADDR_EXT + OFF_RUN_FRAMES + 0, rf % 256)
memory.writebyte(ADDR_EXT + OFF_RUN_FRAMES + 1, math.floor(rf / 256) % 256)
memory.writebyte(ADDR_EXT + OFF_RUN_FRAMES + 2, math.floor(rf / 65536) % 256)
memory.writebyte(ADDR_EXT + OFF_RUN_FRAMES + 3, math.floor(rf / 16777216) % 256)
local pc = 5000   -- exceeded old 874-piece 16-bit wrap
memory.writebyte(ADDR_EXT + OFF_P1_PIECES + 0, pc % 256)
memory.writebyte(ADDR_EXT + OFF_P1_PIECES + 1, math.floor(pc / 256) % 256)

memory.writebyte(ADDR_FP_P_BASE + OFF_OVER, 1) -- Trigger Game Over
step_n(10)
local pps10 = memory.readbyte(ADDR_EXT + OFF_PPS10)
log(string.format("[4/7] 32-BIT PPS: 5000 pcs / 180000 frames -> pps10=%d (%d.%d PPS)",
    pps10, math.floor(pps10 / 10), pps10 % 10))
check(pps10 == 16, "Expected pps10 == 16 (1.6 PPS), got " .. tostring(pps10))

-- ============================================================================
-- Test 5: Unified Multiplayer 2P Full-Size VS (P1=CPU, P2=CPU, P3=OFF, P4=OFF)
-- ============================================================================
tap("select", 25) -- Game Over -> Main Menu
tap("left", 12)   -- MODE: wrap to MULTIPLAY
tap("start", 20)  -- Open Multiplayer Setup (cursor starts on P1; defaults: P1=HUM, P2=HUM, P3=OFF, P4=OFF)
tap("right", 10)  -- P1: HUMAN -> CPU
tap("down", 10)   -- Select P2
tap("right", 10)  -- P2: HUMAN -> CPU
tap("start", 100) -- Launch 2P full-size VS + wait out countdown

-- Verify both CPUs are active in MODE_VERSUS (check "C1"/"C2" nametable tags and pieces placed)
local nt_c1 = string.char(ppu.readbyte(0x2000 + 8 * 32 + 15), ppu.readbyte(0x2000 + 8 * 32 + 16))
local nt_c2 = string.char(ppu.readbyte(0x2000 + 11 * 32 + 15), ppu.readbyte(0x2000 + 11 * 32 + 16))
local p1_s0 = memory.readbyte(ADDR_FP_P_BASE + 0 * PLAYER_STRIDE + OFF_PIECE_SEQ)
local p2_s0 = memory.readbyte(ADDR_FP_P_BASE + 1 * PLAYER_STRIDE + OFF_PIECE_SEQ)
local lag_2p = 0
for _ = 1, 180 do
    joypad.set(1, {})
    emu.frameadvance()
    if emu.lagged() then lag_2p = lag_2p + 1 end
end
local p1_dp = (memory.readbyte(ADDR_FP_P_BASE + 0 * PLAYER_STRIDE + OFF_PIECE_SEQ) - p1_s0) % 256
local p2_dp = (memory.readbyte(ADDR_FP_P_BASE + 1 * PLAYER_STRIDE + OFF_PIECE_SEQ) - p2_s0) % 256
log(string.format("[5/7] MP 2P FULL VS: tags=(%s vs %s) pieces=[%d,%d] lag=%d", nt_c1, nt_c2, p1_dp, p2_dp, lag_2p))
check(nt_c1 == "C1" and nt_c2 == "C2", "Expected C1/C2 labels in 2P full-size VS, got " .. nt_c1 .. "/" .. nt_c2)
check(p1_dp >= 1 and p2_dp >= 1, "Both CPUs must place pieces in 2P full-size VS")
check(lag_2p == 0, "Lag frames in 2P CPU vs CPU: " .. tostring(lag_2p))

-- ============================================================================
-- Test 6: Unified Multiplayer 3P Quadrant Mode (P1=CPU, P2=CPU, P3=CPU, P4=OFF)
-- ============================================================================
tap("start", 15)  -- Pause
tap("select", 25) -- Return to Main Menu (still on MULTIPLAY)
tap("start", 20)  -- Re-open Multiplayer Setup (P1=CPU, P2=CPU, P3=OFF, P4=OFF; cursor on P1)
tap("down", 10)   -- P2
tap("down", 10)   -- P3
tap("left", 10)   -- P3: OFF -> CPU
tap("start", 100) -- Launch 3P Quadrant Battle + wait out countdown

local p4_over = memory.readbyte(ADDR_FP_P_BASE + 3 * PLAYER_STRIDE + OFF_OVER)
local hdr3p = string.char(ppu.readbyte(0x2000 + 13 * 32 + 24), ppu.readbyte(0x2000 + 13 * 32 + 25))
local s3_0 = {
    memory.readbyte(ADDR_FP_P_BASE + 0 * PLAYER_STRIDE + OFF_PIECE_SEQ),
    memory.readbyte(ADDR_FP_P_BASE + 1 * PLAYER_STRIDE + OFF_PIECE_SEQ),
    memory.readbyte(ADDR_FP_P_BASE + 2 * PLAYER_STRIDE + OFF_PIECE_SEQ),
    memory.readbyte(ADDR_FP_P_BASE + 3 * PLAYER_STRIDE + OFF_PIECE_SEQ),
}
local lag_3p = 0
for _ = 1, 180 do
    joypad.set(1, {})
    emu.frameadvance()
    if emu.lagged() then lag_3p = lag_3p + 1 end
end
local d3 = {}
for i = 0, 3 do
    d3[i + 1] = (memory.readbyte(ADDR_FP_P_BASE + i * PLAYER_STRIDE + OFF_PIECE_SEQ) - s3_0[i + 1]) % 256
end
log(string.format("[6/7] MP 3P QUAD: hdr=%s p4_over=%d pieces=[%d,%d,%d,%d] lag=%d",
    hdr3p, p4_over, d3[1], d3[2], d3[3], d3[4], lag_3p))
check(hdr3p == "3P" and p4_over == 1 and d3[4] == 0, "Expected 3P mode with P4 OFF")
check(d3[1] >= 1 and d3[2] >= 1 and d3[3] >= 1, "Expected P1-P3 active in 3P mode")
check(lag_3p == 0, "Lag frames in 3P mode: " .. tostring(lag_3p))

-- ============================================================================
-- Test 7: Locked 60.0 FPS in 4P Battle with 4 simultaneous HARD Bots (60s)
-- ============================================================================
tap("start", 15)  -- Pause
tap("select", 25) -- Return to Main Menu (still on MULTIPLAY)
tap("start", 20)  -- Re-open Multiplayer Setup (P1-P3=CPU, P4=OFF; cursor on P1)
tap("down", 8); tap("down", 8); tap("down", 10) -- P4
tap("left", 10)   -- P4: OFF -> CPU
tap("down", 10)   -- CPU LV
tap("right", 10)  -- CPU LV: MED -> HARD
tap("start", 100) -- Launch 4P Battle + wait out 3-2-1-GO! countdown

for i = 0, 3 do
    check(memory.readbyte(ADDR_EXT + OFF_FP_IS_BOT + i) == 1, "Expected all 4 slots = CPU")
end
check(memory.readbyte(ADDR_EXT + OFF_FP_BOT_LV) == 2, "Expected CPU LV = HARD (2)")

local measured = 0
local lag_frames = 0
local total_pieces = { 0, 0, 0, 0 }
local last_seq = { 0, 0, 0, 0 }
local rematch_cooldown = 0
for i = 0, 3 do
    last_seq[i + 1] = memory.readbyte(ADDR_FP_P_BASE + i * PLAYER_STRIDE + OFF_PIECE_SEQ)
end

while measured < MEASURE_FRAMES do
    local inp = {}
    if rematch_cooldown > 0 and rematch_cooldown <= 3 then
        inp["start"] = true
    end
    joypad.set(1, inp)
    emu.frameadvance()

    local alive = 0
    for i = 0, 3 do
        local base = ADDR_FP_P_BASE + i * PLAYER_STRIDE
        if memory.readbyte(base + OFF_OVER) == 0 then alive = alive + 1 end
        local seq = memory.readbyte(base + OFF_PIECE_SEQ)
        if seq ~= last_seq[i + 1] then
            total_pieces[i + 1] = total_pieces[i + 1] + ((seq - last_seq[i + 1]) % 256)
            last_seq[i + 1] = seq
        end
    end

    if rematch_cooldown > 0 then
        rematch_cooldown = rematch_cooldown - 1
    elseif alive <= 1 then
        rematch_cooldown = 100
    else
        measured = measured + 1
        if emu.lagged() then
            lag_frames = lag_frames + 1
            log(string.format("  LAG FRAME at measured=%d (alive=%d)", measured, alive))
        end
    end
end

log(string.format("[7/7] 4P 60 FPS: measured=%d frames, lag_frames=%d, pieces=[%d,%d,%d,%d]",
    measured, lag_frames, total_pieces[1], total_pieces[2], total_pieces[3], total_pieces[4]))
check(lag_frames == 0, "Lag frames detected: " .. tostring(lag_frames))
for i = 1, 4 do
    check(total_pieces[i] >= 5, "Bot P" .. i .. " placed too few pieces: " .. tostring(total_pieces[i]))
end

log("ALL 7 VERIFICATION CHECKS PASSED!")
os.exit(0)
