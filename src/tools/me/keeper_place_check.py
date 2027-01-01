#!/usr/bin/env python3
"""Where a goalkeeper stands while nothing asks him for a save, against the original's functions, with made-up situations inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: keeper_place_check.py <library> <exe> <image> <ucrtbase.img> <count of situations> <seed> [<calls to write>]
keeper_place.h: keep_place against 0x1409E2A80 (place, pace, action, way there) and 0x1409DA6C0 (what he looks at), keeper_bearing against 0x1409F3930, left_alone against 0x140509170. How soon he would be
somewhere (0x14210AA30) gets a made-up answer. Each situation goes on for a few frames; what he remembers comes from the original before every frame.
"""
from __future__ import annotations

import collections
import math
import random
import struct
import sys

from command_check import MatchFrames, compare, into_a_frame
from save_check import WORLD, f32
from match_frames import PLAYERS
from save_judge_check import BOARD
from way_plan_check import WAY, Walks

PLACES, LOOKS, BEARING, ALONE, RUNS, HOLDS, DIRECTION = 0x1409E2A80, 0x1409DA6C0, 0x1409F3930, 0x140509170, 0x14210AA30, 0x140A53F90, 0x140474C40
BEHAVIOUR, ROUTE, ROUTE_SIZE, POINTS = 84496, 2268, 1364, 120
MEMORY = '2i3f2i8fifif6i'
# the fields of PlaceMemory in the original's object
FIELDS = ((88, 'i'), (8, 'i'), (48, '3f'), (60, 'i'), (64, 'i'), (116, '3f'), (104, '3f'), (148, 'f'), (68, 'f'), (92, 'i'), (96, 'f'), (128, 'i'), (132, 'f'), (136, 'B'), (140, 'i'), (144, 'i'), (100, 'i'), (85, 'B'), (84, 'B'))
GIVEN = '<' + BOARD + 22 * '3fi3f' + f'{3 * POINTS}f3f' + 'if6i' + '44i' + '2fi' + '3i3fi' + '3i3fi3f4i' + WAY + 'i3ffI' + MEMORY + '5i'
OUT = '<' + MEMORY + '6f3i9f3f3iI'
NO_PENALTY = 0, 1, 0, 0, 255, 0             # the state of the match, its phase, the restart, whose it is, who takes it; and the restart that the last touch was
three = lambda *v: tuple(f32(x) for x in v)
degrees = lambda a, b: math.degrees(math.atan2(b[0] - a[0], b[2] - a[2])) % 360
beyond = lambda at, way, far: three(at[0] + far * math.sin(math.radians(way)), 0, at[2] + far * math.cos(math.radians(way)))


