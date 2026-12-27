"""The music (a crooked little waltz in D minor, its boss version, and a quiet one for the shop) and the sounds of the opponents. All made here, with synth.py."""
import numpy as np
from synth import *
import synth
E_ = lambda t, d: np.exp(-t / d)
def box(f, d=1.6, bad=0): # music box: a struck metal tongue, slightly out of tune
    t = T(d); f *= 1 + bad * .004; return (np.sin(2 * np.pi * f * t) * E_(t, .55) + .35 * np.sin(2 * np.pi * f * 2.76 * t) * E_(t, .12) + .16 * np.sin(2 * np.pi * f * 5.4 * t) * E_(t, .04) + .3 * np.sin(2 * np.pi * f * 1.004 * t) * E_(t, .7)) * np.minimum(1, (d - t) * 20)
def bass(f, d=.7): # plucked double bass
    t = T(d); y = sum(np.sin(2 * np.pi * f * k * t * (1 + .0006 * k)) * E_(t, .42 / k ** .7) / k ** 1.1 for k in range(1, 9)); return (y + noise(len(t), 200, 1800, 11) * E_(t, .012) * .7) * np.minimum(1, t * 300) * np.minimum(1, (d - t) * 25)
def bowed(f, d, dark=700): # a low string section that swells
    t = T(d); y = np.zeros(len(t))
    for c in (-11, -3, 6, 12):
        ph = 2 * np.pi * f * 2 ** (c / 1200) * (t + .0009 * np.sin(2 * np.pi * (4.6 + c * .03) * t)); y += sum(np.sin(k * ph + c * k) / k / (1 + (k * f / dark) ** 3) for k in range(1, int(min(16, 6500 / f)) + 1))
    return y * np.minimum(1, t / (d * .3)) * np.minimum(1, (d - t) / (d * .25)) * .5
def voices(f, d): # a far choir singing "oo"
    t = T(d); y = np.zeros(len(t))
    for c in (-14, -5, 4, 13): ph = 2 * np.pi * f * 2 ** (c / 1200) * (t + .0016 * np.sin(2 * np.pi * (5.1 + c * .05) * t + c)); y += sum(np.sin(k * ph) * (1 / (1 + ((k * f - 420) / 260) ** 2) + .35 / (1 + ((k * f - 900) / 200) ** 2)) for k in range(1, int(min(14, 3000 / f)) + 1))
    return (y + noise(len(t), 500, 2500, 9) * .12) * np.sin(np.pi * np.minimum(1, t / d)) ** .7 * .5
def drum(v=1, f=48): t = T(.8); return (np.sin(2 * np.pi * (f * t + f * .045 * (1 - np.exp(-t * 22)))) * E_(t, .2) * 1.3 + noise(len(t), 80, 700, 6) * E_(t, .03) * .5) * v
def tick(v=1, hi=1): t = T(.07); return (np.sin(2 * np.pi * 2300 * hi * t) * E_(t, .008) + noise(len(t), 2500, 7000, 5) * E_(t, .005) * .6) * v
def creak(d=.8, seed=3): t = T(d); r = np.random.RandomState(seed); ph = np.cumsum(38 + 30 * np.sin(2 * np.pi * t / d * .8) + 6 * np.interp(t, np.linspace(0, d, 9), r.normal(size=9))) / RATE; p = (ph % 1 < .08).astype(float); y = np.convolve(p, np.sin(2 * np.pi * 620 * T(.02)) * E_(T(.02), .004) + np.sin(2 * np.pi * 1130 * T(.02)) * E_(T(.02), .003) * .6)[:len(t)]; return y * np.sin(np.pi * t / d) * .5
def tune(s, bus, start, text, unit, v, f): # one word per unit; "-" holds, "." rests
    for i, n in enumerate(text.split()):
        if n not in '-.': s.put(bus, start + i * unit, f(hz(n)), v)
def room(s, bus, g=.35): # a stone cellar
    b = s.bus[bus]; r = np.random.RandomState(4); o = b.copy()
    for k in range(22): d = int((.025 + .07 * k * (1 + .2 * r.rand())) * RATE); o += np.roll(b, d) * g * .87 ** k * (1 if r.rand() < .5 else -1) * .6
    s.bus[bus] = o
