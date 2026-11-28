# EverBlocks Duo — Apotris NES Port

**EverBlocks Duo** is a Nintendo Entertainment System (NES / Famicom) port of [**Apotris**](https://apotris.com) ([source](https://gitea.com/akouzoukos/apotris) by akouzoukos and contributors), adapted for 6502 / 2 KB RAM hardware with **Single-Player Marathon** and **Two-Player Local Versus** modes.

* **Target:** NES / Famicom emulators (FCEUX, Mesen, RetroArch) and real hardware / Evercade VS-R via EverSD.
* **Mapper:** NROM-256 (Mapper 0 — 32 KB PRG-ROM, 8 KB CHR-ROM, 40,976 bytes total) for universal compatibility.
* **License:** **GNU AGPL v3** (switched from EUPL-1.2 to cleanly reuse Apotris's code, gameplay tables, font, and 8×8 sprite assets).

## Attribution & Credits

This project is a derivative NES port based on **Apotris** (<https://apotris.com>, <https://gitea.com/akouzoukos/apotris>) by **akouzoukos** and the Apotris contributors, originally licensed under the GNU Affero General Public License v3.

* **Reused from Apotris (`../apotris`):**
  * Core block-stacking gameplay mechanics, piece shapes, SRS 5-point wall-kick tables, scoring/combo/attack tables, gravity curve, DAS/ARR/SFR tuning, lock-delay extended placement, T-spin 3-corner detection, Perfect Clear, and Versus garbage queue/cancelling rules (`source/tetromino.cpp`, `source/blockEngine.cpp`, `include/blockEngine.hpp`).
  * 8×8 pixel font (`sprites/font/font.png`), glossy/classic block textures (`sprites/01blockTexture.png`, `07blockTexture2.png`, `09blockTexture3.png`, `13blockTexture4.png`, `17blockTexture5.png`, `27blockTexture9.png`, `classic/classic11.png`, `classic/classic12.png`), ghost overlays (`02blockShadow.png`, `15blockShadow3.png`), playfield frame (`05frameTexture.png`), well grid (`03blockGrid.png`), line-clear flash (`04blockClear.png`), and garbage meter (`08barTexture.png`), converted to NES 2bpp CHR-ROM via `tools/convert_apotris_chr.py`.
* **Not reused from Apotris:** Third-party `.mod`/`.it` music and `.vgm`/`.wav` sound effects (incompatible with the NES 2A03 APU and lacking per-track licenses). Sound effects are replaced with an original lightweight NES 2A03 APU register SFX driver (`src/sfx.h`).
* **Third-party library:** Vendored **NESLIB** (`neslib.h`, `neslib.sinc`, `display.sinc`, `crt0.s` from Shiru / clbr fork, <https://github.com/clbr/neslib>) under the **zlib license** (minor modification in `neslib.sinc` / `crt0.s` to guard `FamiToneUpdate` behind `.ifdef USE_FAMITONE`).

See [PORTING.md](PORTING.md) for full technical porting details.

## Build & Run

1. Enter the Nix development shell (provides `cc65`/`cl65`, Python 3 + Pillow, `fceux`, `mesen`):
   ```sh
   nix develop
   ```
2. Build the CHR-ROM and `.nes` ROM:
   ```sh
   make
   ```
   Output: `build/EverBlocksDuo.nes` (NROM-256, Mapper 0).
3. Play in an emulator:
   ```sh
   fceux build/EverBlocksDuo.nes
   # or
   mesen build/EverBlocksDuo.nes
   ```

## Controls (Player 1 = Controller 1, Player 2 = Controller 2)

| Action | Button |
|---|---|
| Move Left / Right | D-pad Left / Right (Apotris DAS=8, ARR=2) |
| Soft Drop (+1 pt/row) | D-pad Down (Apotris SFR=2) |
| Hard Drop (+2 pts/row) | D-pad Up |
| Rotate Clockwise (SRS) | A |
| Rotate Counter-Clockwise (SRS) | B |
| Hold / Swap Piece | SELECT |
| Pause / Start / Confirm | START |

In **Pause** or **Game Over**, press **START** to resume/rematch or **SELECT** to return to the title menu.

## Gameplay Features

* **1P Marathon:** Endless marathon starting at selectable Level 1–15 (scaling up to Apotris Level 19 / 20G), 3-piece NEXT queue, HOLD slot, full 6-digit score, lines, level, combo counter, and callouts (`DOUBLE`, `TRIPLE`, `QUAD!`, `T-SPIN`, `T-MINI`, `B2B!!`, `P.CLR!`).
* **2P Local Versus:** Simultaneous side-by-side 10×20 boards for two NES controllers, per-player HOLD & NEXT previews, Apotris garbage queue with 60-frame grace timer, live red garbage meters, incoming garbage cancelling on line clear, and persistent match win counter (`P1` vs `P2`).
* **Apotris Feel on NES:** Exact Apotris SRS 5-point wall kicks, 7-bag randomizer, 8.8 fixed-point Apotris gravity curve (no floats), 30-frame lock delay with 15 move-resets and lowest-row reset, 3-corner T-Spin Mini/Full detection, Perfect Clear bonus, Back-to-Back ×1.5, and flicker-free VBlank nametable updates + true 7-color OAM sprites.

## License

This project is licensed under the **GNU Affero General Public License v3.0** — see [LICENSE](LICENSE).
Vendored NESLIB files remain under the zlib license.
