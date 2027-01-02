#!/usr/bin/env python3
"""How a man goes and gets the ball (get_ball.h) against the original in a recorded match: each time a team thinks, its men are asked what they would do in that work, several frames in a row; and wherever a man
of the recorded match is at it himself, his own frame is compared.

usage: get_ball_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [print=<n>] [made_up=<n>] [seed=<n>] [pad=1] [men=<n>] [turns=<n>] [store=<file> [stored=<n>]]
made_up, seed, pad: as in marking_live.py. men: how many of a made-up situation; turns: for how many frames each.
All that he keeps (GetBallMemory) goes in as the original has it and is compared after the frame, field by field. In the made-up situations his own movement is made up too: how long he needs to a place, and how
far from him he has the ball there. Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import ctypes
import math
import struct
import sys

from unicorn.x86_const import UC_X86_REG_RIP, UC_X86_REG_XMM2

from command_check import write_calls
from delay_live import DelayCheck
from duel_check import path
from holder_live import nobody_at_a_pad
from shape_live import MEN, NOBODY, Play, call, f32

PLAYERS, OBJECT_AT, SIZE, METHODS = 0x1436F3FC0, 53824, 11144, 0x1426301E0       # the object of this work in that of the player
FRAME, RESET, INSIDE, STYLE, COMMON_FRAME = 0x14094E0E0, 0x14094E610, 0x14094E3A0, 0x14094E550, 0x1405141F0
ESTIMATE, AHEAD, NEXT_KICK, HURRIES, ORDER = 0x1406B9270, 0x1406B3CB0, 0x140934AB0, 0x140934220, 0x140A84F20
SHORT_ENERGY, MEAN_STEP, EXPECTED, WAY_END, OWN_KMH, COLLIDED, SINCE, RECEIVER = 0x140A581C0, 0x140A6C780, 0x140A6C6D0, 0x140A76240, 0x140477130, 0x140A57930, 0x140A51320, 0x140A3E900
EMPTIES, ADDS, ENDS = 0x140A76270, 0x140A75030, 0x140A750A0
STATE, STOP, ASIDE, OPPONENT, AT = 112, 112 + 1552, 112 + 3176, 112 + 7680, 112 + 9304
ROUTE = (('pace', 1372, 'i'), ('watches', 1376, 'i'), ('look', 1380, '3f'), ('second', 1392, '3f'), ('frames', 1404, 'i'), ('active', 1408, 'B'))
# GetBallMemory: name, where the original has it, how.
MEMORY = (
    *((f'run.{n}', STATE + at, form) for n, at, form in (*ROUTE, ('plan.pace', 1416, 'i'), ('plan.watches', 1420, 'i'), ('plan.place', 1424, '3f'), ('plan.made_for', 1436, '3f'), ('plan.then', 1448, '3f'), ('plan.kind', 1460, 'i'),
        ('plan.frame', 1464, 'i'), ('settled', 1468, 'B'), ('lets_pass', 1470, 'B'), ('cuts', 1471, 'B'), ('cut_to', 1476, '3f'), ('place', 1488, '3f'), ('frame', 1500, 'i'), ('beside', 1504, 'B'), ('watched', 1508, 'i'), ('renews', 1512, 'B'),
        ('has_speed', 1513, 'B'), ('speed', 1516, 'f'), ('has_steps', 1520, 'B'), ('steps', 1524, '3f'), ('turns_to_way', 1537, 'B'), ('for_way', 1538, 'B'), ('free', 1539, 'B'), ('at_leisure', 1540, 'B'))),
    *((f'stop.{n}', STOP + at, form) for n, at, form in (*ROUTE, ('lets_go', 1416, 'B'), ('comes_to_stop', 1417, 'B'), ('turns', 1419, 'B'), ('offset', 1420, '3f'), ('way', 1432, 'f'), ('slows', 1436, 'B'))),
    *((f'aside.{n}', ASIDE + at, form) for n, at, form in (*ROUTE, ('mode', 1416, 'i'), ('has_time', 1420, 'B'))),
    *((f'opponent.{n}', OPPONENT + at, form) for n, at, form in (*ROUTE, ('closes', 1416, 'B'), ('fastest', 1428, 'i'), ('seen_in', 1436, 'i'), ('seen', 1440, '3f'), ('to_stand 3', 1480, 'i'), ('to_stand 4', 1492, 'i'))),
    *((f'at.{n}', AT + at, form) for n, at, form in (('place', 0, '3f'), ('offset', 16, '3f'), ('how', 28, 'i'), ('state', 32, 'i'), ('whom', 36, 'i'), ('newest', 40, '3f'), ('to_pass', 52, 'i'), ('newest_frames', 56, 'i'), ('nearest', 60, '3f'),
        ('nearest_frame', 72, 'i'), ('other_frames', 76, 'i'), ('other', 80, 'i'), ('frame', 84, 'i'), ('leaves', 88, 'i'), ('since', 92, 'f'), ('turned_away', 96, 'B'), ('by_wish', 97, 'B'))),
    *((n, STATE + at, form) for n, at, form in (('state', 10864, 'i'), ('whom', 10868, 'i'), ('frames', 10872, 'i'), ('wished', 10876, 'i'), ('settled', 10920, '3f'), ('own_through', 10933, 'B'), ('turned_away', 10934, 'B'),
        ('other_frames', 10936, 'i'), ('other', 10940, 'i'), ('touched', 10944, 'i'), ('lands_in', 10948, 'i'), ('near_goal', 10952, 'B'), ('wish_place', 10956, '3f'), ('wish_way', 10968, 'f'), ('no_wish', 10972, 'i'), ('stays_in', 10976, 'i'),
        ('renews_in', 10980, 'i'), ('wished_way', 10984, 'i'), ('had_none', 10988, 'B'), ('flag_10989', 10989, 'B'), ('newest', 10992, '3f'), ('wish', 11008, 'i'))),
    ('order.stands', 50, 'B'), ('order.free', -1, 'i'), ('order.watches', 52, 'i'), ('order.pace', 56, 'i'), ('order.speed', 60, 'f'), ('order.target', 64, '3f'), ('order.look', 76, '3f'), ('order.second', 88, '3f'),
    ('begun', 8, 'i'), ('contests', 100, 'B'), ('contested', 104, 'i'), ('kind', 108, 'i'), ('meets', 11132, '3f'))
FORM = ''.join(form.replace('B', 'i') for _, _, form in MEMORY)
ANSWER = (('target', '3f'), ('looks_at', '3f'), ('second look', '3f'), ('pace', 'i'), ('action', 'i'), ('speed', 'f'), ('early', 'i'), ('style', 'i'), ('wanted', 'f'), ('asked something else', 'i'))


def memory_of(his: bytes) -> bytes:
    """GetBallMemory, out of the object."""
    values = []
    for _, at, form in MEMORY: values += struct.unpack_from('<' + form, his, at) if at >= 0 else (1,)
    return struct.pack('<' + FORM, *values)


class GetBallCheck(DelayCheck):
    WORK = 'get_ball'

    def __init__(self, play: Play, port, prints: int, made_up: int, seed: int, men: int = 4, turns: int = 5) -> None:
        super().__init__(play, port, prints, made_up, seed)
        self.some, self.turns, self.asked_to, self.asked_ahead, self.context = men, turns, {}, {}, 0
        play.stop_at(FRAME, self.own)

    def begin(self) -> None:
        super().begin()
        m = self.m
        def leave(result: int) -> None:
            sp = m.reg('rsp')
            m.reg('rax', result), m.reg('rsp', sp + 8), m.mu.reg_write(UC_X86_REG_RIP, m.pointer(sp))
        def to(e) -> None:
            if not self.asking: return
            sp = m.reg('rsp')
            place = m.read(m.pointer(sp + 0x28), 12)
            stops, looks = m.read(sp + 0x30, 1)[0] != 0, struct.unpack('<i', m.read(sp + 0x38, 4))[0]
            key = place[:4] + place[8:] + struct.pack('<3i', m.reg('r9') & 0xFFFFFFFF, looks != 0, stops)
            if self.invented is None:
                self.asked_to[key] = place
                return
            known, seconds, on_the_way = self.asked_to.get(key) or self.time_to(key)
            self.asked_to[key] = known, seconds, on_the_way
            if known: m.write(m.reg('rdx'), struct.pack('<f', seconds)), m.write(m.reg('r8'), bytes([on_the_way]))
            leave(known)
        def ahead(e) -> None:
            if not self.asking: return
            question = m.read(m.reg('r8'), 32)
            pace, after, way, _, height, frame, _, kick_way = struct.unpack('<2i3f2if', question)
            key = struct.pack('<3i2fif', m.reg('rdx') & 0xFFFFFFFF, pace, after, way, height, frame, kick_way)
            if self.invented is None:
                self.asked_ahead[key] = question
                return
            known, offset = self.asked_ahead.get(key) or self.offset_of(key)
            self.asked_ahead[key] = known, offset
            if known: m.write(m.reg('r9'), struct.pack('<3f', *offset))
            leave(known)
        m.on(ESTIMATE, to), m.on(AHEAD, ahead)
        self.speeds = [self.s.get(live + 39, 'B') for live in self.s.live]
        m.mu.ctl_flush_tb()

    # His own movement, made up.
    def time_to(self, key: bytes) -> tuple:
        x, z, pace, looks, stops = struct.unpack('<2f3i', key)
        me = self.s.get(self.s.data[self.me] + 1372, '3f')
        far = math.hypot(x - me[0], z - me[2])
        seconds = far / (1.5, 1.5, 3.2, 4.8, 7.6, 7.6)[max(0, min(pace, 5))] * (1.15 if looks else 1) + (0.25 if stops else 0) + self.r.uniform(-0.1, 0.25)
        return self.r.random() < 0.97, f32(max(seconds, -0.1)), far < 0.4 or self.r.random() < 0.15

    def offset_of(self, key: bytes) -> tuple:
        action = struct.unpack('<i', key[:4])[0]
        return action in (7, 8, 9, 10) and self.r.random() < 0.97, (f32(self.r.uniform(-.6, .6)), 0.0, f32(self.r.uniform(-.2, 1.1)))

    def answers_to(self, runner: int) -> bytes:
        """What he asked, with the answers."""
        m, s = self.m, self.s
        tos, aheads = [], []
        for key, got in self.asked_to.items():
            if self.invented is None:
                m.write(self.values, got + struct.pack('<2f', 0, 0))
                known = s.ask(ESTIMATE, runner, self.values + 12, self.values + 16, struct.unpack_from('<i', key, 8)[0], self.values, key[16], key[12], 2, 0) & 0xFF
                got = known != 0, s.get(self.values + 12, 'f'), m.read(self.values + 16, 1)[0]
            tos.append(key + struct.pack('<ifi', got[0], got[1], got[2]))
        for key, got in self.asked_ahead.items():
            if self.invented is None:
                m.write(self.values, got + bytes(12))
                got = s.ask(AHEAD, runner, struct.unpack_from('<i', key)[0], self.values, self.values + 32) & 0xFF, s.get(self.values + 32, '3f')
            aheads.append(key + struct.pack('<i3f', got[0] != 0, *got[1]))
        self.seen['  asked for times'] += len(tos)
        self.seen['  asked where he has the ball'] += len(aheads)
        return struct.pack('<I', len(tos)) + b''.join(tos) + struct.pack('<I', len(aheads)) + b''.join(aheads)

    def way_of(self, way: int) -> bytes:
        """WayPlan."""
        g = self.s.get
        corners, at, points = g(way + 1012, 'B'), g(way + 3, 'B'), g(way + 4, 'B')
        end = g(way + 24 + 12 * (points - 1), '3f') if points else g(way + 8, '3f')
        kmh, action = g(way + 1020 + 16 * g(way + 264, 'B'), 'fi')
        return struct.pack('<i9fi3f2i', corners, *(v for i in range(3) for v in (g(way + 288 + 36 * i, '3f') if i < corners else (0.0,) * 3)), at, *end, sum(kmh > v for v in (0.05, 8, 13.5, 22)) if corners else 0, corners != 0 and action == 2)

    def sight_of(self, me: int, view: int, orders: int, context: int) -> list[bytes]:
        """The pitch, the ball, the distances, the rest of GetBallSight."""
        m, s, g, ask, info = self.m, self.s, self.s.get, self.s.ask, self.s.info
        side, kept, messages = me // MEN, m.pointer(context + 24), m.pointer(context + 224)
        whom, pair, out = (lambda v: v if 0 <= v < 22 else NOBODY), self.values + 224, self.values + 240
        given = []
        for p in range(22):
            d, a, b = s.data[p], s.action[p], s.stats[p]
            m.mu.reg_write(UC_X86_REG_XMM2, struct.unpack('<I', struct.pack('<f', f32(f32(0.69444442) / 54)))[0])
            expected = m.read(ask(EXPECTED, d, out), 12)
            ask(OWN_KMH, d)
            given += [m.read(d + 1372, 12), m.read(d + 1396, 12), expected, m.read(ask(WAY_END, d), 12), struct.pack('<f7i2f', g(d + 1364, 'f'), g(d + 1456, 'i'), g(a + 1, 'B'), *g(a + 26, '2H'), g(d + 1488, 'i'), g(s.live[p] + 49, 'B'),
                      g(s.live[p] + 44, 'B'), s.xmm0, g(a + 292, 'f')), m.read(b + 5140, 12), m.read(b + 5128, 12), struct.pack('<2i', g(b + 5176, 'i'), g(b + 5164, 'i'))]
        for p in range(22): given.append(struct.pack('<4i', g(info + 5960 + p, 'B') != 0, g(s.data[p] + 1492, 'i'), g(s.stats[p] + 5204, 'B') != 0, g(s.stats[p] + 5207, 'B')))
        given.append(struct.pack('<22f', *(g(s.action[p] + 284, 'f') for p in range(22))))
        for t in (0, 1): given += [struct.pack('<if', whom(g(kept + 149568 + 88 * t + 8 * n, 'i')), g(kept + 149572 + 88 * t + 8 * n, 'f')) for n in range(MEN)]
        given.append(struct.pack('<2i3f4i', whom(g(kept + 155676, 'i')), whom(g(kept + 149564, 'i')), *g(kept + 149548, '3f'), g(info + 4460, 'i'), g(info + 4504, 'i'), g(info + 5460, 'i'), g(info + 5464, 'i')))
        team, other, touch = s.team[side], s.team[1 - side], ask(0x140A3E190, messages, 0)
        ask(RECEIVER, messages, out)
        receiver = s.whom(0x140A62EA0, context, g(out, 'Q'))
        given.append(struct.pack('<6i', me, g(team + 596, 'b'), g(team + 597, 'B') != 0, whom(g(other + 120, 'i')), s.whom(0x140A62960, context, 1 - side), s.whom(0x140A62690, context, 1 - side)))
        given.append(struct.pack('<5if', g(touch, 'i'), g(touch + 4, 'i'), g(touch + 16, 'i'), receiver, struct.unpack('<i', struct.pack('<I', ask(SINCE, context) & 0xFFFFFFFF))[0], g(s.ball + 10564, 'f')))
        d, b, live, runner = s.data[me], s.stats[me], s.live[me], g(view + 64, 'Q')
        given.append(struct.pack('<f5i', g(m.pointer(m.pointer(runner + 2568) + 240) + 192, 'f'), *(g(live + n, 'B') for n in (39, 43, 21)), ask(SHORT_ENERGY, b, me) & 0xFF, g(d + 1488, 'i')))
        m.write(pair, struct.pack('<2Q', view, orders))
        order = ask(ORDER, me)
        given.append(m.read(b + 5152, 12) + struct.pack('<2if2if', g(b + 5172, 'i'), g(b + 20, 'i'), g(b + 24, 'f'), ask(NEXT_KICK, pair) & 0xFF, g(b + 32, 'i'), g(b + 56, 'f')))
        given.append(struct.pack('<i3fi2f', g(order, 'B') != 0, *g(order + 36, '3f'), ask(HURRIES, pair) & 0xFF, g(runner + 32, 'f'), g(runner + 3052, 'f')))
        m.mu.reg_write(UC_X86_REG_XMM2, struct.unpack('<I', struct.pack('<f', f32(f32(0.69444442) / 54)))[0])
        given += [m.read(ask(MEAN_STEP, d, out), 12), struct.pack('<4f', g(s.action[me] + 88, 'f'), g(b + 4796, 'f'), 0, g(b + 4804, 'f')), self.way_of(d), struct.pack('<2i', g(s.ball + 10136, 'I') >> 1 & 1, ask(COLLIDED, s.ball) & 0xFF)]
        return [m.read(s.pitch, 72), m.read(s.ball, 10640), s.kept(context), b''.join(given)]

    def one(self, name: str, about: tuple, me: int, his: int, view: int, orders: int, context: int) -> None:
        """One frame of it."""
        m, s, g, ask = self.m, self.s, self.s.get, self.s.ask
        self.me, self.asked_to, self.asked_ahead = me, {}, {}
        given, before = self.sight_of(me, view, orders, context), memory_of(m.read(his, SIZE))
        self.asking = True
        ask(FRAME, his, view, orders, 0)
        self.asking = False
        after = m.read(his, SIZE)
        target = ask(INSIDE, his, self.values + 64, view, his + 64)
        style = ask(STYLE, his, view) & 0xFFFFFFFF
        answer = m.read(target, 12) + after[76:100] + after[56:60] + struct.pack('<i', 2 + (after[52:56] != bytes(4))) + after[60:64] + struct.pack('<2i', after[50] != 0, style) + m.read(orders + 3656, 4) + bytes(4)
        want = memory_of(after) + answer
        blocks = [*given, self.answers_to(g(view + 64, 'Q')), before, bytes(len(want))]
        out = call(self.port, b'get_ball', blocks)[6]
        self.seen[f'{name}: frames'] += 1
        for what in ('kind', 'state', 'at.state', 'at.how', 'wish', 'order.stands', 'run.active', 'stop.active', 'aside.active', 'opponent.active'): self.tally(name, what, want)
        if out == want:
            self.seen[f'{name}: equal'] += 1
            self.calls[self.WORK].append([(b, want if k == 6 else b) for k, b in enumerate(blocks)])
            return
        self.seen[f'{name}: ANOTHER'] += 1
        at, differs = 0, []
        for what, form in (*((n, form.replace('B', 'i')) for n, _, form in MEMORY), *ANSWER):
            size = struct.calcsize('<' + form)
            a, b = want[at:at + size], out[at:at + size]
            if a != b: differs.append((what, struct.unpack('<' + form, a), struct.unpack('<' + form, b)))
            at += size
        differs.sort(key=lambda d: ('.' in d[0]) + d[0].startswith(('run.', 'stop.', 'aside.', 'opponent.')))      # what he decided first, then what came of it
        self.seen[f'  {name}: first other {differs[0][0]}'] += 1
        if self.seen[f'{name}: ANOTHER'] <= self.prints: print(name, about, 'frame', g(s.info + 4504, 'i'), *(f'{w}: original {tuple(round(v, 4) for v in a)} port {tuple(round(v, 4) for v in b)};' for w, a, b in differs[:14]), flush=True)

    def tally(self, name: str, what: str, want: bytes) -> None:
        at = 0
        for n, _, form in MEMORY:
            if n == what: break
            at += struct.calcsize('<' + form.replace('B', 'i'))
        self.seen[f'  {name} {what}: {struct.unpack_from("<i", want, at)[0]}'] += 1

    def own(self) -> None:
        """A man of the match who is at it himself."""
        m = self.m
        if self.s is None: self.play.at_rest(self.begin)
        s, his, view, orders = self.s, m.reg('rcx'), m.reg('rdx'), m.reg('r8')
        regions = (his, SIZE), (orders, 8192)
        old = [(at, m.read(at, size)) for at, size in regions]
        me, context = s.get(view + 4, 'i'), m.pointer(view + 56)
        if s.get(view + 40, 'Q'): self.seen['a user sends him'] += 1
        else: self.play.at_rest(lambda: self.one('his own', (me,), me, his, view, orders, context))
        for at, data in old: m.write(at, data)

    def each(self, name: str, at: int, asked: int, team: int) -> None:
        m, s, g, r = self.m, self.s, self.s.get, self.r
        side, context = g(asked + 16, 'i'), m.pointer(asked)
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        men = [p for p in range(MEN * side, MEN * side + MEN) if g(s.info + 5960 + p, 'B')]
        if name != 'real': men = r.sample(men, min(self.some, len(men)))
        for me in men:
            player = m.pointer(PLAYERS + 8 * me)
            his, view = player + OBJECT_AT, self.room + 128
            if g(his, 'Q') != METHODS: raise RuntimeError('his object is somewhere else')
            old = m.read(his, SIZE)
            m.write(view, struct.pack('<iI3f', g(s.info + 4504, 'i'), me, *g(s.data[me] + 1372, '3f')) + bytes(4) + struct.pack('<f', -1) + bytes(28) + struct.pack('<2Q2i', context, m.pointer(player + 2008), 0x100 | (me % MEN == 0), 0x100))
            m.write(self.orders, bytes(8192)), put(self.orders, '2i', 3, g(s.action[me] + 1, 'B')), put(self.orders + 92, 'i', g(s.stats[me] + 4772, 'B'))
            if name != 'real': self.his(me, context)
            s.ask(RESET, his)
            for turn in range(1 if name == 'real' else self.turns):
                if turn: self.goes_on(me, context)
                if name != 'real': put(self.orders + 92, 'i', r.choice((1, 2, 3, 4, 4)))
                self.one(name, (me, turn), me, his, view, self.orders, context)
            m.write(his, old)

    def his(self, me: int, context: int) -> None:
        """What only he who goes for the ball asks for: where he means to meet it, when, and what he wants to do with it."""
        m, s, r, g = self.m, self.s, self.r, self.s.get
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        kept, info, ball, team = m.pointer(context + 24), s.info, s.ball, s.team[me // MEN]
        start, rate = g(ball + 136, '3f'), 54
        place = g(s.data[me] + 1372, '3f')
        height = r.choice((0.11, 0.11, 0.11, 0.8, 2.0, 5.0))
        if r.random() < 0.8:                                                     # the ball comes his way, more or less
            far = r.choice((3, 8, 15, 30))
            place = f32(start[0] + r.uniform(-far, far)), 0.0, f32(start[2] + r.uniform(-far, far))
            put(s.data[me] + 1372, '3f', *place)
        way = math.degrees(math.atan2(place[0] - start[0], place[2] - start[2])) % 360
        way = (way + r.choice((0, r.gauss(0, 12), r.gauss(0, 60), r.uniform(0, 360)))) % 360
        points = path(r, start, way, r.choice((0, 2, 4, 9, 15, 30, 60, 90)), height, rate)
        for n, point in enumerate(points): put(ball + 136 + 40 * n, '3f', *point)
        self.ball_notes(points, way)
        for p in range(22):
            n = r.choice((0, r.randrange(30), r.randrange(100), 249))
            put(s.stats[p] + 5140, '3f', *points[n])
            newest = points[max(0, min(249, n + r.choice((0, 0, 0, -3, 5, 20))))]
            put(s.stats[p] + 5128, '3f', *(newest if r.random() < 0.85 else (newest[0] + r.gauss(0, 2), 0, newest[2] + r.gauss(0, 2))))
            need = max(1, int(n + r.choice((0, 0, -4, 3, 10, 40))))
            put(s.stats[p] + 5164, '4i', need, need, need + r.choice((0, 0, 6)), max(0, need - r.choice((0, 5, 20, 60))))
            put(s.stats[p] + 5152, '3f', *points[min(249, n + r.choice((0, 0, 8)))])
            put(s.stats[p] + 5204, 'B', r.random() < 0.2), put(s.stats[p] + 5207, 'B', r.choice((0, 0, 1, 5, 7, 8, 9)))
            put(s.data[p] + 1492, 'i', r.choice((1, 5, 5, 54, 2))), put(s.action[p] + 292, 'f', r.uniform(0, 360))
            if r.random() < 0.3: put(s.data[p] + 1488, 'i', 5)
            if r.random() < 0.3: put(s.action[p] + 1, 'B', r.choice((7, 8, 9, 10, 13, 18, 1))), put(s.action[p] + 26, '2H', *r.choice(((3, 9), (12, 9), (0, 0), (2, 30))))
        for t in (0, 1):
            order = sorted(range(MEN * t, MEN * t + MEN), key=lambda p: g(s.stats[p] + 5176, 'i'))
            for n, p in enumerate(order): put(kept + 149568 + 88 * t + 8 * n, 'if', p if g(info + 5960 + p, 'B') else NOBODY, g(s.stats[p] + 5176, 'i')), put(kept + 149568 + 178 + p, 'B', n)
        b = s.stats[me]
        put(s.live[me] + 39, 'B', self.speeds[me])                       # his highest pace has been worked out from it
        put(b + 20, 'i', r.choice((0, 0, 5, 5, 5, 7, 8, 9, 10))), put(b + 24, 'f', r.choice((-1.0, r.uniform(0, 360), (270 if g(team + 596, 'b') == 1 else 90) + r.gauss(0, 30)))), put(b + 32, 'i', r.choice((0, 0, 22, 18, 24, 25, 19, 21))), put(b + 56, 'f', r.uniform(0, 360))
        put(s.data[me] + 1396, '15f', *(r.gauss(0, .06) * (k % 3 != 1) for k in range(15)))
        order = s.ask(ORDER, me)
        put(order, 'B', r.random() < 0.3), put(order + 36, '3f', place[0] + r.gauss(0, 10), 0, place[2] + r.gauss(0, 10))
        put(b + 4796, '3f', r.gauss(0, 1), 0, r.gauss(0, 1))
        put(ball + 10136, 'I', r.choice((0, 0, 0, 0, 0, 2))), put(ball + 10520, 'I', r.choice((0,) * 9 + (4, 8, 16)))
        self.touch = s.ask(0x140A3E190, m.pointer(context + 224), 0)
        put(self.touch + 16, 'i', g(info + 4504, 'i') - r.choice((0, 1, 4, 10, 30, 80)))
        if r.random() < 0.4: put(self.touch, 'i', r.choice((1, 2, 2, 3, 16))), put(self.touch + 4, 'i', me // MEN), put(self.touch + 56, 'Q', s.ask(0x140A62FE0, context, r.choice((me, me, r.randrange(22)))))
        self.lay(me, place, points)

    def lay(self, me: int, place: tuple, points: list) -> None:
        """The way that he is on."""
        m, s, r = self.m, self.s, self.r
        way, corner = s.data[me], self.values + 200
        s.ask(EMPTIES, way)
        if r.random() < 0.2: return
        to = points[r.choice((0, 20, 60, 150))]
        between = [(place[0] + (to[0] - place[0]) * 0.5 + r.gauss(0, 2), 0, place[2] + (to[2] - place[2]) * 0.5 + r.gauss(0, 2))] if r.random() < 0.3 else []
        for at in (place, *between, to):
            m.write(corner, struct.pack('<3f', at[0], 0, at[2])), m.mu.reg_write(UC_X86_REG_XMM2, struct.unpack('<I', struct.pack('<f', -1))[0])
            s.ask(ADDS, way, corner, 0, 0)
        s.ask(ENDS, way)
        m.write(way + 1020 + 16 * m.read(way + 264, 1)[0], struct.pack('<fi', r.choice((5, 11, 16, 28)), r.choice((2, 3))))

    def ball_notes(self, points: list, way: float) -> None:
        """What is known of the ball's way beside its points."""
        m, r, ball = self.m, self.r, self.s.ball
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        rate = 54
        put(ball + 10564, 'f', way), put(ball + 10568, '3f', *((b - a) * rate for a, b in zip(points[0], points[1])))
        peak = max(range(250), key=lambda n: points[n][1])
        put(ball, '3f', *points[peak]), put(ball + 24, 'f', points[peak][1])
        ground = [n for n in range(1, 249) if points[n][1] <= 0.12 and points[n - 1][1] > 0.12][:3]
        ground += [ground[-1] if ground else 0] * (3 - len(ground))
        for k, n in enumerate(ground): put(ball + 28 + 12 * k, '3f', *points[n]), put(ball + 64 + 4 * k, 'i', n), put(ball + 80 + 12 * k, '3f', *points[n]), put(ball + 116 + 4 * k, 'i', n)
        slow = next((n for n in range(249) if math.hypot(points[n + 1][0] - points[n][0], points[n + 1][2] - points[n][2]) * rate * 3.6 < 5), 249)
        put(ball + 12, '3f', *points[slow]), put(ball + 130, 'H', slow), put(ball + 128, 'B', 0)
        self.points, self.way = points, way

    def goes_on(self, me: int, context: int) -> None:
        """The next frame of the match, or a later one."""
        m, s, r, g = self.m, self.s, self.r, self.s.get
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        step = r.choice((1, 1, 1, 1, 3, 10))
        put(s.info + 4504, 'i', g(s.info + 4504, 'i') + step)
        points = self.points[step:] + [self.points[-1]] * step
        if r.random() < 0.08: points = path(r, points[0], r.uniform(0, 360), r.choice((4, 15, 40, 80)), points[0][1], 54)
        for n, point in enumerate(points): put(s.ball + 136 + 40 * n, '3f', *point)
        way = math.degrees(math.atan2(points[1][0] - points[0][0], points[1][2] - points[0][2])) % 360 if points[0] != points[1] else self.way
        self.ball_notes(points, f32(way))
        put(s.ball + 10136, 'I', r.choice((0,) * 12 + (2,))), put(s.ball + 10520, 'I', r.choice((0,) * 20 + (4, 8, 16)))
        for p in range(22):
            b = s.stats[p]
            put(b + 5164, '4i', *(max(0, v - step) for v in g(b + 5164, '4i')))
            x, y, z = g(s.data[p] + 1372, '3f')
            there = g(b + 5128, '3f')
            far = math.hypot(there[0] - x, there[2] - z)
            share = min(1.0, step * r.choice((0, .06, .13)) / far) if far else 0.0
            put(s.data[p] + 1372, '3f', x + (there[0] - x) * share, y, z + (there[2] - z) * share)
            if r.random() < 0.15:
                n = r.randrange(120)
                put(b + 5128, '3f', *points[n]), put(b + 5140, '3f', *points[n])
            if r.random() < 0.05: put(s.action[p] + 1, 'B', r.choice((2, 3, 7, 8, 9, 10, 13, 18))), put(s.action[p] + 26, '2H', *r.choice(((3, 9), (12, 9), (0, 0))))
        b = s.stats[me]
        if r.random() < 0.12: put(b + 20, 'i', r.choice((0, 5, 5, 7, 8)))
        if r.random() < 0.15: put(b + 24, 'f', r.choice((-1.0, r.uniform(0, 360))))
        if r.random() < 0.1: put(b + 32, 'i', r.choice((0, 22, 25)))
        if r.random() < 0.06: put(self.touch + 16, 'i', g(s.info + 4504, 'i'))
        if r.random() < 0.3: put(s.data[me] + 1364, 'f', r.choice((way, (way + 180) % 360, r.uniform(0, 360))))
        if r.random() < 0.3: self.lay(me, g(s.data[me] + 1372, '3f'), points)


def main(library: str, exe: str, image: str, crt: str, frames: str, *more: str) -> int:
    options = dict(x.split('=') for x in more)
    play, port = Play(exe, image, crt), ctypes.CDLL(library)
    port.match_port_call.restype = ctypes.c_char_p
    if 'pad' not in options: nobody_at_a_pad(play)
    number = lambda name, default: int(options.get(name, default))
    check = GetBallCheck(play, port, number('print', 5), number('made_up', 0), number('seed', 1), number('men', 4), number('turns', 5))
    for n in range(int(frames)):
        end = play.frame()
        if end != 'returned': sys.exit(f'frame {n}: {end}')
    for key, count in sorted(check.seen.items(), key=str): print(key, count)
    if 'store' in options: write_calls(options['store'], {'get_ball': check.calls['get_ball'][::max(1, len(check.calls['get_ball']) // number('stored', 60))][:number('stored', 60)]})
    return any('ANOTHER' in str(k) for k in check.seen)


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
