"""Everything that is painted by code: the scenes as DS tiles, letters, cards, frames, the logo and the small sprites."""
import math, os
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageChops
from pack import kmeans, lz
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); ROCK = f'{R}/assets/fonts/NewRocker-Regular.ttf'
def c16(a, alpha=None): # float or byte rgb -> DS colour, ordered dither off
    a = np.asarray(a).astype(np.uint16) >> 3; v = a[..., 0] | a[..., 1] << 5 | a[..., 2] << 10 | 0x8000
    if alpha is not None: v[np.asarray(alpha) < 128] = 0
    return v.astype('<u2')
def img16(im): a = np.array(im.convert('RGBA')); return c16(a[..., :3], a[..., 3])

# ---------------------------------------------------------------- scenes: 4 bit tiles, 15 palettes of 15 colours, each colour in two lights
#   name: picture, exposure, colours of the light groups (left candles, right candles, night), fog tiles kept free
SCENES = dict(title=('title', 1.5, (1, .92, .8), (1, .92, .8), (.85, .95, 1.25), 1), den=('den', 1.0, (.66, .58, .48), (.62, .54, .45), (.42, .50, .56), 0),
    felt=('felt', .62, (1, .95, .85), (1, .95, .85), (.75, .85, 1), 0), felt2=('felt2', .75, (1, .85, .75), (1, .85, .75), (.9, .8, 1), 0), shop=('shop', 1.25, (1, .95, .85), (1, .95, .85), (.8, .8, 1), 0),
    counter=('counter', .5, (1, .95, .9), (1, .95, .9), (.7, .7, 1), 0), stone=('stone', .55, (1.1, .9, .8), (1.1, .9, .8), (.55, .65, 1), 0), grave=('grave', .85, (1.1, .95, .8), (1.1, .95, .8), (.55, .72, 1), 1), dawn=('grave', 1.0, (1, .9, .7), (1, .9, .7), (1.65, .95, .62), 1))
def curve(x): x = x * (1 + x / 7) / (1 + x); g = x.mean(-1, keepdims=True); x = np.clip(g + (x - g) * 1.12, 0, 1) ** (1 / 2.2); return np.clip((x - .035) * 1.06, 0, 1) # light -> colour, the game does the same (looks.c)
def code(x): return np.clip(np.sqrt(np.clip(x, 0, None) / 2.5) * 255 + .5, 0, 255).astype(np.uint8) # light -> byte
def uncode(b): return (b.astype(float) / 255) ** 2 * 2.5
def scene(name): # every colour is kept as three amounts of light: left candles, right candles, night. The game mixes them
    src, ex, cl, cr, ca, fog = SCENES[name]; a = (np.asarray(Image.open(f'{R}/assets/scenes/{src}.png')).astype(float) / 255).reshape(3, 192, 256, 3) ** 2 * 2.5
    a = a * np.array([cl, cr, ca])[:, None, None] * ex
    if name == 'dawn': a *= np.linspace(1.5, .75, 192)[None, :, None, None] * np.array([1.1, .8, .55]); a[2] += np.array([.16, .05, .02]) * np.linspace(0, 1, 192)[:, None, None]
    j = np.concatenate([curve(a[0] * 1.2 + a[1] * .72 + a[2] * .95), curve(a[0] * .72 + a[1] * 1.2 + a[2] * 1.05), curve(a[2]) * .6], -1); a = np.concatenate(list(np.clip(a, 0, 2.5)), -1)
    if name == 'shop': j[8:184, 8:72] = 0; a[8:184, 8:72] = 0 # always behind the score panel
    return tiles(j, a, 640 if fog else 768)