class Places(Walks):
    def __init__(self, m: MatchFrames, r: random.Random) -> None:
        super().__init__(m, r)
        self.target, self.pace, self.action, self.looks, self.random, self.asked = (m.synthetic(name, 64) for name in ('target', 'pace', 'action', 'looks', 'generator', 'asked'))
        for at in (self.target, self.pace, self.action, self.looks, self.random, self.asked): m.define(at, bytes(64), 'made up', 'made up')
        self.reach, self.held = 0, 0

        def holds(e) -> None: m.reg('rax', self.held if struct.unpack('<I', m.read(m.reg('rdx'), 4))[0] > 21 else 0)
        m.replace(RUNS, lambda e: self.runs()), m.replace(HOLDS, holds), m.mu.ctl_flush_tb()
        self.behaviours = {p: m.pointer(PLAYERS + 8 * p) + BEHAVIOUR for p in (0, 11)}
        self.backwards = 0                       # situations where a run for a save changes how he holds himself

    def runs(self) -> None:                      # how soon he is somewhere
        self.m.write(self.asked, self.m.read(self.m.reg('r8'), 12)), self.m.reg('rax', self.reach)

    def way_to(self, a: tuple, b: tuple) -> float:   # the game's own direction
        self.bodies.put(self.vector, '3f', *a), self.bodies.put(self.vector + 32, '3f', *b)
        self.m.call(DIRECTION, self.vector, self.vector + 16, self.vector + 32)
        return self.whole(self.vector + 16, 'f')[0]

    def fly(self, side: int) -> list[tuple]:
        """300 places of a ball: at rest, rolling, played or high, mostly in his half."""
        r, pick, (half, post) = self.r, self.r.choice, self.half
        x = -side * (half - pick((r.uniform(-1, 20), r.uniform(5, 45), r.uniform(30, 100))))
        at = [x, pick((0.11, 0.11, r.uniform(0.11, 4))), r.uniform(-1, 1) * pick((5, 22, 34))]
        goal = (-side * half, 0, r.uniform(-1, 1) * pick((post, 15)))
        way = pick((r.uniform(0, 360), degrees(at, goal), pick((0, 180)) + r.uniform(-30, 30)))
        speed, up = pick(((0, 0), (r.uniform(0, 5), 0), (r.uniform(4, 25), 0), (r.uniform(5, 25), r.uniform(2, 12)), (r.uniform(8, 25), r.uniform(4, 10))))
        out = []
        for _ in range(300):
            out.append(three(*at))
            at[0] += speed / 54 * math.sin(math.radians(way)); at[2] += speed / 54 * math.cos(math.radians(way)); at[1] += up / 54; up -= 9.8 / 54
            speed *= 0.995
            if at[1] < 0.11: at[1], up = 0.11, -up * 0.5 if up < -1.5 else 0
        return out

    def situation(self) -> dict:
        r, pick = self.r, self.r.choice
        half, post = self.half
        flip = lambda p: int(r.random() < p)
        s = {'me': pick((0, 0, 11)), 'side': pick((1, -1)), 'path': self.fly(1), 'at': 0}
        s['path'] = [three(x * s['side'], y, z) for x, y, z in s['path']]
        me, side, path = s['me'], s['side'], s['path']
        mine, others = [p for p in range(22) if p // 11 == me // 11 and p != me], [p for p in range(22) if p // 11 != me // 11]
        near = lambda at, wide: three(at[0] + r.uniform(-wide, wide), 0, at[2] + r.uniform(-wide, wide))
        behind = (-side * (half + 1), 0, 0)
        ball, soon = path[0], path[11]
        way, far = degrees(behind, soon), math.hypot(soon[0] - behind[0], soon[2])
        him = beyond(behind, way + r.uniform(-1, 1) * pick((0, 3, 30)), min(pick((r.uniform(1, 6), r.uniform(2, 20), r.uniform(2, 20), r.uniform(1, 50))), pick((far, 60))))
        s['owner'] = pick((255, 255, pick(others), pick(others), pick(others), pick(mine), pick(mine), me if flip(0.3) else 255))
        s['next'] = 255 if s['owner'] < 22 else pick((255, pick(others), pick(others), pick(mine), me))
        s['next_play'] = pick((255, s['next'], s['owner'], pick(others)))
        s['next_place'] = pick((near(path[r.randrange(0, 60)], pick((0.2, 3))), near(ball, 1), near(ball, 25)))
        s['ahead_of_him'] = near(ball, pick((1, 6)))
        spread = pick((3, 12, 40))
        s['players'] = [him if p == me else near(ball, 0.8) if p == s['owner'] else near(s['next_place'], 4) if p == s['next'] else near(pick((ball, him, ball)), pick((spread, 6, 60))) for p in range(22)]
        s['step'] = [three(r.uniform(-0.1, 0.1) * k, 0, r.uniform(-0.1, 0.1) * k) for k in (r.choice((0, 1, 1)) for _ in range(22))]
        s['face'] = [f32((degrees(at, ball) + r.uniform(-1, 1) * pick((10, 60, 180))) % 360) for at in s['players']]
        s['action'] = [pick((2, 2, 3, 3, 3, 3, 56, 61, 69, 71, 0)) if p == me else pick((2, 2, 4, 5, 6, 7, 8, 9, 10, 10, 18, 3, 54, 14)) for p in range(22)]
        s['played'] = [r.randrange(0, 40) for _ in range(22)]
        s['touch'] = [pick((0, n + r.randrange(0, 40), n + r.randrange(0, 12), r.randrange(1, 60))) for n in s['played']]
        s['gait'] = [r.randrange(0, 6) for _ in range(22)]
        s['height'] = [r.randrange(165, 205) for _ in range(22)]
        s['limb'] = [pick((0, 1, 10, 10)) for _ in range(22)]
        towards = lambda at: f32((pick((degrees(at, him), degrees(at, behind))) + r.uniform(-1, 1) * pick((5, 30, 180))) % 360)
        s['ways'] = [three(towards(at), r.uniform(0, 110), towards(at)) for at in s['players']]
        s['aim'] = [near(at, 4) if flip(0.5) else near(behind, 8) for at in s['players']]
        s['sees'] = [near(ball, 10) if flip(0.5) else beyond(at, pick((90, 270)) + r.uniform(-30, 30), 10) for at in s['players']]
        fast, order = pick((5, 40, 100, 300)), []
        for team in (0, 1):
            squad = list(range(11 * team, 11 * team + 11)); r.shuffle(squad)
            if flip(0.6) and s['next'] in squad: squad.remove(s['next']); squad.insert(0, s['next'])
            order.append(list(zip(squad, sorted(f32(min(250, r.uniform(0, fast))) for _ in squad))))
        s['order'] = order
        s['plays'] = [1 if p == me else int(not flip(0.04)) for p in range(22)]
        s['has'], s['has_frames'], s['phase_frames'], s['frame'] = flip(0.35), r.randrange(0, 200), pick((r.randrange(0, 60), 1000)), r.randrange(1000, 5000)
        s['last_line'], s['defence'] = f32(-side * r.uniform(-20, 53)), f32(-r.uniform(-10, 48))
        s['alone'] = flip(0.3)
        kind, by = pick((1, 2, 3, 16, 5, 7, 4, 8)), pick((me // 11, 1 - me // 11, 1 - me // 11, 2))
        s['log'] = kind, by, pick((0, 0, 5, 9)), s['frame'] - pick((0, 3, 8, 20, 60))
        s['log_place'] = tuple(int(16 * v) / 16 for v in near(ball, pick((2, 30))))
        s['beaten'], s['beaten_from'], s['flag'], s['style'] = flip(0.1), r.randrange(0, 90), pick((0, 0, 1)), r.randrange(0, 8)
        s['before'], s['hands'], s['held'], s['ability'], s['bits'], s['clip'] = pick((62, 1, 77, 0)), int(not flip(0.05)), flip(0.1), pick((45, 60, 99, r.randrange(40, 100))), pick((0, 0, 1, 2)), 1762 if flip(0.05) else 100
        s['stops'] = three(*(r.uniform(-0.3, 0.3) for _ in 'xyz'))
        s['way'] = pick(([], [him, near(him, 2)], [him, near(him, 1), near(him, 6)]))
        s['kmh'], s['way_action'] = r.uniform(0, 30), pick((2, 2, 3))
        s['reach'] = r.randrange(0, 60)
        return s

    def penalty(self, s: dict) -> None:
        """Makes a penalty out of it: before the kick or after it, mostly against his side; or a scene that the game stages."""
        r, pick, side, me = self.r, self.r.choice, s['side'], s['me']
        half, _ = self.half
        flip = lambda p: int(r.random() < p)
        who = me // 11 if flip(0.15) else 1 - me // 11
        phase, state, restart = pick((3, 1)), 9 if flip(0.15) else 0, 6
        taker = pick([p for p in range(11 * who, 11 * who + 11) if p != me]) if flip(0.9) else 255
        spot = three(-side * (half - 11), 0.11, 0)
        if phase == 1:
            end, flies = three(-side * (half + 0.1), r.uniform(0.11, 2.5), r.uniform(-4, 4)), r.randrange(15, 40)
            gone = r.randrange(0, flies)
            s['path'] = [three(*(a + (b - a) * min(1.2, (n + gone) / flies) for a, b in zip(spot, end))) for n in range(300)]
            s['log'] = 5, who, taker % 11 if taker < 22 else 0, s['frame'] - gone
        else: s['path'], s['step'][me] = [spot] * 300, pick((s['step'][me], (0.0, 0.0, 0.0)))
        if flip(0.7): s['players'][me] = three(-side * (half - r.uniform(0, 1)), 0, r.uniform(-1, 1) * pick((0.1, 1, 4)))
        if taker < 22:
            s['players'][taker], s['action'][taker] = beyond(spot, r.uniform(0, 360), r.uniform(0.2, 5)), pick((54, 54, 53, 2))
            s['touch'][taker] = pick((0, s['played'][taker] + r.randrange(0, 30), max(0, s['played'][taker] + r.randrange(-9, 1))))
        s['penalty'] = state, phase, pick((6, 0)) if phase == 1 else 6, who, taker, pick((6, 6, 6, 0)) if phase == 1 else 0

    def lay_out(self, s: dict) -> tuple[list, list, tuple]:
        """Writes the situation; the players and the ball's path as the port gets them, and its velocity."""
        m, put, whole, lists = self.m, self.bodies.put, self.whole, self.lists
        me, side, at = s['me'], s['side'], s['at']
        team, half = me // 11, self.half[0]
        path = [s['path'][min(at + n, 299)] for n in range(POINTS)]
        ball = path[0]
        for n in range(250): put(self.ball + 136 + 40 * n, '3f', *path[min(n, POINTS - 1)])
        velocity = three(*((b - a) * 54 for a, b in zip(path[0], path[1])))
        put(self.ball + 10568, '3f', *velocity), put(self.vector, '3f', *velocity), m.call(0x14046F230, self.vector, self.vector + 16), m.write(self.ball + 10564, m.read(self.vector + 16, 4))
        put(self.ball + 10140, 'i', s['owner'])
        players = []
        for p in range(22):
            data, state, mind, stat = self.data(p), self.table(6600, p), self.minds[p], self.stats[p]
            work = 63 if p == me else 1
            clip = s['clip'] if p == me else 100
            put(state + 1, 'B', s['action'][p]), put(state + 5, 'B', s['limb'][p]), put(state + 8, 'I', 0), put(state + 24, '3h', clip, s['played'][p], s['touch'][p]), put(state + 57, 'B', 2), put(state + 64, 'B', s['gait'][p])
            put(state + 84, 'f', s['ways'][p][1]), put(state + 284, '3f', s['ways'][p][0], s['ways'][p][0], s['ways'][p][2])
            put(data + 4, 'B', 0), put(data + 8, '3f', *s['aim'][p]), put(data + 1364, 'f', s['face'][p]), put(data + 1372, '3f', *s['players'][p]), put(data + 1396, '3f', *s['step'][p]), put(data + 1456, 'i', s['gait'][p])
            put(data + 1488, 'i', work), put(data + 1516, '3f', *s['sees'][p]), put(mind + 4775, 'B', s['height'][p]), put(stat + 49, 'B', s['height'][p]), put(self.info + 5960 + p, 'B', s['plays'][p])
            players.append((*s['players'][p], *s['step'][p], *s['aim'][p], s['face'][p], s['action'][p], clip, 0, s['played'][p], s['touch'][p], 0, 0, work, s['gait'][p], s['height'][p], 40))
        him, data, mind = s['players'][me], self.data(me), self.minds[me]
        # his way
        self.lay(self.way, s['way'])
        put(self.way + 1020, '2f', s['kmh'], s['kmh']), put(self.way + 1036, 'f', s['kmh'])
        for leg in range(3): put(self.way + 1020 + 16 * leg, 'fi', s['kmh'], s['way_action'])
        m.write(data + 264, m.read(self.way + 264, 1364 - 264)), m.write(data + 3, m.read(self.way + 3, 1))
        points = whole(self.way + 4, 'B')[0]
        put(data + 4, 'B', points), m.write(data + 24, m.read(self.way + 24, 12 * 20))
        if not points: put(data + 8, '3f', *s['aim'][me])
        players[me] = (*players[me][:6], *(whole(self.way + 24 + 12 * (points - 1), '3f') if points else s['aim'][me]), *players[me][9:])
        put(data + 1492, 'i', s['before']), put(data + 1540, '2i', s['flag'], s['style'])
        # the lists
        goal, square = (f32(-side * half), 0, 0), lambda a, b: f32(f32(f32(a[2] - b[2]) ** 2) + f32(f32(a[0] - b[0]) ** 2))
        self.bodies.board.fill()
        put(lists + 149548, '3f3i', *s['next_place'], s['next_play'], s['next'], 0)
        put(lists + 141524, '2f', 270, 90)
        for t in (0, 1):
            for i, (p, frames) in enumerate(s['order'][t]):
                put(lists + 149568 + 88 * t + 8 * i, 'if', p, frames)
                if p < 22: put(lists + 149568 + 178 + p, 'B', i)
        put(lists + 155676, 'i', s['owner']), put(lists + 152058, '2B', s['hands'], s['hands']), put(lists + 64 + 20 * team, 'f', s['last_line'])
        # the match, his side and he
        state, phase, restart, who, taker, logged = s.get('penalty', NO_PENALTY)
        put(self.info + 4456, '2i', state, phase), put(self.info + 4504, '2i', s['frame'], s['phase_frames']), put(self.info + 5460, '3i', restart, who, 0), put(self.info + 5948, 'i', taker)
        for t in (0, 1):
            squad, up = self.squad[t], side if t == team else -side
            put(squad + 592, 'f', 90 if up > 0 else 270), put(squad + 596, 'b', up), put(squad + 597, 'B', s['has'] if t == team else 1 - s['has']), put(squad + 536, 'i', s['has_frames'] if (t == team) == bool(s['has']) else 0)
            put(squad + 34652, 'f', s['defence']), put(squad + 46814, 'B', s['alone'] if t == team else 0), put(squad + 47266, 'B', 0), put(squad + 19412, '11i', 0, *range(1, 11))
        kind, by, number, when = s['log']
        put(self.log, '3i', kind, by, number), put(self.log + 16, 'i', when), put(self.log + 28, 'i', logged), put(self.log + 80, '3h', *(int(16 * v) for v in s['log_place']))
        put(mind + 4796, '3f', *s['stops']), put(mind + 4905, 'B', s['beaten']), put(mind + 4908, 'i', s['beaten_from'])
        put(self.stats[me] + 22, 'B', s['ability']), put(self.stats[me] + 72, 'I', (0, 1 << 19, 1 << 20)[s['bits']])
        for t in (0, 1):
            for p, frames in s['order'][t]:
                if p < 22: put(self.minds[p] + 5176, 'i', int(frames))
        if s['owner'] < 22: put(self.minds[s['owner']] + 5140, '3f', *s['ahead_of_him'])
        put(self.circumstances + 4, 'i', me), put(self.circumstances + 40, 'Q', 0), put(self.circumstances + 64, 'Q', m.pointer(m.pointer(PLAYERS + 8 * me) + 2008)), put(self.random, '8I', *(s['seed'],) * 8)
        put(self.decided, '1664i', *(0,) * 1664), put(self.decided + 6592, 'Q', self.random), put(self.decided + 2164, 'i', 63), put(self.decided + 2252, 'i', 8), put(self.asked, '3f', 0, 0, 0)
        self.reach, self.held = s['reach'], s['held']
        return players, path, velocity

    def measure(self, s: dict) -> tuple[bytes, bytes]:
        m, put, whole = self.m, self.bodies.put, self.whole
        players, path, velocity = self.lay_out(s)
        me, side = s['me'], s['side']
        team, data, (kind, by, number, when) = me // 11, self.data(me), s['log']
        thing = self.behaviours[me]
        remembered = lambda: tuple(v for offset, kind in FIELDS for v in whole(thing + offset, kind))
        logged = whole(self.log + 80, '3h')
        state, phase, *restart = s.get('penalty', NO_PENALTY)
        given = struct.pack(GIVEN, s['owner'], s['next'], phase, s['frame'], *s['next_place'], *(v for p in players for v in p), *(v for t in (0, 1) for row in s['order'][t] for v in row),
                            *(v for p in range(22) for v in (*s['sees'][p], s['limb'][p], *s['ways'][p])), *(v for p in path for v in p), *velocity,
                            me, side, s['ability'], s['bits'] == 1, s['bits'] == 2, s['has'], s['has_frames'], s['phase_frames'], *s['plays'], *(p % 11 != 0 for p in range(22)), s['last_line'], s['defence'], s['alone'],
                            kind, by, when, *(v / 16 for v in logged), by < 2 and 11 * by + number == me, s['beaten'], s['beaten_from'], s['flag'], *s['sees'][me], s['style'], *s['stops'], 63, s['before'], s['hands'], s['held'],
                            *self.packed(), s['next_play'], *s['ahead_of_him'], s['reach'], s['seed'], *remembered(), state == 9, *restart)
        def run(f: int, *args) -> int:
            done = m.call(f, *args)
            if not done.ok: sys.exit(f'the original stopped in {f:x}: ' + done.stop)
            return done.rax
        alone = run(ALONE, self.bodies.shared, team) & 0xFF
        put(self.action, 'i', 94)                # none: then a goalkeeper gets 3
        run(PLACES, thing, self.circumstances, self.decided, self.decided, self.target, self.pace, self.action)
        target, pace, action = whole(self.target, '3f'), whole(self.pace)[0], whole(self.action)[0]
        if action == 94: action = 3
        run(LOOKS, thing, self.circumstances, self.target, self.looks)
        put(self.order + 32, '3f', *target)
        bearing = run(BEARING, self.circumstances, self.decided, self.order, data) & 0xFFFFFFFF
        put(self.decided + 2164, 'i', 77), put(self.order, 'i', 77), put(data + 1488, 'i', 77)          # the same on a run for a save
        saving = run(BEARING, self.circumstances, self.decided, self.order, data) & 0xFFFFFFFF
        self.backwards += saving != bearing
        corners = whole(self.decided + ROUTE + 1012, 'B')[0]
        if corners == 1: corners = 0             # begun and given up: 0x142106110 takes no way that has not been ended
        way = [v for i in range(3) for v in (whole(self.decided + ROUTE + 288 + 36 * i, '3f') if i < corners else (0, 0, 0))]
        s['target'], s['pace'], s['chosen'] = target, pace, action
        after = struct.pack(OUT, *remembered(), *target, *whole(self.looks, '3f'), pace, action, corners, *way, *whole(self.asked, '3f'), bearing, saving, alone, whole(self.random + 12, 'I')[0])
        return given, after

    def goes_on(self, s: dict) -> None:
        r, pick = self.r, self.r.choice
        frames, me = pick((1, 1, 1, 2, 6, 14)), s['me']
        s['at'] = min(s['at'] + frames, 200)
        s['frame'] += frames
        s['players'] = [three(*(a + frames * b for a, b in zip(at, step))) for at, step in zip(s['players'], s['step'])]
        far, speed = math.hypot(*(a - b for a, b in zip(s['target'], s['players'][me]))), (0, 1.4, 3, 4.5, 7)[s['pace']] / 54
        if far > 0.01: s['step'][me] = three(*((a - b) / far * min(speed, far) for a, b in zip(s['target'], s['players'][me])))
        s['gait'][me] = pick((s['pace'], s['pace'], r.randrange(0, 6)))
        if r.random() < 0.5: s['action'][me] = s['chosen']
        s['played'] = [n + frames for n in s['played']]
        if r.random() < 0.2: s['owner'] = pick((255, r.randrange(0, 22))); s['next'] = 255 if s['owner'] < 22 else r.randrange(0, 22)
        s['way'] = pick((s['way'], [s['players'][me], s['target']]))
        s['kmh'] = (0, 5, 11, 16, 28)[s['pace']]


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen = Places(m, r), [], collections.Counter()
    for _ in range(int(count)):
        s = k.situation()
        if r.random() < 0.3: k.penalty(s); seen['penalties'] += 1
        thing = k.behaviours[s['me']]
        for offset, kind in FIELDS: k.bodies.put(thing + offset, kind, *(0,) * (3 if kind == '3f' else 1))
        k.bodies.put(thing + 148, 'f', -1), k.bodies.put(thing + 137, 'B', 0)
        for _ in range(r.randrange(1, 9)):
            s['seed'] = r.randrange(0, 1 << 31)
            frames.append(k.measure(s))
            out = struct.unpack(OUT, frames[-1][1])
            size = len(struct.unpack('<' + MEMORY, bytes(struct.calcsize('<' + MEMORY))))
            seen['rule', out[0]] += 1; seen['pace', out[size + 6]] += 1; seen['action', out[size + 7]] += 1; seen['bearing', out[-3]] += 1
            seen['bends'] += out[size + 8] > 0; seen['on the line'] += out[19]; seen['sees a kick'] += out[13] >= 0; seen['nearer side'] += out[17] == s['frame']; seen['asks how soon'] += any(out[-6:-3]); seen['left alone'] += out[-2]
            k.goes_on(s)
    seen['backwards on a saving run'] = k.backwards
    print({(n if isinstance(n, str) else ' '.join(map(str, n))): seen[n] for n in sorted(seen, key=str)})
    return compare(library, 'keeper_place', [frames], GIVEN, OUT, store, [m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 88)], near=2e-4)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
