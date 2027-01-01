#!/usr/bin/env python3
"""How a goalkeeper goes for the ball once he has left his place, against the original's functions, with made-up situations inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: keeper_press_check.py <library> <exe> <image> <ucrtbase.img> <count of situations> <seed> [<calls to write>]
keeper_press.h: press_ball against 0x1409D4300 (place, bend, pace, action), 0x1409D1860 (what he looks at) and 0x1409D42D0. How soon he would be somewhere (0x14210AA30) and whether others are at the ball
first (0x140508600) get made-up answers. Each situation goes on for some frames; what he remembers comes from the original before every frame.
"""
from __future__ import annotations

import collections
import math
import random
import struct
import sys

from command_check import MatchFrames, compare, into_a_frame
from keeper_out_check import Outs
from keeper_place_check import POINTS, ROUTE, three
from match_frames import PLAYERS
from save_check import WORLD, f32
from save_judge_check import BOARD, OTHERS
from way_plan_check import WAY

GOES, LOOKS, EARLY, EXIT, BEHAVIOUR = 0x1409D4300, 0x1409D1860, 0x1409D42D0, 0x1406AF8E0, 84400
MEMORY = 'i3f3i3f2i3f'
FIELDS = ((8, 'i'), (48, '3f'), (60, 'B'), (62, 'B'), (63, 'B'), (64, '3f'), (76, 'i'), (80, 'B'), (84, '3f'))   # of KeeperPressMemory in the original's object
GIVEN = '<' + BOARD + 22 * 'i3f2fi' + f'{3 * POINTS}f3f4i' + 'if4i6f' + WAY + '3f5i' + 'f2i' + MEMORY
OUT = '<' + MEMORY + '6f3i9f2i'