def tiles(j, light, limit, np_=15, nc=15):
    T = j.reshape(24, 8, 32, 8, 9).transpose(0, 2, 1, 3, 4).reshape(768, 64, 9); TL = light.reshape(24, 8, 32, 8, 9).transpose(0, 2, 1, 3, 4).reshape(768, 64, 9); rng = np.random.RandomState(4)
    f = np.concatenate([T.mean(1), T.std(1) * 1.5], -1); cen = f[rng.choice(768, 1)]
    for _ in range(np_ - 1): d = ((f[:, None] - cen[None]) ** 2).sum(-1).min(1); cen = np.vstack([cen, f[np.argmax(d * (.5 + rng.rand(768)))]])
    for _ in range(12):
        w = np.argmin(((f[:, None] - cen[None]) ** 2).sum(-1), 1)
        for k in range(np_):
            if (w == k).any(): cen[k] = f[w == k].mean(0)
    pal = np.zeros((np_, nc, 9))
    for it in range(5):
        for k in range(np_):
            if (w == k).any(): pal[k] = kmeans(T[w == k].reshape(-1, 9), nc, 10)
        e = np.stack([((T[:, :, None] - pal[k][None, None]) ** 2).sum(-1).min(-1).sum(-1) for k in range(np_)], 1); w = np.argmin(e, 1)
        for k in np.setdiff1d(np.arange(np_), w): w[np.argsort(-e.min(1))[rng.randint(40)]] = k # an unused palette helps the worst tile
    B = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16 - .47; B = np.tile(B, (2, 2)).reshape(64, 1) * .028
    idx = np.stack([np.argmin((((T[i] + B)[:, None] - pal[w[i]][None]) ** 2).sum(-1), 1) + 1 for i in range(768)]).astype(np.uint8)
    # equal and nearly equal tiles are stored once
    keep = {}; ref = np.zeros(768, int); rgb = np.stack([pal[w[i]][idx[i] - 1] for i in range(768)]); order = []
    for i in range(768):
        k = (w[i], idx[i].tobytes())
        if k not in keep: keep[k] = i; order.append(i)
        ref[i] = keep[k]
    if len(order) > limit:
        o = np.array(order); X = rgb[o].reshape(len(o), -1); D = (X ** 2).sum(1)[:, None] + (X ** 2).sum(1)[None] - 2 * X @ X.T; np.fill_diagonal(D, 1e9); gone = set()
        while len(order) - len(gone) > limit: a, b = np.unravel_index(np.argmin(D), D.shape); gone.add(int(o[a])); ref[ref == o[a]] = o[b]; D[a] = 1e9; D[:, a] = 1e9
    used = sorted(set(ref)); pos = {t: i for i, t in enumerate(used)}; out = np.zeros((limit, 32), np.uint8)
    for t, i in pos.items(): q = idx[t].reshape(32, 2); out[i] = q[:, 0] | q[:, 1] << 4
    m = np.array([128 + pos[ref[i]] | w[ref[i]] << 12 for i in range(768)], '<u2')
    P = np.zeros((256, 9), np.uint8) # the light of a colour: the average of the pixels that use it
    for k in range(np_):
        q = idx[w == k].reshape(-1); v = TL[w == k].reshape(-1, 9)
        for c in range(1, nc + 1):
            if (q == c).any(): P[k * 16 + c] = code(v[q == c].mean(0))
    return len(used).to_bytes(4, 'little') + P.tobytes() + m.tobytes() + out[:len(used)].tobytes()
def flames(name): return [l.split() for l in open(f'{R}/assets/scenes/{SCENES[name][0]}.txt')]
def fog(): # 128x64 that repeats, 16 levels
    y, x = np.mgrid[0:64, 0:128].astype(float); v = np.zeros((64, 128)); r = np.random.RandomState(3)
    for k in range(26): fx, fy = r.randint(1, 5), r.randint(-3, 4); v += np.sin(2 * np.pi * (x * fx / 128 + y * fy / 64) + r.rand() * 6.3) / (abs(fx) + abs(fy) + 1)
    v = (v - v.min()) / (v.max() - v.min()); b = np.tile(np.array([[0, 2], [3, 1]]) / 4, (32, 64)); t = np.clip(np.clip(v * 1.5 - .5, 0, 1) * 14 + b * (v > .36), 0, 14).astype(np.uint8) + 1; t = t.reshape(8, 8, 16, 8).transpose(0, 2, 1, 3).reshape(128, 32, 2)
    return (t[..., 0] | t[..., 1] << 4).astype(np.uint8)

# ---------------------------------------------------------------- the opponents: 11 pictures each, 255 colours, each colour in four lights
FW_, FH_ = 176, 152
def foe_parts(name):
    a = np.asarray(Image.open(f'{R}/assets/foes/{name}.png')).astype(float).reshape(11, FH_, 5 * FW_, 3) / 255
    li = np.stack([a[:, :, k * FW_:(k + 1) * FW_] ** 2 * 2.5 for k in range(4)], 3); cov = a[:, :, 4 * FW_:, 0]; 
    g = li[8:]; k = cov[8:] > .3; nb = np.stack([np.where(np.roll(k, (i, j), (1, 2))[..., None, None], np.roll(g, (i, j), (1, 2)), 9) for i in (-1, 0, 1) for j in (-1, 0, 1) if i or j]); lo = np.sort(nb, 0)[3]; lo[lo > 8] = 0; side = np.abs(np.arange(FW_) - 88) > 44; g[:, :, side] = np.maximum(g, lo * .95)[:, :, side] # the seam where the sleeve starts
    li = li * np.array([[.90, .83, .74], [.86, .79, .70], [1.5, 1.5, 1.55], [1.25, 1.25, 1.25]]); return li, cov # frame, y, x, light, rgb
