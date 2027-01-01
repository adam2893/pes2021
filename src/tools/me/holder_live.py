#!/usr/bin/env python3
"""The man with the ball (holder_ground.h) against the original in a recorded match: each time he looks at the pitch, the port does, too.

usage: holder_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [print=<n>] [made_up=<n>] [seed=<n>]
The recorded match has a user, who decides for the man with the ball. His pad is taken away: the original's computer plays both sides.
made_up=n: at each of them also n times with the situation changed at random. Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import collections
import ctypes
import math
import random
import struct
import sys

from shape_live import MEN, NOBODY, REGISTRY, SHAPE, Play, call, f32
from walk_live import Walks

LOOKED = 0x142117C30                                                            # all his mates
SEEN = 0x1421194A2                                                               # his sight of the pitch goes on here: who is near, the others' line and the worth of the places are done
SIGHT, STAGE, HIMSELF = 0x142119390, 0x1421197B0, 0x14063C9F0
IMAGE, IMAGE_AT = 0x14211D710, 12992 - 236                                    # the attack he pictures to himself
UNITS = {0: ('shoot', 0x142121920), 2: ('before goal', 0x14212ABA0), 3: ('behind', 0x142129110), 4: ('forwards', 0x14212A700), 5: ('to side', 0x14212B8B0), 6: ('safely', 0x14212B520), 7: ('cross', 0x142129590), 8: ('early cross', 0x14212A2D0),
          9: ('long', 0x14212AD40), 10: ('one two', 0x14212AEB0), 11: ('high ball', 0x142129BE0), 12: ('special', 0x14212BB00), 13: ('to target', 0x14212B9E0)}
DRIBBLE, DRIBBLE_AT, DRIBBLE_SIZE = 0x14212FE70, 13216 - 236, 728             # his dribbles
SECTION, TUNING, TOUCHES = 0x141E5CA20, 0x1437F4808, 20 * 72 * 52                # a section of a file of constants as the program keeps it: ballplayer.o is number 28 of constant_player
STAGE_AT = 12976 - 236                                                          # what he keeps of the attack's stage, from his sight on
MOMENT = 0x14063A490                                                            # what is left of the moment before is still there when this begins
NEAR, LINE, WORTH = 0x14063C670, 0x142138220, 0x142137F90
STEERED = 0x140925470                                                            # before this the table of the steered men is filled for the frame


def nobody_at_a_pad(play: Play) -> None:
    m = play.m
    def away(e) -> None:
        table = m.pointer(m.pointer(REGISTRY) + 384)
        for n in range(24):
            if struct.unpack('<I', m.read(table + 116 * n + 32, 4))[0] < 22: m.write(table + 116 * n + 32, struct.pack('<i', NOBODY))
    m.on(STEERED, away)
    m.mu.ctl_flush_tb()


class HolderCheck:
    def __init__(self, play: Play, port, prints: int, made_up: int, seed: int, others_move: bool = True) -> None:
        self.others_move = others_move
        self.play, self.port, self.prints, self.made_up, self.m, self.s, self.r = play, port, prints, made_up, play.m, None, random.Random(seed)
        self.seen: collections.Counter = collections.Counter()
        play.m.on(MOMENT, lambda e: setattr(self, 'before', self.m.read(self.m.reg('rcx'), 116)))
        play.stop_at(SEEN, self.sight)
        play.stop_at(LOOKED, self.mates)

    def begin(self) -> None:
        self.s = Walks(self.m)
        self.room = self.m.synthetic('his sight', 20480)
        self.m.define(self.room, bytes(20480), 'his sight', 'his sight')
        self.small = self.room + 16384
        self.touches = struct.pack('<8I', 16, 32, *(0,) * 6) + self.m.read(self.s.ask(SECTION, self.m.pointer(TUNING), 28) + 20, TOUCHES)   # as in the file

    def holder(self, context: int, me: int) -> bytes:
        """What the man with the ball reads (HolderSight)."""
        m, s, g, ask, messages = self.m, self.s, self.s.get, self.s.ask, self.m.pointer(context + 224)
        touch, info, stats, action = ask(0x140A3E190, messages, 0), s.info, s.stats[me], s.action[me]
        event = lambda kind: (g(at := ask(0x140A3E940, messages, kind), 'i') != 55, g(at + 20, 'i'), g(at + 8, 'i'))
        restart = event(0)
        by, last = self.small, m.pointer(context + 224)
        ask(0x140A3E7D0, last, by, 0)
        by_side, by_number = g(by, '2I')
        known = by_side <= 1 and by_number <= 39
        goals = [ask(0x1408C9DF0, ask(0x140A3E8A0, last) + 366160 * side, 5) & 0xFFFFFFFF for side in (0, 1)]
        ask(0x140A3C050, info + 4456)
        minute, team = int(s.xmm0) // 3600, s.team[int(me >= MEN)]
        played = g(info + 5460, 'i') in (2, 3) and g(touch + 45, 'B') and restart[0] and restart[1] == 3 and g(touch + 16, 'i') >= restart[2]
        toucher = ask(0x140A62EA0, self.s.registry, g(touch + 4, 'Q')) & 0xFFFFFFFF
        was, one = ask(0x140A3E190, messages, 1), lambda at: (g(at, 'i'), g(at + 4, 'Q'), g(at + 56, 'i'), g(at + 64, 'i'))
        return (struct.pack('<6i6f7i', me, g(info + 4504, 'i'), *g(touch, '2i'), g(touch + 16, 'i'), ask(0x140A3E790, messages, 0) & 0xFFFFFFFF, *(v * 0.0625 for v in g(touch + 80, '6h')), g(touch + 56, 'i'), known, by_side if known else 0, toucher, *event(37)[:3])
                + struct.pack('<3i', *event(12))
                + struct.pack('<3i4f', bool(played), g(ask(0x140A3E5D0, messages, 7, 0), 'i') != 55, g(s.ball + 10528, 'i'), *g(info + 5468, '3f'), g(m.pointer(self.s.registry + 864) + 8, 'f')) + struct.pack('<i', g(m.pointer(self.s.registry + 864) + 4, 'B'))
                + m.read(stats + 5140, 24) + struct.pack('<2i2f', *g(action + 26, '2H'), g(action + 284, 'f'), g(action + 292, 'f'))
                + m.read(s.ball + 10236, 12) + m.read(info + 5948, 8)
                + struct.pack('<7i', *goals, g(info + 4456, 'i'), minute, g(team + 1748, 'i'), g(team + 308, 'i'), g(team + 4, 'i'))
                + struct.pack('<2i', *(g(team + at, 'B') for at in (47266, 46816))) + b''.join(m.read(team + at, size) for at, size in ((16, 4), (24, 4), (44, 8), (64, 8))) + struct.pack('<i', g(info + 4564, 'i') != 0) + m.read(s.listed[me] + 220, 12)
                + struct.pack('<2i', g(team + 8, 'i'), g(team + 72, 'i') != 0) + struct.pack('<2ifi', g(touch + 64, 'i'), one(touch) == one(was), g(s.data[me] + 1368, 'f'), g(stats + 20, 'i'))
                + struct.pack('<11i', *(g(team + 652 + 64 * n, 'i') for n in range(MEN))) + b''.join(self.abilities(p) for p in range(2 * MEN)))

    def abilities(self, p: int) -> bytes:
        g, live, listed = self.s.get, self.s.live[p], self.s.listed[p]
        if self.m.read(live + 64, 16) != self.m.read(listed + 72, 16): raise RuntimeError(f'man {p}: his skills are not those of the roster')   # the original reads both
        return struct.pack('<11i', *(g(live + n, 'B') for n in (23, 26, 27, 28, 39, 40, 42, 44, 49, 38, 52))) + self.m.read(live + 64, 16)

    # The original's answers as the port gives them
    def moment(self, at: int) -> bytes:
        g = self.s.get
        he, m = at - 92, at
        return (struct.pack('<3i2f', *g(he, '2i'), g(he + 8, 'i'), *g(he + 16, '2f')) + self.m.read(he + 24, 32) + self.m.read(m, 4) + self.m.read(m + 8, 80 - 8) + struct.pack('<I', g(m + 80, 'B')) + self.m.read(m + 84, 24)
                + struct.pack('<8i', *g(m + 108, '8B')))

    def near(self, at: int) -> bytes:
        g, count = self.s.get, self.s.get(at, 'I')
        return struct.pack('<I', count) + self.m.read(at + 4, 24 * count)

    def line(self, at: int) -> bytes:
        g, read = self.s.get, self.m.read
        count, covers, gaps = g(at, 'I'), g(at + 856, 'I'), g(at + 1080, 'I')
        if not count: return bytes(12)
        return (struct.pack('<3I2f', count, covers, gaps, g(at + 1508, 'f'), g(at + 1504, 'f')) + read(at + 1480, 12) + read(at + 1492, 12) + read(at + 4, 12 * count)
                + read(at + 860, 20 * covers) + read(at + 1084, 36 * gaps))

    def worth(self, at: int) -> bytes:
        return b''.join(struct.pack('<4f', *(v if (v := self.s.get(at + 28 * n, '7f'))[0] else (0,) * 7)[:2], v[3], v[5]) for n in range(MEN))

    def way(self, at: int) -> bytes:
        g, read = self.s.get, self.m.read
        near = [(g(at + 200 + side, 'B'), read(at + 24 + 88 * side, 88)) for side in (0, 1)]
        return read(at, 24) + read(at + 224, 24) + b''.join(struct.pack('<I', count) + men for count, men in near)

    def lanes(self, at: int) -> bytes:
        g, read = self.s.get, self.m.read
        is_ = g(at + 60, '11i')
        return read(at, 104) + b''.join(self.way(at + 104 + 248 * n) + self.way(at + 2832 + 248 * n) for n in range(MEN) if is_[n] == 11)

    def space(self, at: int) -> bytes:
        g, read = self.s.get, self.m.read
        men, zones, out = at + 8484, at + 2508, b''
        for side in (0, 1):
            count = g(men + 180 + side, 'B')
            out += struct.pack('<I', count) + read(men + 4 + 88 * side, 8 * count)
        out = read(men, 4) + out
        for n in range(MEN):
            r = men + 204 + 368 * n
            out += struct.pack('<I', g(r, 'B'))
            if not g(r, 'B'): continue
            out += read(r + 4, 56)
            for k in range(MEN):
                o = r + 60 + 28 * k
                out += struct.pack('<I', g(o, 'B')) + (read(o + 4, 24) if g(o, 'B') else b'')
        return out + struct.pack('<I', g(zones + 364, 'I') & 0x1801) + read(zones + 368, 16) + read(zones + 392, 8) + struct.pack('<2I', *g(at + 12736, '2B'))

    def image(self, at: int) -> bytes:
        g, read = self.s.get, self.m.read
        return read(at + 160, 56) + struct.pack('<2I', *g(at + 216, '2B')) + read(at + 220, 4) + read(at + 8, 4) + read(at + 60, 4) + struct.pack('<3I', *(g(at + n, 'B') for n in (72, 73, 88))) + read(at + 76, 4) + read(at + 104, 4) + read(at + 120, 4) + read(at + 152, 4)

    def answer(self, at: int) -> bytes:
        g, nothing = self.s.get, (NOBODY, 0, 0, 0, 0)
        does = g(at, 'i')
        if does == 2: return struct.pack('<2if8i', does, g(at + 12, 'i'), 0, 0, 0, 0, g(at + 8, 'i'), *g(at + 16, '3B'), g(at + 20, 'B')) + bytes(12)
        if does == 1: return struct.pack('<2if8i', does, g(at + 8, 'i'), 0, 0, 0, 0, *nothing) + struct.pack('<3f', *(g(at + n, 'f') for n in (12, 20, 16)))
        return struct.pack('<2if8i', does, *g(at + 8, 'if'), *g(at + 16, 'b2B'), *nothing) + bytes(12) if does else struct.pack('<2if8i', 0, 0, 0, 0, 0, 0, *nothing) + bytes(12)

    def dribbles(self, at: int) -> bytes:
        g = self.s.get
        return struct.pack('<fif2iif2i', *(g(at + n, form) for n, form in ((664, 'f'), (668, 'B'), (672, 'f'), (676, 'i'), (680, 'i'), (684, 'B'), (688, 'f'), (692, 'i'), (696, 'i'))))

    def whole_sight(self, name: str, context: int, me: int, he: int, moment: int, given: list[bytes], before: int, plan: bytes = b'') -> None:
        """All of his sight is renewed, from what he saw the frame before."""
        m, s, room = self.m, self.s, self.room
        image, answer = room + IMAGE_AT, self.small + 1024
        m.write(room, m.read(before, DRIBBLE_AT + DRIBBLE_SIZE))
        m.write(room + 2924, bytes(8484 - 2924))
        team = s.team[int(me >= MEN)]
        self.kept = struct.pack('<i', s.get(room + STAGE_AT + 8, 'i')) + b''.join(m.read(room + 8484 + 204 + 368 * n + 32, 16) for n in range(MEN))
        unit = room + DRIBBLE_AT
        if plan: self.other_plan(image), self.other_dribbles(unit)
        kind, way = (3, self.r.uniform(0, 360)) if self.r.random() < 0.8 else (0, 0.0)
        m.write(answer, struct.pack('<4i3f', kind, 0, 0, 0, 0, 0, 0)), m.write(answer + 12, struct.pack('<f', way))
        self.kept += self.image(image) + struct.pack('<if', kind == 3, way) + self.dribbles(unit) + self.answer(unit + 700)[:24]
        found = NOBODY if not plan or self.r.random() < 0.7 else self.r.randrange(MEN * self.side, MEN * self.side + MEN)
        self.kept += struct.pack('<i', found)
        s.ask(SIGHT, room, context, he, moment, team, 1 | 2 | 4 | 8)
        s.ask(STAGE, room + STAGE_AT, context, he, moment, room, team)
        self.ask(name, context, me, given, self.space(room) + m.read(room + STAGE_AT + 8, 4))
        s.ask(IMAGE, image, context, he, moment, room, room + STAGE_AT, team, answer)
        parts = {'image': self.image(image)}
        bundle = answer + 32
        m.write(bundle, struct.pack('<8Q', he, context, 0, team, moment, room, room + STAGE_AT, image))
        s.ask(DRIBBLE, unit, answer, bundle)
        parts['dribble'] = self.dribbles(unit) + self.answer(answer)
        self.seen['  answers (does, how, past somebody): %d %d %d' % struct.unpack('<2i12xi', self.answer(answer)[:24])] += 1
        for number, (kind, function) in UNITS.items():
            one = answer + 1024
            m.write(one, bytes(80) + struct.pack('<i', found if number == 9 else NOBODY)), m.write(answer, bytes(28)), m.write(one + 80, bytes(0))
            m.write(one + 68, struct.pack('<i', found))
            s.ask(function, one, answer, bundle)
            parts[kind if number < 2 else 'pass ' + kind] = self.answer(answer) + (m.read(one + 68, 4) if number in range(2, 14) else b'')
            self.seen['  answers of %s (does, how, its flags): %d %d %d%d%d%d' % (kind, *struct.unpack('<2i20x4i12x', self.answer(answer)))] += 1
        self.ask(name.replace('space', 'image'), context, me, given, parts)

    def mates(self) -> None:
        """Everything about his mates, whatever the original wanted to renew of it in this frame."""
        m, s = self.m, self.s
        me = s.get(m.reg('r8'), 'i')
        context, he, moment = m.reg('rdx'), m.reg('r8'), m.reg('r9')
        def once() -> None:
            m.write(self.room, bytes(8192))
            s.ask(LOOKED, self.room, context, he, moment, 7, NOBODY)
            self.ask('mates', context, me, self.given(context, int(me >= MEN)), self.lanes(self.room))
        self.play.at_rest(once)

    def ask(self, name: str, context: int, me: int, given: list[bytes], want: bytes | dict[str, bytes]) -> None:
        """`want`: what the original answers, or several parts of it that the port gives one after the other."""
        side, s, m = int(me >= MEN), self.s, self.m
        out = call(self.port, b'holder', [name.split(',')[0].encode(), *given, self.holder(context, me), self.m.read(self.s.ball, 10640), self.memory + self.kept, bytes(20480), self.touches])[10]
        for part, wanted in (want if isinstance(want, dict) else {name.split(',')[0]: want}).items():
            self.compare(', '.join([part, *name.split(', ')[1:]]), me, wanted, out)
            out = out[len(wanted):]

    def compare(self, name: str, me: int, want: bytes, out: bytes) -> None:
        self.seen[name] += 1
        if out[:len(want)] == want: return
        self.seen[name, 'ANOTHER ANSWER'] += 1
        if self.prints <= 0: return
        self.prints -= 1
        wrong = [n for n in range(0, len(want), 4) if want[n:n + 4] != out[n:n + 4]]
        value = lambda b, n: (v := struct.unpack_from('<i', b, n)[0]) if abs(struct.unpack_from('<i', b, n)[0]) < 1000 else struct.unpack_from('<f', b, n)[0]
        if name.startswith('image'): print('was', *struct.unpack('<i', self.kept[180:184]), 'is', *struct.unpack_from('<i', want, 0), 'route', *struct.unpack_from('<i', want, 36))
        print(name, 'man', me, 'differs at', *(f'{n // 4}: {value(want, n)} / {value(out, n)};' for n in wrong[:10]), len(wrong), 'of', len(want) // 4)

    def given(self, context: int, side: int) -> list[bytes]:
        s = self.s
        return [s.sight(context, side, 0, 0.0, 0.0, 0.0, 0.0, 0), s.section, self.m.read(s.team[side] + 3144, SHAPE), s.walk(context, side), s.view(context), s.kept(context)]

    def sight(self) -> None:
        m, play = self.m, self.play
        if self.s is None: play.at_rest(self.begin)
        s, at, context = self.s, m.reg("rcx") - 2508, m.reg("rdx")
        he = m.reg("r8")
        me = s.get(he, "i")
        side, b = int(me >= MEN), self.before
        self.memory, self.kept = b[8:16] + b[20:28] + b[76:80] + struct.pack('<I', b[80]), bytes(180 + 112 + 64)
        def once() -> None:
            given = self.given(context, side)
            for name, what, where in (('moment', self.moment, -116), ('near', self.near, 0), ('line', self.line, 688), ('worth', self.worth, 2200)): self.ask(name, context, me, given, what(at + where))
            self.whole_sight('space', context, me, he, at + 120 - 236, given, at)
        play.at_rest(once)
        regions = [(s.info, 6400), (m.pointer(s.registry + 864) + 4, 1), *((d, 1600) for d in s.data), *((x, 32) for x in s.action), (m.pointer(context + 24) + 149500, 6300), (m.pointer(context + 224) + 0x180698, 256), (s.stats[me] + 20, 4), (s.stats[me] + 5140, 24), (s.ball, 10640), (s.team[side], 80), *((s.team[side] + n, 4) for n in (308, 1748, 46816, 47264)),
                   *((x, 80) for x in s.live), *((x + 72, 160) for x in s.listed), *((x + 4772, 4) for x in s.stats), (s.team[side] + 652, 704), (s.team[side] + 19412, 88), (s.team[side] + 41620, 60), (s.team[side] + 47268, 4), (s.team[side] + 36360 + 0x13, 21),
                   (s.team[1 - side] + 1368, 44)]
        for _ in range(self.made_up):
            saved = [(a, m.read(a, size)) for a, size in regions]
            def other() -> None:
                self.side = side
                self.change(context, me, side), self.can(context, side)
                given = self.given(context, side)
                m.write(self.room, bytes(4096))
                s.ask(NEAR, self.room, 1 - side, s.data[me] + 1372), self.ask('near, made up', context, me, given, self.near(self.room))
                s.ask(LINE, self.room, context, side), self.ask('line, made up', context, me, given, self.line(self.room))
                s.ask(WORTH, self.room + 2048, context, side, self.room), self.ask('worth, made up', context, me, given, self.worth(self.room + 2048))
                he = self.small + 256
                m.write(he + 92, self.before), s.ask(HIMSELF, he, context, me), s.ask(MOMENT, he + 92, context, he), self.ask('moment, made up', context, me, given, self.moment(he + 92))
                self.whole_sight('space, made up', context, me, he, he + 92, given, at, True)
            play.at_rest(other)
            for a, old in saved: m.write(a, old)

    def other_plan(self, image: int) -> None:
        """Another picture of the attack from the frame before."""
        r, side = self.r, self.side
        put = lambda at, form, *v: self.m.write(image + at, struct.pack('<' + form, *v))
        mate = lambda: r.choice((NOBODY, *range(MEN * side, MEN * side + MEN)))
        put(8, 'i', r.choice((1, 2, 3))), put(60, 'i', r.choice((1, 2))), put(72, '2B', r.random() < 0.5, r.random() < 0.5), put(76, 'i', mate())
        put(88, 'B', r.random() < 0.5), put(104, 'i', mate()), put(120, 'i', mate()), put(152, 'i', mate())
        put(160, '2i', r.choice((0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9)), r.randint(0, 300)), put(196, '2i', r.randint(1, 8), r.randint(1, 8))

    def other_dribbles(self, unit: int) -> None:
        """Something else is left of his dribbles."""
        r, now = self.r, self.s.get(self.s.info + 4504, 'i')
        put = lambda at, form, *v: self.m.write(unit + at, struct.pack('<' + form, *v))
        few = lambda most: r.choice((0, 0, r.randint(1, most)))
        put(664, 'f', r.uniform(0, 360)), put(668, 'B', r.random() < 0.2), put(672, 'f', r.uniform(0, 360)), put(676, '2i', r.randint(0, 12), now - r.randint(0, 20)), put(684, 'B', r.random() < 0.3)
        put(688, 'f', r.uniform(0, 360)), put(692, '2i', few(4), few(5)), put(700, '4if3B', r.choice((0, 3, 3, 4)), 0, r.randint(3, 6), 0, r.uniform(0, 360), 0, 0, 0)

    def can(self, context: int, side: int) -> None:
        """Everybody of the team can do something else, and is told something else."""
        s, r, team = self.s, self.r, self.s.team[side]
        put = lambda at, form, *v: self.m.write(at, struct.pack('<' + form, *v))
        few = lambda bits: sum(1 << n for n in range(bits) if r.random() < 0.15)
        for p in range(2 * MEN):
            for n in (23, 26, 27, 28, 39, 40, 42, 44): put(s.live[p] + n, 'B', r.randint(50, 99))
            put(s.live[p] + 49, 'B', r.randint(165, 199)), put(s.live[p] + 52, 'B', r.randint(0, 1)), put(s.live[p] + 38, 'B', r.randint(0, 3))
            own = few(41), 1 << r.randint(0, 20), few(7)
            put(s.listed[p] + 72, 'Q2I', *own), put(s.live[p] + 64, 'Q2I', *own), put(s.listed[p] + 220, '3i', *(r.randint(0, 2) for _ in range(3)))
        mate = lambda: r.choice((NOBODY, *range(MEN * side, MEN * side + MEN)))
        put(team + 4, '2i', r.randint(0, 4), r.randint(0, 2)), put(team + 72, 'i', r.random() < 0.2), put(team + 16, 'i', mate()), put(team + 24, 'i', mate()), put(team + 44, '2i', r.randint(0, 900), r.randint(0, 450))
        put(team + 64, '2i', r.random() < 0.2, mate()), put(team + 308, 'i', r.randint(0, 4)), put(team + 1748, 'i', r.randint(0, 6)), put(team + 46816, 'B', r.random() < 0.3), put(team + 47266, 'B', r.random() < 0.2)
        # What the team tells them: roles, tasks, the style of play; and whom the others look after.
        put(team + 41620, 'i', 100 * r.randint(0, 6)), put(team + 47268, 'i', r.randint(0, 4))
        for n in range(21): put(team + 36360 + 0x13 + n, 'B', r.randint(0, 1))
        for n in range(MEN):
            put(team + 652 + 64 * n, 'i', r.choice((0, 1, 7))), put(team + 41632 + 4 * n, 'i', r.choice((0, 1, 30, 31, 37)) if r.random() < 0.4 else 0), put(s.team[1 - side] + 1368 + 4 * n, 'i', mate())
            if n: put(team + 19412 + 4 * n, 'i', r.randint(1, 9)), put(team + 19456 + 4 * n, 'i', r.randint(1, 9))

    def change(self, context: int, me: int, side: int) -> None:
        """Everybody somewhere else, some lying, some sent off."""
        m, s, r = self.m, self.s, self.r
        put = lambda at, form, *v: m.write(at, struct.pack('<' + form, *v))
        line, half = s.get(s.pitch, '2f')
        up = s.get(s.team[side] + 596, 'b')
        near_goal = r.random() < 0.6
        for p in range(22):
            x = up * r.uniform(line - 35, line) if near_goal and r.random() < 0.8 else r.uniform(-line, line)
            put(s.data[p] + 1372, '3f', x, 0, r.uniform(-half, half) * r.choice((1, 1, 0.3)))
            put(s.info + 5960 + p, 'B', r.random() < 0.93)
            put(s.action[p] + 1, 'B', r.choice((2, 2, 3, 3, 2, 3, 17, 87)))
            put(s.action[p] + 8, 'I', r.choice((0, 0, 0, 0, 4, 0x80000100, 0x2000)))
        if self.others_move:
            for p in range(22):
                way, step = r.uniform(0, 360), r.choice((0, 3, 12, 18, 26)) / 3.6 / 54
                if r.random() < 0.5: way = r.uniform(-60, 60) + (90 if up == 1 else 270)
                put(s.data[p] + 1364, 'f', way % 360), put(s.data[p] + 1396, '3f', step * math.sin(math.radians(way)), 0, step * math.cos(math.radians(way)))
                put(s.data[p] + 1488, 'i', r.choice((1, 1, 1, 22, 29, 30, 31, 36, 37, 51, 52))), put(s.stats[p] + 4772, 'i', r.randint(0, 4))
        # He has the ball, or it comes to him; some of the others are close.
        kept, mine, touch = m.pointer(context + 24), s.data[me] + 1372, m.pointer(context + 224) + 0x180698
        if r.random() < 0.5: put(mine, '3f', up * r.uniform(-line, -line / 4), 0, r.uniform(-half, half))
        x, _, z = s.get(mine, '3f')
        for p in r.sample(range(11 * (1 - side), 11 * (2 - side)), r.randint(0, 4)):
            off = r.choice((1, 3, 6))
            put(s.data[p] + 1372, '3f', x + r.uniform(-off, off), 0, z + r.uniform(-off, off)), put(s.data[p] + 1364, 'f', r.uniform(0, 360))
        if self.others_move and r.random() < 0.35:                               # close play before the goal: somebody at his back or before him, mates around
            x, z = up * (line - r.uniform(8, 38)), r.uniform(-18, 18)
            put(mine, '3f', x, 0, z), put(s.data[me] + 1364, 'f', r.uniform(0, 360))
            for p in r.sample(range(11 * (1 - side), 11 * (2 - side)), r.randint(1, 3)): put(s.data[p] + 1372, '3f', x + up * r.uniform(0.3, 5), 0, z + r.uniform(-3, 3)), put(s.info + 5960 + p, 'B', 1)
            for p in r.sample([p for p in range(11 * side, 11 * side + 11) if p != me], r.randint(2, 6)):
                put(s.data[p] + 1372, '3f', x + r.uniform(-14, 14), 0, z + r.uniform(-14, 14)), put(s.info + 5960 + p, 'B', 1), put(s.action[p] + 1, 'B', r.choice((2, 3)))
        scene, mates = r.random() if self.others_move else 1.0, [p for p in range(11 * side, 11 * side + 11) if p != me]
        theirs = [p for p in range(11 * (1 - side), 11 * (2 - side))]
        if scene < 0.2:                                                          # he comes up to a flat line of theirs, mates beside him
            x, z = up * r.uniform(0, 26), r.uniform(-25, 25)
            put(mine, '3f', x, 0, z), put(s.data[me] + 1364, 'f', r.uniform(0, 360))
            for n, p in enumerate(theirs[1:]): put(s.data[p] + 1372, '3f', x + up * r.uniform(1.5, 8), 0, -30 + 6.5 * n + r.uniform(-2, 2) if n > 1 else z + r.uniform(-4, 4)), put(s.info + 5960 + p, 'B', 1)
            for p in r.sample(mates, 5): put(s.data[p] + 1372, '3f', x + r.uniform(-8, 5), 0, z + r.uniform(4, 16) * r.choice((-1, 1))), put(s.info + 5960 + p, 'B', 1), put(s.action[p] + 1, 'B', 3)
        elif scene < 0.3:                                                        # before the goal with his back to it, somebody behind him, mates who run towards it
            x, z = up * (line - r.uniform(10, 21)), r.uniform(-6, 6)
            put(mine, '3f', x, 0, z), put(s.data[me] + 1364, 'f', (270 if up == 1 else 90) + r.uniform(-60, 60))
            p = r.choice(theirs[1:])
            put(s.data[p] + 1372, '3f', x + up * r.uniform(0.5, 3), 0, z + r.uniform(-1, 1)), put(s.info + 5960 + p, 'B', 1)
            for p in r.sample(mates, 4):
                put(s.data[p] + 1372, '3f', x - up * r.uniform(5, 16), 0, z + r.uniform(-5, 5)), put(s.info + 5960 + p, 'B', 1), put(s.action[p] + 1, 'B', 3), put(s.data[p] + 1364, 'f', (90 if up == 1 else 270) + r.uniform(-50, 50))
                put(s.data[p] + 1396, '3f', up * r.uniform(0.02, 0.14), 0, r.uniform(-0.02, 0.02))
        if self.others_move and r.random() < 0.3:                                # somewhere before the goal, the goalkeeper on his line or out of it
            away, aside = r.uniform(5, 32), r.uniform(-50, 50)
            x, z = up * (line - away), away * math.tan(math.radians(aside))
            put(mine, '3f', x, 0, z), put(s.data[me] + 1364, 'f', ((90 if up == 1 else 270) + r.gauss(0, 50)) % 360)
            keeper = theirs[0]
            put(s.data[keeper] + 1372, '3f', up * (line - r.choice((0.5, 1, 4, 12, away - 1))), 0, r.uniform(-4, 4)), put(s.info + 5960 + keeper, 'B', r.random() < 0.97), put(s.action[keeper] + 1, 'B', r.choice((2, 2, 3, 71, 57)))
            for p in r.sample(theirs[1:], r.randint(0, 3)): put(s.data[p] + 1372, '3f', x + up * r.uniform(1, 8), 0, z + r.uniform(-5, 5))
        put(kept + 155676, 'i', r.choice((me, me, NOBODY))), put(kept + 149564, 'i', r.choice((me, NOBODY, 11 * side + 3)))
        place = lambda: (x + r.uniform(-2, 2), r.choice((0.1, 0.1, 0.6, 1.9)), z + r.uniform(-2, 2))
        put(s.stats[me] + 5140, '6f', *place(), *place()), put(kept + 149548, '3f', *place())
        put(touch, 'i', r.choice((1, 2, 5, 6, 7, 8, 9, 11, 14, 15, 16, 20))), put(touch + 4, 'i', r.randint(0, 1)), put(touch + 56, 'i', r.randint(0, 6)), put(touch + 64, 'i', 0)
        if r.random() < 0.15: put(touch, 'i', 6), put(touch + 56, 'i', 6), put(touch + 64, 'i', 17)
        put(touch + 86, '3h', *(r.randint(-130, 130) for _ in range(3))), put(s.stats[me] + 20, 'i', r.choice((3, 3, 3, 3, 3, 3, 10, 18))), put(s.data[me] + 1368, 'f', r.uniform(0, 360))
        put(s.action[me] + 26, '2H', r.randint(0, 20), r.choice((0, r.randint(1, 20))))
        put(s.ball + 10568, '3f', *(r.uniform(-16, 16) for _ in range(3)))
        put(m.pointer(s.registry + 864) + 4, 'B', r.choice((5, 30, 80)))
        now, (bx, by, bz) = place(), s.get(s.ball + 136, '3f')
        way = r.uniform(-0.3, 0.3)
        for n in range(250):
            at = s.ball + 136 + 40 * n
            px, py, pz = s.get(at, '3f')
            put(at, '3f', px - bx + now[0] + way * n, max(0.1, py - by + now[1]), pz - bz + now[2])


def main(library: str, exe: str, image: str, crt: str, frames: str, *more: str) -> int:
    options = dict(x.split('=') for x in more)
    play, port = Play(exe, image, crt), ctypes.CDLL(library)
    port.match_port_call.restype = ctypes.c_char_p
    nobody_at_a_pad(play)
    check = HolderCheck(play, port, int(options.get('print', 5)), int(options.get('made_up', 0)), int(options.get('seed', 1)))
    for n in range(int(frames)):
        end = play.frame()
        if end != 'returned': sys.exit(f'frame {n}: {end}')
    for key, count in sorted(check.seen.items(), key=str): print(key if isinstance(key, str) else ': '.join(key), count)
    return any('ANOTHER' in k[1] for k in check.seen if isinstance(k, tuple))


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
