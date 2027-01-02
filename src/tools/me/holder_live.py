#!/usr/bin/env python3
"""The man with the ball (holder_ground.h) against the original in a recorded match: each time he looks at the pitch, the port does, too.

usage: holder_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [print=<n>] [made_up=<n>] [seed=<n>] [of=mind [who=keeper] | of=kick]
The recorded match has a user, who decides for the man with the ball. His pad is taken away: the original's computer plays both sides.
made_up=n: at each of them also n times with the situation changed at random. of=mind: not his sight and the single units, but the whole
frame of his decision, of everybody who has to decide (holder_mind.h). who=keeper: the changed situations are those of a goalkeeper with the
ball at his feet. of=kick: what is asked of the kick for one of his orders (holder_kick.h), eight invented ones in each situation.
Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import collections
import ctypes
import math
import random
import struct
import sys

from unicorn.x86_const import UC_X86_REG_RIP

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
THINKS, DECIDES, MIND = 0x142110C90, 0x142110D30, 16936                           # whether he is the one and the moment; the decision; what he keeps
CLEARS, CLEARS_ANYWAY = 0x142108630, 0x140979AC0                                 # where he would clear the ball to; and when he has to
UNIT_AT = (13944, 14016, 14080, 14144, 14208, 14280, 14344, 14408, 14472, 14536, 14616, 14680, 14744, 14816, 14880, 14944, 13216, 15048, 15616, 15152, 15472, 15544, 15680, 15752, 15824)
NOT_YET = (0x14212B230, 0x14212AFD0, 0x14212D910, 0x142133950, 0x142133C80, 0x142135C50)   # units that the port does not have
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
                + struct.pack('<11i', *(g(team + 652 + 64 * n, 'i') for n in range(MEN))) + b''.join(self.abilities(p) for p in range(2 * MEN)) + self.decides(context, me, messages, touch))

    def decides(self, context: int, me: int, messages: int, touch: int) -> bytes:
        """And what only the frame of his decision asks."""
        s, g, ask, m = self.s, self.s.get, self.s.ask, self.m
        stats, action, side, registry = s.stats[me], s.action[me], int(me >= MEN), m.pointer(s.registry + 384)
        who = lambda at: ask(0x140A62EA0, s.registry, g(at, 'Q')) & 0xFFFFFFFF
        give, event = ask(0x140A3E940, messages, 24), ask(0x140A3E940, messages, 8)
        waits = ask(0x140A55D40, registry, side, 1) & 0xFF and not ask(0x14062AEC0, registry, me) & 0xFF
        m.write(self.small + 64, struct.pack('<i', me)), m.write(self.small + 64 + 52, struct.pack('<Q', context))
        ask(CLEARS_ANYWAY, self.small + 60)
        anyway = struct.pack('<f', s.xmm0)
        ask(CLEARS, context, me, 0)
        return (struct.pack('<4i', g(stats + 32, 'i'), g(action + 8, 'B') & 1, g(stats + 5036, 'i') == 3 and g(stats + 5089, 'B') == 0, g(touch + 69, 'B')) + struct.pack('<2i2I', g(give, 'i') != 55, g(give + 8, 'i'), who(give + 24), who(give + 120))
                + struct.pack('<7if2i', g(event, 'i') != 55, who(event + 28) == me, g(event + 24, 'i'), bool(waits), g(s.team[side] + 1700 + 4 * (me % MEN), 'i') != 0, g(action + 8, 'B') >> 5 & 1, g(m.pointer(context + 24) + 152058 + side, 'B'), s.xmm0, g(m.pointer(context + 24) + 152060 + side, 'B'), g(s.team[side] + 19268, 'i')) + anyway)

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
        if does == 5: return struct.pack('<2if8i', does, 0, g(at + 8, 'f'), 0, 0, 0, *nothing) + bytes(12)
        if does == 6: return struct.pack('<2if8i', does, 0, 0, 0, 0, 0, *nothing) + bytes(12)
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
        regions = self.regions(context, me, side)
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

    def regions(self, context: int, me: int, side: int) -> list[tuple[int, int]]:
        """What the made-up situations change."""
        m, s = self.m, self.s
        return [(s.info, 6400), (m.pointer(s.registry + 864) + 4, 1), *((d, 1600) for d in s.data), *((x, 32) for x in s.action), (m.pointer(context + 24) + 149500, 6300), (m.pointer(context + 224) + 0x180698, 256), (s.stats[me] + 20, 4), (s.stats[me] + 5140, 24), (s.ball, 10640), (s.team[side], 80), *((s.team[side] + n, 4) for n in (308, 1748, 46816, 47264)),
                   *((x, 80) for x in s.live), *((x + 72, 160) for x in s.listed), *((x + 4772, 4) for x in s.stats), (s.team[side] + 652, 704), (s.team[side] + 19412, 88), (s.team[side] + 41620, 60), (s.team[side] + 47268, 4), (s.team[side] + 36360 + 0x13, 21),
                   (s.team[1 - side] + 1368, 44)]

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
        put(688, 'f', r.uniform(0, 360)), put(692, '2i', few(4), few(5)), put(700, '3if4B', r.choice((0, 3, 3, 4)), 0, r.randint(3, 6), r.uniform(0, 360), 0, 0, 0, 0)

    def can(self, context: int, side: int) -> None:
        """Everybody of the team can do something else, and is told something else."""
        s, r, team = self.s, self.r, self.s.team[side]
        put = lambda at, form, *v: self.m.write(at, struct.pack('<' + form, *v))
        few = lambda bits: sum(1 << n for n in range(bits) if r.random() < 0.15)
        for p in range(2 * MEN):
            for n in (23, 26, 27, 28, 39, 40, 42, 44): put(s.live[p] + n, 'B', r.randint(50, 99))
            put(s.live[p] + 49, 'B', height := r.randint(165, 199)), put(s.stats[p] + 4775, 'B', height), put(s.live[p] + 52, 'B', r.randint(0, 1)), put(s.live[p] + 38, 'B', r.randint(0, 3))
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
                put(s.data[p] + 1488, 'i', r.choice((1, 1, 1, 22, 29, 30, 31, 36, 37, 51, 52))), put(s.stats[p] + 4772, 'B', r.randint(0, 4))
        # He has the ball, or it comes to him; some of the others are close.
        kept, mine, touch = m.pointer(context + 24), s.data[me] + 1372, m.pointer(context + 224) + 0x180698
        keeps = me % MEN == 0                                                    # a goalkeeper, and mostly before his own goal
        if keeps and r.random() < 0.9: put(mine, '3f', -up * (line - r.uniform(0.5, 26)), 0, r.uniform(-24, 24))
        elif r.random() < 0.5: put(mine, '3f', up * r.uniform(-line, -line / 4), 0, r.uniform(-half, half))
        x, _, z = s.get(mine, '3f')
        for p in r.sample(range(11 * (1 - side), 11 * (2 - side)), r.randint(0, 4)):
            off = r.choice((1, 3, 6))
            put(s.data[p] + 1372, '3f', x + r.uniform(-off, off), 0, z + r.uniform(-off, off)), put(s.data[p] + 1364, 'f', r.uniform(0, 360))
        if self.others_move and not keeps and r.random() < 0.35:                               # close play before the goal: somebody at his back or before him, mates around
            x, z = up * (line - r.uniform(8, 38)), r.uniform(-18, 18)
            put(mine, '3f', x, 0, z), put(s.data[me] + 1364, 'f', r.uniform(0, 360))
            for p in r.sample(range(11 * (1 - side), 11 * (2 - side)), r.randint(1, 3)): put(s.data[p] + 1372, '3f', x + up * r.uniform(0.3, 5), 0, z + r.uniform(-3, 3)), put(s.info + 5960 + p, 'B', 1)
            for p in r.sample([p for p in range(11 * side, 11 * side + 11) if p != me], r.randint(2, 6)):
                put(s.data[p] + 1372, '3f', x + r.uniform(-14, 14), 0, z + r.uniform(-14, 14)), put(s.info + 5960 + p, 'B', 1), put(s.action[p] + 1, 'B', r.choice((2, 3)))
        scene, mates = r.random() if self.others_move and not keeps else 1.0, [p for p in range(11 * side, 11 * side + 11) if p != me]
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
        if self.others_move and not keeps and r.random() < 0.3:                                # somewhere before the goal, the goalkeeper on his line or out of it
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


class MindCheck(HolderCheck):
    """The whole frame of a decision, out of what he keeps of the frames before."""
    def __init__(self, play: Play, port, prints: int, made_up: int, seed: int, of_keeper: bool) -> None:
        self.others_move, self.of_keeper = True, of_keeper
        self.play, self.port, self.prints, self.made_up, self.m, self.s, self.r = play, port, prints, made_up, play.m, None, random.Random(seed)
        self.seen, self.making = collections.Counter(), False
        play.stop_at(THINKS, self.thinks)

    def begin(self) -> None:
        super().begin()
        m = self.m
        self.copy = m.synthetic('his mind', 17408)
        m.define(self.copy, bytes(17408), 'his mind', 'his mind')
        def answers_nothing(e) -> None:                                          # but the match itself goes on with them
            if not self.making: return
            sp = m.reg('rsp')
            m.reg('rsp', sp + 8), m.mu.reg_write(UC_X86_REG_RIP, m.pointer(sp))
        for at in NOT_YET: m.on(at, answers_nothing)
        m.mu.ctl_flush_tb()

    def before_it(self, at: int) -> tuple[bytes, bytes]:
        """What he keeps of his moments; and of his sight, his picture, his decisions."""
        m, g = self.m, self.s.get
        b, sight = m.read(at + 120, 116), at + 236
        memory = b[8:16] + b[20:28] + b[76:80] + struct.pack('<I', b[80])
        unit = sight + DRIBBLE_AT
        kept = struct.pack('<i', g(at + 12976 + 8, 'i')) + b''.join(m.read(sight + 8484 + 204 + 368 * n + 32, 16) for n in range(MEN)) + self.image(at + 12992)
        kept += struct.pack('<if', g(at + 16900, 'i') == 3, g(at + 16912, 'f')) + self.dribbles(unit) + self.answer(unit + 700)[:24] + m.read(at + UNIT_AT[9] + 68, 4)
        return memory, kept + b''.join(self.decisions(at).values()) + struct.pack('<2i', g(at + 16768, 'i'), g(at + 16828, 'i')) + self.old_sight(at + 236) + self.counted(at)

    def counted(self, at: int) -> bytes:
        """The ways he has seen so far, and whom a goalkeeper would pass to."""
        return self.m.read(at + 236 + 2924, 48) + self.m.read(at + UNIT_AT[21] + 64, 4)

    def old_sight(self, at: int) -> bytes:
        """The worth of their places, and the ways to them."""
        worth = (self.s.get(at + 2200 + 28 * n, '7f') for n in range(MEN))
        return b''.join(struct.pack('<4f', w[0], w[1], w[3], w[5]) for w in worth) + b''.join(self.way(at + 2924 + 104 + 248 * n) + self.way(at + 2924 + 2832 + 248 * n) for n in range(MEN))

    def decisions(self, at: int) -> dict[str, bytes]:
        m, g = self.m, self.s.get
        units = b''.join(struct.pack('<2i', g(at + u + 56, 'i'), g(at + u + 40, 'i')) + self.answer(at + u + 12) for u in UNIT_AT)
        answers = b''.join(self.answer(at + 15904 + 132 + 28 * n) for n in range(25))
        return {'units': units, 'answers': answers, 'decision': self.answer(at + 16900) + m.read(at + 16868, 4) + m.read(at + 16864, 4) + self.answer(at + 16872) + m.read(at + 16852, 12) + struct.pack('<2i', g(at + 16761, 'B'), g(at + 16932, 'i'))}

    def after_it(self, at: int) -> dict[str, bytes]:
        m, g = self.m, self.s.get
        b, sight, o = m.read(at + 120, 116), at + 236, at + 16764
        flags = g(o + 33, 'B')
        order = (struct.pack('<2i', g(o, 'B'), g(o + 4, 'i')) + m.read(o + 8, 24) + struct.pack('<4i', g(o + 32, 'B'), flags & 1, flags >> 1 & 1, flags >> 4 & 1) + m.read(o + 36, 16) + struct.pack('<5i', *g(o + 56, '5B'))
                 + m.read(o + 64, 8) + struct.pack('<3i', g(o + 72, 'b'), g(o + 73, 'B'), g(o + 84, 'B')))
        return {'mind': b[8:16] + b[20:28] + b[76:80] + struct.pack('<I', b[80]) + struct.pack('<i', g(at + 12976 + 8, 'i')), 'room': b''.join(m.read(sight + 8484 + 204 + 368 * n + 32, 16) for n in range(MEN)), 'image': self.image(at + 12992),
                'dribble': self.dribbles(sight + DRIBBLE_AT), 'long pass': m.read(at + UNIT_AT[9] + 68, 4), **self.decisions(at), 'order': order, 'old sight': self.old_sight(sight), 'counted': self.counted(at)}

    def thinks(self) -> None:
        m, play = self.m, self.play
        if self.s is None: play.at_rest(self.begin)
        s, at, asked = self.s, m.reg('rcx'), m.reg('rdx')
        me, context = s.get(asked + 4, 'i'), m.pointer(asked + 56)
        side = int(me >= MEN)
        play.at_rest(lambda: self.one('mind', at, asked, context, me, side))
        if (me % MEN != 0) if self.of_keeper else not s.get(self.copy + 16, 'B'): return
        events = play.at_rest(lambda: [(s.ask(0x140A3E940, m.pointer(context + 224), kind), 160) for kind in (8, 24)])
        regions = self.regions(context, me, side) + [(s.team[side] + 120, 4), *events, (s.stats[me] + 32, 4), (s.stats[me] + 5036, 56), (s.team[side] + 19268, 4)]
        for _ in range(self.made_up):
            saved = [(a, m.read(a, size)) for a, size in regions]
            def other() -> None:
                self.side = side
                self.change(context, me, side), self.can(context, side), self.acts(context, me, side)
                self.one('mind, made up', at, asked, context, me, side, True)
            play.at_rest(other)
            for a, old in saved: m.write(a, old)

    def one(self, name: str, at: int, asked: int, context: int, me: int, side: int, other: bool = False) -> None:
        m, s = self.m, self.s
        m.write(self.copy, m.read(at, MIND))
        if other: self.other_mind(me)
        given = self.given(context, side)
        self.memory, self.kept = self.before_it(self.copy)
        self.making = True
        sight = self.holder(context, me)
        s.ask(THINKS, self.copy, asked), s.ask(DECIDES, self.copy, asked)
        self.making = False
        want = self.after_it(self.copy)
        self.seen['  orders (the ball man, work, by the unit, breaks off): %d %d %d %d' % (s.get(self.copy + 16, 'B'), s.get(self.copy + 16768, 'i'), s.get(self.copy + 16864, 'i'), s.get(self.copy + 16848, 'B'))] += 1
        out = call(self.port, b'holder', [b'mind', *given, sight, m.read(s.ball, 10640), self.memory + self.kept, bytes(20480), self.touches])[10]
        for part, wanted in want.items():
            self.compare(', '.join([part, *name.split(', ')[1:]]), me, wanted, out)
            out = out[len(wanted):]

    def some_answer(self, unit: int) -> bytes:
        r, way = self.r, self.r.uniform(0, 360)
        if unit == 0: return struct.pack('<3i4f', 1, unit, r.randint(1, 5), 52, 1, r.uniform(-3, 3), 0)[:28]
        if unit == 1: return struct.pack('<2if4i', 5, unit, way, 0, 0, 0, 0)
        if unit in range(2, 14): return struct.pack('<4i5B3xi', 2, unit, r.randrange(MEN * self.side, MEN * self.side + MEN), 3 if unit == 3 else r.choice((0, 0, 0, 1, 2)), *(r.randint(0, 1) for _ in range(3)), 0, r.randint(0, 1), 0)
        if unit == 16: return struct.pack('<3ifb2Bx2i', 3, unit, r.randint(0, 6), way, 0, r.randint(0, 1), r.randint(0, 1), 0, 0)
        if unit == 18: return struct.pack('<2if4i', 5, unit, way, 0, 0, 0, 0) if r.random() < 0.5 else struct.pack('<7i', 6, unit, 0, 0, 0, 0, 0)
        if unit == 19: return struct.pack('<3ifb2Bx2i', 3, unit, 5, way, 0, 0, 0, 0, 0)
        if unit in (20, 21): return struct.pack('<4i5B3xi', 2, unit, r.randrange(MEN * self.side, MEN * self.side + MEN), unit - 20, 0, unit - 20, 0, 0, 0, 0)
        if unit == 17: return struct.pack('<3ifb2Bx2i', 4, unit, r.choice((3, 4, 12, 14, 15, 16, 17)), way, r.choice((-1, 1)), r.randint(0, 1), 0, 0, 0)
        return struct.pack('<7i', 0, 25, 0, 0, 0, 0, 0)

    def other_mind(self, me: int) -> None:
        """He has thought of something else in the frames before."""
        r, at, now = self.r, self.copy, self.s.get(self.s.info + 4504, 'i')
        put = lambda where, form, *v: self.m.write(at + where, struct.pack('<' + form, *v))
        self.other_plan(at + 12992), self.other_dribbles(at + 13216)
        nothing = self.some_answer(25)
        for n, unit in enumerate(UNIT_AT):
            state = r.choice((0, 1, 1, 2, 2))
            put(unit + 56, 'i', state), put(unit + 40, 'i', now - r.choice((r.randint(0, 8), r.randint(0, 70))) if state == 2 else -1)
            self.m.write(at + unit + 12, self.some_answer(n) if state == 2 and r.random() < 0.8 else nothing)
            self.m.write(at + 15904 + 132 + 28 * n, self.some_answer(n) if r.random() < 0.2 else nothing)
        if r.random() < 0.3: put(120 + 20, 'i', r.randint(50, 60))                # he has had the ball for long
        decided = r.choice((18, 19, 20, 21, 21, 16, 25) if me % MEN == 0 else (*range(14), *range(14), 16, 16, 17, 25))
        put(UNIT_AT[21] + 64, 'i', r.choice((NOBODY, NOBODY, MEN * self.side + r.randint(1, 10)))), put(236 + 2924, '12i', *(r.choice((0, 0, r.randint(1, 30))) for _ in range(12)))
        if decided < 25 and r.random() < 0.8: self.m.write(at + 15904 + 132 + 28 * decided, self.some_answer(decided))
        self.m.write(at + 16900, self.some_answer(16) if r.random() < 0.8 else nothing)
        x, _, z = self.s.get(self.s.ball + 136, '3f')
        put(16852, '3f', x + r.choice((0.5, 6)), 0.1, z), put(16864, 'i', decided), put(16868, 'i', r.choice((16, decided)))
        put(16761, 'B', r.random() < 0.8), put(16932, 'i', now - r.choice((0, 2, 4, 5, 6, 30, 400))), put(16768, 'i', r.choice((3, 22, 27))), put(16828, 'i', r.choice((3, 14, 15, 16, 151)))

    def acts(self, context: int, me: int, side: int) -> None:
        """And he himself does something else."""
        s, r, messages = self.s, self.r, self.m.pointer(context + 224)
        put = lambda at, form, *v: self.m.write(at, struct.pack('<' + form, *v))
        now, mates = s.get(s.info + 4504, 'i'), range(MEN * side, MEN * side + MEN)
        put(s.info + 5960 + me, 'B', r.random() < 0.97), put(s.team[side] + 120, 'i', me if r.random() < 0.9 else r.choice(mates))
        if r.random() < 0.4: put(s.action[me] + 1, 'B', r.choice((4, 5, 6, 7, 8, 9, 10, 14, 18, 27, 25, 68)))
        put(s.action[me] + 8, 'B', r.choice((0, 0, 0, 1, 1, 4, 32))), put(s.stats[me] + 20, 'i', r.choice((3, 3, 3, 3, 3, 4, 5, 8, 8, 9, 10, 18))), put(s.stats[me] + 32, 'i', r.choice((25, 25, 3)))
        put(s.stats[me] + 5036, 'i', r.choice((0, 3, 3))), put(s.stats[me] + 5089, 'B', r.randint(0, 1))
        touch = messages + 0x180698
        named = lambda p: struct.pack('<Q', s.ask(0x140A62FE0, context, p) & 0xFFFFFFFFFFFFFFFF)
        if r.random() < 0.3: self.m.write(touch + 4, named(me)), put(touch + 16, 'i', now - r.randint(0, 25))
        put(touch + 69, 'B', r.random() < 0.2), put(touch + 64, 'i', r.choice((0, 0, 0, 3, 4, 17)))
        event = s.ask(0x140A3E940, messages, 8)
        put(event, 'i', r.choice((8, 8, 55))), put(event + 24, 'i', r.choice((0, 0, 1))), self.m.write(event + 28, named(r.choice((me, r.randrange(22)))))
        event = s.ask(0x140A3E940, messages, 24)
        put(event, 'i', r.choice((24, 24, 55))), put(event + 8, 'i', now - r.choice((10, 50, 200))), self.m.write(event + 24, named(r.choice(mates))), self.m.write(event + 120, named(me if r.random() < 0.8 else r.choice(mates)))
        if r.random() < 0.15: self.m.write(s.ball + 140, struct.pack('<f', 1.7))
        if me % MEN: return
        # A goalkeeper: with the ball at his feet for a while, and who of the others comes, or is sent elsewhere.
        kept, team = self.m.pointer(context + 24), s.team[side]
        put(kept + 152058, '4B', *(r.random() < 0.7 for _ in range(4))), put(team + 19268, 'i', r.choice((NOBODY, r.choice(mates)))), put(s.action[me] + 8, 'B', r.choice((0, 0, 0, 0, 1, 32)))
        put(s.action[me] + 1, 'B', r.choice((2, 3))), put(kept + 155676, 'i', r.choice((me, me, me, NOBODY))), put(s.info + 5960 + me, 'B', 1)


class KickCheck(MindCheck):
    """From an order to kick to the request of the kick."""
    REQUEST, FRAME, WISH = 0x140A85820, 0x140513BF0, 0x1409F8030                    # an empty request; the frame of a kind of behaviour that kicks; the wish of the kick
    OBJECT, WORKS = 2432, 106128                                                 # from the player's object to his mind, and to the objects of his kinds of behaviour
    KICKS = {18: 'long pass', 19: 'cross', 21: 'clearance', 22: 'short pass', 24: 'through pass', 25: 'shot'}

    def one(self, name: str, at: int, asked: int, context: int, me: int, side: int, other: bool = False) -> None:
        m, s, r, g = self.m, self.s, self.r, self.s.get
        m.write(self.copy, m.read(at, MIND))
        before = b''.join(self.before_it(self.copy))
        s.ask(THINKS, self.copy, asked)                                          # whether he is the one with the ball
        sight, given, ball = self.holder(context, me), self.given(context, side), m.read(s.ball, 10640)
        places = [(s.team[side] + 36072, 2), (s.team[side] + 652, 64 * MEN), *((s.data[p] + 1488, 4) for p in range(MEN * side, MEN * side + MEN))]
        before_it = [(a, m.read(a, size)) for a, size in places]
        if other:                                                                # the last touch is his whom the log names; and long passes have rules for what the one does who gets them
            messages = m.pointer(context + 224)
            s.ask(0x140A3E7D0, messages, s.ask(0x140A3E190, messages, 0) + 4, 0)
            m.write(places[0][0], struct.pack('<H', r.choice((13, 5))))
            for n in range(MEN): m.write(s.team[side] + 652 + 64 * n, struct.pack('<i', r.choice((0, 7)))), m.write(s.team[side] + 668 + 64 * n, bytes([r.randint(0, 1)])), m.write(places[2 + n][0], struct.pack('<i', r.choice((1, 1, 30, 31, 54))))
            sight, given = self.holder(context, me), self.given(context, side)
        order, request, kind = s.ask(0x140A84F20, me), self.room + 8192, self.small
        if order != at + 16764: raise RuntimeError('his order is not where his mind keeps it')
        kept = m.read(order, 92)
        for _ in range(8):
            work, whom, line = r.choice((18, 18, 18, 21, 22, 22, 25, 25, 19, 24)), r.choice([p for p in range(MEN * side, MEN * side + MEN) if p != me]), g(s.pitch, 'f')
            shot, at_goal, clears = r.randint(0, 5), (r.choice((-1, 1)) * line, r.uniform(0, 2.4), r.uniform(-4, 4)), r.choice((-1.0, r.uniform(0, 360)))
            gives, flags, over = r.random() < 0.3, r.choice((0, 0, 0, 1, 2, 3)), r.random() < 0.5
            m.write(order, struct.pack('<B3x2i3ffiBB2x', 1, work, shot, *at_goal, clears, whom, gives, flags | (0x10 if over else 0)))
            m.write(kind, struct.pack('<i', work)), m.write(request, bytes(4300))
            r_ = request + 2164
            s.ask(self.REQUEST, r_)
            s.ask(self.FRAME, m.pointer(at - self.OBJECT + self.WORKS + 8 * work), asked, request, kind), s.ask(self.WISH, asked, r_, 0)
            how = g(r_ + 1848, 'B')
            exact = not (work in (19, 24) or work == 25 and shot == 5 or how & 0x10 and not gives)   # the last: a pass of the team's plan (0x140518390)
            want = struct.pack('<3i', 1, not exact, g(r_ + 4, 'i')) + m.read(r_ + 1516, 12) + m.read(r_ + 1832, 4) + m.read(r_ + 1840, 4)
            want += struct.pack('<6i', g(r_ + 1845, 'B'), g(r_ + 1846, 'B'), *(how >> n & 1 for n in (0, 2, 4, 5))) + m.read(r_ + 1536, 4) + m.read(r_ + 1560, 24) + (m.read(r_ + 32, 12) if how & 0x10 else b'')
            given_order = struct.pack('<2i3ff5i', work, shot, *at_goal, clears, whom, gives, flags & 1, flags >> 1 & 1, over)
            out = call(self.port, b'holder', [b'kick', *given, sight, ball, before, bytes(20480), self.touches, given_order])[10]
            self.compare(', '.join([self.KICKS[work] + ('' if exact else ' (not ported)'), *name.split(', ')[1:]]), me, want, out)
        m.write(order, kept)
        for a, old in before_it: m.write(a, old)


def main(library: str, exe: str, image: str, crt: str, frames: str, *more: str) -> int:
    options = dict(x.split('=') for x in more)
    play, port = Play(exe, image, crt), ctypes.CDLL(library)
    port.match_port_call.restype = ctypes.c_char_p
    nobody_at_a_pad(play)
    asked = play, port, int(options.get('print', 5)), int(options.get('made_up', 0)), int(options.get('seed', 1))
    of = {'mind': MindCheck, 'kick': KickCheck}.get(options.get('of'))
    check = of(*asked, options.get('who') == 'keeper') if of else HolderCheck(*asked)
    for n in range(int(frames)):
        end = play.frame()
        if end != 'returned': sys.exit(f'frame {n}: {end}')
    for key, count in sorted(check.seen.items(), key=str): print(key if isinstance(key, str) else ': '.join(key), count)
    return any('ANOTHER' in k[1] for k in check.seen if isinstance(k, tuple))


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
