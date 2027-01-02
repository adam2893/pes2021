#!/usr/bin/env python3
"""Where to a goalkeeper sends the ball that he holds, against the original's functions, with made-up situations inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: keeper_sends_check.py <library> <exe> <image> <ucrtbase.img> <count of situations> <seed> [<calls to write>]
keeper_sends.h: send_from_hands against 0x1409CE630 (punt), 0x1409D04A0 (throw), 0x1409D0E80 (throw into space) and 0x1409D1520 with 0x1409D1460 (drops it).
Nobody is found to receive a user's ball (the searches 0x140507880 and 0x1409CF9E0 answer so), and there are no free spots to throw to. The computer's goalkeeper
has somebody in mind in half of its situations; into space he throws to one then only beside the goal (anywhere else the aim is that of a through pass).
"""
from __future__ import annotations

import collections
import random
import struct
import sys

from command_check import MatchFrames, compare, into_a_frame
from keeper_place_check import PLAYERS, WORLD, Places, f32
from save_check import SECTION
from save_judge_check import BOARD

ORDERS = {64: (66080, 0x1409CE630, 65), 65: (66128, 0x1409D04A0, 66), 66: (66176, 0x1409D0E80, 66), 79: (66064, 0x1409D1520, 68)}   # task: its object in the player's unit, its order, its action
SEARCHES, DROPS_AT = (0x140507880, 0x1409CF9E0), 0x1409D1460
GIVEN = '<' + BOARD + 'ifi4i2i4f3f3f2i3f' + 'i3f3i'
OUT = '<i3f2f3i6fi'
SKILLS = 1 << 18, 1 << 20, 1 << 35


