# Porting Notes — Apotris → Blockenheld (NES)

* **Upstream Source:** [Apotris](https://gitea.com/akouzoukos/apotris) (<https://apotris.com>) by akouzoukos and contributors (pinned commit `58170776db8df93cb4e575501692939dea34f085`)
* **License:** GNU AGPL v3 (see [LICENSE](LICENSE))

## Licensing

Blockenheld is licensed under **GNU AGPL v3**, matching upstream [Apotris](https://gitea.com/akouzoukos/apotris), so it directly ports Apotris's core block-engine logic, tables, CPU bot heuristics, and sprite assets.

Apotris's third-party tracker music (`.mod`/`.it`) and multiboot `.vgm`/`.wav` sound effects were **not** reused (both for unclear per-track licensing and NES 2A03 hardware incompatibility).

## What Was Ported from Apotris

### 1. Gameplay Engine, Modes & CPU Bot (`src/apotris_port.h`, `src/engine.c`, `src/bot.c`, `src/mode4p.c`, `src/main.c`)
* **Piece order & SRS shapes** (`source/tetromino.cpp` `tetrominos[7][4][4][4]`): native Apotris order `I, J, L, O, S, T, Z`.
* **SRS 5-point wall kicks** (`source/tetromino.cpp` `kicks[2][2][4][5][2]`): exact CW & CCW kick tables for I and J/L/S/T/Z using Apotris's screen-coordinate `y+ = down` convention.
* **Scoring, T-Spin & Combo tables** (`source/tetromino.cpp` `scoring[17][3]`, `comboTable[20]`):
  * Single / Double / Triple / Quad points & attack (`0/1/2/4`).
  * 3-corner T-Spin Mini & Full detection, scoring, and attack (`2/4/6`).
  * Perfect Clear detection (`+10` attack + bonus points).
  * Back-to-Back (×1.5 points, `+1` attack) and 20-step combo table.
* **Gravity curve** (`source/tetromino.cpp` `gravity[19]`): converted from `float` cells/frame (`0.01667 G` → `20.0 G`) into 8.8 fixed-point 16-bit integers (`4` → `5120`) for fast 6502 execution.
* **Handling & Lock Delay** (`include/blockEngine.hpp`, `source/blockEngine.cpp`): `DAS = 8`, `ARR = 2`, `SFR = 2`, 30-frame grounded lock delay with `lockMoveCounter = 15` resets and `lowest_y` reset.
* **7-Bag Randomizer & Queue** (`BAG_7`): 14-slot two-bag buffer supporting 3-piece NEXT preview (Solo) and 1-piece NEXT preview (Versus), seeded with Apotris-style input entropy (`sampleEntropy` pattern).
* **Extra Apotris Modes:** 40-Line Sprint, 2-Minute Ultra, and 10-Row Dig Mode with live `MM:SS` timers and `3-2-1-GO!` round countdown.
* **Versus Garbage System** (`source/blockEngine.cpp` `garbageQueue`): 4-slot fixed garbage queue per player with 60-frame grace timer, incoming garbage cancelling on line clears, live vertical garbage meter, and clustered-hole rising rows.
* **CPU Bot (`src/bot.c`):** Lightweight incremental 6502 heuristic bot inspired by `source/bot.cpp` — time-sliced placement evaluation (clears, holes, landing depth, surface bumpiness) at locked 60.0 FPS across both VS CPU Bot and 4-Player Battle (up to 4 simultaneous HARD Bots), with EASY / MED / HARD pacing.

### 2. Visual Assets (`tools/convert_apotris_chr.py` → `assets/tiles.chr`, via `make assets`)
Converted from the four vendored [Apotris](https://gitea.com/akouzoukos/apotris) sprites in `assets/apotris/` (see [assets/apotris/ATTRIBUTION.md](assets/apotris/ATTRIBUTION.md)), plus Gallia Belgica Systems studio boot logo and Kaartenheld assets (`assets/palette.txt`, `assets/intrepid.png`, `assets/menu_cursor.png`), into an 8 KB NES 2bpp CHR-ROM:
* **Font:** `assets/intrepid.png` (8×8 ASCII `' '..'_'`) alongside Apotris overlays.
* **Blocks & UI:** Flat *Kaartenheld* card-style 8×8 tiles (`0x80..0x87`) and 4×4 quarter-tiles (`0xD0..0xF2`), plus vendored Apotris overlays `08barTexture.png`, `04blockClear.png`, `15blockShadow3.png`, `02blockShadow.png`.
* **Boot Splash:** `assets/gallia_belgica_systems.png` (tiles `0x90..0xC6`).

### 3. Audio & NES Hardware Adaptations
* **Chiptune BGM + SFX (`src/sfx.h`, `src/sfx.c`):** Zero-conflict NES 2A03 APU driver playing Kaartenheld `.uge` chiptune adaptations (`BATTLE`, `OPENING`, `TITLE`, `VICTORY`, `GAME OVER`, and Kaartenheld SFX) with dynamic Danger/Panic tempo scaling.
* **Flicker-free rendering:** Incremental VBlank nametable updates + packed 4×4 OAM sprites (`1–2` sprites/piece in 4P Battle) and alternating P1/P2 OAM priority.
* **Mapper:** **MMC1 / SxROM (Mapper 1)** — 64 KB PRG-ROM (4 × 16 KB banks), 8 KB CHR-ROM, 8 KB battery-backed WRAM at `$6000–$7FFF`.

## What Was Left Out (NES Hardware Constraints)

* Direct built-in TCP/WebRTC online netcode (use RetroArch or Mesen Netplay with 2P/4P Versus instead), Tower/Combo/Death modes, replays/fumen, custom skin editor, ARS/BARS/SDRS rotation systems, 35-bag randomizer, and GBA/PC/3DS/Android platform layers.
