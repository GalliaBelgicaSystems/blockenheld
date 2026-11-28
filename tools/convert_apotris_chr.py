#!/usr/bin/env python3
"""
Convert Apotris 8x8 sprites and font (../apotris/sprites/) into an 8 KB NES
2bpp CHR-ROM (assets/tiles.chr) for EverBlocks Duo (Apotris NES Port).

Source assets: Apotris (https://gitea.com/akouzoukos/apotris)
License: GNU AGPL v3 (see ../LICENSE).
"""

import os
import sys
from PIL import Image

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
APOTRIS_SPRITES = os.path.join(os.path.dirname(REPO_ROOT), "apotris", "sprites")
SPLASH_PNG = os.path.join(REPO_ROOT, "assets", "gallia_belgica_systems.png")
OUT_CHR = os.path.join(REPO_ROOT, "assets", "tiles.chr")
OUT_SPLASH_H = os.path.join(REPO_ROOT, "src", "splash_logo_map.h")
SPLASH_TILE_BASE = 0x90


def encode_tile(grid):
    """Encode an 8x8 matrix of 2-bit palette indices (0..3) to 16-byte NES CHR."""
    p0 = bytearray(8)
    p1 = bytearray(8)
    for y in range(8):
        b0 = 0
        b1 = 0
        for x in range(8):
            c = grid[y][x] & 3
            bit = 7 - x
            if c & 1:
                b0 |= 1 << bit
            if c & 2:
                b1 |= 1 << bit
        p0[y] = b0
        p1[y] = b1
    return bytes(p0) + bytes(p1)


def empty_tile():
    return bytes(16)


def load_8x8(rel_path, x0=0, y0=0):
    im = Image.open(os.path.join(APOTRIS_SPRITES, rel_path))
    px = im.load()
    return [[px[x0 + x, y0 + y] for x in range(8)] for y in range(8)]


def map_grid(grid, mapping):
    return [[mapping.get(c, 0) for c in row] for row in grid]


def flip_h(grid):
    return [list(reversed(row)) for row in grid]


def flip_v(grid):
    return list(reversed([list(row) for row in grid]))


def rot_cw(grid):
    return [[grid[7 - x][y] for x in range(8)] for y in range(8)]


def rot_ccw(grid):
    return [[grid[x][7 - y] for x in range(8)] for y in range(8)]


