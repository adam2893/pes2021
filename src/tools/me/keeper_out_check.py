#!/usr/bin/env python3
"""Whether a goalkeeper leaves his place for the ball, against the original's function, with made-up situations inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: keeper_out_check.py <library> <exe> <image> <ucrtbase.img> <count of situations> <seed> [<calls to write>]
keeper_out.h: leaves_for_ball against 0x142115100 with all that it asks. Each situation goes on for a few frames; what he remembers comes from the original before every frame.
"""
from __future__ import annotations

import collections
import random
import struct
import sys

from command_check import REGISTRY, MatchFrames, compare, into_a_frame
from keeper_place_check import POINTS, Places, three
from save_check import LAST_TOUCH, WORLD, f32
from save_judge_check import BOARD

COMES_OUT = 0x142115100
GIVEN = '<' + BOARD + 22 * '2i7f' + f'{3 * POINTS}f3f4i' + '3ifi' + '6i' + '5iI3f' + '3i' + '5i'
OUT = '<4i'
WORKS = 63, 62, 62, 62, 5, 52, 77


class Outs(Places):
    def __init__(self, m: MatchFrames, r: random.Random) -> None:
        super().__init__(m, r)
        self.record = m.synthetic('record', 64)
        m.define(self.record, bytes(64), 'made up', 'made up')
        self.log_before = m.call(LAST_TOUCH, m.pointer(self.bodies.shared + 224), 1).rax
        self.bodies.put(m.pointer(REGISTRY) + 944, 'Q', 0)      # not the mode of the game in which he always comes

    def situation(self) -> dict:
        r, pick = self.r, self.r.choice
        flip = lambda p: int(r.random() < p)
        s = super().situation()
        me = s['me']
        if flip(0.35):                                          # a ball on its way out, wide, over or into the goal, or already behind the line
            half, post = self.half
            x, z, far = -s['side'] * (half - pick((r.uniform(-4, 3), r.uniform(1, 25)))), r.uniform(-1, 1) * pick((3, 9, 30)), r.uniform(4, 26) / 54
            to = -s['side'] * half - x, r.uniform(-1, 1) * pick((post, post + 1, 9, 20)) - z
            along, up = far / max(0.1, (to[0] ** 2 + to[1] ** 2) ** 0.5), pick((0, 0, r.uniform(0, 9)))
            s['path'] = [three(x + n * along * abs(to[0]) * -s['side'], max(0.11, 0.11 + up * n / 54 - 4.9 * (n / 54) ** 2), z + n * along * to[1]) for n in range(300)]
        path = s['path']
        mine, others = [p for p in range(22) if p // 11 == me // 11 and p != me], [p for p in range(22) if p // 11 != me // 11]
        near = lambda at, wide: three(at[0] + r.uniform(-wide, wide), 0, at[2] + r.uniform(-wide, wide))
        scene = pick(('mate', 'opponent', 'opponent', 'loose', 'loose', 'loose', 'loose', 'loose'))
        s['owner'] = pick(mine) if scene == 'mate' else pick(others) if scene == 'opponent' else 255
        if s['owner'] < 22:
            s['players'][s['owner']], s['action'][s['owner']] = near(path[0], 0.8), pick((4, 5, 6, 7, 7, 8, 8, 9, 10, 10, 2, 18))
            if flip(0.5): s['played'][s['owner']], s['touch'][s['owner']] = (n := r.randrange(0, 40)), n + r.randrange(1, 14)
        s['action'][me], s['alone'] = pick((2, 2, 3, 3, 3, 56, 61, 69, 71)), flip(0.8 if scene == 'opponent' else 0.4)
        s['works'] = pick(WORKS)
        # How soon everybody is there: he and the first of the others nearly together, and the lists know it only roughly.
        fast = pick((8, 25, 60, 120, 180, 300))
        first, rival = r.uniform(0, fast), pick(others)
        soon = {p: int(r.uniform(fast / 2, fast * 3)) for p in range(22)}
        soon[me], soon[rival] = int(first), int(first * r.uniform(0.6, 2) + r.uniform(-3, 40))
        s['soon'] = [min(pick((249, 249, 400)), max(0, soon[p])) for p in range(22)]
        for squad in (mine, others):                            # now and then none of them gets there while the path is known
            for p in squad if flip(0.06) else (): s['soon'][p] += 250
        s['run'] = [min(499, n + r.randrange(0, 20)) for n in s['soon']]
        s['order'] = [sorted(((p, f32(max(0, s['soon'][p] + r.uniform(-1, 1) * pick((0.4, 8))))) for p in range(11 * t, 11 * t + 11)), key=lambda x: x[1]) for t in (0, 1)]
        if flip(0.4):                                           # nobody of his side is before him
            team = me // 11
            s['order'][team] = sorted(((p, f32(n + 60) if p != me and n < s['soon'][me] + 5 else n) for p, n in s['order'][team]), key=lambda x: x[1])
        if flip(0.03): s['order'][me // 11] = [(me, f32(s['soon'][me]))] + [(255, 1e6)] * 10
        if scene != 'opponent' and flip(0.03): s['order'][1 - me // 11] = [(255, 1e6)] * 11
        s['meets'] = [path[min(n, 299)] if flip(0.8) else near(path[0], 5) for n in s['soon']]
        s['newest'] = [at if flip(0.7) else near(at, 3) for at in s['meets']]
        if flip(0.5): s['next_place'] = s['meets'][pick((me, me, rival))]
        s['next_play'], s['next'] = pick((255, me, rival, pick(mine))), pick((255, me, rival))
        s['ball_ways'] = [f32(r.uniform(0, 360)) for _ in range(22)]
        s['height'][me] = r.randrange(180, 202)
        kind = pick((1, 2, 3, 3, 16, 5, 5, 7, 4, 8))
        s['log'], s['ago'] = (kind, pick((0, 1, 1 - me // 11, me // 11, 2)), r.randrange(0, 11)), pick((0, 2, 2, 5, 40))
        s['before_it'] = pick((s['log'][1:3], (pick((0, 1)), r.randrange(0, 11))))
        s['lifted'], s['restart'], s['meant'], s['marks'] = pick((0, 1.2, 1.6)), pick((0, 0, 4, 1)), pick(((me // 11, me % 11), (pick((0, 1)), r.randrange(0, 11)))), pick((0, 0, 1 << 12, r.randrange(0, 1 << 20)))
        s['task'], s['out'], s['rival'] = pick((0, 0, 0, 62, 62, 67)), flip(0.5), pick((255, rival, pick(others)))
        s['beaten'], s['beaten_from'] = flip(0.3), r.randrange(0, 120)
        s['level'], s['person'], s['help'] = 100 * r.randrange(0, 7), flip(0.15), pick((None, None, None, r.randrange(0, 4)))
        s['steered'], s['phase'] = flip(0.02), pick((1, 1, 1, 1, 2))
        if s['phase_frames'] == 1 and flip(0.8): s['phase_frames'] = 2
        s['seed'] = 0
        return s

    def measure(self, s: dict) -> tuple[bytes, bytes]:
        m, put, whole, me, side = self.m, self.bodies.put, self.whole, s['me'], s['side']
        team, (kind, by, number) = me // 11, s['log'][:3]
        s['log'] = kind, by, number, s['frame'] - s['ago']
        s['log_place'] = (s['path'][0][0], s['lifted'], s['path'][0][2])
        players, path, velocity = self.lay_out(s)
        lands = next((n for n in range(1, POINTS) if path[n][1] < 0.12 and max(at[1] for at in path[:n]) > 1), 0)
        bounces = ([n for n in range(1, POINTS - 1) if path[n][1] <= path[n - 1][1] and path[n][1] < path[n + 1][1]] + [0, 0, 0])[:3]
        put(self.ball + 64, 'i', lands), put(self.ball + 116, '3i', *bounces)
        players[me] = (*players[me][:17], s['works'], *players[me][18:])
        put(self.data(me) + 1488, 'i', s['works'])
        for p in range(22):
            put(self.minds[p] + 5176, 'i', s['soon'][p]), put(self.minds[p] + 5168, 'i', s['run'][p]), put(self.minds[p] + 5140, '3f', *s['meets'][p]), put(self.minds[p] + 5180, '3f', *s['meets'][p])
            put(self.minds[p] + 5128, '3f', *s['newest'][p]), put(self.table(6600, p) + 288, 'f', s['ball_ways'][p])
        put(self.info + 4460, 'i', s['phase'])
        put(self.log + 28, 'i', s['restart']), put(self.log + 56, '2i', *((s['marks'], 0) if kind == 5 else s['meant'])), put(self.log_before + 4, '2i', *s['before_it'])
        squad = self.squad[team]
        put(squad + 41620, 'i', s['level']), put(squad + 41628, 'B', s['person'])
        for i in range(24): put(self.users + 116 * i + 32, 'i', 255), put(self.users + 116 * i + 6, 'B', 0), put(self.users + 116 * i + 13, 'B', 0), put(self.users + 4328 + 4 * i, 'i', 3)
        if s['help'] is not None: put(self.users + 116 + 32, 'i', 11 * team + 5), put(self.users + 4328 + 4, 'i', s['help'])
        if s['steered']: put(self.users + 32, 'i', me)
        put(self.circumstances + 40, 'Q', self.vector if s['steered'] else 0)
        mind = self.minds[me]
        put(self.record + 8, '3i', s['task'], 0, s['rival']), put(mind + 5026, 'B', s['out']), put(mind + 5019, 'B', 0), put(mind + 4905, 'B', s['beaten']), put(mind + 4908, 'i', s['beaten_from'])
        of = lambda who: 11 * who[0] + who[1] if who[0] < 2 else 255
        helped = s['help'] is not None and s['help'] <= 2
        given = struct.pack(GIVEN, s['owner'], s['next'], s['phase'], s['frame'], *s['next_place'], *(v for p in players for v in p), *(v for t in (0, 1) for row in s['order'][t] for v in row),
                            *(v for p in range(22) for v in (s['soon'][p], s['run'][p], *s['meets'][p], *s['newest'][p], s['ball_ways'][p])), *(v for at in path for v in at), *velocity, lands, *bounces,
                            me, s['steered'], s['hands'], side, s['ability'], s['bits'] == 1, s['bits'] == 2, s['alone'], helped, 0 if s['person'] else s['level'], s['phase_frames'],
                            kind, by, s['log'][3], s['restart'], of(s['meant']) if kind != 5 else 255, s['marks'] if kind == 5 else 0, *(v / 16 for v in whole(self.log + 80, '3h')), of((by, number)), of(s['before_it']), s['next_play'],
                            s['task'], s['out'], s['rival'], s['beaten'], s['beaten_from'])
        done = m.call(COMES_OUT, self.record, self.circumstances, self.decided, mind)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        s['task'], s['out'], s['rival'] = whole(self.record + 8)[0], whole(mind + 5026, 'B')[0], whole(self.record + 16)[0]
        return given, struct.pack(OUT, s['task'], s['out'], s['rival'], whole(mind + 5019, 'B')[0])

    def goes_on(self, s: dict) -> None:
        r = self.r
        frames = r.choice((1, 1, 2, 5))
        s['at'], s['frame'], s['ago'] = min(s['at'] + frames, 200), s['frame'] + frames, s['ago'] + frames
        for name in ('soon', 'run'): s[name] = [max(0, n - frames) for n in s[name]]
        s['order'] = [[(p, f32(max(0.0, n - frames))) for p, n in side] for side in s['order']]
        s['works'], s['task'] = (62 if s['out'] else r.choice(WORKS)), 0
        s['players'] = [three(*(a + frames * b for a, b in zip(at, step))) for at, step in zip(s['players'], s['step'])]
        s['played'] = [n + frames for n in s['played']]


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen = Outs(m, r), [], collections.Counter()
    for _ in range(int(count)):
        s = k.situation()
        for _ in range(r.choice((1, 1, 2, 4))):
            whose = 'nobody' if s['owner'] > 21 else 'mate' if s['owner'] // 11 == s['me'] // 11 else 'opponent'
            on_way = s['out']
            frames.append(k.measure(s))
            _, out, _, weighed = struct.unpack(OUT, frames[-1][1])
            seen[whose, 'goes on' if out and on_way else 'comes out' if out else 'gives up' if on_way else 'stays'] += 1; seen['weighed'] += weighed
            k.goes_on(s)
    print({(n if isinstance(n, str) else ' '.join(n)): seen[n] for n in sorted(seen, key=str)})
    return compare(library, 'keeper_out', [frames], GIVEN, OUT, store, [m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 88)])


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
