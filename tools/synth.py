"""A small studio in numpy: band-limited instruments, drums, a step sequencer that loops without a seam, and the DS sound format."""
import numpy as np
RATE = 16384; rng = np.random.RandomState(7)
STEP = [7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767]
IDX = [-1, -1, -1, -1, 2, 4, 6, 8]
def adpcm(s):
    s = np.clip(np.asarray(s, float), -32000, 32000).astype(int).tolist(); s = s[:len(s) // 8 * 8]; p, i = s[0], 0; out = bytearray(int(p).to_bytes(2, 'little', signed=True) + b'\0\0'); lo = None
    for v in s:
        st = STEP[i]; d = v - p; n = 0
        if d < 0: n = 8; d = -d
        diff = st >> 3
        if d >= st: n |= 4; d -= st; diff += st
        if d >= st >> 1: n |= 2; d -= st >> 1; diff += st >> 1
        if d >= st >> 2: n |= 1; diff += st >> 2
        p = max(-32767, p - diff) if n & 8 else min(32767, p + diff); i = min(88, max(0, i + IDX[n & 7]))
        if lo is None: lo = n
        else: out.append(lo | n << 4); lo = None
    return bytes(out)
N = {'C': 0, 'D': 2, 'E': 4, 'F': 5, 'G': 7, 'A': 9, 'B': 11}
FLAT = {'Bb': 'A#', 'Eb': 'D#'}
def hz(n): return 440 * 2 ** ((N[n[0]] + (1 if '#' in n else -1 if 'b' in n else 0) + 12 * int(n[-1]) - 57) / 12)
T = lambda d: np.arange(int(d * RATE)) / RATE
def noise(n, lo, hi, seed=None): r = np.random.RandomState(seed) if seed is not None else rng; x = np.fft.rfft(r.normal(size=n)); f = np.fft.rfftfreq(n, 1 / RATE); x *= 1 / (1 + (lo / np.maximum(f, 1)) ** 6) / (1 + (f / hi) ** 6); y = np.fft.irfft(x, n); return y / max(1e-9, np.abs(y).max())
def tone(f, d, shape='saw', cut=(3000, 900, .15), det=(0,), vib=0, a=.004, r=.03, dec=None, sus=1.): # harmonics fade above a moving cutoff: (start, end, time)
    n = int((d + r) * RATE); t = np.arange(n) / RATE; fc = cut[1] + (cut[0] - cut[1]) * np.exp(-t / cut[2]); y = np.zeros(n)
    for c in det:
        ph = 2 * np.pi * f * 2 ** (c / 1200) * (t + (vib * np.sin(2 * np.pi * 5.6 * t) * np.minimum(1, t * 4) / 100 if vib else 0) * .02); m = int(min(28, 7600 / f)); p0 = rng.uniform(0, 6)
        for k in range(1, m + 1):
            if shape == 'square' and k % 2 == 0: continue
            amp = (2 * np.sin(np.pi * k * .25) / k if shape == 'pulse' else 1 / k if shape in ('saw', 'square') else (k == 1) * 1. + (k == 2) * .25 + (k == 3) * .1)
            if amp: y += amp * np.sin(k * ph + (p0 if len(det) > 1 else 0)) / (1 + (k * f / fc) ** 4)
    e = np.minimum(1, t / a) * np.clip((d + r - t) / r, 0, 1); e = e * (sus + (1 - sus) * np.exp(-t / dec)) if dec else e; return y * e / len(det) ** .5
def kick(v=1): t = T(.22); return np.sin(2 * np.pi * (46 * t + 9 * (1 - np.exp(-t * 32)) * .55)) * np.exp(-t * 14) * v * 1.2 + noise(len(t), 1500, 6000, 1) * np.exp(-t * 300) * .4
def snare(v=1): t = T(.2); return (noise(len(t), 900, 7500, 2) * np.exp(-t * 20) * .9 + np.sin(2 * np.pi * 190 * t) * np.exp(-t * 28) * .7) * v
def clap(v=1): t = T(.18); return noise(len(t), 1100, 5000, 3) * (np.exp(-t * 26) + sum(np.exp(-np.abs(t - k * .011) * 500) for k in range(3))) * .45 * v
def hat(v=1, d=.035): t = T(.12); return noise(len(t), 5500, 8000, 4) * np.exp(-t / d) * .5 * v
def tom(f, v=1): t = T(.3); return np.sin(2 * np.pi * (f * t + f * .02 * (1 - np.exp(-t * 20)))) * np.exp(-t * 10) * v
class Song:
    def __init__(s, bpm, bars): s.q = 60 / bpm / 4; s.n = int(round(bars * 16 * s.q * RATE)); s.bus = {}; s.duck = np.ones(s.n); s.memo = {}
    def put(s, bus, step, y, v=1.):
        b = s.bus.setdefault(bus, np.zeros(s.n)); i = int(round(step * s.q * RATE)) % s.n; k = np.arange(i, i + len(y)) % s.n; np.add.at(b, k, y * v)
    def note(s, bus, step, name, steps, v=1., **kw): key = (name, steps, tuple(sorted(kw.items()))); s.memo.setdefault(key, None); y = s.memo[key] if s.memo[key] is not None else tone(hz(name), steps * s.q * .96, **kw); s.memo[key] = y; s.put(bus, step, y, v)
    def line(s, bus, start, text, unit=2, v=1., up=0, **kw): # "E5 - G5 ." one word per unit of sixteenths
        w = text.split(); i = 0
        while i < len(w):
            if w[i] in '-.': i += 1; continue
            j = i + 1
            while j < len(w) and w[j] == '-': j += 1
            n = w[i]; s.note(bus, start + i * unit, n[:-1] + str(int(n[-1]) + up), (j - i) * unit, v, **kw); i = j
    def drums(self, start, bars, **p): # x hit, o softer
        f = {'k': kick, 's': snare, 'c': clap, 'h': hat, 'o': lambda v: hat(v, .16)}
        for b in range(bars):
            for d, pat in p.items():
                pat = pat.replace(' ', '')
                for i, ch in enumerate(pat[(b * 16) % len(pat):][:16]):
                    if ch != '.':
                        st = start + b * 16 + i; self.put("dr", st, f[d](1. if ch == 'x' else .5))
                        if d == 'k': i0 = int(st * self.q * RATE) % self.n; L = int(.16 * RATE); k = np.arange(i0, i0 + L) % self.n; self.duck[k] = np.minimum(self.duck[k], .45 + .55 * np.arange(L) / L)
    def echo(s, bus, steps, g, rep=3): b = s.bus[bus]; o = b.copy(); d = int(steps * s.q * RATE); [o.__iadd__(np.roll(b, d * k) * g ** k) for k in range(1, rep + 1)]; s.bus[bus] = o
    def mix(s, level=9000, **g): y = sum(b * g.get(k, 1.) * (1 if k == 'dr' else s.duck) for k, b in s.bus.items()); f = np.fft.rfft(y); fr = np.fft.rfftfreq(len(y), 1 / RATE); f *= 1 / (1 + (55 / np.maximum(fr, 1)) ** 4); y = np.fft.irfft(f, len(y)); y *= level / np.sqrt((y ** 2).mean()); return np.tanh(y / 27000) * 27000
CH = {'m': (0, 3, 7), 'M': (0, 4, 7), 'm7': (0, 3, 7, 10), 'M7': (0, 4, 7, 11), '7': (0, 4, 7, 10), 'sus': (0, 5, 7), '9': (0, 4, 10, 14), 'm9': (0, 3, 10, 14)}
NM = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B']
def chord(name, octave, lo=None): # 'Em7' -> notes, folded so that they start above lo
    r = name[:2] if len(name) > 1 and name[1] in '#b' else name[0]; q = name[len(r):] or 'M'; b = N[r[0]] + (1 if '#' in r else -1 if 'b' in r else 0) + 12 * octave; o = []
    for i in CH[q]:
        n = b + i
        if lo is not None:
            while n - 12 >= lo: n -= 12
            while n < lo: n += 12
        o.append(n)
    return [NM[n % 12] + str(n // 12) for n in sorted(o)]
