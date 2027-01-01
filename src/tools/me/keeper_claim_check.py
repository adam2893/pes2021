#!/usr/bin/env python3
"""Whether a goalkeeper goes for the ball himself, against the original's function, with made-up situations inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: keeper_claim_check.py <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
keeper_claim.h, claims_ball against 0x1404FC4D0.
"""
from __future__ import annotations

import collections
import random
import struct
import sys

from command_check import MatchFrames, compare, into_a_frame
from save_judge_check import Judge

CLAIMS = 0x1404FC4D0
GIVEN = '<13i'


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen, pick = Judge(m, r), [], collections.Counter(), r.choice
    side, put = m.synthetic('side', 28000), k.bodies.put
    m.define(side, bytes(28000), 'made up', 'made up')
    put(side + 27976, '2Q', k.bodies.shared, k.squad[0])
    m.mu.ctl_flush_tb()
    data, state, squad, claims = k.data(0), k.table(6600, 0), k.squad[0], 0
    for _ in range(int(count)):
        flip = lambda p: int(r.random() < p)
        if flip(0.3): claims = flip(0.7)
        phase, first, there, has, owner = pick((1,) * 12 + (0, 2)), pick((0, 3, 7, 7, 9, 255)), pick((0, 0, 4, 255)), flip(0.4), pick((0, 0, 5, 13, 255))
        work, weighed = pick((*range(0, 90), 2, 3, 4, 5, 18, 20, 21, 22, 24, 52, 62, 62, 77, 77, 77)), flip(0.15)
        action, clip, played, touch = pick((2, 2, 3, 3, 8, 10, 54, 65, 56, 57, 58, 59, 60, 61, 69, r.randrange(0, 92))), pick((1845, 1889, 1897, 1910, 4212, r.randrange(1880, 1940), r.randrange(1, 4390))), r.randrange(0, 40), pick((0, r.randrange(0, 40)))
        put(squad + 1767, 'B', claims), put(k.info + 4460, 'i', phase), put(squad + 120, 'i', first), put(k.lists + 149568, 'i', there), put(k.lists + 149746, 'B', there != 0), put(squad + 597, 'B', has), put(k.lists + 155676, 'i', owner)
        put(data + 1488, 'i', work), put(k.minds[0] + 5019, 'B', weighed), put(state + 1, 'B', action), put(state + 24, 'H', clip), put(state + 26, '2h', played, touch)
        done = m.call(CLAIMS, side)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        now = m.read(squad + 1767, 1)[0]
        frames.append((struct.pack(GIVEN, claims, 0, phase, first, there, has, owner, work, weighed, action, clip, played, touch), struct.pack('<i', now)))
        seen['goes on' if claims and now else 'begins' if now else 'gives up' if claims else 'stays'] += 1
        claims = now
    print(dict(seen))
    return compare(library, 'keeper_claim', [frames], GIVEN, '<i', store, [])


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
