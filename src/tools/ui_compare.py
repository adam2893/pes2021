#!/usr/bin/env python3
"""Compares the draws of a screen we built with a capture of the original (offline; both files stay in private-reference).

usage: ui_compare.py <ours.jsonl (ui_screen --jsonl)> <capture.jsonl> [--limit PX] [--all] [--group]
Every visible quadrilateral of the capture is paired with ours of the same kind: letters with letters in reading order,
pictures and plates by the nearest corners. Masks around nothing visible do not count. Nothing else is dropped silently: what has no partner on either side is listed.
Reported per part: largest distance of a corner in pixels, largest difference of the texture rectangle in texels,
largest difference of a colour factor in steps of 1/127. Exit 0 = every corner within the limit (1 pixel) and no
quadrilateral without a partner.
"""
import collections
import json
import math
import sys


def quads(vertices, strip):
    """corner lists of the quadrilaterals in a draw"""
    n = 4 if strip else 6
    for i in range(0, len(vertices) - n + 1, n):
        seen = []
        for v in vertices[i:i + n]:
            if v[:4] not in seen:
                seen.append(v[:4])
        yield sorted(seen, key=lambda c: [math.floor(c[0] + 0.27), math.floor(c[1] + 0.27), c[2:]]), vertices[i][4:8]   # corners that are equal but for the last digits; hardly any lies at .73


def visible(q, colour, mul):
    if colour[3] * mul[3] <= 0:
        return False
    xs, ys = [c[0] for c in q], [c[1] for c in q]
    return max(xs) > 0 and max(ys) > 0 and min(xs) < 1920 and min(ys) < 1080 and max(xs) > min(xs) and max(ys) > min(ys)


def load_capture(path):
    rows = [json.loads(line) for line in open(path)]
    out, i = [], 0
    while i < len(rows):
        d = rows[i]
        mask = d['st'] is not None and d['st'][0] == 'NOT_EQUAL'
        if d['wm'] == 0 and not mask:       # clears the mask: nothing to see
            i += 1
            continue
        letters = d['ps'] == 'text'
        done = 0
        while True:                          # a text is drawn letter by letter from one growing vertex buffer
            v = rows[i]['v'][done:]
            if rows[i]['top'] == 'TRIANGLELIST' and len(rows[i]['ix']) != len(rows[i]['v']):   # corners shared by triangles
                v = [rows[i]['v'][k] for k in rows[i]['ix']]
            for q, c in quads(v, rows[i]['top'] == 'TRIANGLESTRIP'):
                if mask or visible(q, c, rows[i]['mul']):
                    out.append({'kind': 'mask' if mask else 'letter' if letters else 'picture', 'q': q, 'mul': rows[i]['mul'], 'add': rows[i]['add'],
                                'c': c, 'tex': d['tex'], 'name': '#%d' % rows[i]['n'], 'inside': d['st'] is not None and not mask})
            done = len(rows[i]['v'])
            if letters and i + 1 < len(rows) and rows[i + 1]['ps'] == 'text' and len(rows[i + 1]['v']) == done + 4 and rows[i + 1]['v'][:4] == d['v'][:4]:
                i += 1
                continue
            break
        i += 1
    return out


def load_ours(path):
    out = []
    for line in open(path):
        d = json.loads(line)
        if d['mask'] == 'close':
            continue
        letters = d['tex'] and d['tex'][2] == 'letter'
        for q, c in quads(d['v'], False):
            if d['mask'] == 'open' or visible(q, c, d['mul']):
                out.append({'kind': 'mask' if d['mask'] == 'open' else 'letter' if letters else 'picture', 'q': q, 'mul': d['mul'], 'add': d['add'],
                            'c': c, 'tex': d['tex'], 'name': d['node'], 'inside': d['mask'] == 'inside'})
    return out


def used_masks(items):
    """leaves out masks around nothing visible (parts of the screen that are off the picture)"""
    return [o for i, o in enumerate(items) if o['kind'] != 'mask' or (i + 1 < len(items) and items[i + 1]['inside'])]


