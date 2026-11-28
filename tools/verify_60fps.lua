-- Headless 60.0 FPS + 4-HARD-Bot Verification Script for Blockenheld (NES)
-- Supports both FCEUX (headless CI via `make test-fps`) and Mesen 2 (`--testRunner`).
--
-- Usage (FCEUX, headless):
--   QT_QPA_PLATFORM=offscreen SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
--     fceux --sound 0 --loadlua tools/verify_60fps.lua build/Blockenheld.nes
--
-- Usage (Mesen 2):
--   Mesen --testRunner build/Blockenheld.nes tools/verify_60fps.lua
--
-- Exit code:
--   0 = PASS (0 lag frames across MEASURE_FRAMES of active 4-HARD-bot 4P Battle gameplay,
--             and all 4 bots actively placed pieces)
--   1 = FAIL (one or more lag frames detected, or bots did not run)

local MEASURE_FRAMES = 3600  -- 60 seconds of active 4-HARD-bot 4P Battle gameplay

-- Fixed WRAM addresses from src/game.h
local ADDR_FP_IS_BOT = 0x6080 + 19  -- EXT->fp_is_bot[0..3]
local ADDR_FP_BOT_LV = 0x6080 + 23  -- EXT->fp_bot_lvl (2 = HARD)
local ADDR_FP_P_BASE = 0x6100       -- FP_P[0..3], stride 287 bytes
local PLAYER_STRIDE  = 287
local OFF_OVER       = 27           -- Player.over
local OFF_PIECE_SEQ  = 36           -- Player.piece_seq

-- Scripted P1 button sequence to reach 4P Battle with 4 HARD Bots via Multiplayer lobby:
--   Splash -> START -> Menu (mode 0) -> LEFT (wrap to MULTIPLAY) -> START (Multiplayer Setup, cursor on P1)
--   -> RIGHT (P1: HUMAN->CPU) -> DOWN (P2) -> RIGHT (P2: HUMAN->CPU)
--   -> DOWN (P3) -> LEFT (P3: OFF->CPU) -> DOWN (P4) -> LEFT (P4: OFF->CPU)
--   -> DOWN (CPU LV) -> RIGHT (MED->HARD) -> START (Launch 4P Battle!)
local script = {
    { frame =  25, btn = "start" }, -- Skip splash -> Main Menu
    { frame =  45, btn = "left"  }, -- MODE: wrap to MULTIPLAY
    { frame =  60, btn = "start" }, -- Open Multiplayer Setup (cursor starts on P1)
    { frame =  75, btn = "right" }, -- P1: HUMAN -> CPU
    { frame =  85, btn = "down"  }, -- Select P2
    { frame =  95, btn = "right" }, -- P2: HUMAN -> CPU
    { frame = 105, btn = "down"  }, -- Select P3
    { frame = 115, btn = "left"  }, -- P3: OFF -> CPU
    { frame = 125, btn = "down"  }, -- Select P4
    { frame = 135, btn = "left"  }, -- P4: OFF -> CPU
    { frame = 145, btn = "down"  }, -- Select CPU LV
    { frame = 155, btn = "right" }, -- CPU LV: MED -> HARD
    { frame = 170, btn = "start" }, -- Start 4P Battle!
}

local START_MEASURE = 270 -- After 75-frame 3-2-1-GO! countdown finishes

local function log_line(msg)
    if emu and emu.log then
        emu.log(msg)
    end
    io.stdout:write(msg .. "\n")
    io.stdout:flush()
end

local function is_fceux()
    return (memory ~= nil and joypad ~= nil and emu ~= nil and emu.frameadvance ~= nil)
end

-- ============================================================================
-- FCEUX runner
-- ============================================================================
if is_fceux() then
    emu.speedmode("maximum")

    local frame = 0
    local measured = 0
    local lag_frames = 0
    local total_pieces = { 0, 0, 0, 0 }
    local last_seq = { 0, 0, 0, 0 }
    local started = false
    local rematch_cooldown = 0

    while true do
        -- Apply scripted P1 inputs
        local inp = {}
        for _, step in ipairs(script) do
            if frame >= step.frame and frame < step.frame + 3 then
                inp[step.btn] = true
                break
            end
        end
        if rematch_cooldown > 0 and rematch_cooldown <= 3 then
            inp["start"] = true
        end
        joypad.set(1, inp)

        emu.frameadvance()
        frame = frame + 1

        if frame == START_MEASURE then
            local bots_ok = true
            for i = 0, 3 do
                if memory.readbyte(ADDR_FP_IS_BOT + i) ~= 1 then bots_ok = false end
                last_seq[i + 1] = memory.readbyte(ADDR_FP_P_BASE + i * PLAYER_STRIDE + OFF_PIECE_SEQ)
            end
            local lv = memory.readbyte(ADDR_FP_BOT_LV)
            if not bots_ok or lv ~= 2 then
                log_line(string.format("FAIL: expected 4 HARD bots (lv=2), got bots_ok=%s lv=%d", tostring(bots_ok), lv))
                os.exit(1)
            end
            started = true
        elseif started then
            local alive = 0
            for i = 0, 3 do
                local base = ADDR_FP_P_BASE + i * PLAYER_STRIDE
                if memory.readbyte(base + OFF_OVER) == 0 then
                    alive = alive + 1
                end
                local seq = memory.readbyte(base + OFF_PIECE_SEQ)
                if seq ~= last_seq[i + 1] then
                    local delta = (seq - last_seq[i + 1]) % 256
                    total_pieces[i + 1] = total_pieces[i + 1] + delta
                    last_seq[i + 1] = seq
                end
            end

            if rematch_cooldown > 0 then
                rematch_cooldown = rematch_cooldown - 1
            elseif alive <= 1 then
                -- Round ended; press START for next round and skip screen setup + countdown
                rematch_cooldown = 100
            else
                measured = measured + 1
                if emu.lagged() then
                    lag_frames = lag_frames + 1
                    log_line(string.format("LAG FRAME at frame=%d (measured=%d, alive=%d)", frame, measured, alive))
                end

                if measured >= MEASURE_FRAMES then
                    local all_active = true
                    for i = 1, 4 do
                        if total_pieces[i] < 5 then all_active = false end
                    end
                    log_line(string.format(
                        "4P HARD-BOT FPS TEST: measured=%d frames, lag_frames=%d, pieces=[%d,%d,%d,%d]",
                        measured, lag_frames,
                        total_pieces[1], total_pieces[2], total_pieces[3], total_pieces[4]
                    ))
                    if lag_frames == 0 and all_active then
                        log_line("PASS: locked 60.0 FPS verified (0 lag frames)")
                        os.exit(0)
                    else
                        log_line("FAIL: lag frames detected or bots inactive")
                        os.exit(1)
                    end
                end
            end
        end
    end
