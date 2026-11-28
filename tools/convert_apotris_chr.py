#!/usr/bin/env python3
"""
Convert vendored Apotris 8x8 sprites (assets/apotris/, from
https://gitea.com/akouzoukos/apotris @ 58170776db8df93cb4e575501692939dea34f085)
and Kaartenheld / Gallia Belgica Systems assets into an 8 KB NES 2bpp CHR-ROM
(assets/tiles.chr) for Blockenheld (Kaartenheld Universe / Apotris NES Port).

Source assets: Apotris (https://gitea.com/akouzoukos/apotris, see assets/apotris/ATTRIBUTION.md)
License: GNU AGPL v3 (see ../LICENSE).
"""

import os
import sys
from PIL import Image

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
APOTRIS_SPRITES = os.path.join(REPO_ROOT, "assets", "apotris")
INTREPID_PNG = os.path.join(REPO_ROOT, "assets", "intrepid.png")
CURSOR_PNG = os.path.join(REPO_ROOT, "assets", "menu_cursor.png")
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

    # --- 1. Kaartenheld Intrepid 8x8 ASCII Font (assets/intrepid.png) -> 0x21..0x7E ---
    # 128x48 = 16 cols x 6 rows of 8x8 glyphs starting at ASCII 0x20 (' ').
    # PT0 (BG on warm parchment): index 1 = crisp dark ink (espresso/crimson/forest).
    # PT1 (Sprites over dark well): index 3 = bright white/gold face, index 2 = 1px drop shadow.
    if not os.path.isfile(INTREPID_PNG):
        sys.exit(f"ERROR: Intrepid font not found: {INTREPID_PNG}")
    font_im = Image.open(INTREPID_PNG).convert("RGB")
    fpx = font_im.load()
    for code in range(0x21, 0x7F):
        idx = code - 0x20
        row = idx // 16
        col = idx % 16
        bg_g = [[1 if fpx[col * 8 + x, row * 8 + y][0] < 128 else 0 for x in range(8)] for y in range(8)]
        pt0[code] = encode_tile(bg_g)

        # Sprite font: bright face (3) + crisp 1px bottom-right shadow (2)
        spr_g = [[0] * 8 for _ in range(8)]
        for y in range(8):
            for x in range(8):
                if bg_g[y][x]:
                    if y + 1 < 8 and x + 1 < 8:
                        spr_g[y + 1][x + 1] = 2
        for y in range(8):
            for x in range(8):
                if bg_g[y][x]:
                    spr_g[y][x] = 3
        pt1[code] = encode_tile(spr_g)

    # --- 2. Dark Obsidian Well Grid (0x01) ---
    # Fills empty playfield cells with color 1 (0x0F Obsidian Black in BG Pal 2)
    # with a subtle dark castle-stone corner dot (color 2 = 0x00).
    subtle_grid = [[1] * 8 for _ in range(8)]
    subtle_grid[0][0] = 2
    pt0[0x01] = encode_tile(subtle_grid)

    # --- 3. Kaartenheld Carved Wood & Gold Well Frame Borders (0x02..0x09) ---
    # BG Pal 0: 0=parchment(0x37), 1=espresso(0x07), 2=warm wood(0x17), 3=gold(0x27).
    # Vertical left bar occupies columns 3..7 (adjacent to well on the right):
    #   parchment | espresso rim | warm wood | bright gold ridge | warm wood | espresso rim
    bar_pattern = [0, 0, 0, 1, 2, 3, 2, 1]
    frame_left = [list(bar_pattern) for _ in range(8)]
    frame_right = flip_h(frame_left)
    frame_top = rot_cw(frame_left)     # bar along bottom edge of tile (above well)
    frame_bot = rot_ccw(frame_left)    # bar along top edge of tile (below well)

    # Clean mitered wood-and-gold corners with gold corner stud
    tl = [[0] * 8 for _ in range(8)]
    for y in range(3, 8):
        for x in range(3, 8):
            d = min(x - 3, y - 3)
            tl[y][x] = [1, 2, 3, 2, 1][d]
    tl[5][5] = 3  # bright gold corner stud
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
    # BG Pal 1: 0=parchment, 1=deep crimson, 2=heart red, 3=gold highlight.
    bar_empty_map = {0: 0, 1: 1, 2: 1, 3: 1, 4: 0}
    bar_fill_map = {0: 0, 1: 1, 2: 1, 3: 1, 4: 2}
    b_et = map_grid(load_8x8("08barTexture.png", 0, 0), bar_empty_map)
    b_em = map_grid(load_8x8("08barTexture.png", 8, 0), bar_empty_map)
    b_eb = flip_v(b_et)
    b_ft = map_grid(load_8x8("08barTexture.png", 16, 0), bar_fill_map)
    b_fm = map_grid(load_8x8("08barTexture.png", 24, 0), bar_fill_map)
    # Add bright gold center specular stripe inside filled garbage bar
    for y in range(1, 8):
        b_ft[y][3] = 3
    for y in range(8):
        b_fm[y][3] = 3
    b_fb = flip_v(b_ft)

    pt0[0x0A] = encode_tile(b_et)
    pt0[0x0B] = encode_tile(b_em)
    pt0[0x0C] = encode_tile(b_eb)
    pt0[0x0D] = encode_tile(b_ft)
    pt0[0x0E] = encode_tile(b_fm)
    pt0[0x0F] = encode_tile(b_fb)

    # --- 5. Wood & Gold UI Divider (0x10), Clear Flash (0x11), Kaartenheld Cursor (0x12) ---
    divider = [[0] * 8 for _ in range(8)]
    for x in range(8):
        divider[2][x] = 1  # espresso top line
        divider[3][x] = 3  # bright gold core
        divider[4][x] = 2  # warm wood shadow
    pt0[0x10] = encode_tile(divider)

    clear_raw = load_8x8("04blockClear.png")
    clear_tile = [[0 if c != 0 else 3 for c in row] for row in clear_raw]
    pt0[0x11] = encode_tile(clear_tile)

    # Kaartenheld pointing-hand cursor from assets/menu_cursor.png (left 8x8 tile)
    if not os.path.isfile(CURSOR_PNG):
        sys.exit(f"ERROR: Kaartenheld cursor not found: {CURSOR_PNG}")
    cur_im = Image.open(CURSOR_PNG).convert("RGB")
    cpx = cur_im.load()
    cursor_tile = [[0] * 8 for _ in range(8)]
    for y in range(8):
        for x in range(8):
            r, g, b = cpx[x, y]
            if not (r > 240 and g > 240 and b > 240):
                cursor_tile[y][x] = 1  # dark espresso hand silhouette
    # Warm wood interior highlight on center pixels of the pointing hand
    for y in range(2, 6):
        for x in range(1, 5):
            if cursor_tile[y][x] == 1 and cursor_tile[y - 1][x] == 1 and cursor_tile[y + 1][x] == 1:
                cursor_tile[y][x] = 2
    pt0[0x12] = encode_tile(cursor_tile)

    # --- 6. Kaartenheld Flat Graphic Card / Tile Tetrominos (0x80..0x87 in PT0) ---
    # Matches Florent Berault's flat Kaartenheld style (card_frames.png, combat-tile.png):
    # crisp 1px obsidian outline (#), 100% flat solid fill (m), zero 3D bevels or specular
    # glints, and minimal symmetrical flat accents (s, d, h) so every piece reads cleanly.
    # BG Pal 2 (Parchment): 0=parchment(0x37), 1=obsidian(0x0F), 2=wood(0x17), 3=card gold(0x27).
    def parse_art(rows):
        chmap = {".": 0, "#": 1, "d": 1, "s": 2, "m": 3, "h": 0}
        return [[chmap[c] for c in r] for r in rows]

    # 0x80 (I): Flat Water Blue card tile (clean 1px flat inset border)
    art_I = [
        "########",
        "#ssssss#",
        "#smmmms#",
        "#smmmms#",
        "#smmmms#",
        "#smmmms#",
        "#ssssss#",
        "########",
    ]
    # 0x81 (J): Flat Mage Blue tile (minimal 2x2 dark center pip)
    art_J = [
        "########",
        "#mmmmmm#",
        "#mmmmmm#",
        "#mmddmm#",
        "#mmddmm#",
        "#mmmmmm#",
        "#mmmmmm#",
        "########",
    ]
    # 0x82 (L): Flat Card Gold & Wood tile (card_frames.png miniature with flat dash)
    art_L = [
        "########",
        "#ssssss#",
        "#smmmms#",
        "#smhhms#",
        "#smmmms#",
        "#smmmms#",
        "#ssssss#",
        "########",
    ]
    # 0x83 (O): Flat Fire Gold tile (subtle flat 2x2 warm gold center)
    art_O = [
        "########",
        "#mmmmmm#",
        "#mmmmmm#",
        "#mmssmm#",
        "#mmssmm#",
        "#mmmmmm#",
        "#mmmmmm#",
        "########",
    ]
    # 0x84 (S): Flat Forest Green tile (clean flat 2px horizontal card dash)
    art_S = [
        "########",
        "#mmmmmm#",
        "#mmmmmm#",
        "#mmhhmm#",
        "#mmmmmm#",
        "#mmmmmm#",
        "#mmmmmm#",
        "########",
    ]
    # 0x85 (T): Flat Poison Purple tile (clean flat 2x2 center pip)
    art_T = [
        "########",
        "#mmmmmm#",
        "#mmmmmm#",
        "#mmhhmm#",
        "#mmhhmm#",
        "#mmmmmm#",
        "#mmmmmm#",
        "########",
    ]
    # 0x86 (Z): Flat Crimson Red tile (flat 1px dark-red border + flat 2x2 center)
    art_Z = [
        "########",
        "#ssssss#",
        "#smmmms#",
        "#smssms#",
        "#smssms#",
        "#smmmms#",
        "#ssssss#",
        "########",
    ]
    # 0x87 (Garbage): Flat dark stone block (minimal 2x2 hollow center)
    art_G = [
        "########",
        "#ssssss#",
        "#ssssss#",
        "#ss##ss#",
        "#ss##ss#",
        "#ssssss#",
        "#ssssss#",
        "########",
    ]

    piece_arts = [art_I, art_J, art_L, art_O, art_S, art_T, art_Z]
    for i, art in enumerate(piece_arts):
        pt0[0x80 + i] = encode_tile(parse_art(art))
    garb_mapped = parse_art(art_G)
    pt0[0x87] = encode_tile(garb_mapped)

    # Ghost tiles in BG (0x88, 0x89) & preview tile (0x8A)
    ghost_out = load_8x8("15blockShadow3.png")
    pt0[0x88] = encode_tile([[2 if c != 0 else 1 for c in row] for row in ghost_out])
    ghost_chk = load_8x8("02blockShadow.png")
    pt0[0x89] = encode_tile([[2 if c != 0 else 1 for c in row] for row in ghost_chk])
    pt0[0x8A] = pt0[0x80]

    # --- 7. Pattern Table 1: Active Piece & Ghost OAM Sprites (Kaartenheld Medieval Tiles!) ---
    # Each of the 7 pieces gets a crisp matching medieval tile in PT1 with authentic
    # Kaartenheld Red / Blue / Green / Gold / Purple palettes (no color clash!):
    #   Pal 0 (Blue):        1=Mage Blue(0x12),   2=Water Blue(0x21),  3=White(0x30)
    #   Pal 1 (Wood/Gold):   1=Wood(0x17),        2=Card Gold(0x27),   3=Fire Gold(0x38)
    #   Pal 2 (Green/Pois):  1=Poison(0x14),      2=Forest Grn(0x1A),  3=White(0x30)
    #   Pal 3 (Crimson Red): 1=Curtain Red(0x06), 2=Heart Red(0x16),   3=White(0x30)
    # Map symbols for sprite tiles (0=transparent -> shows dark obsidian well as crisp 1px outline!):
    #   3-tone (I, L, Z):  #=0, s=1, m=2, h=3
    #   Alt-1  (J, T):     #=0, s=0, m=1, h=3  (uses ONLY color 1 + highlight 3, zero bleed!)
    #   Bright (O):        #=1, s=2, m=3, h=3  (wood rim + gold shade + bright fire-gold core!)
    #   Alt-2  (S):        #=0, s=2, m=2, h=3  (uses ONLY Forest Green 2 + crisp highlight 3, zero purple!)
    def enc_spr(rows, cmap):
        return encode_tile([[cmap[c] for c in r] for r in rows])

    cm_3tone  = {"#": 0, "d": 0, "s": 1, "m": 2, "h": 3}
    cm_alt1   = {"#": 0, "d": 0, "s": 1, "m": 1, "h": 3}
    cm_bright = {"#": 0, "d": 0, "s": 2, "m": 3, "h": 3}
    cm_alt2   = {"#": 0, "d": 0, "s": 2, "m": 2, "h": 3}

    pt1[0x01] = enc_spr(art_I, cm_3tone)   # I: Water Blue (pal 0)
    pt1[0x02] = enc_spr(art_J, cm_alt1)    # J: Mage Blue (pal 0)
    pt1[0x03] = enc_spr(art_O, cm_bright)  # O: Gilded Fire Gold (pal 1)
    pt1[0x08] = enc_spr(art_L, cm_3tone)   # L: Carved Wood & Gold (pal 1)
    pt1[0x09] = enc_spr(art_S, cm_alt2)    # S: Forest / Slime Green (pal 2)
    pt1[0x0A] = enc_spr(art_T, cm_alt1)    # T: Poison Purple (pal 2)
    pt1[0x0B] = enc_spr(art_Z, cm_3tone)   # Z: Kaartenheld Crimson Red (pal 3)

    # Tile 0x04: Ghost outline sprite from 15blockShadow3.png (uses color 1 = warm wood in pal 1)
    pt1[0x04] = encode_tile([[1 if c != 0 else 0 for c in row] for row in ghost_out])
    # Tile 0x05: Ghost checker sprite from 02blockShadow.png
    pt1[0x05] = encode_tile([[1 if c != 0 else 0 for c in row] for row in ghost_chk])
    # Tile 0x06: Flash sprite from 04blockClear.png
    pt1[0x06] = encode_tile(clear_tile)
    # Tile 0x07: Garbage sprite
    pt1[0x07] = encode_tile(garb_mapped)

    # --- 7b. 4-Player 4x4 Quarter-Tile Graphics (PT0 0xD0..0xF2, PT1 0x80..0xBF) ---
    # Each 8x8 tile encodes a 2x2 block of 4x4 px cells: bit0=TL, bit1=TR, bit2=BL, bit3=BR.
    # Flat Kaartenheld style: crisp 3x3 solid color core + 1px dark seam on right/bottom!
    def make_qtile_bg(mask, fill_col):
        g = [[1] * 8 for _ in range(8)]  # 1 = obsidian black empty well
        if (mask & 1) == 0:
            g[0][0] = 2  # subtle grid dot on empty top-left quadrant
        for qi, (qx, qy) in enumerate(((0, 0), (4, 0), (0, 4), (4, 4))):
            if mask & (1 << qi):
                for dy in range(3):
                    for dx in range(3):
                        g[qy + dy][qx + dx] = fill_col
        return encode_tile(g)

    for m in range(16):
        pt0[0xD0 + m] = make_qtile_bg(m, 3)  # Normal locked stack (card gold / theme bright)
        pt0[0xE0 + m] = make_qtile_bg(m, 2)  # Garbage locked stack (wood / stone)

    # 4x4 line-clear flash tiles in PT0 (0xF0=top row, 0xF1=bottom row, 0xF2=both rows)
    for fi, fmask in enumerate((1, 2, 3)):
        fg = [[1] * 8 for _ in range(8)]
        if fmask & 1:
            for y in range(3):
                for x in range(8):
                    fg[y][x] = 0  # bright parchment/ivory flash
        if fmask & 2:
            for y in range(4, 7):
                for x in range(8):
                    fg[y][x] = 0
        pt0[0xF0 + fi] = encode_tile(fg)

    # Packed 4x4 OAM sprite quarter-tiles in PT1 (0x80..0xBF):
    #   0x80..0x8F: color 2 flat 3x3 (I=Water Blue, L=Card Gold, S=Forest Green, Z=Crimson Red)
    #   0x90..0x9F: color 1 flat 3x3 (J=Mage Blue, T=Poison Purple)
    #   0xA0..0xAF: color 3 flat 3x3 (O=Fire Gold)
    #   0xB0..0xBF: color 1 hollow 3x3 outline (Wood Ghost!)
    def make_qtile_spr(mask, fill_col, hollow=False):
        g = [[0] * 8 for _ in range(8)]
        for qi, (qx, qy) in enumerate(((0, 0), (4, 0), (0, 4), (4, 4))):
            if mask & (1 << qi):
                for dy in range(3):
                    for dx in range(3):
                        if hollow and dx == 1 and dy == 1:
                            continue
                        g[qy + dy][qx + dx] = fill_col
        return encode_tile(g)

    for m in range(16):
        pt1[0x80 + m] = make_qtile_spr(m, 2, False)
        pt1[0x90 + m] = make_qtile_spr(m, 1, False)
        pt1[0xA0 + m] = make_qtile_spr(m, 3, False)
        pt1[0xB0 + m] = make_qtile_spr(m, 1, True)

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
