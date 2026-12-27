#!/usr/bin/env python3
"""video.py OUT.mp4: films the PC build playing a few fights (host/build/host video), with the game's own sounds and music. Needs ffmpeg."""
import os, re, subprocess, sys, tempfile
import numpy as np
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0, R + '/tools'); from synth import STEP, IDX
out = os.path.abspath(sys.argv[1]); tmp = tempfile.mkdtemp(); os.chdir(R); MIX, SFX_RATE, MUS_RATE = 32768, 22050, 16384

# picture: both screens side by side, the top one (the opponent) larger
vf = ('[0:v]split[a][b];[a]crop=256:192:0:0,scale=1024:768:flags=neighbor[t];[b]crop=256:192:0:192,scale=768:576:flags=neighbor[u];'
      'color=0x0b090d:s=1920x1080:r=60[c];[c][t]overlay=48:156:shortest=1[d];[d][u]overlay=1104:252:shortest=1,format=yuv420p')
game = subprocess.Popen(['host/build/host', 'video', tmp + '/log'], stdout=subprocess.PIPE)
subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', '256x384', '-r', '60', '-i', '-', '-filter_complex', vf, '-c:v', 'libx264', '-preset', 'veryfast', '-crf', '18', '-threads', '8', tmp + '/v.mp4'], stdin=game.stdout, check=True)
if game.wait(): sys.exit('the game stopped')
frames = int(subprocess.run(['ffprobe', '-v', 'error', '-select_streams', 'v', '-show_entries', 'stream=nb_frames', '-of', 'csv=p=0', tmp + '/v.mp4'], capture_output=True, text=True).stdout)

# sound: the same samples, speeds and volumes as source/main.c, mixed the way the console does it
def decode(name):
    b = open(f'gen/{name}.bin', 'rb').read(); b = b[:len(b) & ~3]; p, i = int.from_bytes(b[:2], 'little', signed=True), b[2]; o = []
    for x in b[4:]:
        for n in (x & 15, x >> 4):
            st = STEP[i]; d = (st >> 3) + (st if n & 4 else 0) + (st >> 1 if n & 2 else 0) + (st >> 2 if n & 1 else 0)
            p = max(-32767, p - d) if n & 8 else min(32767, p + d); i = min(88, max(0, i + IDX[n & 7])); o.append(p)
    return np.array(o, float) / 32768

order = [m.lower() for m in re.findall(r'SFX_(\w+)', re.search(r'enum \{ SFX_.*?SFX_COUNT', open('gen/assets.h').read())[0])]; music = ['table', 'shop', 'boss']
total = int(frames / 60 * MIX); mix = np.zeros(total); bank = {}
def get(n):
    if n not in bank: bank[n] = decode(n)
    return bank[n]
ev = [l.split() for l in open(tmp + '/log')]; playing = []; last = None
for k, f, i, p in ev:
    t = int(int(f) / 60 * MIX); i, p = int(i), int(p)
    if k == 's':
        d = get('sfx_' + order[i]); x = (np.arange(int(len(d) / (SFX_RATE * p / 100) * MIX)) * SFX_RATE * p / 100 / MIX).astype(int); x = d[x[x < len(d)]][:max(0, total - t)]; mix[t:t + len(x)] += x
    elif last is None or last[1:] != (i, p): last = (t, i, p); playing.append(last)
pos = 0.
for n, (t, i, p) in enumerate(playing):
    end = playing[n + 1][0] if n + 1 < len(playing) else total; d = get('mus_' + music[i])
    if n == 0 or playing[n - 1][1] != i: pos = 0.
    x = pos + np.arange(end - t) * MUS_RATE * p / 100 / MIX; mix[t:end] += d[x.astype(int) % len(d)] * 105 / 127; pos = x[-1] + 1 if len(x) else pos
print('sounds', sum(e[0] == 's' for e in ev), 'music changes', len(playing), 'loudest %.2f' % np.abs(mix).max(), 'rms %.3f' % np.sqrt((mix ** 2).mean()), 'over %.4f%%' % (100 * (np.abs(mix) * .5 > 1).mean()))
fade = np.minimum(1, (total - np.arange(total)) / MIX / 1.5); (np.clip(mix * .5, -1, 1) * fade * 32767).astype('<i2').tofile(tmp + '/a.raw')
subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', tmp + '/v.mp4', '-f', 's16le', '-ar', str(MIX), '-ac', '1', '-i', tmp + '/a.raw', '-c:v', 'copy', '-c:a', 'aac', '-b:a', '160k', '-ar', '48000', '-ac', '2', '-shortest', '-movflags', '+faststart', out], check=True)
for f in os.listdir(tmp): os.remove(f'{tmp}/{f}')
os.rmdir(tmp); print(out, frames / 60, 's')
