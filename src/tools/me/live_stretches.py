#!/usr/bin/env python3
"""How long the user's man of the port does what the original's did, from many starting points of a live recording (docs/me/slice-c.md, "Beside the running original").

usage: live_stretches.py <library> <every> <folder>/*[0-9].gz        cuts of live_cuts.py; a start every so many frames
A stretch ends where the original leads him by itself (to a free ball, or as a goalkeeper: slice D), after 70 frames, or with the cut. It begins only after ten frames of moving or watching: of an action of his own no more than the step is recorded.
Printed: every frame in which something is different first, then the quarters."""
import collections
import contextlib
import gzip
import io
import os
import re
import statistics
import struct
import sys

sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'oracle')]
import contact_follow as c  # noqa: E402

LONGEST, SHORTEST, FAR, BEFORE = 70, 15, 5.0, 10
MOVES, TOLD, FREE_BALL = (2, 3), 22 * 32 + 13 * 12, 5
ROW = re.compile(r'^ *(\d+) p(\d+) +off +([\d.]+) cm +([\d.]+) deg.*?original +(\d+/ *\d+) +(\S+).*?\| port +(\d+/ *\d+) +(\S+)', re.M)


def scene(path: str) -> tuple[list[int], list[bool]]:
    """His action in every frame of a cut, and whether the original leads him there by itself."""
    raw, told, man = gzip.open(path).read(), gzip.open(path[:-3] + '.told.gz').read(), int(os.path.basename(path).split('_')[1])
    count, action = len(raw) // c.RECORD, sum(c.MATCH.values()) + sum(size for name, size in c.HIS.items() if list(c.HIS).index(name) < list(c.HIS).index('state')) + 1
    doing = [raw[c.RECORD * i + action] for i in range(count)]
    work = lambda i: struct.unpack_from('<i', told, TOLD * min(i + 1, count - 1) + 32 * man)[0]
    return doing, [doing[i] in MOVES and (man in (0, 11) or work(i) == FREE_BALL) for i in range(count)]


def follow(library: str, path: str, start: int, frames: int) -> list[tuple]:
    out = io.StringIO()
    with contextlib.redirect_stdout(out): c.compare(library, path, 'heard', f'from={start}', f'frames={frames}')
    rows = ROW.findall(out.getvalue())
    if not rows: sys.exit(f'{path} from {start}: nothing followed: {out.getvalue()[-200:]}')
    return [r for r in rows if r[1] == rows[0][1]]


def main(library: str, every: str, *paths: str) -> int:
    same, near, length, first = [], [], [], collections.defaultdict(list)
    for path in paths:
        doing, led = scene(path)
        last, count, name = None, len(doing), os.path.basename(path)[:-3]
        for start in range(1, count - SHORTEST):
            if doing[start] not in MOVES or last is not None and start - last < int(every) or any(doing[k] not in MOVES for k in range(max(0, start - BEFORE), start)): continue
            until = next((k for k in range(start, count) if led[k]), count)
            if until - start < SHORTEST: continue
            last = start
            rows = follow(library, path, start, min(LONGEST, until - start))
            other, off = (next((k for k, r in enumerate(rows) if test(r)), None) for test in (lambda r: r[5] != r[7], lambda r: float(r[2]) > FAR))
            same.append(len(rows) if other is None else other), near.append(len(rows) if off is None else off), length.append(len(rows))
            if other is not None: first[name, start + other].append((other, *(map(float, rows[other - 1][2:4]) if other else (0.0, 0.0)), start, *rows[other][4:]))
    for (name, at), found in sorted(first.items()):
        frames, cm, degrees, start, *acts = min(found, key=lambda x: (x[1] > 2, -x[0]))
        print(f'{name} frame {at}: {len(found)} starts; from {start} after {frames} frames, {cm} cm {degrees} deg off before; original {acts[0]} {acts[1]} port {acts[2]} {acts[3]}')
    quarters = lambda v: [round(x) for x in statistics.quantiles(v, n=4)]
    print(len(length), 'starts; same movements', quarters(same), 'within 5 cm', quarters(near), 'of', quarters(length), '; to the end', sum(a == b for a, b in zip(same, length)), 'and', sum(a == b for a, b in zip(near, length)))
    return 0


if __name__ == '__main__':
    if len(sys.argv) < 4: sys.exit(__doc__)
    sys.exit(main(*sys.argv[1:]))