def mixed(li, l, r_, n, e): return curve(li[..., 0, :] * l + li[..., 1, :] * r_ + li[..., 2, :] * n + li[..., 3, :] * e)
def foe(name):
    li, cov = foe_parts(name); on = cov > .42; li = li * np.clip(cov * 1.05, 0, 1)[..., None, None] ** 1.3; px = li[on]
    f = np.concatenate([mixed(px, .85, .35, 1, 1), mixed(px, .35, .85, 1, 1), mixed(px, 0, 0, 1, 1) * .7], -1); pal = kmeans(f, 255, 10); idx = np.zeros(on.shape, np.uint8)
    B = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16 - .47; D = np.tile(B, (FH_ // 4, FW_ // 4))[None].repeat(11, 0)[on]; x = f + D[:, None] * .022; o = np.empty(len(x), np.uint8); cc = (pal ** 2).sum(1)
    for i in range(0, len(x), 20000): o[i:i + 20000] = np.argmin(cc[None] - 2 * x[i:i + 20000] @ pal.T, 1) + 1
    idx[on] = o; P = np.zeros((256, 12), np.uint8); v = px.reshape(-1, 12)
    for c in range(1, 256):
        if (o == c).any(): P[c] = code(v[o == c].mean(0))
    ey = [[int(t) for t in l.split()] for l in open(f'{R}/assets/foes/{name}.txt')]; head, data = b'', []; pz = lz(P.tobytes()); off = 11 * 8 + 7 * 4 + 4; data.append(pz); n = off + len(pz); n += -n % 4; data[-1] += bytes(n - off - len(pz))
    for k in range(11): # each cut to what is there: where it is in the blob, x, y, width, height
        yy, xx = np.nonzero(on[k]); x0, x1, y0, y1 = xx.min() & ~1, xx.max() + 1, yy.min(), yy.max() + 1; x1 += x1 - x0 & 1; z = lz(idx[k, y0:y1, x0:x1].tobytes()); head += int(n).to_bytes(4, 'little') + bytes([x0, y0, x1 - x0, y1 - y0]); z += bytes(-len(z) % 4); data.append(z); n += len(z)
    head += bytes(max(0, min(255, q)) for e in ey for q in e) + int(off).to_bytes(4, 'little'); return head + b''.join(data)
def portrait(name): # head and chest, 64x64 with a see-through background
    li, cov = foe_parts(name); im = np.zeros((FH_, FW_, 3)); al = np.zeros((FH_, FW_))
    for k in (0, 1, 8): c = cov[k][..., None]; im = im * (1 - c) + mixed(li[k], 1.0, .4, 1.1, 1) * c; al = np.maximum(al, cov[k])
    top = max(0, min(np.nonzero(al.max(1) > .5)[0][0] - 2, 40)); h = 104; x0 = 88 - h // 2; q = np.dstack([im, al])[top:top + h, x0:x0 + h]; v = Image.fromarray((np.clip(q, 0, 1) * 255).astype('u1'), 'RGBA').resize((64, 64), Image.LANCZOS); v = np.asarray(v); rgb = Image.fromarray(np.clip(v[..., :3] * 1.08, 0, 255).astype('u1')).quantize(240, Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE).convert('RGB'); return c16(np.asarray(rgb), v[..., 3])

# ---------------------------------------------------------------- letters: 0 nothing, 1 outline, 2..8 outline to full
def font(size, chars, ow, drop, k=6):
    f = ImageFont.truetype(ROCK, size * k); asc = int(round(f.getbbox('H')[1] / k)); cap = f.getbbox('H'); H = int(math.ceil((f.getbbox('Hgjp|')[3]) / k)) - asc + 2 * ow + drop + 1; w, off, data = [], [], bytearray()
    for ch in range(32, 127):
        c = chr(ch); off.append(len(data))
        if c not in chars: w.append((0, 0)); continue
        adv = max(2, int(round(f.getlength(c) / k))); W = adv + 2 * ow + 2; im = Image.new('L', (W * k, H * k)); ImageDraw.Draw(im).text(((ow + .5) * k, (ow - asc) * k), c, 255, f)
        a = np.asarray(im.resize((W, H), Image.BOX)).astype(float) / 255; a = np.clip(a * 1.25, 0, 1); body = a > .18; o = np.zeros_like(body); p = np.pad(body, 8)
        for dy in range(-ow, ow + 1 + drop):
            for dx in range(-ow, ow + 1):
                if abs(dx) + abs(min(dy, ow) if dy > 0 else dy) <= ow + (ow > 1): o |= p[8 - dy:8 - dy + H, 8 - dx:8 - dx + W]
        v = np.where(body, 1 + np.round(a * 7), np.where(o, 1, 0)).astype(np.uint8); w.append((W, adv)); data += v.tobytes()
    head = np.zeros(95 * 4 + 4, '<u2'); head[0], head[1], head[2] = H, ow, int(round((cap[3] - cap[1]) / k))
    for i in range(95): head[4 + i * 4:8 + i * 4] = (w[i][0], w[i][1], off[i] & 0xFFFF, off[i] >> 16)
    return head.tobytes() + bytes(data)
FONTS = dict(f12=(13, set(map(chr, range(32, 127))), 1, 0), f20=(21, set(map(chr, range(32, 127))), 1, 1), f34=(36, set("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 '!ouinserawk"), 2, 1))

# ---------------------------------------------------------------- cards, 34x46
CW, CH, K = 34, 46, 8
INKS = [(47, 38, 78), (206, 28, 46), (12, 112, 92), (226, 106, 16)]
def suit_mask(s, w, k=K): # w pixels wide, k times larger
    n = int(w * k); y, x = np.mgrid[0:n, 0:n]; x = (x + .5) / n * 2 - 1; y = (y + .5) / n * 2 - 1; ax = np.abs(x)
    def heart(x, y): return (np.hypot(ax - .47, y + .32) < .5) | ((ax + (y + .12) * .92 < .93 - .0) & (y > -.18) & (ax < .95))
    stem = (ax < .1 + np.clip(y - .3, 0, 1) ** 2 * .75) & (y > .1) & (y < .97)
    if s == 1: m = heart(x, y)
    elif s == 0: y2 = -y * 1.12 - .12; m = (np.hypot(ax - .47, y2 + .3) < .48) | ((ax + (y2 + .12) * .86 < .92) & (y2 > -.2)); m = (m & (y < .62)) | stem
    elif s == 2: m = (np.hypot(x, y + .48) < .46) | (np.hypot(ax - .5, y - .2) < .46) | (np.hypot(x, y - .05) < .3) | stem
    else: m = (ax ** .92 * 1.18 + np.abs(y) ** .92) < .98
    return Image.fromarray((m * 255).astype('u1'))
def paper():
    y, x = np.mgrid[0:CH, 0:CW]; e = np.minimum(np.minimum(x, CW - 1 - x), np.minimum(y, CH - 1 - y)); r = 4; dx = np.maximum(r - np.minimum(x, CW - 1 - x) - .5, 0); dy = np.maximum(r - np.minimum(y, CH - 1 - y) - .5, 0); d = np.hypot(dx, dy); inside = d <= r - .2; rim = inside & ((e == 0) | (d > r - 1.35)); return inside, rim, e
def glyph(txt, size, k=K): f = ImageFont.truetype(ROCK, int(size * k)); b = f.getbbox(txt); im = Image.new('L', (b[2] - b[0], b[3] - b[1])); ImageDraw.Draw(im).text((-b[0], -b[1]), txt, 255, f); return im
def put(big, mask, cx, cy, col, w=None, h=None, flip=False):
    if w: mask = mask.resize((int(w * K), int(h * K)), Image.LANCZOS)
    if flip: mask = mask.transpose(Image.ROTATE_180)
    big.paste(col, (int(cx * K - mask.width / 2), int(cy * K - mask.height / 2)), mask)
def court(name, ink):
    a = (np.asarray(Image.open(f'{R}/assets/scenes/{name}.png')).astype(float) / 255).reshape(3, 192, 256, 3) ** 2 * 2.5; lum = a[0] * 1.5 + a[1] * .8; al = lum.sum(-1) > .004
    x = lum * (1 + lum / 5) / (1 + lum) * 1.25; ratio = lum[..., 0] / (lum[..., 2] + 1e-4); robe = (ratio < 1.17) & al; c = np.array(ink) / 255.; x[robe] = np.clip(x[robe].mean(-1, keepdims=True) * 2.3, 0, 1.4) * (c ** 1.4 * .9 + .1)
    x = np.clip(x, 0, 1) ** (1 / 2.0) * 255; im = np.dstack([x, np.where(al, 255, 0)]).astype('u1'); return Image.fromarray(im, 'RGBA')
def cards():
    """indexed: 0 nothing, 1 rim, 2 paper, 3 paper towards the edge, 4 light edge, the rest fixed colours"""
    ins, rim, e = paper(); out = []; PAP = np.array([250, 240, 216])
    names = {11: 'J', 12: 'Q', 13: 'K', 14: 'A'}
    emb = skull_mask(11)
    for s in range(4):
        for r in range(2, 15):
            big = Image.new('RGB', (CW * K, CH * K), tuple(PAP)); ink = INKS[s]
            pips = {2: [(0, 0), (0, 1)], 3: [(0, 0), (0, .5), (0, 1)], 4: [(-1, 0), (1, 0), (-1, 1), (1, 1)], 5: [(-1, 0), (1, 0), (0, .5), (-1, 1), (1, 1)], 6: [(-1, 0), (1, 0), (-1, .5), (1, .5), (-1, 1), (1, 1)],
                    7: [(-1, 0), (1, 0), (0, .25), (-1, .5), (1, .5), (-1, 1), (1, 1)], 8: [(-1, 0), (1, 0), (0, .25), (-1, .5), (1, .5), (0, .75), (-1, 1), (1, 1)], 9: [(-1, 0), (1, 0), (-1, .333), (1, .333), (0, .5), (-1, .667), (1, .667), (-1, 1), (1, 1)],
                    10: [(-1, 0), (1, 0), (0, .167), (-1, .333), (1, .333), (-1, .667), (1, .667), (0, .833), (-1, 1), (1, 1)]}.get(r, [])
            sz = 8.6 if r < 4 else 7.6 if r < 7 else 6.8
            for a, b in pips: put(big, suit_mask(s, sz), 20.6 + a * 5.2, 9.5 + b * 27, ink, flip=b > .5)
            if r == 14:
                put(big, suit_mask(s, 23), 17.5, 23.5, ink); put(big, emb, 17.5, 22.5 if s != 2 else 24, tuple(PAP), 10, 10)
            if 11 <= r <= 13:
                bx = (8, 5, 31, 41); d = ImageDraw.Draw(big); lt = tuple(int(255 - (255 - v) * .34) for v in ink); d.rectangle([v * K for v in bx], lt); cx, cy = 19.5, 21
                for q in range(24): 
                    if q % 2: a0, a1 = q * math.pi / 12, (q + 1) * math.pi / 12; d.polygon([(cx * K, cy * K)] + [((cx + 60 * math.cos(t)) * K, (cy + 60 * math.sin(t)) * K) for t in (a0, a1)], tuple(int(255 - (255 - v) * .5) for v in ink))
                mask = Image.new('L', big.size); ImageDraw.Draw(mask).rectangle([v * K for v in bx], 255); base = Image.new('RGB', big.size, tuple(PAP)); big = Image.composite(big, base, mask)
                im = court({11: 'jack', 12: 'queen', 13: 'king'}[r], ink).crop((34, 0, 222, 192)); hh = 31 if r == 11 else 36; y1 = 41 - hh if r > 11 else 9; im = im.resize((int(hh * 188 / 192 * K), hh * K), Image.LANCZOS); m2 = Image.new('L', big.size); m2.paste(im.split()[3], (int((19.5 - hh * 94 / 192) * K), y1 * K)); lay = Image.new('RGB', big.size); lay.paste(im.convert('RGB'), (int((19.5 - hh * 94 / 192) * K), y1 * K))
                dk = m2.filter(ImageFilter.MaxFilter(9)); dk = ImageChops.multiply(dk, mask); big.paste((28, 18, 34), (0, 0), dk); big.paste(lay, (0, 0), ImageChops.multiply(m2, mask)); d = ImageDraw.Draw(big)
                for k in range(K): d.rectangle([bx[0] * K - k, bx[1] * K - k, bx[2] * K + k, bx[3] * K + k], outline=ink)
            idx_pad = Image.new('L', big.size)
            if r > 10 and r < 14: # room for the corner sign
                d = ImageDraw.Draw(big); d.rounded_rectangle([1 * K, 1 * K, 11.5 * K, 20 * K], 3 * K, tuple(PAP)); 
            g = glyph(names.get(r, str(r)), 13); gw = min(g.width / K, 8.6); put(big, g, 1.9 + max(gw, 6.5) / 2, 7.2, ink, gw, 9); put(big, suit_mask(s, 6.8), 5.3, 15.6, ink)
            if r == 14: put(big, g, CW - 1.9 - max(gw, 6.5) / 2, CH - 7.2, ink, gw, 9, True)
            a = np.asarray(big.resize((CW, CH), Image.BOX)).astype(float); pd = np.abs(a - PAP).sum(-1) < 16; out.append((a, pd))
    fix = np.concatenate([a[~p & ins & ~rim] for a, p in out]) / 255; pal = kmeans(fix, 58, 14); res = np.zeros((52, CH, CW), np.uint8)
    for i, (a, p) in enumerate(out):
        q = np.argmin(((a.reshape(-1, 1, 3) / 255 - pal[None]) ** 2).sum(-1), 1).reshape(CH, CW) + 5; q[p] = 2; q[p & (e == 1)] = 4; q[p & (e == 2)] = 3; q[rim] = 1; q[~ins] = 0; res[i] = q
    P = np.zeros((64, 3)); P[1] = (40, 28, 40); P[2] = PAP; P[3] = PAP * .95; P[4] = (255, 252, 240); P[5:63] = pal * 255
    return c16(np.clip(P, 0, 255)).tobytes() + res.tobytes()
def skull_mask(w, k=K, bones=False):
    n = int(w * k); y, x = np.mgrid[0:n, 0:n]; x = (x + .5) / n * 2 - 1; y = (y + .5) / n * 2 - 1; ax = np.abs(x)
    m = (np.hypot(ax / .92, (y + .2) / .78) < 1) | ((ax < .5) & (y > 0) & (y < .95)); m &= ~(np.hypot(ax - .38, y + .02) < .26); m &= ~((ax * 1.7 + (.22 - y) * -1 < .24) & (y > .16) & (y < .5) & (ax < (y - .16) * .6)); m &= ~((y > .62) & ((ax < .05) | (np.abs(ax - .27) < .05))); return Image.fromarray((m * 255).astype('u1'))
def backs():
    ins, rim, e = paper(); out = []; gold = (232, 182, 84)
    F = [((28, 74, 150), (54, 116, 204)), ((150, 30, 36), (206, 62, 52)), ((92, 24, 84), (150, 48, 126)), ((176, 120, 26), (226, 176, 58)), ((40, 40, 62), (78, 80, 116)), ((92, 58, 28), (146, 98, 50)), ((18, 98, 84), (38, 156, 122)), ((26, 20, 30), (196, 60, 34)), ((60, 130, 168), (150, 212, 226))]
    for n, (a, b) in enumerate(F):
        W, H = CW * K, CH * K; y, x = np.mgrid[0:H, 0:W] / K; u, v = x - 17, y - 23
        pat = [((u + v) % 6 < 3), ((np.floor(u / 4) + np.floor(v / 4)) % 2 == 0), (np.abs(u % 8 - 4) + np.abs(v % 8 - 4) < 3), (np.hypot(u % 8 - 4, v % 8 - 4) < 2.7), ((v + np.abs(u % 8 - 4)) % 5 < 2.2), ((np.abs((u + v) % 7 - 3.5) < .7) | (np.abs((u - v) % 7 - 3.5) < .7)), (np.sin(u * .9 + np.sin(v * .5) * 2) > .2), (np.hypot(u, v) % 5 < 1.6 + np.sin(np.arctan2(v, u) * 8)), (np.abs(np.hypot(u % 9 - 4.5, v % 9 - 4.5) - 3) < .8)][n]
        g = np.where(pat[..., None], b, a).astype(float); ed = np.minimum(np.minimum(x, CW - x), np.minimum(y, CH - y)); g[ed < 2.8] = (250, 240, 216); g[(ed >= 2.8) & (ed < 3.9)] = gold
        rr = np.hypot(u, v * .92); g[rr < 10.3] = gold; g[rr < 9.2] = [c * .45 for c in a]; im = Image.fromarray(g.astype('u1')); put(im, skull_mask(12), 17, 23, (250, 240, 216), 12.5, 13)
        q = np.asarray(im.resize((CW, CH), Image.BOX)).astype(int); q = np.clip(q * (1.08 - np.mgrid[0:CH, 0:CW][0][..., None] / CH * .22), 0, 255).astype('u1').copy(); q[rim] = (40, 28, 40); out.append(c16(q, ins * 255))
    return np.stack(out)

# ---------------------------------------------------------------- frames for trinkets and other things, 34x42, the hole is transparent; and what is behind them
def frames():
    FW, FH = 34, 42; W, H = FW * K, FH * K; y, x = np.mgrid[0:H, 0:W]; x = (x + .5) / K; y = (y + .5) / K; out = []
    def rr(m, r): dx = np.maximum(np.abs(x - FW / 2) - FW / 2 + m + r, 0); dy = np.maximum(np.abs(y - FH / 2) - FH / 2 + m + r, 0); return np.hypot(dx, dy) - r
    for base in [(96, 112, 140), (60, 142, 86), (190, 52, 62), (236, 180, 54), (92, 112, 196), (206, 140, 52), (142, 78, 178)]: # common, uncommon, rare, legendary, moon and spell, pack, relic
        b = np.array(base, float); d = rr(0, 5); o = rr(4, 3); l = np.clip(1.25 - (x / FW + y / FH) * .55 + .28 * np.sin((x - y) * .55), .35, 1.7); g = b * l[..., None]
        edge = rr(1, 4.2); g[edge > -.9] = np.clip(b * 1.5 + 30, 0, 255) * np.where((x / FW + y / FH) < 1, 1, .45)[edge > -.9][:, None]; g[o < .9] = b * .38; g[d > -1] = (18, 12, 20)
        for cx, cy in ((3.4, 3.4), (FW - 3.4, 3.4), (3.4, FH - 3.4), (FW - 3.4, FH - 3.4)): q = np.hypot(x - cx, y - cy); g[q < 2.6] = (24, 16, 24); m = q < 1.8; g[m] = np.clip(b * 1.7 + 40, 0, 255) * np.where(x - cx + y - cy < 0, 1, .6)[m][:, None]
        q = np.abs(x - FW / 2) + np.abs(y - FH + 3.0) * 1.2; g[q < 4] = (24, 16, 24); m = q < 2.8; g[m] = np.clip(b * 1.5 + 50, 0, 255) * np.where(x < FW / 2, 1, .6)[m][:, None]
        al = (d < 0) & ((o > 0) | (np.hypot(x - 3.4, y - 3.4) < 2.6) | (q < 4)); im = Image.fromarray(np.dstack([np.clip(g, 0, 255), al * 255]).astype('u1'), 'RGBA'); s = np.asarray(im.resize((FW, FH), Image.BOX)).astype(float); rgb = np.asarray(Image.fromarray(np.clip(g, 0, 255).astype('u1')).resize((FW, FH), Image.BOX)); out.append(c16(rgb, s[..., 3]))
    for c1, c2 in [((70, 66, 92), (22, 18, 34)), ((176, 190, 214), (64, 74, 104)), ((236, 122, 40), (92, 20, 16)), ((158, 70, 196), (44, 14, 70)), ((70, 200, 190), (16, 60, 84)), ((56, 60, 116), (14, 12, 36)), ((126, 70, 44), (44, 18, 20)), ((112, 46, 130), (36, 12, 48))]: # editions, then sky, pack, relic
        y1, x1 = np.mgrid[0:FH, 0:FW]; t = np.clip(np.hypot((x1 - 16.5) / 19, (y1 - 18) / 24), 0, 1)[..., None]; g = np.array(c1) * (1 - t) + np.array(c2) * t; b = (np.array([[0, 2], [3, 1]])[y1 % 2, x1 % 2] * 2.)[..., None]; e = np.minimum(np.minimum(x1, FW - 1 - x1), np.minimum(y1, FH - 1 - y1)); out.append(c16(np.clip(g + b, 0, 255), (e >= 3) * 255))
    return np.stack(out)
def logo():
    k = 4; W, H = 252, 58; f = ImageFont.truetype(ROCK, 41 * k); parts = [("Dead Man's ", (255, 244, 214), (196, 150, 92)), ("Ante", (255, 96, 60), (170, 10, 30))]; tw = sum(f.getlength(t) for t, *_ in parts); s = min(1, (W - 12) * k / tw); f = ImageFont.truetype(ROCK, int(41 * k * s)); tw = sum(f.getlength(t) for t, *_ in parts)
    m = Image.new('L', (W * k, H * k)); d = ImageDraw.Draw(m); col = np.zeros((H * k, W * k, 3)); x = (W * k - tw) / 2; top = f.getbbox('H')[1]; y0 = 8 * k - top; bot = f.getbbox('H')[3] + y0
    for t, a, b in parts:
        w = f.getlength(t); d.text((x, y0), t, 255, f); q = np.clip((np.arange(H * k) - 8 * k) / (bot - 8 * k), 0, 1)[:, None]; q = np.where(q < .5, q * .6, .35 + (q - .5) * 1.3); col[:, int(x):int(x + w) + k * 3] = (np.array(a) * (1 - q) + np.array(b) * q)[:, None]; x += w
    a = np.asarray(m).astype(float) / 255; sm = np.asarray(m.filter(ImageFilter.GaussianBlur(k * .8))).astype(float) / 255; sh = np.clip((np.roll(sm, (k // 2, k // 2), (0, 1)) - np.roll(sm, (-k // 2, -k // 2), (0, 1))) * 1.1, -.6, .6); col = np.clip(col * (1 + sh[..., None]), 0, 255)
    o1 = m.filter(ImageFilter.MaxFilter(2 * k + 1)); o2 = m.filter(ImageFilter.MaxFilter(4 * k + 1)); drop = ImageChops.offset(o2, 0, 2 * k); im = Image.new('RGB', m.size, (12, 6, 14)); al = ImageChops.lighter(o2, drop); im.paste((92, 26, 30), (0, 0), o1); im.paste((14, 6, 14), (0, 0), ImageChops.multiply(o1, ImageChops.invert(m.filter(ImageFilter.MaxFilter(k + 1))))); im.paste(Image.fromarray(col.astype('u1')), (0, 0), m)
    return c16(np.asarray(im.resize((W, H), Image.LANCZOS)), np.asarray(al.resize((W, H), Image.BOX)))

# ---------------------------------------------------------------- small hardware sprites, 4 bit; first colour rows of 16
def sprites():
    """returns tiles, palettes and a table: first tile, width, height, palette"""
    T, tab = [], []
    def add(a, pal): h, w = a.shape; t = a.reshape(h // 8, 8, w // 8, 8).transpose(0, 2, 1, 3).reshape(-1, 32, 2).astype(np.uint8); tab.append((sum(len(x) for x in T), w, h, pal)); T.append((t[..., 0] | t[..., 1] << 4).astype(np.uint8))
    y, x = np.mgrid[0:64, 0:64]; dx = np.maximum(np.abs(x - 31.5) - 13, 0); dy = np.maximum(np.abs(y - 31.5) - 19, 0); d = np.hypot(dx, dy); add(((d < 4) | ((d < 5.2) & ((x + y) % 2 == 0))).astype(int), 0)
    y, x = np.mgrid[0:32, 0:64]; d = np.hypot((x - 31.5) / 30, (y - 15.5) / 12); add(((d < .8) | ((d < 1) & ((x + y) % 2 == 0))).astype(int), 0)
    for k in range(6): # candle flames
        y, x = np.mgrid[0:32, 0:16].astype(float); t = (30 - y) / 26; sway = (math.sin(k * math.pi / 3) * 1.6) * np.clip(t, 0, 1) ** 1.6; ht = 1 + .1 * math.cos(k * math.pi / 3 * 2); t2 = t / ht; w = 4.6 * np.sqrt(np.clip(t2 * 3.2, 0, 1)) * np.clip(1 - t2, 0, 1) ** .8
        q = np.abs(x - 7.5 - sway) / (w + .001); v = np.where((t2 > 0) & (t2 < 1) & (q < 1), 1 + (1 - q ** 1.6) * 13 * (1 - .45 * t2 ** 2), 0); v = np.where((v > 0) & (t2 < .16), v * .55, v); add(np.clip(np.round(v), 0, 14).astype(int), 1)
    for r in (.8, 1.4, 2.2): y, x = np.mgrid[0:8, 0:8]; d = np.hypot(x - 3.5, y - 3.5); add(np.where(d < r, 4 + (d < r * .5) * 4, np.where(d < r + .8, 1, 0)), 2) # dust and embers
    for k, r in enumerate((3, 6, 7.5, 5)): # twinkle
        y, x = np.mgrid[0:16, 0:16]; a, b = np.abs(x - 7.5), np.abs(y - 7.5); v = (a * b * 2.2 + (a + b) * .55) / r; add(np.where(v < .28, 14, np.where(v < .55, 10, np.where(v < 1, 5, 0))) * ((a + b) < r * 1.6), 3)
    for k in range(3): y, x = np.mgrid[0:8, 0:8]; p = [(x + y > 4) & (x < 6) & (y < 6), (x - y > -2) & (x + y < 10) & (y > 1), (np.abs(x - 3.5) + np.abs(y - 3.5) * .6 < 2.6)][k]; add(np.where(p, 6 + (x + y) % 5 * 2, 0), 4) # splinters
    P = np.zeros((8, 16, 3)); P[0, 1:] = 0
    ramp = lambda s: np.array([[np.interp(i / 14, np.linspace(0, 1, len(s)), [c[j] for c in s]) for j in range(3)] for i in range(15)])
    P[1, 1:] = ramp([(120, 20, 10), (226, 82, 14), (255, 160, 30), (255, 224, 110), (255, 255, 230)]); P[2, 1:] = ramp([(120, 50, 20), (220, 110, 40), (255, 200, 100), (255, 240, 190)]); P[3, 1:] = ramp([(180, 110, 30), (255, 210, 90), (255, 255, 240)]); P[4, 1:] = ramp([(60, 90, 120), (140, 200, 230), (255, 255, 255)]); P[5, 1:] = ramp([(70, 6, 10), (200, 20, 20), (255, 110, 70)]); P[6, 1:] = ramp([(30, 50, 80), (90, 140, 190), (190, 220, 240)]); P[7, 1:] = ramp([(0, 60, 40), (40, 200, 120), (200, 255, 220)])
    return np.concatenate(T), c16(np.clip(P, 0, 255)).reshape(-1), tab
