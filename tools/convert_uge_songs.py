#!/usr/bin/env python3
"""Convert hUGETracker songs (generated/music/*.c from uge2source, or v6 .uge
files under assets/music/) into compact NES row tables for src/sfx.h -> src/sfx_songs.h

Usage: python3 tools/convert_uge_songs.py [path/to/kaartenheld/generated/music]

Row encoding (1 byte / row / channel):
  0 = nothing, 255 = gate off (cut), otherwise (hUGE note index + 1).
  Noise channel: 0 = nothing, 1 = kick, 2 = snare, 3 = soft hi-hat.
  Kaartenheld songs (indices 0..3): 64 rows / pattern.
  Blockenheld Type A/B/C (indices 4..6): 32 rows / pattern (even rows only;
    all odd rows in the source .uge files are empty).
hUGE note index 0 = C3.  The same NES period table serves Pulse and Triangle
(Triangle sounds one octave below, like the GB wave channel).
"""
import re, sys, os, struct

NAMES = ['C_','Cs','D_','Ds','E_','F_','Fs','G_','Gs','A_','As','B_']
FRAMES_PER_ROW = 6 * 60.0988 / 64.0   # tempo 6 ticks @ 64 Hz -> NES frames

def parse(path):
    s = open(path).read()
    pats = {}
    for m in re.finditer(r'static const unsigned char (P\d+)\[\] = \{(.*?)\n\};', s, re.S):
        rows = []
        for n in re.finditer(r'DN\((\w+),(\d+),0x([0-9A-Fa-f]+)\)', m.group(2)):
            nm, ins, fx = n.groups()
            note = None if nm == '___' else (int(nm[2]) - 3) * 12 + NAMES.index(nm[:2])
            rows.append((note, int(ins), int(fx, 16)))
        pats[m.group(1)] = rows
    orders = []
    for k in range(1, 5):
        m = re.search(r'order%d\[\] = \{(.*?)\}' % k, s)
        orders.append([x.strip() for x in m.group(1).split(',')])
    waves = [tuple(map(int, x.split(','))) for x in re.findall(r'\{(\d+,\d+,\d+,\d+,\d+)\}',
             re.search(r'wave_instruments\[\w*\] = \{(.*?)\};', s, re.S).group(1))]
    return pats, orders, waves

def flatten(pats, orders, ch):
    out = []
    for p in orders[ch]:
        out += pats[p]
    return out

def convert(path, noise_map, tri_gate_default=None, max_rows=None):
    pats, orders, waves = parse(path)
    n = len(orders[0])
    total = n * 64
    chans = []
    for ch in range(4):
        rows = flatten(pats, orders, ch)
        v = [0] * total
        gate_end = [None] * total
        for i, (note, ins, fx) in enumerate(rows):
            if note is not None:
                if ch == 3:
                    v[i] = noise_map.get(ins, 2)
                else:
                    v[i] = note + 1
            elif (fx >> 8) == 0xE and v[i] == 0:
                v[i] = 255
        if ch == 2:   # Triangle: gate length from wave-instrument length counter
            last = None
            for i, (note, ins, fx) in enumerate(rows):
                if note is None: continue
                ln, vol, wv, _, flags = waves[ins - 1]
                if flags & 0x40:
                    dur_rows = max(1, round((256 - ln) / 256.0 * 60.0988 / FRAMES_PER_ROW))
                    j = i + dur_rows
                    # only insert cut if nothing else happens earlier / at that row
                    k = i + 1
                    while k < min(j, total) and v[k] == 0: k += 1
                    if k == j and j < total and v[j] == 0:
                        v[j] = 255
        chans.append(v)
    return n, chans

def convert_uge_v6(path, noise_map, row_stride=1):
    d = open(path, 'rb').read()
    pos = 0
    def u8():
        nonlocal pos; v = d[pos]; pos += 1; return v
    def u32():
        nonlocal pos; v = struct.unpack_from('<I', d, pos)[0]; pos += 4; return v
    def shortstr():
        nonlocal pos; pos += 256
    ver = u32()
    if ver != 6:
        raise ValueError(f'{path}: expected .uge version 6, got {ver}')
    shortstr(); shortstr(); shortstr()
    for _ in range(45):
        u32(); shortstr(); u32(); u8(); u8(); u32(); u8(); u32(); u32(); u32(); u8(); u32(); u32(); u32(); u8()
        pos += 64 * 17
    pos += 512
    u32(); u8(); u32()
    num_pats = u32()
    pats = {}
    for _ in range(num_pats):
        idx = u32()
        rows = []
        for _ in range(64):
            note, ins, unused, ec = struct.unpack_from('<IIII', d, pos); pos += 16
            ep = d[pos]; pos += 1
            rows.append((note, ins, ec, ep))
        pats[idx] = rows
    orders = []
    for _ in range(4):
        olen = u32()
        o = [u32() for _ in range(olen)]
        orders.append(o[:-1])
    n = len(orders[0])
    chans = []
    for ch in range(4):
        v = []
        for i in range(n):
            raw = pats[orders[ch][i]]
            if row_stride > 1:
                for r in range(len(raw)):
                    if r % row_stride != 0 and (raw[r][0] != 90 or raw[r][2] == 0xE):
                        raise ValueError(f'{path}: non-empty skipped row {r} in ch{ch} pat {orders[ch][i]}')
            for r in range(0, 64, row_stride):
                note, ins, ec, ep = raw[r]
                if note != 90:
                    v.append(noise_map.get(ins, 2) if ch == 3 else note + 1)
                elif ec == 0xE:
                    v.append(255)
                else:
                    v.append(0)
        chans.append(v)
    return n, chans

