#!/usr/bin/env python3
"""Renders the backgrounds with tools/scene.c into assets/scenes/ (three light groups below each other, square root of the light).
Only needed after a change to scene.c: scenes.py [samples] [names...]"""
import os, subprocess, sys, tempfile
import numpy as np
from PIL import Image
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); O = f'{R}/assets/scenes'; os.makedirs(O, exist_ok=True)
spp = sys.argv[1] if len(sys.argv) > 1 else '110'; names = sys.argv[2:] or 'title den felt felt2 shop counter stone grave king queen jack'.split()
with tempfile.TemporaryDirectory() as t:
    subprocess.run(['gcc', '-O3', '-march=native', '-ffast-math', '-fopenmp', '-w', '-o', f'{t}/scene', f'{R}/tools/scene.c', '-lm'], check=True)
    for n in names:
        fl = subprocess.run(['nice', f'{t}/scene', n, spp, f'{t}/o'], check=True, capture_output=True, text=True, env=os.environ | {'OMP_NUM_THREADS': str(max(1, os.cpu_count() - 3))}).stdout
        a = np.fromfile(f'{t}/o', '<f4').reshape(3, 192, 256, 3)
        for g in a: # single bright specks left by the random sampling
            s = np.stack([np.roll(np.roll(g, i, 0), j, 1) for i in (-1, 0, 1) for j in (-1, 0, 1) if i or j]); m = np.sort(s, 0)[-2]; np.minimum(g, m * 1.15 + .01, out=g)
        Image.fromarray((np.sqrt(np.clip(a / 2.5, 0, 1)) * 255 + .5).astype('u1').reshape(576, 256, 3)).save(f'{O}/{n}.png', optimize=True); open(f'{O}/{n}.txt', 'w').write(fl); print(n, flush=True)
