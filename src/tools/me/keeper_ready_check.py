#!/usr/bin/env python3
"""A goalkeeper gets ready for a shot: what he decides on, against the original's function, with made-up situations inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: keeper_ready_check.py <library> <exe> <image> <ucrtbase.img> <count of situations> <seed> [<calls to write>]
keeper_ready.h: get_ready against 0x1409E6870. Each situation goes on for a few frames; what he remembers comes from the original before every frame.
"""
from __future__ import annotations

import collections
import random
import struct
import sys

from command_check import MatchFrames, compare, into_a_frame
from keeper_place_check import NO_PENALTY, POINTS, WORLD, Places
from match_frames import PLAYERS
from save_judge_check import BOARD

READY, WORK, REQUEST, GETS_READY = 0x1409E6870, 102776, 2164, 71
GIVEN = '<' + BOARD + f'{3 * POINTS}f' + 'if2i3f3ii3f'
OUT = '<2i3fi6f2i'


class Readies(Places):
    def around(self, at: tuple) -> tuple:   # a metre from there, to either side
        return at[0], 0.0, at[2] + self.r.choice((-1, 1))

    def thinks(self, s: dict, begun: bool) -> tuple[bytes, bytes, int]:
        m, put, whole, me = self.m, self.bodies.put, self.whole, s['me']
        players, path, _ = self.lay_out(s)
        put(self.circumstances + 56, 'Q', self.bodies.shared), put(self.lists + 149564, 'i', s['next'])
        asks, work = self.decided + REQUEST, m.pointer(PLAYERS + 8 * me) + WORK
        put(work + 8, 'i', begun and whole(work + 8)[0])
        put(asks + 1894, '2B', 0, 0), put(asks + 1905, 'B', 20), put(asks + 60, '3f', 0, -1, 0)
        remembers = lambda: (whole(work + 8)[0] != 0, whole(work + 28, 'B')[0], *whole(work + 16, '3f'))
        state, phase, restart, _, taker, _ = s.get('penalty', NO_PENALTY)
        guess = s.get('guess', (2, 0.0, -1.0, 0.0))
        put(self.decided + 6536, '3f', *guess[1:])
        given = struct.pack(GIVEN, s['owner'], s['next'], phase, s['frame'], *s['next_place'], *(v for p in players for v in p), *(v for t in (0, 1) for row in s['order'][t] for v in row), *(v for p in path for v in p), me, s['side'],
                            *remembers(), restart, taker, state == 9, *guess)
        done = m.call(READY, work, self.circumstances, self.decided)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        goes_on = done.rax & 0xFF
        out = (*whole(asks + 32, '3f'), *whole(asks + 60, '3f'), whole(asks + 1905, 'B')[0], whole(asks + 4)[0] == 2) if goes_on else (0,) * 8
        return given, struct.pack(OUT, *remembers(), goes_on, *out), goes_on


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen = Readies(m, r), [], collections.Counter()
    for _ in range(int(count)):
        s = k.situation()
        s['plays'], s['seed'], me = [1] * 22, 1, s['me']
        if r.random() < 0.3:
            k.penalty(s)
            s['guess'] = (0, *k.around(s['players'][me])) if r.random() < 0.7 else (2, 0.0, -1.0, 0.0)
        s['target'], s['pace'], s['chosen'] = s['aim'][me], r.randrange(0, 5), 71
        for n in range(r.randrange(1, 5)):
            s['action'][me] = r.choice((3, 3, GETS_READY)) if n else r.choice((2, 3))
            given, out, goes_on = k.thinks(s, n > 0)
            frames.append((given, out))
            seen['goes on' if goes_on else 'has done it'] += 1
            k.goes_on(s)
    print(dict(seen))
    return compare(library, 'keeper_ready', [frames], GIVEN, OUT, store, [m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 88)], near=2e-4)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