class Sends(Places):
    def __init__(self, m: MatchFrames, r: random.Random) -> None:
        super().__init__(m, r)
        for search in SEARCHES: m.replace(search, lambda e: m.reg('rax', 255))
        m.mu.ctl_flush_tb()

    def near_ones(self, places: list[tuple]) -> None:
        """Who is how far from whom, the nearest first, as the match keeps it."""
        for p, (x, _, z) in enumerate(places):
            for team in (0, 1):
                row = sorted((f32(f32(f32(x - places[q][0]) ** 2) + f32(f32(z - places[q][2]) ** 2)), q) for q in range(11 * team, 11 * team + 11) if q != p)
                at = self.lists + 142924 + 200 * p
                for n in range(11): self.bodies.put(at + 88 * team + 8 * n, 'if', *(row[n][::-1] if n < len(row) else (255, 1e6)))
                for n, (_, q) in enumerate(row): self.bodies.put(at + 0xB2 + q, 'B', n)

    def sends(self, s: dict) -> tuple[int, bytes, bytes]:
        m, r, put, whole, pick, me = self.m, self.r, self.bodies.put, self.whole, self.r.choice, s['me']
        side, team, decided = s['side'], me // 11, self.decided
        task, to = pick((64, 64, 65, 66, 66, 79)), 255
        if task != 79 and r.random() < 0.5:
            to, half = pick([p for p in range(11 * team, 11 * team + 11) if p != me]), self.half[0]
            if task == 66:
                out_of_goal = sorted(r.uniform(0.2, 5.3) for _ in 'ab')
                s['players'][me], s['players'][to] = ((f32(-side * (half - x)), 0.0, f32(r.uniform(-25, 25))) for x in out_of_goal[::-1])
            elif r.random() < 0.6: s['players'][to] = tuple(f32(v) for v in (s['players'][me][0] + side * r.uniform(-3, 60), 0, s['players'][me][2] + r.uniform(-25, 25)))
            if r.random() < 0.5:                                                 # somebody of the others close to him
                other = r.randrange(11 * (1 - team), 11 * (2 - team))
                s['players'][other] = tuple(f32(v) for v in (s['players'][me][0] + r.uniform(-4, 4), 0, s['players'][me][2] + r.uniform(-4, 4)))
        players, path, _ = self.lay_out(s)
        self.near_ones(s['players'])
        at, order, action = ORDERS[task]
        flip = lambda p: int(r.random() < p)
        does, style, gait = pick((3, 3, action)), pick((1, 3, 4, 5, 6, 7, 9)), pick((1, 3, 3, 4, 5))
        computers = to < 22
        way, power, manual, high = f32(pick(((90 if side > 0 else 270) + r.uniform(-120, 120), r.uniform(0, 360))) % 360), f32(pick((r.random(), r.random(), 1.0))), flip(0.4), flip(0.3)
        if task == 64 and flip(0.3): power = 0.0
        skills, told = [flip(0.4) for _ in SKILLS], flip(0.6) if not computers else 0
        if computers: power, manual, high = 0.0, 0, 0
        kind, low, up_high = pick((0, 0, 1, 29, 31, 33, 34, 36, 37, 39, 44, 47)) if computers else 0, flip(0.3) if computers else 0, flip(0.3) if computers else 0
        kmh, looks, place, step, face = s['ways'][me][1], s['sees'][me], s['players'][me], s['step'][me], s['face'][me]
        if flip(0.5): kmh = f32(r.uniform(0, 12))
        state, mind, stat, squad = self.table(6600, me), self.minds[me], self.stats[me], self.squad[team]
        put(state + 1, 'B', does), put(state + 64, 'B', gait), put(state + 66, 'B', style), put(state + 84, 'f', kmh), put(self.data(me) + 1456, 'i', gait)
        put(mind + 5017, '2B', low, up_high), put(mind + 5028, 'i', to)
        if computers: put(squad + 41632 + 4 * (to % 11), 'i', kind), put(self.data(to) + 4, 'B', 0), put(self.minds[to] + 4796, '3f', *s['stops'])
        put(stat + 64, 'Q', sum(bit for bit, has in zip(SKILLS, skills) if has)), put(squad + 47266, 'B', 0)
        put(squad + 592, 'f', 90 if side > 0 else 270), put(squad + 596, 'b', side)
        put(self.lists + 117516, 'H', 0), put(self.info + 4460, 'i', 1), put(self.info + 6005, 'B', 0), put(self.circumstances + 56, 'Q', self.bodies.shared), put(self.circumstances + 4, 'i', me)
        m.write(decided + 2164, bytes(2152))
        put(decided + 2168, 'i', action), put(decided + 2224, '3f', 0, -1, 0), put(decided + 4009, 'B', 3 if high and told and task == 64 else 2 if task == 64 else 0), put(decided + 4012, 'B', manual * told)
        put(decided + 3680, '3f', *((way, 1, power) if told else (0, 0, 0)))
        does_it = m.pointer(PLAYERS + 8 * me) + at
        begun, over = int(flip(0.4) or task == 64 and not told and not computers), 0   # in the first frame of a punt he is told
        if computers and task == 66: begun = 0
        first = tuple(f32(v) for v in (place[0] + r.uniform(-30, 30), 0, place[2] + r.uniform(-30, 30))) if begun else (0.0, 0.0, 0.0)
        put(does_it + 8, 'i', begun), put(does_it + 16, '3fi', *first, to if begun or does == 65 else 255)   # in the middle of a punt he goes by what he has settled, put(does_it + 32, 'Q', 0), put(does_it + 40, 'Q', 0)
        if task == 66 and begun: over = flip(0.3); put(does_it + 32, 'B', over)
        put(does_it + (32 if task == 64 else 36), '2f', power, way)
        if task == 64 and (begun or does == 65): put(does_it + 40, '2B', 3 if high else 2, manual)
        done = m.call(order, does_it, self.circumstances, decided)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        sent = whole(decided + 2168, 'i')[0] == action
        aim, style_out = whole(decided + 3724, '3f'), whole(decided + (4084 if task == 64 else 4080), 'i')[0]
        if task == 79:
            m.call(DROPS_AT, does_it, self.circumstances)
            aim, style_out = whole(does_it + 32, '3f'), 0
        going = (0.0,) * 6 if sent else (*whole(decided + 2196, '3f'), *whole(decided + 2184, '3f'))
        pace = 0 if sent else whole(decided + 2256, 'i')[0]
        loft = whole(decided + 4009, 'B')[0]
        out = struct.pack(OUT, sent, *(aim if sent else (0, 0, 0)), *(whole(decided + 3680, '3f')[::2] if sent and task != 79 else (0, 0)), *((style_out, 2 if task == 79 else loft, 0 if task == 79 else whole(decided + 4012, 'B')[0] & 1) if sent else (0, 0, 0)), *going, pace)
        players[me] = (*players[me][:10], does, *players[me][11:18], gait, *players[me][19:])
        given = struct.pack(GIVEN, s['owner'], s['next'], 1, s['frame'], *s['next_place'], *(v for p in players for v in p), *(v for t in (0, 1) for row in s['order'][t] for v in row),
                            me, side, style, *skills, told, task, manual + 16 * high, way, 1, power, kmh, *looks, *path[0], begun, over, *first, to, *s['stops'], kind, low, up_high)
        return task if sent else -task, given, out


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen = Sends(m, r), [], collections.Counter()
    for _ in range(int(count)):
        s = k.situation()
        s['seed'] = 1
        kind, given, out = k.sends(s)
        frames.append((given, out)), seen.update((kind,))
    print('tasks, less than 0 if he walks first', dict(seen))
    constants = open(SECTION, 'rb').read()   # gk.o, goalKick.o
    return compare(library, 'keeper_sends', [frames], GIVEN, OUT, store, [m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 88), constants[77664:77792], constants[77792:77824]], near=2e-4)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
