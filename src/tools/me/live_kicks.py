#!/usr/bin/env python3
"""The user's kicks in a live recording: the port starts a few frames before the kick's action begins, plays the ball itself, and the ball's velocity right after the touch is compared (docs/me/slice-c.md, "Beside the running original").
The receiver is the original's (its choice is slice D).

usage: live_kicks.py <library> <frames before> <folder>/*[0-9].gz        cuts of live_cuts.py"""
import contextlib
import gzip
import io
import math
import os
import re
import struct
import sys

sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'oracle')]
import contact_follow as c  # noqa: E402

KICKS, RATE, NEAR = (8, 9, 10), 54, 0.05
BALL = re.compile(r'^ *(\d+) ball off +[\d.]+ cm, original ([-\d.]+) ([-\d.]+) ([-\d.]+) at [\d.]+ m/s, port ([-\d.]+) ([-\d.]+) ([-\d.]+)', re.M)


def main(library: str, before: str, *paths: str) -> int:
    seen, good = set(), 0
    for path in paths:
        raw, name = gzip.open(path).read(), os.path.basename(path)[:-3]
        count, first, man = len(raw) // c.RECORD, int(name.split('_')[0]), name.split('_')[1]
        action = [raw[c.RECORD * i + sum(c.MATCH.values()) + 2761] for i in range(count)]
        touched = [struct.unpack_from('<i', raw, c.RECORD * i + 4)[0] for i in range(count)]
        for i in range(1, count - 1):
            if action[i] not in KICKS or action[i - 1] == action[i] or (first + i, man) in seen: continue
            touch = next((k for k in range(i, count - 2) if touched[k + 1] != touched[k] and action[k] == action[i]), None)
            if touch is None: continue
            start, out = max(i - int(before), 0), io.StringIO()
            if start < i: seen.add((first + i, man))
            with contextlib.redirect_stdout(out): c.compare(library, path, 'heard', 'ball=own', 'receiver=given', f'from={start}', f'frames={touch - start + 2}')
            rows = [tuple(map(float, r)) for r in BALL.findall(out.getvalue())]
            if len(rows) < 2: print(f'{name} frame {i}: nothing followed: {out.getvalue()[-160:]}'); continue
            theirs, ours = ([RATE * (rows[-1][at + k] - rows[-2][at + k]) for k in range(3)] for at in (1, 4))
            apart, turned = math.dist(theirs, ours), (math.degrees(math.atan2(ours[0], ours[2]) - math.atan2(theirs[0], theirs[2])) + 180) % 360 - 180
            good += apart < NEAR
            print(f'{name} frame {i}, touch {touch - i} later: original {math.hypot(*theirs):.1f} m/s, port {math.hypot(*ours):.1f}, turned {turned:.1f} degrees, {apart:.2f} m/s apart')
    print(good, 'of', len(seen), 'within 5 cm/s')
    return 0


if __name__ == '__main__':
    if len(sys.argv) < 4: sys.exit(__doc__)
    sys.exit(main(*sys.argv[1:]))
