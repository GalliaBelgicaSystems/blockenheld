# Blockenheld — A Kaartenheld Tale (NES)

**Blockenheld** is a Nintendo Entertainment System (NES / Famicom) puzzle game set in the **Kaartenheld** universe, built by **Gallia Belgica Systems** as a **60.0 FPS** port of [**Apotris**](https://apotris.com) ([source](https://gitea.com/akouzoukos/apotris) by akouzoukos and contributors) for 6502 / 2 KB RAM hardware — featuring **10 game modes**, including **Unified 2P–4P Multiplayer** (each of P1–P4 configurable as `HUMAN`, `CPU`, or `OFF`, automatically launching full-size 2P side-by-side Versus for 2 players or 2×2 quarter-tile 3P/4P Battle via Four Score / Famicom 4P Adapter at a locked 60.0 FPS!), **Kaartenheld Dungeon Gauntlet**, **4 Biome Themes**, **Zone mode**, and **Kaartenheld chiptune music**.

* **Target:** NES / Famicom emulators (FCEUX, Mesen, RetroArch — including online Netplay via RetroArch/Mesen on 2P/4P Versus) and real hardware / Evercade VS-R via EverSD. Runs locked at **60.0 FPS** across every mode — including **4P Battle with 4 simultaneous HARD Bots**.
* **Mapper:** **MMC1 / SxROM (Mapper 1)** — 64 KB PRG-ROM (4 × 16 KB banks with reset stubs), 8 KB CHR-ROM, 8 KB battery-backed WRAM at `$6000–$7FFF` (73,744 bytes total).
* **License:** **GNU AGPL v3** (matching upstream [Apotris](https://gitea.com/akouzoukos/apotris)).

## Screenshots

### Gameplay (4× Native Resolution)

| 1P Marathon | 2P Local Versus | 4P Battle |
|---|---|---|
| ![1P Marathon](screenshots/marathon.gif) | ![2P Local Versus](screenshots/versus.gif) | ![4P Battle](screenshots/4p_battle.gif) |

### Screens

| Main Menu | Options & Themes | Instructions | 1P Solo (Parchment) | 1P Solo (Dungeon Dark) |
|---|---|---|---|---|
| ![Main Menu](screenshots/menu.png) | ![Options](screenshots/options.png) | ![Instructions](screenshots/instructions.png) | ![Solo Mode](screenshots/solo.png) | ![Dungeon Theme](screenshots/dungeon.png) |

| Dungeon Gauntlet | 2P Local Versus | 4P Battle Setup | 4P Battle (2×2 Quarter-Tile) | High Scores | Credits |
|---|---|---|---|---|---|
| ![Gauntlet](screenshots/gauntlet.png) | ![2P Local Versus](screenshots/versus.png) | ![4P Battle Setup](screenshots/4p_setup.png) | ![4P Battle](screenshots/4p_battle.png) | ![High Scores](screenshots/high_scores.png) | ![Credits](screenshots/credits.png) |

## Attribution & Credits

This project is a derivative NES port based on **Apotris** (<https://apotris.com>, <https://gitea.com/akouzoukos/apotris>) by **akouzoukos** and the Apotris contributors, originally licensed under the GNU Affero General Public License v3.

* **Reused from [Apotris](https://gitea.com/akouzoukos/apotris) (commit `58170776db8df93cb4e575501692939dea34f085`):**
  * Core block-stacking gameplay mechanics, piece shapes, SRS 5-point wall-kick tables, scoring/combo/attack tables, gravity curve, DAS/ARR/SFR tuning, lock-delay extended placement, T-spin 3-corner detection, Perfect Clear, Versus garbage queue/cancelling rules, and heuristic CPU Bot evaluation (`source/tetromino.cpp`, `source/blockEngine.cpp`, `source/bot.cpp`, `include/blockEngine.hpp`).
  * Ghost overlays (`02blockShadow.png`, `15blockShadow3.png`), line-clear flash (`04blockClear.png`), and garbage meter (`08barTexture.png`), vendored in `assets/apotris/` (see [assets/apotris/ATTRIBUTION.md](assets/apotris/ATTRIBUTION.md)) and converted to NES 2bpp CHR-ROM via `tools/convert_apotris_chr.py`.
* **Gallia Belgica Systems / Kaartenheld Universe:**
  * **Art & Visual Direction by Florent Bérault:** warm parchment/wood/crimson/forest palette ([assets/palette.txt](assets/palette.txt)), pointing-hand menu cursor (`assets/menu_cursor.png`), carved wood-and-gold well borders, 4 Kaartenheld biome themes (*Parchment*, *Forest*, *Castle*, *Dungeon*), and flat 8×8 graphic card-style tetromino tiles in *Kaartenheld* Red, Blue, Green, Gold, and Purple palettes, paired with the Intrepid 8×8 pixel font (`assets/intrepid.png`) and the Gallia Belgica Systems boot splash (`assets/gallia_belgica_systems.png`).
  * **Programming by Bruno Rodrigues.**
* **Audio (`src/sfx.h`):** Lightweight NES 2A03 APU driver with dynamic Danger/Panic tempo speed-up, *Kaartenheld* SFX, and music ported from *Kaartenheld* Game Boy `.uge` tracks by **Jonas Bryan**:
  * **TITLE FANFARE:** NES 2A03 port of *title short.uge* played once upon entering the Main Menu after the boot splash screen.
  * **VICTORY FANFARE:** 3-channel NES 2A03 port of *victory.uge* played once upon winning a Versus/Gauntlet round or clearing Sprint/Dig/Ultra.
  * **GAME OVER THEME:** 2-channel NES 2A03 port of *game over.uge* played on loss.
  * **BATTLE:** 3-channel NES 2A03 port of *Battle BGM.uge* (Pulse 2 lead, Pulse 1 counter-melody, Triangle staccato bass).
  * **OPENING:** 4-channel NES 2A03 port of *opening more.uge* (Pulse 2 lead, Pulse 1 harmony, Triangle bass swell, Noise hi-hat rhythm).
  * **MIMIC / BOSS / CASINO / TYPE A-C:** selectable from the menu `MUSIC` option (`BATTLE`, `OPENING`, `OFF`, `MIMIC`, `BOSS`, `CASINO`, `TYPE A`, `TYPE B`, `TYPE C`) in any mode. `MIMIC` plays *Mimic_intro.uge* once, then loops *Mimic.uge*; `BOSS` loops *Boss fight.uge*; `CASINO` loops *casino.uge*; `TYPE A`, `TYPE B`, and `TYPE C` loop NES 2A03 RetroDAW arrangements *assets/music/blocken-type-{A,B,C}.rdaw* (from *blocken-type-{A,B,C}.uge*, converted by `tools/convert_uge_songs.py` into `src/sfx_songs.h`).
  * **GAUNTLET MUSIC:** ignores the menu choice (except `OFF`): STG1/STG2 always play `BATTLE`, STG3 plays `MIMIC`, BOSS plays `BOSS`.
  * **OFF:** Music disabled (SFX remain active).
  * **Kaartenheld SFX:** *sfx hit.uge* on P1/2P line clears, *chest opening.uge* on Quad (4-line) clears & Zone bursts, *sfx hurt.uge* on incoming/rising garbage, and *sfx accept.uge* on menu confirm/accept.
  *(Third-party Apotris `.mod`/`.it`/`.vgm`/`.wav` audio is not reused.)*
* **Third-party library:** Vendored **NESLIB** (`neslib.h`, `neslib.sinc`, `crt0.s` from Shiru / clbr fork, <https://github.com/clbr/neslib>) under the **zlib license**. (FamiTone2 is omitted; audio uses the main-loop `src/sfx.h` driver.)

See [PORTING.md](PORTING.md) for full technical porting details.

## Build & Run

A prebuilt release ROM is committed at `dist/Blockenheld.nes`. To build from source:

1. Enter the Nix development shell (`cc65`/`cl65`, Python 3 + Pillow, `fceux`, `Mesen`), or use any system `cc65` installation:
   ```sh
   nix develop
   ```
2. Build the `.nes` ROM:
   ```sh
   make
   ```
   Output: `build/Blockenheld.nes` (MMC1 / Mapper 1, 64 KB PRG + 8 KB CHR + 8 KB WRAM).
   * To regenerate `assets/tiles.chr` and `src/splash_logo_map.h` from the vendored PNGs in `assets/` and `assets/apotris/`, run `make assets` (requires Python 3 + Pillow).
   * To refresh the tracked release ROM `dist/Blockenheld.nes`, run `make dist`.
   * `make clean` removes `build/` and `.o` artifacts without touching `dist/Blockenheld.nes`.
   * To run the full headless verification suite (menu rendering, dual-copy SRAM recovery, first-hold regression, 32-bit PPS, and 3,600-frame 4P 4-HARD-bot 60.0 FPS lag-frame test), run `make test` (or `make test-fps` for the 60.0 FPS check alone).
3. Play in an emulator:
   ```sh
   fceux build/Blockenheld.nes
   # Enable NES Four Score for 4 human controllers in 4P Battle:
   fceux --fourscore 1 build/Blockenheld.nes
   # or
   Mesen build/Blockenheld.nes
   ```

## Controls (Players 1–4 = Controllers 1–4 via NES Four Score / Famicom 4P Adapter)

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

In **Pause** or **Game Over** (which also displays your run's **Pieces Per Second `PPS:X.X`**), press **START** to resume/rematch (or advance to the next foe in Gauntlet) or **SELECT** to return to the title menu.

## Game Modes (All 10 Modes)

Cycle modes on the main menu (`MODE`) with Left/Right; the second row automatically switches between `LEVEL` (01–15), `STAGE` (`STG1`–`BOSS`), or `SETUP: 2-4P` depending on the selected mode. Selecting `MULTIPLAY` opens the unified **Multiplayer** lobby.

| # | Menu Label | Players | Goal / Rules | SRAM Record |
|---|---|---|---|---|
| 1 | `MARATHON` | 1P | Endless stacking; levels 1–19 (up to 20G), Zone enabled | Best Score & Lines |
| 2 | `40L SPRINT` | 1P | Clear 40 lines as fast as possible (`MM:SS`) | Best Time |
| 3 | `2M ULTRA` | 1P | 2-minute score attack (`02:00` countdown) | Best Score |
| 4 | `DIG MODE` | 1P | Clear 10 messy garbage rows (`MM:SS`) | Best Time |
| 5 | `CHEESE DIG` | 1P | Endless messy garbage survival (`< 4` rows spawns more) | Best Lines |
| 6 | `MASTER 20G` | 1P | Instant 20G gravity; lock delay shrinks `30f → 15f` | Shared Marathon Best |
| 7 | `INVISIBLE` | 1P | Locked blocks turn invisible until line-clear flash | Shared Marathon Best |
| 8 | `4-WIDE REN` | 1P | Center 4-wide well with permanent side walls + 3-cell residual | — |
| 9 | `GAUNTLET` | 1P vs CPU | 4-stage Kaartenheld Boss Rush (`SLM → KOB → MIM → BOS`) | Dungeon Clears |
| 10 | `MULTIPLAY` | 2–4P / CPUs | Unified 2P/3P/4P lobby (`P1–P4`: `HUMAN` / `CPU` / `OFF`) | 1P vs CPU Wins/Games |

### Mode Details

* **1. `MARATHON`:** Endless Apotris-tuned marathon starting at selectable Level 1–15 (scaling up to Level 19 / 20G), 3-piece `NEXT` queue, `HOLD` slot, Zone meter, combo counter, and callouts (`DOUBLE`, `TRIPLE`, `QUAD!`, `T-SPIN`, `T-MINI`, `SPIN!`, `B2B!!`, `P.CLR!`, `ZONE!!`, `OCTO!!`).
* **2. `40L SPRINT`:** Speedrun to 40 cleared lines with live `LEFT` counter and `MM:SS` stopwatch.
* **3. `2M ULTRA`:** High-score Sprint over a strict 2-minute (`02:00`) countdown timer.
* **4. `DIG MODE`:** Race to excavate through 10 pre-filled messy garbage rows down to the floor (`GARB` counter + `MM:SS`).
* **5. `CHEESE DIG` (`ENDLESS CHEESE DIG`):** Endless Swiss-cheese garbage survival — whenever fewer than 4 garbage rows remain, new staggered single-hole messy garbage rises from below. Tracks best lines cleared.
* **6. `MASTER 20G` (`MASTER 20G MODE`):** Instant 20G gravity from piece 1 (pieces drop immediately onto the stack/floor on spawn) with lock delay tightening from 30 frames down to 15 frames as levels increase.
* **7. `INVISIBLE` (`INVISIBLE PHANTOM`):** Locked pieces fade into the obsidian background grid immediately upon locking, briefly revealing during line-clear flashes.
* **8. `4-WIDE REN` (`4-WIDE COMBO TRAIN`):** Permanent 3-wide garbage walls on columns `0–2` and `7–9` with a 3-cell bottom residual row for practicing long center 4-wide combo chains (garbage-only bottom rows never trigger endless refill so only the center 4 columns are in play).
* **9. `GAUNTLET` (Kaartenheld Dungeon Gauntlet):** 4-stage Boss Rush against escalating *Kaartenheld* dungeon foes with selectable starting stage:
  * **STG1 — `SLM` (Slime):** `EASY` AI, slower move cadence, clean garbage.
  * **STG2 — `KOB` (Kobold):** `MED` AI, faster cadence, clean garbage.
  * **STG3 — `MIM` (Mimic):** `MED` AI, fast cadence, messy cheese garbage.
  * **BOSS — `BOS` (Dungeon Boss):** `HARD` AI, rapid placement, messy cheese garbage.
  Beat a stage and press **START** on `NEXT FOE` to advance; clearing Stage 4 (`DUNGEON!`) increments your persistent `GAUNT` clear counter.
* **10. `MULTIPLAY` (Unified 2P / 3P / 4P Multiplayer):** Single pre-match lobby where each of `P1–P4` can be independently set to **`HUMAN`**, **`CPU`**, or **`OFF`** (enforcing at least 2 active players):
  * **2 active players:** Automatically launches the full-size **8×8 side-by-side 2P Versus** layout (supports Human vs Human with optional `VS HDCP`, Human vs CPU — tracked in SRAM `CPU` Wins/Games — CPU vs CPU, or RetroArch / Mesen Netplay).
  * **3 or 4 active players:** Automatically launches the **2×2 quarter-tile Battle** layout (four full **10×20** wells using 4×4 pixel quarter-tile packing and 1–2 OAM sprites/piece for zero scanline flicker, with any `OFF` slot cleanly disabled), running at a **locked 60.0 FPS** even with 4 simultaneous HARD CPUs!
  * **TARGET (3P/4P):** `ALL` (send garbage to every living opponent), `NEXT` (clockwise to the next surviving player), or `RAND` (random surviving opponent); automatically displays `2P VS` when 2 players are active.
  * **CPU LV (`EASY` / `MED` / `HARD`)** and **START LEVEL (`01–15`)**, plus optional **FT1 / FT3 / FT5** match sets from Options.

## Options, Modern Mechanics & Juice

* **Options Screen (`OPTIONS` — persisted to dual-copy checksummed battery SRAM `$6000` / `$7F00`):**
  * **THEME:** 4 live-previewed *Kaartenheld* biome palettes — **PARCHMNT** (default), **FOREST**, **CASTLE**, and **DUNGEON** (dark mode).
  * **DAS (`06–12`) & ARR (`1–3`):** Custom handling finesse.
  * **GHOST (`ON/OFF`):** Toggle the ghost landing preview.
  * **ALLSPIN (`ON/OFF`):** Enable immobile All-Spin detection (`SPIN!` bonus + B2B + attack) on every tetromino in addition to 3-corner T-Spins.
  * **ZONE (`ON/OFF`):** Toggle the *Tetris Effect*-style **Zone** meter in Solo modes (clear lines to fill the meter; press `SELECT+DOWN` at ≥ 50% to freeze gravity and stack cleared lines at the bottom for huge `ZONE!!` / `OCTO!!` explosions).
  * **VS SETS (`FT1` / `FT3` / `FT5`) & VS HDCP (`0R–6R`):** Match set length (used across 2P/3P/4P Multiplayer rounds) and starting garbage handicap for P1 in 2P Human vs Human.
* **Game Feel:** Hardware PPU Y-scroll **screen shake** on Quads/T-Spins/All-Spins/Zone bursts/incoming garbage, **fast golden-white glowing well border pulse** during active **Zone** (speeding up in the final 45 frames), **Danger / Panic** crimson border pulse + faster BGM tempo when stacked near the top, **IRS & IHS** (Initial Rotation / Hold Systems), **Quick-Restart (`SELECT+START`)**, and **end-of-run `PPS`**.
* **In-Game Manual (`INSTRUCTIONS`):** 6-section browsable reference built directly into the ROM (`L/R/A` to flip pages, `START/B` to return) covering Controls, Solo Modes 1–4, Solo Modes 5–8, Gauntlet & Multiplayer (9–10), Zone & Mechanics, and Options & SRAM Scores.
* **High Scores Screen (`HIGH SCORES`):** Tracks Marathon Score & Lines, 40L Sprint Best Time, 2M Ultra Best Score, Dig Mode Best Time, 1P vs CPU Wins/Games, Gauntlet Clears, and Endless Cheese Best Lines in dual-copy checksummed battery SRAM (`$6000` primary / `$7F00` backup) with `NEWBEST!` alerts and `SELECT+B` reset.

## License

This project is licensed under the **GNU Affero General Public License v3.0** — see [LICENSE](LICENSE).
Vendored NESLIB files remain under the zlib license.