def build_chr():
    if not os.path.isdir(APOTRIS_SPRITES):
        sys.exit(f"ERROR: Apotris sprites directory not found: {APOTRIS_SPRITES}")

    pt0 = [empty_tile() for _ in range(256)]  # Pattern Table 0: Background
    pt1 = [empty_tile() for _ in range(256)]  # Pattern Table 1: Sprites

    # --- 1. Apotris ASCII Font (sprites/font/font.png) -> 0x21..0x7E ---
    # Layout in Apotris font.png: 464x16 = 58 cols x 2 rows of 8x8 glyphs
    # starting at ASCII 0x21 ('!'). Index 2 = white face, Index 3 = drop shadow.
    font_im = Image.open(os.path.join(APOTRIS_SPRITES, "font", "font.png"))
    fpx = font_im.load()
    font_map = {0: 0, 1: 1, 2: 3, 3: 1}  # 3=white text, 1=dark drop shadow
    for code in range(0x21, 0x7F):
        idx = code - 0x21
        row = idx // 58
        col = idx % 58
        g = [[font_map.get(fpx[col * 8 + x, row * 8 + y], 0) for x in range(8)] for y in range(8)]
        tile = encode_tile(g)
        pt0[code] = tile
        pt1[code] = tile

    # --- 2. Well background grid (0x01) from 03blockGrid.png ---
    # 03blockGrid.png is a checkerboard; keep a clean subtle dot/corner grid
    # derived from 03blockGrid.png (sparse dots so the playfield looks crisp on NES).
    raw_grid = load_8x8("03blockGrid.png")
    subtle_grid = [[0] * 8 for _ in range(8)]
    for y in range(8):
        for x in range(8):
            # Take top-left & subtle inner corner pixel where 03blockGrid is set
            if (x == 0 and y == 0) or (x == 4 and y == 4):
                subtle_grid[y][x] = 1
    pt0[0x01] = encode_tile(subtle_grid)

    # --- 3. Playfield Frame Borders (0x02..0x09) from 05frameTexture.png ---
    # 05frameTexture.png has a vertical glossy border on columns 4..7 (right side).
    # Palette values: 0=black, 1=dark, 2=mid, 3=bright.
    frame_left = map_grid(load_8x8("05frameTexture.png"), {0: 0, 1: 1, 2: 2, 3: 3})
    frame_right = flip_h(frame_left)
    frame_top = rot_cw(frame_left)     # bar along bottom edge of tile (above well)
    frame_bot = rot_ccw(frame_left)    # bar along top edge of tile (below well)

    # Build clean mitered corners combining the two meeting Apotris frame edges
    def combine_corner(a, b):
        return [[max(a[y][x], b[y][x]) for x in range(8)] for y in range(8)]

    # Mask corners so they don't overhang outside the box
    tl = [[max(frame_left[y][x] if y >= 4 else 0, frame_top[y][x] if x >= 4 else 0) for x in range(8)] for y in range(8)]
    tr = flip_h(tl)
    bl = flip_v(tl)
    br = flip_h(bl)

    pt0[0x02] = encode_tile(frame_left)
    pt0[0x03] = encode_tile(frame_right)
    pt0[0x04] = encode_tile(frame_top)
    pt0[0x05] = encode_tile(frame_bot)
    pt0[0x06] = encode_tile(tl)
    pt0[0x07] = encode_tile(tr)
    pt0[0x08] = encode_tile(bl)
    pt0[0x09] = encode_tile(br)

    # --- 4. Garbage Meter Bar (0x0A..0x0F) from 08barTexture.png ---
    # 08barTexture.png is 72x8:
    #   tile 0 (x=0..7): empty top cap
    #   tile 1 (x=8..15): empty middle segment
    #   tile 2 (x=16..23): filled top cap (index 4 = inner fill)
    #   tile 3 (x=24..31): filled middle segment
    bar_empty_map = {0: 0, 1: 1, 2: 1, 3: 2, 4: 0}
    bar_fill_map = {0: 0, 1: 1, 2: 1, 3: 2, 4: 3}
    b_et = map_grid(load_8x8("08barTexture.png", 0, 0), bar_empty_map)
    b_em = map_grid(load_8x8("08barTexture.png", 8, 0), bar_empty_map)
    b_eb = flip_v(b_et)
    b_ft = map_grid(load_8x8("08barTexture.png", 16, 0), bar_fill_map)
    b_fm = map_grid(load_8x8("08barTexture.png", 24, 0), bar_fill_map)
    b_fb = flip_v(b_ft)

    pt0[0x0A] = encode_tile(b_et)
    pt0[0x0B] = encode_tile(b_em)
    pt0[0x0C] = encode_tile(b_eb)
    pt0[0x0D] = encode_tile(b_ft)
    pt0[0x0E] = encode_tile(b_fm)
    pt0[0x0F] = encode_tile(b_fb)

    # --- 5. UI Divider (0x10), Clear Flash (0x11), Cursor (0x12) ---
    divider = [[0] * 8 for _ in range(8)]
    for x in range(8):
        divider[3][x] = 2
        divider[4][x] = 1
    pt0[0x10] = encode_tile(divider)

    clear_tile = map_grid(load_8x8("04blockClear.png"), {0: 2, 7: 3})
    # Fill check pattern with bright flash colors 2 & 3
    clear_raw = load_8x8("04blockClear.png")
    clear_tile = [[3 if c != 0 else 2 for c in row] for row in clear_raw]
    pt0[0x11] = encode_tile(clear_tile)

    cursor_raw = load_8x8("41corner.png")
    cursor_tile = map_grid(cursor_raw, {0: 0, 1: 1, 2: 2, 3: 3})
    pt0[0x12] = encode_tile(cursor_tile)

    # --- 6. Apotris Block Textures for BG Locked Pieces (0x80..0x87) ---
    # Piece order matches Apotris: 0=I, 1=J, 2=L, 3=O, 4=S, 5=T, 6=Z
    # Distinct textures from Apotris sprites/ so all 7 pieces stay readable in BG!
    # 0x80 (I): 01blockTexture.png (bright glossy)
    pt0[0x80] = encode_tile(map_grid(load_8x8("01blockTexture.png"), {1: 0, 2: 2, 3: 3, 4: 3}))
    # 0x81 (J): 07blockTexture2.png (dark/mid retro bevel)
    pt0[0x81] = encode_tile(map_grid(load_8x8("07blockTexture2.png"), {0: 0, 1: 1, 2: 2, 3: 3}))
    # 0x82 (L): 09blockTexture3.png (sharp diamond bevel)
    pt0[0x82] = encode_tile(map_grid(load_8x8("09blockTexture3.png"), {1: 1, 2: 2, 3: 3}))
    # 0x83 (O): classic/classic12.png (classic hollow center)
    pt0[0x83] = encode_tile(map_grid(load_8x8("classic/classic12.png"), {1: 0, 3: 2, 4: 3}))
    # 0x84 (S): 13blockTexture4.png (diagonal bevel)
    pt0[0x84] = encode_tile(map_grid(load_8x8("13blockTexture4.png"), {1: 0, 2: 2, 3: 3}))
    # 0x85 (T): classic/classic11.png (textured classic)
    pt0[0x85] = encode_tile(map_grid(load_8x8("classic/classic11.png"), {1: 0, 2: 3, 3: 2}))
    # 0x86 (Z): 17blockTexture5.png (dithered bold, mid+highlight)
    pt0[0x86] = encode_tile(map_grid(load_8x8("17blockTexture5.png"), {1: 2, 3: 3}))
    # 0x87 (Garbage): 27blockTexture9.png (framed hollow dark garbage)
    pt0[0x87] = encode_tile(map_grid(load_8x8("27blockTexture9.png"), {0: 1, 2: 2}))
    # Make garbage border crisp with black outer edge & gray hollow box
    garb = load_8x8("27blockTexture9.png")
    garb_mapped = [[2 if c != 0 else 0 for c in row] for row in garb]
    for i in range(1, 7):
        garb_mapped[1][i] = 2
        garb_mapped[6][i] = 1
        garb_mapped[i][1] = 2
        garb_mapped[i][6] = 1
    garb_mapped[3][3] = 1
    garb_mapped[3][4] = 1
    garb_mapped[4][3] = 1
    garb_mapped[4][4] = 1
    pt0[0x87] = encode_tile(garb_mapped)

    # Ghost tiles in BG (0x88, 0x89) & glossy preview tile (0x8A)
    ghost_out = load_8x8("15blockShadow3.png")
    pt0[0x88] = encode_tile([[2 if c != 0 else 0 for c in row] for row in ghost_out])
    ghost_chk = load_8x8("02blockShadow.png")
    pt0[0x89] = encode_tile([[1 if c != 0 else 0 for c in row] for row in ghost_chk])
    pt0[0x8A] = encode_tile(map_grid(load_8x8("01blockTexture.png"), {1: 0, 2: 1, 3: 2, 4: 3}))

    # --- 7. Pattern Table 1: Active Piece & Ghost OAM Sprites ---
    # Derived directly from Apotris 01blockTexture.png & 15blockShadow3.png!
    # Three color-index variants allow 7 distinct Apotris piece colors using
    # only NES's 4 sprite palettes:
    #   Tile 0x01 (Main):  1->0 (outline), 2->1 (shadow), 3->2 (main), 4->3 (specular)
    #                      Used for I (Cyan, pal0), L (Orange, pal1), S (Green, pal2), Z (Red, pal3)
    #   Tile 0x02 (Alt):   1->0 (outline), 2->1 (main),   3->1 (main), 4->3 (specular)
    #                      Used for J (Blue, pal0), T (Purple, pal2)
    #   Tile 0x03 (Bright):1->1 (rim),     2->2 (shade),  3->3 (bright), 4->3 (specular)
    #                      Used for O (Yellow, pal1)
    blk1 = load_8x8("01blockTexture.png")
    pt1[0x01] = encode_tile(map_grid(blk1, {1: 0, 2: 1, 3: 2, 4: 3}))
    pt1[0x02] = encode_tile(map_grid(blk1, {1: 0, 2: 1, 3: 1, 4: 3}))
    pt1[0x03] = encode_tile(map_grid(blk1, {1: 1, 2: 2, 3: 3, 4: 3}))

    # Tile 0x04: Ghost outline sprite from 15blockShadow3.png (uses color 1 = gray in pal3)
    pt1[0x04] = encode_tile([[1 if c != 0 else 0 for c in row] for row in ghost_out])
    # Tile 0x05: Ghost checker sprite from 02blockShadow.png
    pt1[0x05] = encode_tile([[1 if c != 0 else 0 for c in row] for row in ghost_chk])
    # Tile 0x06: Flash sprite from 04blockClear.png
    pt1[0x06] = encode_tile(clear_tile)
    # Tile 0x07: Garbage sprite
    pt1[0x07] = encode_tile(garb_mapped)

    # --- 8. Gallia Belgica Systems Boot Splash Logo (0x90..0xC6 in PT0) ---
    # Source: assets/gallia_belgica_systems.png (104x40 = 13x5 tiles, 55 unique).
    # Single NES palette: 0=White(0x30), 1=Red(0x16), 2=Blue(0x12), 3=Black(0x0F).
    if not os.path.isfile(SPLASH_PNG):
        sys.exit(f"ERROR: Splash logo not found: {SPLASH_PNG}")

    splash_shades = {
        (255, 255, 255): 0,  # white background
        (184, 68, 68): 1,    # red bracket
        (0, 60, 242): 2,     # blue bracket
        (0, 0, 0): 3,        # black text
        (122, 122, 122): 3,  # anti-aliasing -> black
    }
    sim = Image.open(SPLASH_PNG).convert("RGB")
    sw, sh = sim.size
    assert sw % 8 == 0 and sh % 8 == 0, f"Splash logo size {sw}x{sh} not multiple of 8"
    spx = sim.load()
    stx, sty = sw // 8, sh // 8
    unique_tiles = {}
    tile_order = []
    splash_map = []
    for ty in range(sty):
        for tx in range(stx):
            g = [[splash_shades[spx[tx * 8 + x, ty * 8 + y]] for x in range(8)] for y in range(8)]
            enc = encode_tile(g)
            if enc not in unique_tiles:
                unique_tiles[enc] = len(tile_order)
                tile_order.append(enc)
            splash_map.append(SPLASH_TILE_BASE + unique_tiles[enc])

    assert SPLASH_TILE_BASE + len(tile_order) <= 256, "Splash logo exceeds PT0 free space"
    for i, enc in enumerate(tile_order):
        pt0[SPLASH_TILE_BASE + i] = enc

    with open(OUT_SPLASH_H, "w") as hf:
        hf.write("/* Auto-generated by tools/convert_apotris_chr.py from assets/gallia_belgica_systems.png */\n")
        hf.write("#ifndef SPLASH_LOGO_MAP_H\n#define SPLASH_LOGO_MAP_H\n\n")
        hf.write(f"#define SPLASH_LOGO_W {stx}\n")
        hf.write(f"#define SPLASH_LOGO_H {sty}\n")
        hf.write(f"#define SPLASH_LOGO_X {(32 - stx) // 2}\n")
        hf.write(f"#define SPLASH_LOGO_Y {(30 - sty) // 2}\n\n")
        hf.write(f"static const unsigned char splash_logo_map[{len(splash_map)}] = {{\n")
        for r in range(sty):
            row = splash_map[r * stx:(r + 1) * stx]
            hf.write("    " + ", ".join(f"0x{b:02X}" for b in row) + ",\n")
        hf.write("};\n\n#endif /* SPLASH_LOGO_MAP_H */\n")

    os.makedirs(os.path.dirname(OUT_CHR), exist_ok=True)
    chr_bytes = b"".join(pt0) + b"".join(pt1)
    assert len(chr_bytes) == 8192, f"Expected 8192 bytes, got {len(chr_bytes)}"
    with open(OUT_CHR, "wb") as f:
        f.write(chr_bytes)
    non_zero = sum(1 for b in chr_bytes if b != 0)
    print(f"Generated {OUT_CHR} ({len(chr_bytes)} bytes, {non_zero} non-zero bytes, {len(tile_order)} splash tiles)")


if __name__ == "__main__":
    build_chr()