class Presses(Outs):
    def __init__(self, m: MatchFrames, r: random.Random) -> None:
        super().__init__(m, r)
        self.presses = {p: m.pointer(PLAYERS + 8 * p) + BEHAVIOUR for p in (0, 11)}
        self.answers = {}
        m.replace(OTHERS, lambda e: m.reg('rax', self.answers['others'])), m.replace(EXIT, lambda e: m.reg('rax', self.answers['exit'])), m.mu.ctl_flush_tb()

    def runs(self) -> None:
        reg, a = self.m.reg, self.answers
        to, stops, looks = self.whole(reg('r8'), '3f'), self.m.pointer(reg('rsp') + 0x28) & 0xFF, self.whole(reg('r9'), 'B')[0]
        far = math.sqrt((to[0] - a['from'][0]) * (to[0] - a['from'][0]) + (to[2] - a['from'][2]) * (to[2] - a['from'][2]))
        reg('rax', a['least'] + int(far * a['per_metre'] * (6 - (reg('rdx') & 0xFFFFFFFF))) + 5 * stops + 3 * looks)

    def situation(self) -> dict:
        r, pick = self.r, self.r.choice
        flip = lambda p: int(r.random() < p)
        s = super().situation()
        me, half, long = s['me'], self.half[0], flip(0.25)
        if long:                                                # a long ball that rolls or flies into his area, and nobody near it
            x, z, speed, up, y = half - r.uniform(17, 40), r.uniform(-15, 15), r.uniform(9, 24) / 54, pick((0, 0, r.uniform(0, 7))), 0.11
            to, s['path'], s['owner'] = (r.uniform(-12, 12) - z) / 120, [], 255
            for n in range(300):
                s['path'].append(three(-s['side'] * x, y, z))
                x, z, y, up = x + speed, z + to, max(0.11, y + up / 54), up - 9.8 / 54 if y + up / 54 > 0.11 else 0
            s['players'][me] = three(-s['side'] * (half - r.uniform(2, 22)), 0, r.uniform(-9, 9))
        path = s['path']
        near = lambda at, wide: three(at[0] + r.uniform(-wide, wide), 0, at[2] + r.uniform(-wide, wide))
        if flip(0.4):                                           # he is on his way to it, or nearly there
            at = path[min(s['soon'][me], 200)]
            s['players'][me] = near(at, pick((0.4, 2, 6, 15)))
        if flip(0.3): s['players'][me] = (f32(math.copysign(self.half[0] - pick((r.uniform(-1, 3), r.uniform(8, 25))), -s['side'])), 0.0, f32(r.uniform(-18, 18)))
        if long:                                                # he can have it while it is still outside
            s['soon'][me] = pick((r.randrange(0, 60), r.randrange(0, 119)))
            s['meets'][me] = path[s['soon'][me]]
        if long or flip(0.35):                                  # the others are far away
            team = 1 - me // 11
            s['order'][team] = [(p, f32(n + 150)) for p, n in s['order'][team]]
            for p, n in s['order'][team]:
                if p < 22: s['soon'][p] = int(n)
        if s['next'] not in dict(s['order'][s['next'] // 11 % 2]): s['next'] = 255   # the lists know every man who is asked about
        ball = path[0]
        if flip(0.5): s['face'][me] = f32((math.degrees(math.atan2(ball[0] - s['players'][me][0], ball[2] - s['players'][me][2])) + r.uniform(-1, 1) * pick((8, 45, 120))) % 360)
        s['comes'], s['steers'], s['reaction'], s['glides'] = flip(0.08), flip(0.05), pick((0, 0, 0, 0, 0, 3)), [pick((0, r.randrange(0, 60), 255)) for _ in range(22)]
        s['answers'] = dict(per_metre=f32(r.uniform(0.5, 4)), least=pick((0, r.randrange(0, 25))), others=flip(0.3), exit=pick((0, 10, 30)))
        s['seen'] = s['meets'][me] if flip(0.7) else near(s['meets'][me], 4)
        s['way'] = pick(([], [s['players'][me], s['meets'][me]], [near(s['players'][me], 2), s['meets'][me]], [near(s['players'][me], 2), near(s['players'][me], 3), near(s['meets'][me], 2)]))
        s['kmh'] = pick((0, 5, 11, 16, 28, 28))
        return s

    def measure(self, s: dict) -> tuple[bytes, bytes]:
        m, put, whole, me, side = self.m, self.bodies.put, self.whole, s['me'], s['side']
        team, (kind, by, number) = me // 11, s['log'][:3]
        s['log'], s['log_place'] = (kind, by, number, s['frame'] - s['ago']), (0, 0, 0)
        players, path, velocity = self.lay_out(s)
        lands = next((n for n in range(1, POINTS) if path[n][1] < 0.12 and max(at[1] for at in path[:n]) > 1), 0)
        bounces = ([n for n in range(1, POINTS - 1) if path[n][1] <= path[n - 1][1] and path[n][1] < path[n + 1][1]] + [0, 0, 0])[:3]
        put(self.ball + 64, 'i', lands), put(self.ball + 116, '3i', *bounces)
        for p in range(22):
            put(self.minds[p] + 5176, 'i', s['soon'][p]), put(self.minds[p] + 5140, '3f', *s['meets'][p]), put(self.minds[p] + 5180, '3f', *s['meets'][p]), put(self.table(6600, p) + 49, 'B', s['glides'][p])
        put(self.minds[me] + 5180, '3f', *s['seen'])
        for i in range(24): put(self.users + 116 * i + 32, 'i', 255)
        if s['steers']: put(self.users + 116 * 3 + 32, 'i', me)
        put(self.squad[team] + 242, 'B', s['comes']), put(self.squad[team] + 1700, '11i', *(s['reaction'],) * 11)
        self.answers = {**s['answers'], 'from': s['players'][me]}
        thing, way = self.presses[me], list(self.packed())
        if way[0] == 0: way[11:14] = s['aim'][me]               # the end of his last way
        remembered = lambda: [v for offset, kind in FIELDS for v in whole(thing + offset, kind)]
        a = s['answers']
        given = struct.pack(GIVEN, s['owner'], s['next'], 1, s['frame'], *s['next_place'], *(v for p in players for v in p), *(v for t in (0, 1) for row in s['order'][t] for v in row),
                            *(v for p in range(22) for v in (s['soon'][p], *s['meets'][p], s['ways'][p][0], s['ways'][p][1], s['glides'][p])), *(v for at in path for v in at), *velocity, lands, *bounces,
                            me, side, s['alone'], s['beaten'], s['beaten_from'], s['flag'], *s['sees'][me], *s['stops'], *way, *s['seen'], s['steers'], s['comes'], s['hands'], s['reaction'], a['exit'],
                            a['per_metre'], a['least'], a['others'], *remembered())

        def run(f: int, *args) -> int:
            done = m.call(f, *args)
            if not done.ok: sys.exit(f'the original stopped in {f:x}: ' + done.stop)
            return done.rax
        run(GOES, thing, self.circumstances, self.decided, self.decided, self.target, self.pace, self.action)
        run(LOOKS, thing, self.circumstances, self.target, self.looks)
        early = run(EARLY, thing, self.circumstances) & 0xFF
        s['target'], s['pace'], s['chosen'] = whole(self.target, '3f'), whole(self.pace)[0], whole(self.action)[0]
        corners = whole(self.decided + ROUTE + 1012, 'B')[0]
        way = [v for i in range(3) for v in (whole(self.decided + ROUTE + 288 + 36 * i, '3f') if i < corners else (0, 0, 0))]
        s['remembers'] = remembered()
        return given, struct.pack(OUT, *s['remembers'], *s['target'], *whole(self.looks, '3f'), s['pace'], s['chosen'], corners, *way, early, whole(self.decided + 6572, 'B')[0])

    def goes_on(self, s: dict) -> None:
        r, me, before = self.r, s['me'], s['at']
        super().goes_on(s)
        frames = s['at'] - before
        far, speed = math.hypot(*(a - b for a, b in zip(s['target'], s['players'][me]))), (0, 1.4, 3, 4.5, 7)[s['pace']] / 54
        if far > 0.01 and r.random() < 0.7: s['step'][me] = three(*((a - b) / far * min(speed, far) for a, b in zip(s['target'], s['players'][me])))
        s['gait'][me] = r.choice((s['pace'], s['pace'], r.randrange(0, 6)))
        if r.random() < 0.5: s['action'][me] = s['chosen']
        s['way'], s['kmh'] = r.choice((s['way'], [s['players'][me], s['target']], [s['players'][me], s['target']])), (0, 5, 11, 16, 28)[s['pace']]
        s['reaction'] = max(0, s['reaction'] - frames)


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen = Presses(m, r), [], collections.Counter()
    size = len(struct.unpack('<' + MEMORY, bytes(struct.calcsize('<' + MEMORY))))
    for _ in range(int(count)):
        s = k.situation()
        for offset, kind in FIELDS: k.bodies.put(k.presses[s['me']] + offset, kind, *(0,) * (3 if kind == '3f' else 1))
        for _ in range(r.choice((1, 2, 4, 8))):
            frames.append(k.measure(s))
            out = struct.unpack(OUT, frames[-1][1])
            seen['pace', out[size + 6], 'action', out[size + 7]] += 1; seen['bends'] += out[size + 8] > 0; seen['waits'] += out[4]; seen['at the edge'] += out[5]; seen['beside it'] += out[6]; seen['has time'] += out[11]
            k.goes_on(s)
    print({(n if isinstance(n, str) else ' '.join(map(str, n))): seen[n] for n in sorted(seen, key=str)})
    return compare(library, 'keeper_press', [frames], GIVEN, OUT, store, [m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 88)])


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