# waltz: 12 steps are one bar of three beats. Song counts bars of 16 steps, so 48 steps = 3 of its bars = 4 bars of the waltz
MEL = "D5 - F5 - E5 -  A4 - - - . .  Bb4 - D5 - C#5 -  A4 - - - . .  G4 - Bb4 - A4 -  F4 - - - E4 -  F4 - G4 - E4 -  D4 - - - . ."
ME2 = "A5 - - - G5 F5  E5 - C#5 - A4 -  Bb4 - - - A4 G4  A4 - - - . .  D5 - Eb5 - D5 -  C5 - Bb4 - A4 -  G4 - E4 - C#4 -  D4 - - - . ."
CH1 = [('D2', 'A3', 'D4', 'F4'), ('A1', 'A3', 'C#4', 'G4'), ('G1', 'Bb3', 'D4', 'G4'), ('A1', 'A3', 'C#4', 'E4'), ('G1', 'Bb3', 'D4', 'G4'), ('D2', 'A3', 'D4', 'F4'), ('A1', 'G3', 'C#4', 'E4'), ('D2', 'A3', 'D4', 'F4')]
CH2 = [('F1', 'A3', 'C4', 'F4'), ('A1', 'G3', 'C#4', 'E4'), ('G1', 'Bb3', 'D4', 'G4'), ('D2', 'A3', 'D4', 'F4'), ('Eb2', 'Bb3', 'Eb4', 'G4'), ('F1', 'A3', 'C4', 'F4'), ('A1', 'G3', 'Bb3', 'E4'), ('D2', 'A3', 'D4', 'F4')]
def waltz(s, start, chords, v=1, oom=1):
    for b, c in enumerate(chords):
        s.put('ba', start + b * 12, bass(hz(c[0])), v)
        for q in (4, 8):
            for n in c[1:]: s.put('ac', start + b * 12 + q, tone(hz(n), .16, 'saw', cut=(1300, 700, .08), det=(-7, 7), a=.012, r=.06), .34 * oom)
def table():
    s = Song(92, 18) # 18 * 16 = 288 steps = 24 bars of the waltz, 47 s
    r = np.random.RandomState(5); mb = lambda f: box(f, 1.7, r.normal())
    waltz(s, 0, CH1); waltz(s, 96, CH2); waltz(s, 192, CH1, .9, .6)
    tune(s, 'mb', 0, MEL, 2, .8, mb); tune(s, 'mb', 96, ME2, 2, .75, mb)
    for b, c in enumerate(CH1): s.put('st', 192 + b * 12, bowed(hz(c[2]) / 2, 12 * s.q * 1.15), .55)
    for i, n in enumerate("D5 A4 Bb4 A4 G4 F4 E4 D4".split()): s.put('vo', 192 + i * 12, voices(hz(n), 12 * s.q * 1.2), .8)
    for i in range(24): s.put('tk', i * 12, tick(.5)); s.put('tk', i * 12 + 6, tick(.3, .8))
    for i in (0, 48, 96, 144, 192, 240): s.put('dr2', i, drum(.7)); s.put('dr2', i + 44, drum(.35, 60))
    s.put('cr', 88, creak(.9, 3), .5); s.put('cr', 180, creak(.7, 8), .4); s.put('cr', 268, creak(1., 12), .5)
    for b, g in (('mb', .5), ('vo', .5), ('tk', .3), ('cr', .5), ('ac', .3)): room(s, b, g)
    return s.mix(6800, ba=.95, ac=.55, mb=.55, st=.5, vo=.34, tk=.35, dr2=.8, cr=.4)
def boss():
    s = Song(126, 12); r = np.random.RandomState(6) # 192 steps = 16 bars of the waltz, 23 s
    C = [CH1[0], CH1[0], CH1[2], CH1[3], CH2[4], CH1[5], CH1[6], CH1[7]] * 2
    for b, c in enumerate(C):
        for i in range(6): s.put('os', b * 12 + i * 2, tone(hz(c[0]) * (2 if i % 3 else 1), .13, 'saw', cut=(1500, 420, .05), det=(-9, 8), a=.004, r=.03), .9 if i % 3 == 0 else .55)
        s.put('dr2', b * 12, drum(1.2, 44)); s.put('dr2', b * 12 + 8, drum(.7, 58)); s.put('dr2', b * 12 + 4, drum(.45, 66))
        if b % 2: s.put('dr2', b * 12 + 10, drum(.8, 52))
        s.put('st', b * 12, bowed(hz(c[1]) / 2, 12 * s.q * 1.1, 1100), .7); s.put('st', b * 12, bowed(hz(c[3]) / 2, 12 * s.q * 1.1, 1100), .5)
        for i in range(6): s.put('tk', b * 12 + i * 2, tick(.6 if i % 2 == 0 else .35, 1.1))
    tune(s, 'mb', 0, MEL, 2, .7, lambda f: box(f, 1.1, r.normal())); tune(s, 'br', 96, MEL, 2, .8, lambda f: tone(f / 2, .30, 'saw', cut=(2400, 700, .12), det=(-10, 0, 10), a=.015, r=.08))
    for i, n in enumerate("D5 D5 Bb4 A4 Bb4 A4 G4 F4".split()): s.put('vo', 96 + i * 12, voices(hz(n), 12 * s.q * 1.25), 1)
    for b, g in (('mb', .4), ('vo', .5), ('br', .4), ('dr2', .25)): room(s, b, g)
    return s.mix(8200, os=.6, dr2=.95, st=.45, tk=.3, mb=.5, br=.6, vo=.5)
