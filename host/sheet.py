"""Puts pictures next to each other: sheet.py out.png columns scale files..."""
import sys
from PIL import Image
o, c, k, f = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), sys.argv[4:]; W, H = 256 * k + 8, 392 * k + 8
s = Image.new('RGB', (W * c - 8, H * ((len(f) + c - 1) // c) - 8), (16, 14, 20))
for i, n in enumerate(f): im = Image.open(n); s.paste(im.resize((im.width * k, im.height * k), 0), (i % c * W, i // c * H))
s.save(o)
