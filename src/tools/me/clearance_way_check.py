#!/usr/bin/env python3
"""Where to a player kicks the ball when he only wants it away, against the original's function, with made-up situations inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: clearance_way_check.py <library> <exe> <image> <ucrtbase.img> <count of situations> <seed> [<calls to write>]
clearance_way.h: clearance_way against 0x140979AC0 (with 0x142108630 in it), for goalkeepers and field players, with and without the ball. Everybody is on the pitch.
saves_own_goal against 0x14097A330: a ball near his own goal line, most of them on the way in. His team's plan sends nobody (its entries 60 and 109, slice D).
"""
from __future__ import annotations

import collections
import random
import struct
import sys

from command_check import MatchFrames, compare, into_a_frame
from keeper_place_check import POINTS, WORLD, Places, degrees, f32, three
from save_judge_check import BOARD

WAY, BEST, OWN_GOAL = 0x140979AC0, 0x142108630, 0x14097A330
GIVEN = '<' + BOARD + f'{3 * POINTS}f3f' + 'f2i3f' + '2if3f2i'
LINE = '<' + BOARD + f'{3 * POINTS}f3f' + '3i4if4i'
STAYS_AHEAD = 4                                  # the task of his team's plan that narrows the search


class Clears(Places):
    def clearance(self) -> dict:
        r, pick = self.r, self.r.choice
        s = self.situation()
        side, new = s['side'], r.randrange(0, 22)
        old, up = s['me'], side if (new < 11) == (s['me'] < 11) else -side
        for key in ('players', 'step', 'face', 'action', 'played', 'touch', 'gait', 'height', 'limb', 'ways', 'aim', 'sees'): s[key][old], s[key][new] = s[key][new], s[key][old]
        s['me'], s['side'], s['plays'] = new, up, [1] * 22
        half, wing = self.half[0], 33
        wide = pick((6, 20, 34))
        him = three(-up * (half - pick((r.uniform(0.2, 6), r.uniform(1, 18), r.uniform(1, 18), r.uniform(1, 60), r.uniform(80, 107), -1.5))), 0, r.uniform(-1, 1) * wide)
        spread, forward = pick((3, 8, 25)), pick((0.3, 0.7))
        around = lambda at, far: three(at[0] + r.uniform(-far, far), 0, max(-wing, min(wing, at[2] + r.uniform(-far, far))))
        s['players'] = [him if p == new else around(him, spread) if r.random() > forward else three(r.uniform(-half, half), 0, r.uniform(-wing, wing)) for p in range(22)]
        # the ball comes to him
        fly, meets_at = s['path'], pick((0, 0, 3, 15, 40))
        there = fly[meets_at]
        s['path'] = [three(x - there[0] + him[0] + 0.5 * up, y, z - there[2] + him[2]) for x, y, z in fly]
        s['at'], s['meets'] = 0, s['path'][meets_at] if r.random() < 0.8 else three(him[0] + r.uniform(-3, 3), pick((0.1, 0.9, 1.8, r.uniform(0, 3))), him[2] + r.uniform(-3, 3))
        s['face'][new] = f32(pick(((90 if up > 0 else 270) + r.uniform(-60, 60), degrees(him, s['path'][0]) + r.uniform(-40, 40), r.uniform(0, 360))) % 360)
        if r.random() < 0.3:                     # he runs after it to his own goal
            speed, way = r.uniform(3, 9) / 54, pick((-up, -up, up))
            s['step'][new] = three(way * speed, 0, r.uniform(-0.04, 0.04)); s['face'][new] = f32((90 if way > 0 else 270) + r.uniform(-30, 30))
        s['action'][new] = pick((0, 2, 3))
        s['owner'] = pick((255, 255, 255, new, r.randrange(0, 22)))
        s['bounced'], s['lands'] = int(r.random() < 0.2), int(r.random() < 0.7)
        landing = next((n for n in range(1, POINTS) if s['path'][n][1] < 0.12), 60)
        s['drop'], s['peak'] = s['path'][landing], max(y for _, y, _ in s['path'][:POINTS])
        if r.random() < 0.05:                    # met in the air far aside, on the way back to his own goal and with an opponent there: only off the pitch
            s['owner'], s['meets'] = 255, three(-up * r.uniform(43, 52), r.uniform(0.7, 2), pick((-1, 1)) * r.uniform(40, 44))
            s['players'] = [three(s['meets'][0] + r.uniform(-5, 5), 0, s['meets'][2] + r.uniform(-5, 5)) if p == new or r.random() < 0.1 else at for p, at in enumerate(s['players'])]
            s['path'] = [three(s['meets'][0], 1, s['meets'][2] + (n - 20) * 0.1 * (1 if s['meets'][2] > 0 else -1)) for n in range(300)]
            s['step'][new], s['face'][new] = three(-up * r.uniform(1, 8) / 54, 0, 0), f32((270 if up > 0 else 90) + r.uniform(-90, 90))
        s['ahead'], s['seed'] = int(r.random() < 0.15), 1
        return s

    def measure_way(self, s: dict) -> tuple[bytes, bytes]:
        m, put, whole, lists = self.m, self.bodies.put, self.whole, self.lists
        players, path, velocity = self.lay_out(s)
        me, half = s['me'], self.half[0]
        mind = self.minds[me]
        put(self.ball, '3f', 0, s['peak'], 0), put(self.ball + 28, '3f', *s['drop']), put(self.ball + 76, 'B', s['lands']), put(self.ball + 128, 'B', s['bounced']), put(self.ball + 10528, 'i', 0)
        put(mind + 5140, '3f', *s['meets']), put(mind + 4772, 'B', STAYS_AHEAD * s['ahead'])
        for base, line in ((142236, half), (141748, -half)):
            for t in (0, 1):
                for i, (far, p) in enumerate(sorted((f32(abs(f32(line - players[p][0]))), p) for p in range(11 * t, 11 * t + 11))): put(lists + base + 88 * t + 8 * i, 'if', p, far), put(lists + base + 176 + p, 'B', i)
        for p in range(22): put(lists + 141524 + 88 * me + 4 * p + 5800, 'f', self.way_to(players[me][:3], players[p][:3]))
        put(self.circumstances + 56, 'Q', self.bodies.shared)
        done = m.call(WAY, self.circumstances)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        has = s['owner'] == me
        given = struct.pack(GIVEN, s['owner'], s['next'], 1, s['frame'], *s['next_place'], *(v for p in players for v in p), *(v for t in (0, 1) for row in s['order'][t] for v in row), *(v for p in path for v in p), *velocity,
                            s['peak'], s['bounced'], s['lands'], *s['drop'], me, 11 * (me // 11), s['side'], *(path[0] if has else s['meets']), has, s['ahead'])
        return given, struct.pack('<I', done.xmm0 & 0xFFFFFFFF)

    def rolls(self, s: dict) -> tuple[bytes, bytes]:
        """The same scene with the ball before his own goal."""
        r, pick, put, side = self.r, self.r.choice, self.bodies.put, s['side']
        (half, post), me, team = self.half, s['me'], s['me'] // 11
        start = (-side * (half - pick((r.uniform(0, 3), r.uniform(0, 12), r.uniform(-1, 1)))), r.uniform(-1.3, 1.3) * post)
        speed, aside = pick((r.uniform(1, 25), r.uniform(1, 25), 0, r.uniform(-15, -1))) / 54, r.uniform(-6, 6) / 54
        s['path'] = [three(start[0] - side * speed * n, 0.11, start[1] + aside * n) for n in range(300)]
        s['owner'] = pick((me, me, me, me, 255, r.randrange(22)))
        s['next'] = me if r.random() < (0.05 if s['owner'] == me else 0.6) else 255
        s['frame'], s['phase_frames'] = r.randrange(400, 9000), 300
        by = pick((side, -side))
        s['log'] = (pick((1, 2, 3, 4, 5, 6, 7, 13, 16)), 0, 0, s['frame'] - pick((0, 1, 2, 10, 60)))
        players, path, velocity = self.lay_out(s)
        kind, _, _, when = s['log']
        who = pick(range(22)) if r.random() < 0.8 else me
        task, reaction, claims, hands = pick((2, 5, 17, 4, 63)), pick((0, 0, 0, 0, 7)), int(r.random() < 0.25), int(r.random() < 0.5)
        put(self.log + 4, '2i', who // 11, who % 11), put(self.data(me) + 1488, 'i', task), put(self.squad[team] + 1700 + 4 * (me % 11), 'i', reaction), put(self.squad[team] + 1767, 'B', claims)
        put(self.lists + 152058, '2B', *(hands if t == team else 1 - hands for t in (0, 1))), put(self.squad[team] + 41632, '11i', *(11 * [2]))
        put(self.circumstances + 56, 'Q', self.bodies.shared)
        done = self.m.call(OWN_GOAL, self.circumstances)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        given = struct.pack(LINE, s['owner'], s['next'], 1, s['frame'], *s['next_place'], *(v for p in players for v in p), *(v for t in (0, 1) for row in s['order'][t] for v in row), *(v for p in path for v in p), *velocity,
                            kind, who, when, me, s['next'], 11 * team, task, side, reaction, claims, hands, 0)
        return given, struct.pack('<i', done.rax & 0xFF)


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    seen: collections.Counter = collections.Counter()
    into_a_frame(m)
    k = Clears(m, r)
    frames, lines = [], []
    for _ in range(int(count)):
        s = k.clearance()
        frames.append(k.measure_way(s))
        seen['has the ball' if s['owner'] == s['me'] else 'goes to it'] += 1
        lines.append(k.rolls(s))
        seen['kicks it off his line' if lines[-1][1][0] else 'does not'] += 1
    print(dict(seen))
    pitch = m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 88)
    bad = compare(library, 'own_goal', [lines], LINE, '<i', store and store.replace('.bin', '_own_goal.bin'), [pitch])
    return compare(library, 'clearance_way', [frames], GIVEN, '<f', store, [pitch], near=2e-4) or bad


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