def shop():
    s = Song(84, 12); r = np.random.RandomState(7) # 192 steps = 16 bars, 34 s: the same waltz in a warmer key
    C = [('F2', 'A3', 'C4', 'E4'), ('D2', 'A3', 'C4', 'F4'), ('G1', 'Bb3', 'D4', 'F4'), ('C2', 'G3', 'Bb3', 'E4'), ('F2', 'A3', 'C4', 'E4'), ('Bb1', 'Bb3', 'D4', 'F4'), ('C2', 'G3', 'Bb3', 'E4'), ('F2', 'A3', 'C4', 'F4')] * 2
    waltz(s, 0, C, .8, .7); tune(s, 'mb', 0, "C5 - . - A4 -  F4 - - - . .  D5 - . - Bb4 -  G4 - - - . .  E5 - . - C5 -  D5 - - - . .  Bb4 - G4 - E4 -  F4 - - - . .", 2, .6, lambda f: box(f, 1.8, r.normal() * .5))
    tune(s, 'mb', 96, "A5 - G5 - E5 -  F5 - - - D5 -  Bb4 - D5 - F5 -  E5 - - - . .  C5 - E5 - G5 -  F5 - - - D5 -  C5 - Bb4 - G4 -  F4 - - - . .", 2, .5, lambda f: box(f, 1.8, r.normal() * .5))
    for i in range(16): s.put('tk', i * 12 + 4, tick(.25)); s.put('tk', i * 12 + 8, tick(.25)); 
    for b, g in (('mb', .4), ('ac', .3)): room(s, b, g)
    return s.mix(6000, ba=.9, ac=.5, mb=.6, tk=.3)
MUSIC = dict(table=table, shop=shop, boss=boss)
def music(k): synth.rng = np.random.RandomState(7); return adpcm(MUSIC[k]())
EFFECTS = ['voice', 'slam', 'lean', 'hurt', 'burn', 'snuff']
def effect(k): # played 22050 times a second like the other sounds, made for 16384: a third higher
    sw = lambda t, a, b, q: np.sin(2 * np.pi * (b * t + (a - b) / q * (1 - np.exp(-t * q))))
    if k == 'voice': t = T(.11); ph = 2 * np.pi * (118 * t - 90 * t * t); y = sum(np.sin(n * ph) * (1 / (1 + ((n * 118 - 480) / 170) ** 2) + .7 / (1 + ((n * 118 - 1250) / 260) ** 2) + .1) for n in range(1, 24)) * np.sin(np.pi * t / .11) ** .6 * .35
    if k == 'slam': t = T(.75); y = np.tanh(sw(t, 150, 38, 18) * E_(t, .16) * 2.2 + noise(len(t), 90, 1500, 3) * E_(t, .035) * 1.6 + noise(len(t), 1500, 6000, 4) * E_(t, .05) * .25 + np.interp(t, [.05, .12, .3], [0, .2, 0]) * noise(len(t), 2500, 7000, 8) * .6)
    if k == 'lean': t = T(.8); y = creak(.8, 21) * 1.6 + noise(len(t), 200, 1400, 7) * np.sin(np.pi * t / .8) ** 2 * .45
    if k == 'hurt': t = T(.42); y = np.tanh((sum(np.sin(n * 2 * np.pi * (170 * t - 130 * t * t)) / n for n in range(1, 14)) * (1 + .5 * np.sin(2 * np.pi * 43 * t)) * 1.3 + noise(len(t), 400, 3500, 6) * .7) * E_(t, .14) * 1.5) * np.minimum(1, t * 90)
    if k == 'burn': t = T(1.5); r = np.random.RandomState(2); cr = np.zeros(len(t)); cr[r.randint(0, len(t), 90)] = r.uniform(.3, 1, 90); y = noise(len(t), 120, 1700, 9) * np.sin(np.pi * np.minimum(1, t / 1.5) ** .6) * .9 + np.convolve(cr, noise(200, 1500, 7000, 3) * E_(np.arange(200) / RATE, .003))[:len(t)] * .9
    if k == 'snuff': t = T(.45); y = noise(len(t), 900, 6500, 5) * np.minimum(1, t * 60) * E_(t, .07) * .9 + noise(len(t), 3500, 7500, 6) * E_(t, .16) * .25
    return adpcm(np.clip(y, -1.2, 1.2) * 22000 * np.minimum(1, (len(y) - np.arange(len(y))) / 200))
if __name__ == '__main__': # listen to them on the PC: sound.py FOLDER
    import sys, wave
    for k, f in MUSIC.items():
        y = f(); w = wave.open(f'{sys.argv[1]}/{k}.wav', 'wb'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE); w.writeframes(y.astype('<i2').tobytes()); w.close(); print(k, round(len(y) / RATE, 1), 's', len(y) // 2048, 'KB', 'peak', int(np.abs(y).max()), 'rms', int(np.sqrt((y ** 2).mean())))
