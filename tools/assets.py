#!/usr/bin/env python3
"""Turns assets/ into gen/: one .bin per kind plus data.s (.incbin) and assets.h.
Pictures are packed (pack.lz) and unpacked into memory when the game starts; what is drawn by code comes from looks.py. Sound is IMA ADPCM with the DS 4-byte header."""
import math, os, re, subprocess
import sys
import numpy as np
from PIL import Image
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0, f'{R}/tools')
import looks, sound
from pack import lz, unlz
G = os.path.join(R, 'gen'); os.makedirs(G, exist_ok=True)

TRINKET_DEF = re.findall(r'^T\((\w+), "([^"]*)", "([^"]*)", (\d), (\d+)\) // (.*)$', open(f'{R}/source/trinkets.def').read(), re.M)
TRINKETS = [t[0].lower() for t in TRINKET_DEF]
BOSSES = '''ghoul shade hellion mummy bog vampire orbeyes fiend exec statue phantom hungry spectre imp lich mouth serpent revenant toll shroud reaper skel wight'''.split()
ITEMS = '''ink fire glass iron gold prism sc_s sc_h sc_c sc_d up burn copy wealth summon moons pk_card pk_moon pk_spell pk_trink relic
stone luck wheel tithe deja rift soul'''.split()
SFX = dict(slide='card-slide-1', slide2='card-slide-2', slide3='card-slide-3', place='card-place-1', place2='card-place-2',
           fan='card-fan-1', shuffle='card-shuffle', chip='chip-lay-1', chip2='chip-lay-2', stack='chips-stack-1',
           stack2='chips-stack-3', coins='chips-handle-3', pack='cards-pack-open-1', dice='dice-throw-1', shove='card-shove-1')
SFX_RATE, MUS_RATE = 22050, 16384 # the music and some sounds are made in sound.py

def conv(im):
    a = np.array(im.convert('RGBA')).astype(np.uint16)
    v = (a[..., 0] >> 3) | (a[..., 1] >> 3) << 5 | (a[..., 2] >> 3) << 10 | 0x8000
    v[a[..., 3] < 128] = 0
    return v.astype('<u2')

def load(kind, names):
    return np.stack([conv(Image.open(f'{R}/assets/{kind}/{n}.png')) for n in names])

