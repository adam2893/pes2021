#!/usr/bin/env python3
"""Compares a picture we drew with a captured picture of the original (offline; both files stay in private-reference).

usage: ui_pixels.py <ours.png> <original.png> [--skip x0,y0,x1,y1 ...] [--map out.png]
Ours is reduced to the size of the original's window. Prints how far the pixels are apart (0..255, largest of the three
colours) and the 64 x 36 pixel tiles that differ most. --skip leaves out rectangles (in the original's pixels), --map
writes the difference as a picture. A report, not a test: the original smooths edges, we do not.
"""
import argparse

import numpy as np
from PIL import Image

p = argparse.ArgumentParser()
p.add_argument('ours')
p.add_argument('original')
p.add_argument('--skip', action='append', default=[])
p.add_argument('--map')
a = p.parse_args()
original = Image.open(a.original).convert('RGB')
ours = Image.open(a.ours).convert('RGB').resize(original.size, Image.BILINEAR)
d = np.abs(np.asarray(ours, int) - np.asarray(original, int)).max(axis=2)
used = np.ones(d.shape, bool)
for s in a.skip:
    x0, y0, x1, y1 = map(int, s.split(','))
    used[y0:y1, x0:x1] = False
v = d[used]
print('pixels %d: mean difference %.2f; within 2: %.2f %%, within 8: %.2f %%, over 32: %.2f %%' %
      (v.size, v.mean(), 100 * (v <= 2).mean(), 100 * (v <= 8).mean(), 100 * (v > 32).mean()))
tiles = [(np.where(used, d, 0)[y:y + 36, x:x + 64].mean(), x, y) for y in range(0, d.shape[0], 36) for x in range(0, d.shape[1], 64)]
print('largest tiles (mean, x, y):', ' '.join('%.1f@%d,%d' % t for t in sorted(tiles, reverse=True)[:8]))
if a.map:
    Image.fromarray(np.clip(np.where(used, d, 0) * 4, 0, 255).astype('uint8')).save(a.map)
