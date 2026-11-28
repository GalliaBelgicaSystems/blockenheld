# Blockenheld — A Kaartenheld Tale (NES)

**Blockenheld** is a Nintendo Entertainment System (NES / Famicom) puzzle game set in the **Kaartenheld** universe, built by **Gallia Belgica Systems** as a 60 FPS port of [**Apotris**](https://apotris.com) ([source](https://gitea.com/akouzoukos/apotris) by akouzoukos and contributors) for 6502 / 2 KB RAM hardware with **11 game modes**, **Kaartenheld Dungeon Gauntlet**, **4 Biome Themes**, **Zone mode**, **VS CPU Bot**, **Two-Player Local Versus**, and **Kaartenheld chiptune music**.

* **Target:** NES / Famicom emulators (FCEUX, Mesen, RetroArch — including online Netplay via RetroArch/Mesen on 2P Local Versus) and real hardware / Evercade VS-R via EverSD. Runs locked at **60.0 FPS** across 1P, 4-Wide, Dungeon Gauntlet, VS CPU Bot, and 2P Versus.
* **Mapper:** NROM-256 (Mapper 0 — 32 KB PRG-ROM, 8 KB CHR-ROM, 40,976 bytes total, battery-backed SRAM at `$6000`) for universal compatibility.
* **License:** **GNU AGPL v3** (switched from EUPL-1.2 to cleanly reuse Apotris's code, gameplay tables, and 8×8 block sprite assets).

## Screenshots

| Main Menu | Options & Themes | 1P Solo (Parchment) | 1P Solo (Dungeon Dark) |
|---|---|---|---|
| ![Main Menu](screenshots/menu.png) | ![Options](screenshots/options.png) | ![Solo Mode](screenshots/solo.png) | ![Dungeon Theme](screenshots/dungeon.png) |

| Dungeon Gauntlet | 2P Local Versus | High Scores | Credits |
|---|---|---|---|
| ![Gauntlet](screenshots/gauntlet.png) | ![2P Local Versus](screenshots/versus.png) | ![High Scores](screenshots/high_scores.png) | ![Credits](screenshots/credits.png) |

## Attribution & Credits

This project is a derivative NES port based on **Apotris** (<https://apotris.com>, <https://gitea.com/akouzoukos/apotris>) by **akouzoukos** and the Apotris contributors, originally licensed under the GNU Affero General Public License v3.

* **Reused from Apotris (`../apotris`):**
  * Core block-stacking gameplay mechanics, piece shapes, SRS 5-point wall-kick tables, scoring/combo/attack tables, gravity curve, DAS/ARR/SFR tuning, lock-delay extended placement, T-spin 3-corner detection, Perfect Clear, Versus garbage queue/cancelling rules, and heuristic CPU Bot evaluation (`source/tetromino.cpp`, `source/blockEngine.cpp`, `source/bot.cpp`, `include/blockEngine.hpp`).
  * Glossy/classic 8×8 block textures (`sprites/01blockTexture.png`, `07blockTexture2.png`, `09blockTexture3.png`, `13blockTexture4.png`, `17blockTexture5.png`, `27blockTexture9.png`, `classic/classic11.png`, `classic/classic12.png`), ghost overlays (`02blockShadow.png`, `15blockShadow3.png`), line-clear flash (`04blockClear.png`), and garbage meter (`08barTexture.png`), converted to NES 2bpp CHR-ROM via `tools/convert_apotris_chr.py`.
* **Gallia Belgica Systems / Kaartenheld Universe:**
  * **Art & Visual Direction by Florent Bérault:** warm parchment/wood/crimson/forest palette (`palette.txt`), pointing-hand menu cursor (`assets/menu_cursor.png`), carved wood-and-gold well borders, 4 Kaartenheld biome themes (*Parchment*, *Forest*, *Castle*, *Dungeon*), and element-inspired tetromino palette ramps adapted from *Kaartenheld*, paired with the Intrepid 8×8 pixel font (`assets/intrepid.png`) and the Gallia Belgica Systems boot splash (`assets/gallia_belgica_systems.png`).
  * **Programming by Bruno Rodrigues.**
* **Audio (`src/sfx.h`):** Lightweight NES 2A03 APU driver with SFX, dynamic Danger/Panic tempo speed-up, and selectable BGM ported from *Kaartenheld* Game Boy `.uge` tracks by **Jonas Bryan**:
  * **BATTLE:** 3-channel NES 2A03 port of *Battle BGM.uge* (Pulse 2 lead, Pulse 1 counter-melody, Triangle staccato bass).
  * **OPENING:** 4-channel NES 2A03 port of *opening more.uge* (Pulse 2 lead, Pulse 1 harmony, Triangle bass swell, Noise hi-hat rhythm).
  * **OFF:** Music disabled (SFX remain active).
  *(Third-party Apotris `.mod`/`.it`/`.vgm`/`.wav` audio is not reused.)*
* **Third-party library:** Vendored **NESLIB** (`neslib.h`, `neslib.sinc`, `display.sinc`, `crt0.s` from Shiru / clbr fork, <https://github.com/clbr/neslib>) under the **zlib license**.

See [PORTING.md](PORTING.md) for full technical porting details.

## Build & Run

1. Enter the Nix development shell (`cc65`/`cl65`, Python 3 + Pillow, `fceux`, `mesen`):
   ```sh
   nix develop
   ```
2. Build the CHR-ROM and `.nes` ROM:
   ```sh
   make
   ```
   Output: `build/Blockenheld.nes` (NROM-256, Mapper 0).
3. Play in an emulator:
   ```sh
   fceux build/Blockenheld.nes
   # or
   mesen build/Blockenheld.nes
   ```

## Controls (Player 1 = Controller 1, Player 2 = Controller 2)

| Action | Button |
|---|---|
| Move Left / Right | D-pad Left / Right (configurable DAS 6–12, ARR 1–3) |
| Soft Drop (+1 pt/row) | D-pad Down (Apotris SFR=2) |
| Hard Drop (+2 pts/row) | D-pad Up |
| Rotate Clockwise / CCW (SRS + IRS) | A / B (hold during spawn for Initial Rotation) |
| Hold / Swap Piece (IHS) | SELECT (hold during spawn for Initial Hold) |
| Activate **Zone** (Solo, ≥ 50% meter) | SELECT + D-pad Down |
| Instant **Quick-Restart** | SELECT + START |
| Pause / Start / Confirm | START |

In **Pause** or **Game Over** (which also displays your run's **Pieces Per Second `PPS:X.X`**), press **START** to resume/rematch or **SELECT** to return to the title menu.

## Game Modes (11 Modes)

* **1P Marathon:** Endless marathon starting at selectable Level 1–15 (scaling up to Apotris Level 19 / 20G), 3-piece NEXT queue, HOLD slot, Zone meter, combo counter, and callouts (`DOUBLE`, `TRIPLE`, `QUAD!`, `T-SPIN`, `T-MINI`, `SPIN!`, `B2B!!`, `P.CLR!`, `ZONE!!`, `OCTO!!`).
* **1P 40L Sprint:** Clear 40 lines as fast as possible with live `LEFT` counter and `MM:SS` timer.
* **1P 2M Ultra:** 2-minute score attack (`02:00` countdown).
* **1P Dig Mode:** Clear through 10 pre-filled messy garbage rows down to the floor.
* **1P Endless Cheese Dig:** Endless Swiss-cheese garbage survival — new messy garbage rows rise from below whenever fewer than 4 garbage rows remain.
* **1P Master 20G:** Instant 20G gravity from piece 1 with lock delay shrinking from 30 frames down to 15 frames as levels rise (TGM-inspired).
* **1P Invisible Phantom:** Locked blocks vanish into the obsidian well grid and briefly reveal during line-clear flashes.
* **1P 4-Wide Combo Trainer:** Permanent 3-wide side walls on columns 0–2 and 7–9 with a 3-cell bottom residual for practicing endless center 4-wide REN combos.
* **Kaartenheld Dungeon Gauntlet:** 4-stage Boss Rush against escalating dungeon foes (**SLM** Slime → **GOB** Goblin → **MIM** Mimic → **BOS** Dungeon Boss) with rising AI skill, garbage cadence, and tracked full dungeon clears.
* **1P VS CPU Bot:** Side-by-side versus battle against an incremental 6502 Apotris-style heuristic CPU Bot (**EASY**, **MED**, or **HARD**) with full garbage queue, red garbage meters, garbage cancelling, and optional **FT1 / FT3 / FT5** match sets.
* **2P Local Versus:** Simultaneous side-by-side 10×20 boards for two NES controllers with configurable **FT1 / FT3 / FT5** sets and **P1 Handicap (`0R–6R`)** (also supports online play via RetroArch / Mesen Netplay).

## Options, Modern Mechanics & Juice

* **Options Screen (`OPTIONS` — persisted to battery SRAM `$6000`):**
  * **THEME:** 4 live-previewed *Kaartenheld* biome palettes — **PARCHMNT** (default), **FOREST**, **CASTLE**, and **DUNGEON** (dark mode).
  * **DAS (`06–12`) & ARR (`1–3`):** Custom handling finesse.
  * **GHOST (`ON/OFF`):** Toggle the ghost landing preview.
  * **ALLSPIN (`ON/OFF`):** Enable immobile All-Spin detection (`SPIN!` bonus + B2B + attack) on every tetromino in addition to 3-corner T-Spins.
  * **ZONE (`ON/OFF`):** Toggle the *Tetris Effect*-style **Zone** meter in Solo modes (clear lines to fill the meter; press `SELECT+DOWN` at ≥ 50% to freeze gravity and stack cleared lines at the bottom for huge `ZONE!!` / `OCTO!!` explosions).
  * **VS SETS (`FT1` / `FT3` / `FT5`) & VS HDCP (`0R–6R`):** Match set length and starting garbage handicap for P1 in 2P Versus.
* **Game Feel:** Hardware PPU Y-scroll **screen shake** on Quads/T-Spins/All-Spins/Zone bursts/incoming garbage, **Danger / Panic** crimson border pulse + faster BGM tempo when stacked near the top, **IRS & IHS** (Initial Rotation / Hold Systems), **Quick-Restart (`SELECT+START`)**, and **end-of-run `PPS`**.
* **High Scores Screen (`HIGH SCORES`):** Tracks Marathon Score & Lines, 40L Sprint Best Time, 2M Ultra Best Score, Dig Mode Best Time, VS CPU Wins/Games, Gauntlet Clears, and Endless Cheese Best Lines in battery SRAM (`$6000`) with `NEWBEST!` alerts and `SELECT+B` reset.

## License

This project is licensed under the **GNU Affero General Public License v3.0** — see [LICENSE](LICENSE).
Vendored NESLIB files remain under the zlib license.