def moons():
    """12 shaded planets, one per poker hand."""
    base = [(150,150,165),(210,190,140),(200,120,80),(90,170,210),(230,140,60),(120,110,220),(200,70,80),(190,90,200),(240,210,90),(90,200,140),(230,120,170),(235,235,245)]
    out = []
    for k, col in enumerate(base):
        im = Image.new('RGBA', (32, 32)); rng = np.random.RandomState(k + 5)
        craters = [(rng.randint(8, 24), rng.randint(8, 24), rng.randint(1, 4)) for _ in range(6)]
        rad = 9 + k % 3
        for y in range(32):
            for x in range(32):
                dx, dy = x - 15.5, y - 15.5; d = math.hypot(dx, dy)
                if d <= rad:
                    l = 1.15 - (dx + dy + rad) / (rad * 2.6)
                    if k % 3 == 1 and int((dy + dx * .3) // 3) % 2: l *= .8
                    if k % 3 != 1 and any(math.hypot(x-a, y-b) <= c for a, b, c in craters): l *= .78
                    l = max(.28, round(l * 5) / 5)
                    if d > rad - 1: l *= .55
                    im.putpixel((x, y), tuple(min(255, int(c * l)) for c in col) + (255,))
                if k % 4 == 3:
                    e = (dx / 15.0) ** 2 + ((dy + dx * .35) / 3.4) ** 2
                    if .62 < e < 1.05 and (d > rad or dy + dx * .35 > 0): im.putpixel((x, y), (235, 220, 180, 255))
        for _ in range(7):
            a, b = rng.randint(0, 32, 2)
            if im.getpixel((int(a), int(b)))[3] == 0: im.putpixel((int(a), int(b)), (200, 205, 255, 255))
        out.append(conv(im))
    return np.stack(out)

STEP = [7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767]
IDX = [-1,-1,-1,-1,2,4,6,8]
def adpcm(path, rate, vol, cut=0):
    raw = subprocess.run(['ffmpeg','-v','error','-i',path,'-af',f'volume={vol}','-ac','1','-ar',str(rate),'-f','s16le','-'], stdout=subprocess.PIPE, check=True).stdout
    s = np.frombuffer(raw, '<i2').astype(float)
    if cut: s = s[:int(cut * rate)]; k = rate // 100; s[-k:] *= np.linspace(1, 0, k); s[:k] *= np.linspace(0, 1, k)
    s = s.astype(int).tolist(); s = s[:len(s) // 8 * 8]
    p, i = s[0], 0; out = bytearray(int(p).to_bytes(2, 'little', signed=True) + b'\0\0'); lo = None
    for v in s:
        st = STEP[i]; d = v - p; n = 0
        if d < 0: n = 8; d = -d
        diff = st >> 3
        if d >= st: n |= 4; d -= st; diff += st
        if d >= st >> 1: n |= 2; d -= st >> 1; diff += st >> 1
        if d >= st >> 2: n |= 1; diff += st >> 2
        p = max(-32767, p - diff) if n & 8 else min(32767, p + diff)
        i = min(88, max(0, i + IDX[n & 7]))
        if lo is None: lo = n
        else: out.append(lo | n << 4); lo = None
    return bytes(out)

blobs, full = {}, {}
def icons(kind): # each one packed by itself, unpacked when it is needed: a table of positions, then per icon the number of colours, the colours and 32x32 bytes
    a = dict(trinkets=lambda: load('trinkets', TRINKETS), bosses=lambda: np.stack([looks.portrait(n) for n in BOSSES]), items=lambda: load('items', ITEMS), moons=moons)[kind](); out, pos = b'', []
    for im in a:
        cols = np.unique(im[im > 0]); assert len(cols) < 256; pos.append(len(out)); d = lz(bytes(np.concatenate([[len(cols) + 1, 0], cols]).astype('<u2').tobytes()) + np.where(im > 0, np.searchsorted(cols, im) + 1, 0).astype(np.uint8).tobytes()); out += d
    return kind, np.array(pos, '<u4').tobytes() + out, len(out)
def picture(job): # runs in its own process
    k, *a = job
    if k == 'foe': b = looks.foe(a[0]); return 'foe_' + a[0], b, max(b[4 + 6] * b[4 + 7], 0)
    if k == 'icons': d = b''
    elif k == 'scene': d = looks.scene(a[0])
    elif k == 'font': d = looks.font(*looks.FONTS[a[0]])
    else: d = dict(cards=looks.cards, backs=lambda: looks.backs().tobytes(), frames=lambda: looks.frames().tobytes(), logo=lambda: looks.logo().tobytes(), sprites=lambda: looks.sprites()[0].tobytes())[k]()
    if k == 'icons': return icons(a[0])
    z = lz(d); assert unlz(z) == d; return (a[0] if k == 'font' else 'bg_' + a[0] if k == 'scene' else k), z, len(d)
from concurrent.futures import ProcessPoolExecutor
if __name__ == '__main__':
    with ProcessPoolExecutor() as ex:
        f = {f'sfx_{k}': ex.submit(adpcm, f'{R}/assets/sfx/{v}.ogg', SFX_RATE, 1.6) for k, v in SFX.items()}
        f |= {f'mus_{k}': ex.submit(sound.music, k) for k in sound.MUSIC} | {f'sfx_{k}': ex.submit(sound.effect, k) for k in sound.EFFECTS}
        jobs = [(k,) for k in 'cards backs frames logo sprites'.split()] + [('icons', k) for k in 'trinkets bosses items moons'.split()] + [('font', k) for k in looks.FONTS] + [('scene', k) for k in looks.SCENES] + [('foe', k) for k in BOSSES]
        for n, z, l in ex.map(picture, jobs): blobs['z_' + n] = z; full[n] = l; print(f'{n:10} {l // 1024:4} KB, packed {len(z) // 1024}')
        for k, v in f.items(): blobs[k] = v.result()
    blobs['fog_tiles'] = looks.fog().tobytes(); _, spal, stab = looks.sprites(); blobs['spr_pal'] = spal.tobytes()
    h = ['// generated by tools/assets.py', '#pragma once', '#include <stdint.h>', f'#define SFX_RATE {SFX_RATE}', f'#define MUS_RATE {MUS_RATE}']
    s = ['@ generated'.replace('@', '/*') + ' */', '.section .rodata']
    for k, b in blobs.items():
        open(f'{G}/{k}.bin', 'wb').write(b)
        t = 'uint16_t' if k == 'spr_pal' else 'uint8_t'
        h.append(f'extern const {t} {k}[]; enum {{ {k}_size = {len(b)} }};')
        s += ['.balign 32', f'.global {k}', f'{k}:', f'.incbin "{k}.bin"']
    for pre, names in (('SPR_T', TRINKETS), ('SPR_B', BOSSES), ('SPR_I', ITEMS), ('SFX', list(SFX) + sound.EFFECTS)):
        h.append('enum { ' + ', '.join(f'{pre}_{n.upper()}' for n in names) + f', {pre}_COUNT }};')
    h.append('enum { ' + ', '.join(f'z_{k}_full = {v}' for k, v in full.items()) + ' };')
    h.append('enum { ' + ', '.join('BG_' + k.upper() for k in looks.SCENES) + ', BG_COUNT };'); h.append('#define FOE_LIST ' + ', '.join('z_foe_' + k for k in BOSSES)); area = lambda r: max(blobs['z_foe_' + k][i * 8 + 6] * blobs['z_foe_' + k][i * 8 + 7] for k in BOSSES for i in r); h.append(f'enum {{ FOE_BODY_MAX = {area([0])}, FOE_HEAD_MAX = {area(range(1, 8))}, FOE_ARMS_MAX = {area(range(8, 11))} }};'); h.append('#define BG_LIST ' + ', '.join('z_bg_' + k for k in looks.SCENES))
    fl = [[(int(x), int(y), round(float(c))) for x, y, c in looks.flames(k)][:7] for k in looks.SCENES] # x, y, pixels per unit
    h.append('static const int16_t scene_flame[BG_COUNT][8][3] __attribute__((unused)) = {' + ', '.join('{' + ', '.join('{%d, %d, %d}' % q for q in f) + '}' for f in fl) + '};')
    h.append('static const struct { uint16_t tile; uint8_t w, h, pal; } spr_table[] __attribute__((unused)) = {' + ', '.join('{%d, %d, %d, %d}' % t for t in stab) + '};')
    s.append('.section .note.GNU-stack,"",%progbits')
    open(f'{G}/assets.h', 'w').write('\n'.join(h) + '\n'); open(f'{G}/data.s', 'w').write('\n'.join(s) + '\n')
    rar = ['Common', 'Uncommon', 'Rare', 'Legendary']; os.makedirs(f'{R}/docs', exist_ok=True)
    rows = [f'| ![](../assets/trinkets/{i.lower()}.png) | {n} | {d.replace(" (now #)", "").replace(" (now +#)", "").replace(" (now $#)", "").replace(" (#)", "").replace("$#", "$1").replace("#", "_(random)_")} | {rar[int(r)]} | ${c} | {b} |' for i, n, d, r, c, b in TRINKET_DEF]
    open(f'{R}/docs/TRINKETS.md', 'w').write(f'# All {len(rows)} trinkets\n\nThe last column names the Balatro joker with the same or the closest effect.\n\n| | Name | Effect | Rarity | Cost | Like |\n|---|---|---|---|---|---|\n' + '\n'.join(rows) + '\n')
    print('total', sum(map(len, blobs.values())) // 1024, 'KB')
