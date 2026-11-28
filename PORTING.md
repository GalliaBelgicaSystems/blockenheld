# Porting Notes — Apotris → EverBlocks Duo (NES)

* **Upstream Source:** [Apotris](https://gitea.com/akouzoukos/apotris) (<https://apotris.com>) by akouzoukos and contributors
* **Local Reference Clone:** `../apotris`
* **License:** GNU AGPL v3 (see [LICENSE](LICENSE))

## Licensing Decision

Apotris is licensed under **GNU AGPL v3**. Because EUPL-1.2 → AGPL-3.0 compatibility is one-way (EUPL-1.2 code may be combined into an AGPL-3.0 work, whereas AGPL-3.0 code/assets cannot be relicensed inbound into EUPL-1.2), **EverBlocks Duo switched from EUPL-1.2 to GNU AGPL v3** so it can directly port Apotris's core block-engine logic, tables, font, and 8×8 sprite assets.

Apotris's third-party tracker music (`.mod`/`.it`) and multiboot `.vgm`/`.wav` sound effects were **not** reused (both for unclear per-track licensing and NES 2A03 hardware incompatibility).

## What Was Ported from Apotris

### 1. Gameplay Engine & Tables (`src/apotris_port.h`, `src/main.c`)
* **Piece order & SRS shapes** (`source/tetromino.cpp` `tetrominos[7][4][4][4]`): native Apotris order `I, J, L, O, S, T, Z`.
* **SRS 5-point wall kicks** (`source/tetromino.cpp` `kicks[2][2][4][5][2]`): exact CW & CCW kick tables for I and J/L/S/T/Z using Apotris's screen-coordinate `y+ = down` convention.
* **Scoring, T-Spin & Combo tables** (`source/tetromino.cpp` `scoring[17][3]`, `comboTable[20]`):
  * Single / Double / Triple / Quad points & attack (`0/1/2/4`).
  * 3-corner T-Spin Mini & Full detection (front-corner + 5th-kick check), scoring, and attack (`2/4/6`).
  * Perfect Clear detection (`+10` attack + bonus points).
  * Back-to-Back (×1.5 points, `+1` attack) and 20-step combo table.
* **Gravity curve** (`source/tetromino.cpp` `gravity[19]`): converted from `float` cells/frame (`0.01667 G` → `20.0 G`) into 8.8 fixed-point 16-bit integers (`4` → `5120`) for fast 6502 execution without floating point.
* **Handling & Lock Delay** (`include/blockEngine.hpp`, `source/blockEngine.cpp`):
  * `DAS = 8`, `ARR = 2`, `SFR = 2` soft-drop rate.
  * 30-frame grounded lock delay with `lockMoveCounter = 15` resets and `lowest_y` reset on downward progress.
* **7-Bag Randomizer & Queue** (`BAG_7`): 14-slot two-bag buffer supporting 3-piece NEXT preview (Solo) and 1-piece NEXT preview (Versus), seeded with Apotris-style input entropy (`sampleEntropy` pattern) using a 16-bit xorshift PRNG.
* **Versus Garbage System** (`source/blockEngine.cpp` `garbageQueue`):
  * 4-slot fixed garbage queue per player with 60-frame (1s) grace timer.
  * Incoming garbage is cancelled first by the defender's line clears before sending overflow back.
  * Live vertical garbage meter next to each well; clustered-hole garbage rises on non-clearing locks (capped at 8 rows per lock).

### 2. Visual Assets (`tools/convert_apotris_chr.py` → `assets/tiles.chr`)
Converted directly from `../apotris/sprites/` into an 8 KB NES 2bpp CHR-ROM:
* **Font:** `sprites/font/font.png` (`464×16`, 58×2 grid of 8×8 drop-shadow ASCII glyphs `'!'..'~'`) mapped straight to tiles `0x21..0x7E` in both BG and Sprite pattern tables.
* **Blocks:** `01blockTexture.png` (active 7-color OAM sprites + I locked tile), `07blockTexture2.png` (J), `09blockTexture3.png` (L), `classic/classic12.png` (O), `13blockTexture4.png` (S), `classic/classic11.png` (T), `17blockTexture5.png` (Z), and `27blockTexture9.png` (garbage).
* **UI & Effects:** `03blockGrid.png` (subtle well dot grid), `05frameTexture.png` (well frame walls & corners), `08barTexture.png` (vertical garbage meter), `04blockClear.png` (line-clear flash), `15blockShadow3.png` & `02blockShadow.png` (ghost piece).

### 3. NES-Specific Adaptations
* **Flicker-free rendering:** Zero per-frame `ppu_off()` calls during gameplay; incremental VBlank `NT_UPD_HORZ`/`NT_UPD_VERT` nametable updates via `set_vram_update()` + OAM sprites for active and ghost pieces (with overlap skipping and alternating P1/P2 OAM priority).
* **6502 performance:** 1D 200-byte board with `row_off[20]` LUT (zero runtime `y * 10` multiplies) and cached `ghost_y` (only recomputed on piece movement/rotation/spawn).
* **Audio:** Original lightweight NES 2A03 APU register SFX driver (`src/sfx.h`).
* **Mapper:** NROM-256 (Mapper 0: 32 KB PRG, 8 KB CHR).

## What Was Left Out (NES Hardware Constraints)

* Extra game modes (Sprint, Dig, Ultra, Blitz, Zone, Tower, Survival, Training, Combo, Death), CPU Bot AI, online/WebRTC/GBA-link netcode, replays/fumen, custom skin editor, ARS/BARS/SDRS rotation systems, 35-bag randomizer, and GBA/PC/3DS/Android platform layers.
