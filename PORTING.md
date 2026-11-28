# Porting Notes — Apotris → EverBlocks Duo (NES)

* **Upstream Source:** [Apotris](https://gitea.com/akouzoukos/apotris) (<https://apotris.com>) by akouzoukos and contributors
* **Local Reference Clone:** `../apotris`
* **License:** GNU AGPL v3 (see [LICENSE](LICENSE))

## Licensing Decision

Apotris is licensed under **GNU AGPL v3**. Because EUPL-1.2 → AGPL-3.0 compatibility is one-way (EUPL-1.2 code may be combined into an AGPL-3.0 work, whereas AGPL-3.0 code/assets cannot be relicensed inbound into EUPL-1.2), **EverBlocks Duo switched from EUPL-1.2 to GNU AGPL v3** so it can directly port Apotris's core block-engine logic, tables, CPU bot heuristics, font, and 8×8 sprite assets.

Apotris's third-party tracker music (`.mod`/`.it`) and multiboot `.vgm`/`.wav` sound effects were **not** reused (both for unclear per-track licensing and NES 2A03 hardware incompatibility).

## What Was Ported from Apotris

### 1. Gameplay Engine, Modes & CPU Bot (`src/apotris_port.h`, `src/bot.h`, `src/main.c`)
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
* **CPU Bot (`src/bot.h`):** Lightweight incremental 6502 heuristic bot inspired by `source/bot.cpp` — evaluates 3 candidate `(rot, x)` placements per frame (clears, holes, landing depth, surface bumpiness) with zero frame drops and EASY / MED / HARD pacing.

### 2. Visual Assets (`tools/convert_apotris_chr.py` → `assets/tiles.chr`)
Converted directly from `../apotris/sprites/` (plus Gallia Belgica Systems studio boot logo) into an 8 KB NES 2bpp CHR-ROM:
* **Font:** `sprites/font/font.png` (`464×16`, 8×8 drop-shadow ASCII `'!'..'~'`) mapped to tiles `0x21..0x7E`.
* **Blocks & UI:** `01blockTexture.png`, `07blockTexture2.png`, `09blockTexture3.png`, `13blockTexture4.png`, `17blockTexture5.png`, `27blockTexture9.png`, `classic/classic11.png`, `classic/classic12.png`, `03blockGrid.png`, `05frameTexture.png`, `08barTexture.png`, `04blockClear.png`, `15blockShadow3.png`, `02blockShadow.png`.
* **Boot Splash:** `assets/gallia_belgica_systems.png` (55 unique tiles in `0x90..0xC6`).

### 3. Audio & NES Hardware Adaptations
* **Chiptune BGM + SFX (`src/sfx.h`):** Zero-conflict NES 2A03 APU driver — Pulse 1 + Noise for SFX; Pulse 2 + Triangle for selectable classic Game Boy/NES-style chiptune music (`TYPE-A` Korobeiniki folk arrangement, `TYPE-B` original arcade chiptune, or `OFF`).
* **Flicker-free rendering:** Incremental VBlank nametable updates (`<= 72` bytes/VBlank) + 7-color OAM sprites with overlap skipping and alternating P1/P2 OAM priority.
* **Mapper:** NROM-256 (Mapper 0: 32 KB PRG, 8 KB CHR).

## What Was Left Out (NES Hardware Constraints)

* Direct built-in TCP/WebRTC online netcode (use RetroArch or Mesen Netplay with 2P Local Versus instead), Zone/Tower/Combo/Death modes, replays/fumen, custom skin editor, ARS/BARS/SDRS rotation systems, 35-bag randomizer, and GBA/PC/3DS/Android platform layers.
