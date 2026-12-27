#!/usr/bin/env python3
"""Renders the opponents (tools/foes.c) into assets/foes/: one picture per opponent. Rows: body, 7 heads, 3 pairs of arms. Columns: left candles, right candles,
night, own glow (square root of the light), coverage. Only needed after a change to foes.c or scene.c: foes.py [quality 1 = normal] [names...]"""
import os, re, subprocess, sys, tempfile
import numpy as np
from PIL import Image
from concurrent.futures import ThreadPoolExecutor
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); O = f'{R}/assets/foes'; os.makedirs(O, exist_ok=True)
NAMES = re.findall(r'"(\w+)"', re.search(r'FNAME\[\] = \{([^}]*)\}', open(f'{R}/tools/foes.c').read())[1]); FRAMES = [(2, 0)] + [(4, i) for i in range(7)] + [(8, i) for i in range(3)]; W, H = 176, 152
def clean(a): # specks left by the random sampling: a pixel is never much brighter than its second brightest neighbour of the same layer
    k = a[..., 12:13]; g = a[..., :12]; n = [np.where(np.roll(k, (i, j), (0, 1)) > .3, np.roll(g, (i, j), (0, 1)), 0) for i in (-1, 0, 1) for j in (-1, 0, 1) if i or j]; m = np.sort(np.stack(n), 0)[-3]; o = g.copy(); o[..., :9] = np.minimum(g, m * 1.12 + .004)[..., :9]; return o
if __name__ == '__main__':
    q = float(sys.argv[1]) if len(sys.argv) > 1 else 1; names = sys.argv[2:] or NAMES
    with tempfile.TemporaryDirectory() as t, ThreadPoolExecutor(3) as ex:
        subprocess.run(['gcc', '-O3', '-march=native', '-ffast-math', '-fopenmp', '-w', '-o', f'{t}/scene', f'{R}/tools/scene.c', '-lm'], check=True)
        def one(n, f):
            l, p = f; spp = int({2: 72, 4: 120, 8: 90}[l] * q); o = f'{t}/{n}{l}{p}'; e = subprocess.run(['nice', f'{t}/scene', f'foe:{n}:{l}:{p}', str(spp), o], check=True, capture_output=True, text=True, env=os.environ | {'OMP_NUM_THREADS': '3'}).stdout; a = np.fromfile(o, '<f4').reshape(H, W, 13); os.remove(o); return a, e.split()
        for n in names:
            rs = list(ex.map(lambda f: one(n, f), FRAMES)); rows = []
            for a, _ in rs: g = np.sqrt(np.clip(clean(a) / 2.5, 0, 1)); g[a[..., 12] == 0] = 0; rows.append(np.concatenate([g[..., k * 3:k * 3 + 3] for k in range(4)] + [np.repeat(a[..., 12:13], 3, -1)], 1))
            Image.fromarray((np.concatenate(rows) * 255 + .5).astype('u1')).save(f'{O}/{n}.png', optimize=True); open(f'{O}/{n}.txt', 'w').write('\n'.join(' '.join(e) for (a, e), f in zip(rs, FRAMES) if f[0] == 4) + '\n'); print(n, flush=True)
