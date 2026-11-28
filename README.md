# EverBlocks Duo — NES Homebrew Project (early source milestone)

**Target:** NES / Famicom-compatible emulators and hardware, with Evercade VS-R as a target to validate through EverSD.
**Game:** single-player marathon + two-player local versus.
**Controls:** D-pad move, A rotate, B hard drop, SELECT hold/swap, START pause.
**Art:** original procedural block tiles and simple text; no third-party art/audio.

## Important status

This is an early NES source-code milestone, **not a compiled `.nes` ROM yet**. This environment does not have cc65/ca65/ld65 or the NESLIB library installed, so a valid ROM could not be built or tested here. Do not rename a source file to `.nes`; it will not work.

The project is structured for cc65 + NESLIB. It still needs compilation, emulator testing, and several gameplay/rendering refinements before release.

## Build prerequisites

- Nix with flakes (`nix develop` provides everything below)
- cc65 toolchain (`cc65`, `ca65`, `ld65`, `cl65`)
- NESLIB (`neslib.h`, `neslib.sinc`, `display.sinc`, `crt0.s` — vendored here from https://github.com/clbr/neslib)
- A NES emulator such as Mesen or FCEUX for testing

NESLIB upstream: https://github.com/clbr/neslib
cc65 upstream: https://github.com/cc65/cc65

## Build

1. Enter the dev shell: `nix develop` (copied from `kaartenheld/flake.nix`, adapted from GBDK/RGBDS to cc65 + Mesen/FCEUX).
2. Run `make`.
3. The output is `build/EverBlocksDuo.nes` (CNROM, mapper 3 — see `nes.cfg`).

`nes.cfg`, `crt0.s`, `neslib.h`, `neslib.sinc`, `display.sinc` follow the `cnrom` sample at https://github.com/clbr/nes.

## Controls

| Action | Player 1 | Player 2 |
|---|---|---|
| Move | D-pad | D-pad |
| Rotate clockwise | A | A |
| Hard drop | B | B |
| Hold / swap | SELECT | SELECT |
| Pause | START | START |

The VS-R uses two Evercade controllers, but the actual VS-R + EverSD + NES emulator controller mapping must be checked on hardware. NES ROMs see standard NES controller ports; EverSD/RetroArch is responsible for mapping the two physical controllers to those ports.

## Game rules

- Solo: endless marathon, increasing speed, SELECT holds one tetromino.
- Versus: two simultaneous boards; clearing 2/3/4 lines sends 1/2/4 garbage rows to the opponent.
- Seven tetrominoes: I, O, T, S, Z, J, L.
- One hold per active piece; hold becomes available again after locking.

## Known prototype limitations / next work

- Needs a full compile-and-test pass. This is intentionally an early prototype.
- The initial rendering is deliberately simple; improve title/menu, board borders, HUD and hold/next boxes.
- Add a proper NES randomizer (seeded 7-bag), scoring/high scores, line-clear animation and sound.
- Improve rotation to full SRS-style wall kicks and add lock delay.
- Fix pause/resume to remember whether solo or versus was active.
- Validate simultaneous two-controller input on Mesen/FCEUX and then on VS-R.
- Verify NESLIB and cc65 memory/linker configuration, then generate a distributable ROM.

## License

This project is **split-licensed** (same model as `kaartenheld`):

- **Code** (`src/`, `tools/`, build scripts, `crt0.s` glue, `nes.cfg`) is released under the [European Union Public Licence v. 1.2](LICENSE) (EUPL-1.2). You may use, modify, and redistribute it — including commercially — provided that derivative source stays under the EUPL (or a compatible licence listed in its Appendix) and attribution notices are kept.
- **Assets** (original procedural block tiles, generated CHR, artwork, music, docs images) are **not** covered by the EUPL and remain under **CC BY 4.0** (attribution required). There are currently no bundled third-party graphics, fonts, or sounds.

NESLIB itself (`neslib.h`, `neslib.sinc`, `display.sinc`, `crt0.s`) is a third-party library under its own terms (zlib licence, Shiru / clbr fork) — see upstream https://github.com/clbr/neslib.

This is a plain-language summary, not legal advice; the licence texts are authoritative.
