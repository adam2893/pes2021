#!/usr/bin/env python3
"""Who runs without the ball (runs.h) against the original in a recorded match: each time a team thinks, the original's manager of the runs is asked, with the kinds of runs that the port has.

usage: runs_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [print=<n>] [made_up=<n>] [seed=<n>] [pad=1] [store=<file> [stored=<n>]]
The options are those of marking_live.py. Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import math
import struct
import sys

from delay_live import DelayCheck, main
from marking_live import TEAM
from shape_live import MEN, NOBODY, SHAPE, call

MANAGER, SIZE, SELECTORS, KINDS = 0x140525530, 0x2C00, 0x2AA0, (38, 39)           # the kinds that the port has; the others are taken out of the original's list
ANSWER = (('leader', 0, 8, '2i'), ('overlaps', 8, 12, 'i'), ('rests', 12, 56, '11i'), ('pulled', 56, 100, '11i'),
          *((f'man {n}', 100 + 120 * n, 220 + 120 * n, 'i' * 14 + 'fffifff' + 'i' * 9) for n in range(MEN)))


class RunsCheck(DelayCheck):
    WORK, ANSWER = 'runs', ANSWER

    def __init__(self, play, *more) -> None:
        super().__init__(play, *more)
        self.managers: dict[int, tuple[int, int]] = {}
        play.m.on(MANAGER, lambda e: self.managers.__setitem__(play.m.reg('r8') & 0xFFFFFFFF, (play.m.reg('rcx'), play.m.pointer(play.m.reg('rsp') + 0x28))))

    def runs(self, context: int, side: int, team: int) -> bytes:
        """RunSight."""
        m, s, g, ask = self.m, self.s, self.s.get, self.s.ask
        own, other, kept, first = s.team[side], s.team[1 - side], m.pointer(context + 24), MEN * side
        small = lambda v: v if 0 <= v < 22 else NOBODY
        given = [type(self).orders(self, own)]
        def man(p: int) -> bytes:
            """RunMan."""
            b, whose, listed = s.stats[p], p // MEN, lambda ability: ask(0x140A61E00, context, p, ability) & 0xFF
            ask(0x140A760E0, s.data[p], s.data[p] + 1372)
            left = s.xmm0
            return struct.pack('<if2if9i2i', g(b + 192, 'i'), left, g(b + 196, 'B'), g(b + 20, 'i'), g(b + 56, 'f'), g(b + 69, 'B'), g(b + 72, 'i'), g(b + 5036, 'i'), small(g(b + 5060, 'i')), g(b + 5268, 'i'), small(g(b + 5264, 'i')),
                               listed(20), ask(0x140A64230, p, 6, s.roster[whose]) & 0xFF, g(s.live[p] + 38, 'B'), g(s.live[p] + 52, 'B'), ask(0x140A62D90, context, p, 0) & 0xFFFFFFFF == 1624)
        given += [man(first + n) for n in range(MEN)]
        worth = dict(struct.iter_unpack('<if', m.read(team + 49248, 176)))
        for n in range(MEN):
            sent = [ask(0x140A41B30, t, 1, n) & 0xFF != 0 and ask(0x140A41B80, t, 1, first + n) & 0xFF == 0 for t in (own, team)]
            given.append(struct.pack('<6if', *sent, *(g(team + at, 'I') >> n & 1 for at in (47288, 49448)), *(g(team + at + 4 * n, 'i') for at in (46920, 46964)), worth.get(first + n, 0.0)))
        for at in (142524, 142724):
            far = dict(struct.iter_unpack('<if', m.read(kept + at, 176)))
            given.append(struct.pack('<22f', *(far.get(p, 1e6) for p in range(22))))
        touch = ask(0x140A3E190, m.pointer(context + 224), 0)
        given.append(struct.pack('<3f', *(v * 0.0625 for v in g(touch + 80, '3h'))))
        sent = lambda t: small(g(t + 47316, 'i')) if g(t + 47336, 'B') else NOBODY
        by = s.whom(0x1405969B0, context, side)
        free = (g(s.action[by] + 36, 'H'), g(s.action[by] + 8, 'I') >> 26 & 1) if by < 22 else (0, 0)
        given.append(struct.pack('<16i', sent(own), g(own + 47140, 'i'), s.whom(0x140A62360, context, side, 1), g(other + 42252, 'i'), g(own + 46815, 'B'), g(own + 42248, 'i'), g(own + 46816, 'B'), g(team + 597, 'B'), g(team + 47266, 'B'),
                                 g(team + 47140, 'i'), g(team + 46838, 'B'), g(team + 47268, 'B'), *free, small(g(team + 120, 'i')), sent(team)) + m.read(team + 47324, 12))
        count = g(kept + 117516, 'i')
        return b''.join(given) + struct.pack('<i', count) + m.read(kept + 117520, 20 * count) + b''.join(man(MEN * (1 - side) + n) for n in range(MEN))

    def memory_of(self, manager: int) -> bytes:
        """RunMemory."""
        g = self.s.get
        return struct.pack('<3i', min(g(manager + 0x17B0, 'I'), NOBODY), g(manager + 0x1810, 'i'), g(manager + 8 + 4 * 39, 'i')) + self.m.read(manager + 0x17B4, 88)

    def defence(self, context: int, side: int, touch: int) -> None:
        """The team has the ball, and attacks."""
        super().defence(context, side, touch)
        m, s, r, g = self.m, self.s, self.r, self.s.get
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        kept, first, second, info = m.pointer(context + 24), MEN * side, MEN * (1 - side), s.info
        own, other, working = s.team[side], s.team[1 - side], self.working
        up, now, (line, half) = g(own + 596, 'b'), g(info + 4504, 'i'), g(s.pitch, '2f')
        inside = lambda x, z: (max(-line, min(line, x)), 0.0, max(-half, min(half, z)))
        both = lambda at, form, *v: (put(own + at, form, *v), put(working + at, form, *v))
        ball = inside(up * r.choice((r.uniform(-20, line), r.uniform(15, line), r.uniform(33, line))), r.choice((1, -1)) * r.choice((r.uniform(0, half), r.uniform(18, half))))
        places = {first + n: inside(ball[0] + up * r.uniform(-28, 18), r.uniform(-half, half)) for n in range(MEN)}
        places |= {second + n: inside(ball[0] + up * r.uniform(-6, 30), r.uniform(-half, half) * r.choice((1, 0.6))) for n in range(MEN)}
        if r.random() < 0.6:
            for p in (*r.sample(range(first, first + MEN), 4), *r.sample(range(second, second + MEN), 4)): places[p] = inside(up * r.uniform(line - 24, line - 2), r.uniform(-18, 18))
        leader = first + r.randrange(1, MEN)
        places[leader] = inside(ball[0] + r.gauss(0, 0.6), ball[2] + r.gauss(0, 0.6))
        back = first + r.choice([n for n in range(1, MEN) if first + n != leader])                                   # the full back who goes past him
        if r.random() < 0.8: places[back] = inside(ball[0] - up * r.uniform(-4, 16), math.copysign(min(half, abs(ball[2]) + r.uniform(-6, 14)), ball[2]))
        attack = 90 if up == 1 else 270
        for p, place in places.items():
            d, way, step = s.data[p], (r.uniform(0, 360) if r.random() < 0.4 else attack + r.gauss(0, 35)) % 360, r.choice((0, 5, 14, 20, 27)) / 3.6 / 54
            put(d + 1372, '3f', *place), put(d + 1364, 'f', (way + r.gauss(0, 30)) % 360), put(d + 1396, '3f', step * math.sin(math.radians(way)), 0, step * math.cos(math.radians(way)))
            count = r.choice((0, 2, 3)) if g(d + 4, 'B') else 0
            put(d + 3, 'B', 0), put(d + 4, 'B', count), put(d + 1012, 'B', count != 0)
            end = inside(place[0] + up * r.uniform(-3, 20), place[2] + r.gauss(0, 7))
            for n in range(count): put(d + 24 + 12 * n, '3f', *(a + (b - a) * (n + 1) / count for a, b in zip(place, end)))
            put(d + 8, '3f', *(end if count else place)), m.write(s.stats[p] + 4784, m.read(s.ask(0x140A76240, d), 12))
            put(s.action[p] + 1, 'B', r.choice((2, 2, 2, 3, 3, 3, 3, 7, 8, 9, 72, 15))), put(d + 1488, 'i', r.choice((1, 1, 1, 4, 5, 17, 38, 38, 39, 39, 30)))
            put(s.action[p] + 284, 'f', r.uniform(0, 360))
        was, lift = g(s.ball + 136, '3f'), r.choice((0.1, 0.1, 0.1, 0.9, 1.7))
        for n in range(250):
            x, y, z = g(s.ball + 136 + 40 * n, '3f')
            put(s.ball + 136 + 40 * n, '3f', x - was[0] + ball[0], max(0.1, y - was[1] + lift), z - was[2] + ball[2])
        put(kept + 149548, '3f', ball[0], lift, ball[2])
        put(kept + 155676, 'i', r.choice((leader, leader, leader, NOBODY))), put(kept + 149564, 'i', r.choice((NOBODY, leader, leader, r.randrange(22)))), put(own + 120, 'i', r.choice((leader, leader, leader, NOBODY)))
        both(597, 'B', r.random() < 0.97), put(working + 120, 'i', g(own + 120, 'i')), put(info + 4460, 'i', r.choice((1,) * 12 + (3,))), put(info + 4564, 'i', r.choice((0, 1, 2)))
        ahead = sorted((up * places[second + n][0] for n in range(1, MEN)), reverse=True)
        put(kept + 56 + 20 * (1 - side) + 8, 'f', up * max(ahead[1], 0.0, up * ball[0] if r.random() < 0.3 else 0.0))      # their offside line
        for n in range(MEN):
            b, d, p = s.stats[first + n], s.data[first + n], first + n
            put(b + 192, 'i', r.choice((0, 1, 2, 4, 6, 7, 8, 9, 10))), put(b + 196, 'B', r.random() < 0.05), put(b + 20, 'i', r.choice((1, 2, 8, 9, 10, 31, 37))), put(b + 56, 'f', r.uniform(0, 360)), put(b + 69, 'B', r.choice((0, 1, 2, 3)))
            put(b + 72, 'i', r.choice((25, 24, 20))), put(b + 5036, 'i', r.choice((25, 25, 24))), put(b + 5060, 'i', r.choice((NOBODY, first + r.randrange(MEN)))), put(b + 5268, 'i', r.choice((4, 4, 4, 0, 1, 2, 3))), put(b + 5264, 'i', r.choice((NOBODY, first + r.randrange(MEN))))
            put(b + 28, 'i', r.choice((NOBODY, NOBODY, first + r.randrange(MEN))))
            for t in (own, working):
                task = r.choice((0, 0, 1, 1, 1, 17, 34, 38, 38, 39, 16, 36)) if t == own or r.random() < 0.3 else g(own + 41632 + 4 * n, 'i')
                since = now - r.choice((0, 1, 20, 60, 120, 200))
                put(t + 41632 + 4 * n, 'i', task), put(t + 41676 + 52 * n, '13i', *(v for k in range(4) for v in (task, since, now)), r.randrange(4))
                put(t + 648 + 64 * n, 'B', r.choice((0, 2, 5, 6, 7) if task == 38 else (0, 0, 16)))
                put(t + 652 + 64 * n, '2i', r.choice((0, 0, 1)), r.choice((0, 0, 0, 1))), put(t + 668 + 64 * n, 'B', r.random() < 0.1)
                put(t + 46920 + 4 * n, 'i', r.choice((48, 48, 48, 36, 0))), put(t + 46964 + 4 * n, 'i', r.choice((0, 0, 1, 34)))
        for t in (own, working):
            put(t + 47140, 'i', r.choice((3, 3, 0, 1, 2))), put(t + 46838, 'B', r.random() < 0.3), put(t + 46816, 'B', r.random() < 0.2), put(t + 46815, 'B', r.random() < 0.3), put(t + 42248, 'i', r.choice((1, 1, 2, 0)))
            put(t + 47268, 'B', r.choice((0, 1, 2, 2, 3, 4))), put(t + 47288, 'I', r.getrandbits(11) & r.getrandbits(11)), put(t + 49448, 'H', r.getrandbits(11) & r.getrandbits(11) & r.getrandbits(11))
            put(t + 47316, 'i', r.choice((NOBODY, first + r.randrange(MEN)))), put(t + 47324, '3f', *inside(up * r.uniform(36, line), r.uniform(-16, 16))), put(t + 47336, 'B', r.random() < 0.15)
            put(t + 36160, 'i', r.choice((back, back, back, NOBODY, first + r.randrange(MEN))))
            for n in range(MEN): put(t + 19456 + 4 * n, 'i', r.choice((1, 2, 2, 3, 4, 5, 6, 7, 8, 9, 9)) if n else 0)
            put(t + 19456 + 4 * (back - first), 'i', r.choice((2, 2, 2, 5, 8)))
            for n in range(5): put(t + 47352 + 40 + 8 * n, '2i', r.getrandbits(11) & r.getrandbits(11) & r.getrandbits(11) & r.getrandbits(11), NOBODY)
        put(other + 42252, 'i', r.choice((0, 1, 2, 5)))
        put(touch, 'i', r.choice((1, 2, 3, 3, 6, 6, 6, 7, 9, 16))), put(touch + 28, 'i', r.choice((0, 0, 0, 3, 5))), put(touch + 64, 'i', r.choice((0, 0, 3, 4))), put(touch + 16, 'i', now - r.choice((0, 1, 2, 10, 17, 18, 40)))
        for n in range(4): put(kept + 154872 + 16 * side + 4 * n, 'i', r.choice((0, 0, 0, 0, 1, 3, 4, 5, 6, 7)))
        for p in range(22):
            put(s.stats[p] + 4772, 'B', r.choice((0, 1, 2, 3, 4, 4)))
        for at, far in ((142524, lambda z: abs(half - z)), (142724, lambda z: abs(-half - z))):
            for t in range(2):
                listed = sorted((far(places[p][2]), p) for p in range(MEN * t, MEN * t + MEN) if g(info + 5960 + p, 'B'))
                for n in range(MEN): put(kept + at + 88 * t + 8 * n, 'if', *((listed[n][1], listed[n][0]) if n < len(listed) else (NOBODY, 1e6)))
                for n, (_, p) in enumerate(listed): put(kept + at + 178 + p, 'B', n)

    def more(self, at: int, team: int, context: int, side: int) -> None:
        self.working = team
        super().more(at, team, context, side)

    def rank(self, kept: int) -> None:
        """Whoever is not on the pitch is in none of the lists."""
        super().rank(kept)
        m, g = self.m, self.s.get
        for where in (149260, 149568, 141548, 141748, 142036, 142236, *(142924 + 200 * p for p in range(22))):
            for t in range(2):
                listed = [x for x in struct.iter_unpack('<if', m.read(kept + where + 88 * t, 88)) if 0 <= x[0] < 22 and g(self.s.info + 5960 + x[0], 'B')]
                m.write(kept + where + 88 * t, b''.join(struct.pack('<if', *x) for x in listed + [(NOBODY, 0.0 if where >= 142924 and where < 142924 + 200 * 22 else 1e6)] * (MEN - len(listed))))
                for n, (p, _) in enumerate(listed): m.write(kept + where + 178 + p, bytes([n]))
                for p in {*range(MEN * t, MEN * t + MEN)} - {x[0] for x in listed}: m.write(kept + where + 178 + p, bytes([MEN - 1]))      # where the original finds that he is nowhere

    def each(self, name: str, at: int, asked: int, team: int) -> None:
        m, s, g, r = self.m, self.s, self.s.get, self.r
        side, context = g(asked + 16, 'i'), m.pointer(asked)
        if side not in self.managers: return
        manager, files = self.managers[side]
        m.write(team + 540, m.read(s.info + 4504, 4))                            # the team's own number of the frame, which the orders are kept with
        kinds = [g(manager + SELECTORS + 16 * n, 'i') for n in range(11)]
        chosen = [m.pointer(manager + SELECTORS + 16 * n + 8) for n, kind in enumerate(kinds) if kind in KINDS]
        saved = [(where, m.read(where, size)) for where, size in ((manager, SIZE), (team, TEAM), *((x, 2048) for x in chosen))]
        for n, kind in enumerate(kinds):
            if kind not in KINDS: m.write(manager + SELECTORS + 16 * n + 8, bytes(8))
        if name == 'made up':
            m.write(manager + 0x17B0, struct.pack('<I', r.choice((g(manager + 0x17B0, 'I'), NOBODY)))), m.write(manager + 0x1810, struct.pack('<i', r.choice((g(manager + 0x1810, 'i'), -1))))
            m.write(manager + 8 + 4 * 39, struct.pack('<i', r.choice((0, 1, 2)))), m.write(manager + 0x17B4, struct.pack('<22i', *(r.choice((0, 0, 1, 40)) for _ in range(22))))
        given = [*self.given(at, asked, team, context, side, 0), self.defender(at, asked, team, context, side), self.closer(at, asked, team, context, side), m.read(s.ball, 10640), m.read(team + 3144, SHAPE), self.runs(context, side, team)]
        before = self.memory_of(manager) + type(self).orders(self, team)
        s.ask(MANAGER, manager, team, side, context, files)
        want = self.memory_of(manager) + type(self).orders(self, team)
        for where, old in saved: m.write(where, old)
        blocks = [*given, before, bytes(len(want))]
        out = call(self.port, b'runs', blocks)[14]
        if out == want: self.calls['runs'].append([(b, want if k == 14 else b) for k, b in enumerate(blocks)])
        tasks = [[struct.unpack_from('<i', v, 100 + 120 * n)[0] for n in range(MEN)] for v in (before, want, out)]
        about = side, 'leader', *struct.unpack_from('<3i', want), 'before, original, port', *tasks
        for what, a, b, form in self.ANSWER: self.compare(f'{name} {what}', about, want[a:b], out[a:b], form)
        for kind in KINDS:
            was, now = ([t == kind for t in tasks[k]] for k in (0, 1))
            self.seen[f'  {name} {kind} begun'] += sum(b and not a for a, b in zip(was, now))
            self.seen[f'  {name} {kind} ended'] += sum(a and not b for a, b in zip(was, now))
            self.seen[f'  {name} {kind} goes on'] += sum(a and b for a, b in zip(was, now))
        for n in range(MEN):
            if tasks[1][n] == 38 != tasks[0][n]: self.seen[f"  {name} 38 begun, post {struct.unpack_from('<i', want, 100 + 120 * n + 84)[0]}"] += 1


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:], kind=RunsCheck))
