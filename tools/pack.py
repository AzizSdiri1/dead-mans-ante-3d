"""LZ4 style compression (own small encoder, the decoder is in source/gfx.c) and palettes."""
import numpy as np
def lz(d):
    n, out, tab, i, lit = len(d), bytearray(), {}, 0, 0
    def emit(ls, le, ml, off):
        L = le - ls; t = min(L, 15) << 4 | (min(ml - 4, 15) if ml else 0); out.append(t)
        if L >= 15:
            r = L - 15
            while r >= 255: out.append(255); r -= 255
            out.append(r)
        out.extend(d[ls:le])
        if ml:
            out.extend((off & 255, off >> 8))
            if ml - 4 >= 15:
                r = ml - 19
                while r >= 255: out.append(255); r -= 255
                out.append(r)
    while i < n - 12:
        k = d[i:i + 4]; best, bo = 0, 0
        for c in tab.get(k, ())[-12:][::-1]:
            if i - c > 65535: break
            m = 4
            while m < n - 5 - i and m < 4096 and d[c + m] == d[i + m]: m += 1
            if m > best: best, bo = m, i - c
        tab.setdefault(k, []).append(i)
        if best >= 4:
            emit(lit, i, best, bo)
            for j in range(i + 1, min(i + best, i + 64)): tab.setdefault(d[j:j + 4], []).append(j)
            i += best; lit = i
        else: i += 1
    emit(lit, n, 0, 0); return n.to_bytes(4, 'little') + bytes(out)
def unlz(b):
    n, i, o = int.from_bytes(b[:4], 'little'), 4, bytearray()
    while i < len(b):
        t = b[i]; i += 1; L = t >> 4
        if L == 15:
            while True:
                x = b[i]; i += 1; L += x
                if x != 255: break
        o += b[i:i + L]; i += L
        if i >= len(b): break
        off = b[i] | b[i + 1] << 8; i += 2; m = (t & 15) + 4
        if t & 15 == 15:
            while True:
                x = b[i]; i += 1; m += x
                if x != 255: break
        for _ in range(m): o.append(o[-off])
    assert len(o) == n; return bytes(o)
def kmeans(px, k, it=24, seed=2):
    """px: n x dims; well spread palette, rare colours keep a place"""
    r = np.random.RandomState(seed); u, c = np.unique(np.round(px * 80).astype(int), axis=0, return_counts=True); u = u / 80.
    if len(u) > 9000: p = c ** .5; s = r.choice(len(u), 9000, False, p / p.sum()); u, c = u[s], c[s]
    w = np.minimum(c, 300) ** .5
    if len(u) <= k: return np.vstack([u, np.zeros((k - len(u), px.shape[1]))])
    cen = [u[r.randint(len(u))]]; d = ((u - cen[0]) ** 2).sum(1)
    for _ in range(k - 1): p = d * w; j = r.choice(len(u), p=p / p.sum()); cen.append(u[j]); d = np.minimum(d, ((u - u[j]) ** 2).sum(1))
    cen = np.array(cen)
    for _ in range(it):
        i = np.argmin((cen ** 2).sum(1)[None] - 2 * u @ cen.T, 1)
        for j in range(k):
            m = i == j
            if m.any(): cen[j] = (u[m] * w[m, None]).sum(0) / w[m].sum()
    return cen
B4 = (np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) + .5) / 16 - .5
def assign(img, cen, dith): # ordered dither, nearest colour
    h, w, n = img.shape; b = np.tile(B4, (h // 4 + 1, w // 4 + 1))[:h, :w, None] * dith; x = (img + b).reshape(-1, n); o = np.empty(len(x), np.uint8); cc = (cen ** 2).sum(1)
    for i in range(0, len(x), 20000): o[i:i + 20000] = np.argmin(cc[None] - 2 * x[i:i + 20000] @ cen.T, 1)
    return o.reshape(h, w)