def emit(name, n, chans, f, pat_len=64):
    pool, ords = [], []
    for ch in range(4):
        o = []
        for i in range(n):
            pat = tuple(chans[ch][i*pat_len:(i+1)*pat_len])
            if pat not in pool: pool.append(pat)
            o.append(pool.index(pat))
        ords += o
    f.write('/* %s: %d orders, %d unique %d-row patterns */\n' % (name, n, len(pool), pat_len))
    f.write('static const unsigned char sg_%s_ord[%d] = { %s };\n' % (name, len(ords), ', '.join(map(str, ords))))
    f.write('static const unsigned char sg_%s_pat[%d] = {\n' % (name, len(pool) * pat_len))
    for p in pool:
        for i in range(0, pat_len, 16):
            f.write('    ' + ','.join(str(x) for x in p[i:i+16]) + ',\n')
    f.write('};\n')
    return n

def main():
    here = os.path.dirname(__file__)
    src = sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, '..', '..', 'kaartenheld', 'generated', 'music')
    blk_src = os.path.join(here, '..', 'assets', 'music')
    dst = os.path.join(here, '..', 'src', 'sfx_songs.h')
    c_songs = [('intro', 'mimic_intro.c', {}),
               ('mimic', 'mimic.c', {5: 2}),
               ('boss',  'boss_fight.c', {12: 1, 9: 2}),
               ('casino', 'casino.c', {1: 3, 12: 1, 7: 2})]
    uge_songs = [('blka', 'blocken-type-A.uge', {1: 3, 12: 1}),
                 ('blkb', 'blocken-type-B.uge', {9: 2, 12: 1}),
                 ('blkc', 'blocken-type-C.uge', {1: 3, 12: 1})]
    lo, hi = [], []
    for k in range(0, 48):
        f_hz = 130.8128 * 2 ** (k / 12.0)
        p = round(1789773 / (16 * f_hz)) - 1
        lo.append(p & 255); hi.append(p >> 8)
    with open(dst, 'w') as f:
        f.write('/* GENERATED by tools/convert_uge_songs.py from Kaartenheld Mimic_intro.uge,\n'
                ' * Mimic.uge, Boss fight.uge, casino.uge (music by Jonas Bryan) and\n'
                ' * assets/music/blocken-type-{A,B,C}.uge. Do not edit. */\n')
        f.write('#ifndef SFX_SONGS_H\n#define SFX_SONGS_H\n\n')
        f.write('/* NES period for hUGE note index k (0 = C3), index with (row value - 1) */\n')
        f.write('static const unsigned char sg_per_lo[48] = { %s };\n' % ', '.join('0x%02X' % x for x in lo))
        f.write('static const unsigned char sg_per_hi[48] = { %s };\n\n' % ', '.join(str(x) for x in hi))
        counts = []
        names = []
        for name, fn, nm in c_songs:
            n, chans = convert(os.path.join(src, fn), nm)
            counts.append(emit(name, n, chans, f, pat_len=64))
            names.append(name)
            f.write('\n')
        for name, fn, nm in uge_songs:
            n, chans = convert_uge_v6(os.path.join(blk_src, fn), nm, row_stride=2)
            counts.append(emit(name, n, chans, f, pat_len=32))
            names.append(name)
            f.write('\n')
        k = len(names)
        f.write('static const unsigned char *const sg_ord_tbl[%d] = { %s };\n' % (k, ', '.join('sg_%s_ord' % nm for nm in names)))
        f.write('static const unsigned char *const sg_pat_tbl[%d] = { %s };\n' % (k, ', '.join('sg_%s_pat' % nm for nm in names)))
        f.write('static const unsigned char sg_n_tbl[%d] = { %s };\n' % (k, ', '.join(map(str, counts))))
        f.write('\n#endif\n')

main()
