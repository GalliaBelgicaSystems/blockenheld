# Vendored Apotris Sprite Assets

These four PNG files are vendored directly from **Apotris** so that `assets/tiles.chr` can be regenerated reproducibly via `make assets` (`tools/convert_apotris_chr.py`) without requiring an external sibling checkout of Apotris.

* **Upstream project:** [Apotris](https://apotris.com) — <https://gitea.com/akouzoukos/apotris>
* **Authors:** akouzoukos and the Apotris contributors
* **Pinned commit:** `58170776db8df93cb4e575501692939dea34f085` (2026-11-24)
* **License:** GNU Affero General Public License v3.0 (see [../../LICENSE](../../LICENSE))

## Included Files (from upstream `sprites/`)

| File | Usage in Blockenheld (`assets/tiles.chr`) |
|---|---|
| `02blockShadow.png` | Checkered ghost piece overlay (BG tile `0x89`, Sprite tile `0x05`) |
| `04blockClear.png` | Line-clear flash tile (BG tile `0x11`, Sprite tile `0x06`) |
| `08barTexture.png` | Versus garbage meter bar tiles (BG tiles `0x0A`–`0x0F`) |
| `15blockShadow3.png` | Outline ghost piece overlay (BG tile `0x88`, Sprite tile `0x04`) |