def distance(a, b):
    if len(a['q']) != len(b['q']):
        return 1e9
    return max(max(abs(p[0] - r[0]), abs(p[1] - r[1])) for p, r in zip(a['q'], b['q']))


def same_texture(a, b):
    plain = lambda t: [0, 0] if not t or t[:2] == [4, 4] else t[:2]      # one colour is drawn with a white picture of 4 x 4
    return a['kind'] != 'picture' or plain(a['tex']) == plain(b['tex'])


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    limit = float(sys.argv[sys.argv.index('--limit') + 1]) if '--limit' in sys.argv else 1.0
    if '--limit' in sys.argv:
        args.remove(sys.argv[sys.argv.index('--limit') + 1])
    ours, theirs = used_masks(load_ours(args[0])), used_masks(load_capture(args[1]))
    free = collections.defaultdict(list)
    for o in ours:
        free[o['kind']].append(o)
    parts, alone, order = collections.OrderedDict(), [], []
    for t in theirs:
        best = min((o for o in free[t['kind']] if same_texture(o, t)), key=lambda o: distance(o, t), default=None)
        if best is None or distance(best, t) > 20:
            alone.append(t)
            continue
        free[t['kind']].remove(best)
        order.append(ours.index(best))
        r = parts.setdefault(best['name'], dict(n=0, px=0.0, uv=0.0, tone=0.0, inside=0))
        r['n'] += 1
        r['px'] = max(r['px'], distance(best, t))
        if t['kind'] == 'picture' and t['tex']:
            w, h = t['tex'][:2]
            r['uv'] = max(r['uv'], max(max(abs(p[2] - s[2]) * w, abs(p[3] - s[3]) * h) for p, s in zip(best['q'], t['q'])))
        if t['kind'] != 'mask':
            r['tone'] = max(r['tone'], max(abs(x - y) * 127 for x, y in zip(best['mul'] + best['add'], t['mul'] + t['add'])),
                            max(abs(x - y) for x, y in zip(best['c'], t['c'])) / 255 * 127)
        r['inside'] += best['inside'] != t['inside']
    print('%-86s %5s %7s %7s %6s' % ('part', 'quads', 'pixels', 'texels', 'tone'))
    for k, r in parts.items():
        if '--all' in sys.argv or r['px'] > 0.05 or r['uv'] > 0.05 or r['tone'] > 0.5 or r['inside']:
            print('%-86s %5d %7.2f %7.2f %6.1f%s' % (k[-86:], r['n'], r['px'], r['uv'], r['tone'], '  mask differs' if r['inside'] else ''))
    rest = [o for v in free.values() for o in v]
    groups = collections.OrderedDict()
    for side, items in (('only in the capture', alone), ('only in ours', rest)):
        for o in items:
            key = (side, o['kind'], str((o['tex'] or ['-', '-'])[2:])[:60] if side.endswith('capture') and o['kind'] == 'picture' else o['name'] if side.endswith('ours') else '')
            g = groups.setdefault(key, [0, [1e9, 1e9, -1e9, -1e9]])
            g[0] += 1
            for c in o['q']:
                g[1] = [min(g[1][0], c[0]), min(g[1][1], c[1]), max(g[1][2], c[0]), max(g[1][3], c[1])]
    for (side, kind, name), (n, box) in groups.items():
        print('%s: %d %s %s in %s' % (side, n, kind, name, ' '.join('%.0f' % b for b in box)))
    worst = max((r['px'] for r in parts.values()), default=0)
    swaps = sum(a > b for a, b in zip(order, order[1:]))
    good = not alone and not rest and worst <= limit
    print('paired %d of %d in the capture (ours %d); largest distance %.2f px; drawn in another order at %d places: %s' %
          (len(theirs) - len(alone), len(theirs), len(ours), worst, swaps, 'ok' if good else 'DIFFERENT'))
    return 0 if good else 1


if __name__ == '__main__':
    sys.exit(main())