end

-- ============================================================================
-- Mesen 2 runner
-- ============================================================================
local function mesen_finish(code)
    if emu.exit then emu.exit(code) else emu.stop(code) end
end

local frame = 0
local measured = 0
local lag_frames = 0
local strobe_this_frame = false
local total_pieces = { 0, 0, 0, 0 }
local last_seq = { 0, 0, 0, 0 }
local started_measure = false
local rematch_cooldown = 0

emu.addMemoryCallback(function(addr, val)
    strobe_this_frame = true
end, emu.callbackType.write, 0x4016)

local function read_wram(addr)
    return emu.read(addr, emu.memType.nesMemory)
end

local function on_input_poll()
    for _, step in ipairs(script) do
        if frame >= step.frame and frame < step.frame + 3 then
            local t = {}
            t[step.btn] = true
            emu.setInput(t, 0)
            return
        end
    end
    if rematch_cooldown > 0 and rematch_cooldown <= 3 then
        emu.setInput({ start = true }, 0)
    end
end

local function on_end_frame()
    frame = frame + 1

    if frame == START_MEASURE then
        local bots_ok = true
        for i = 0, 3 do
            if read_wram(ADDR_FP_IS_BOT + i) ~= 1 then bots_ok = false end
            last_seq[i + 1] = read_wram(ADDR_FP_P_BASE + i * PLAYER_STRIDE + OFF_PIECE_SEQ)
        end
        local lv = read_wram(ADDR_FP_BOT_LV)
        if not bots_ok or lv ~= 2 then
            log_line(string.format("FAIL: expected 4 HARD bots (lv=2), got bots_ok=%s lv=%d", tostring(bots_ok), lv))
            mesen_finish(1)
            return
        end
        started_measure = true
        strobe_this_frame = false
        return
    end

    if started_measure then
        local alive = 0
        for i = 0, 3 do
            local base = ADDR_FP_P_BASE + i * PLAYER_STRIDE
            if read_wram(base + OFF_OVER) == 0 then
                alive = alive + 1
            end
            local seq = read_wram(base + OFF_PIECE_SEQ)
            if seq ~= last_seq[i + 1] then
                local delta = (seq - last_seq[i + 1]) % 256
                total_pieces[i + 1] = total_pieces[i + 1] + delta
                last_seq[i + 1] = seq
            end
        end

        if rematch_cooldown > 0 then
            rematch_cooldown = rematch_cooldown - 1
            strobe_this_frame = false
            return
        end

        if alive <= 1 then
            rematch_cooldown = 100
            strobe_this_frame = false
            return
        end

        measured = measured + 1
        if not strobe_this_frame then
            lag_frames = lag_frames + 1
            log_line(string.format("LAG FRAME at frame=%d (measured=%d, alive=%d)", frame, measured, alive))
        end

        if measured >= MEASURE_FRAMES then
            local all_active = true
            for i = 1, 4 do
                if total_pieces[i] < 5 then all_active = false end
            end
            log_line(string.format(
                "4P HARD-BOT FPS TEST: measured=%d frames, lag_frames=%d, pieces=[%d,%d,%d,%d]",
                measured, lag_frames,
                total_pieces[1], total_pieces[2], total_pieces[3], total_pieces[4]
            ))
            if lag_frames == 0 and all_active then
                log_line("PASS: locked 60.0 FPS verified (0 lag frames)")
                mesen_finish(0)
            else
                log_line("FAIL: lag frames detected or bots inactive")
                mesen_finish(1)
            end
            return
        end
    end

    strobe_this_frame = false
end

emu.addEventCallback(on_input_poll, emu.eventType.inputPolled)
emu.addEventCallback(on_end_frame, emu.eventType.endFrame)
