#!/usr/bin/env python3
"""The port of the rules for a player with the ball against the original's, with made-up situations inside a frame of a match. Research tool.

The first controller steers the ball owner of the image for some frames. In the frame named last the match stops where the original chooses his next step
(0x1407B37D0). From there every case changes his movement, his step, the ball's path, the order, abilities and opponents, runs the original's function
and the port, and compares what is kept and what is asked of the body.

usage: dribble_check.py <library> <exe> <image> <ucrtbase.img> <player> <held> <cases> [seed] [steps, comma separated, or -] [cases to print] [store=<file>]
held: how he was steered before, as in request_trace.py, e.g. 81:90:127*30
"""
from __future__ import annotations

import collections
import ctypes
import math
import os
import random
import struct
import sys
from typing import NamedTuple

from unicorn import x86_const
from unicorn.x86_const import UC_X86_REG_XMM0, UC_X86_REG_XMM1, UC_X86_REG_XMM2

import move_check
from move_check import CONSTANTS, GENERATOR, INFO, PATH, PLAYERS, REGISTRY, RUN, RUN_BLENDS, CBlock, Case, Makers, get
from match_frames import MatchFrames
from port_check import EMPTY_RECORD, KICK_RECORD, write_calls

CHOOSE, TAKE_KICK, ENTRY, ENTRIES = 0x1407B37D0, 0x1407A5650, 116, 24
OBJECT, OWN, ORDER, RESULTS, TABLE_OWN = 15360, 1024, 4096, 256, 1744
DRIBBLE = open(os.path.join(os.environ['PES_PRIVATE'], 'gameplay/constant/constant_player.raw'), 'rb').read()[77184:77296]  # dribble.o
STEPS = (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 20, 21, 22, 23)
RECEIVING = (1203, 1204, 1205, 1206, 1207, 1208, 950)      # clips in which a ball is brought under control
ROWS = tuple(range(805, 830)) + tuple(range(845, 913)) + tuple(range(1130, 1145)) + (1377, 1380)
# steps whose clips come from rows of their own, and those that have one clip or two
ROWS_OF = {10: (820,), 12: (920, 921), 18: (821, 822, 823, 824), 20: (896, 897, 930, 931), 21: (932, 933)}
CLIPS_OF = {14: (1038, 1037), 15: (929, 928), 16: (1036, 1035), 17: (1035, 1036)}
CATCHING_UP = (1380, 1459, 1465, 1468, 1470, 1475, 1477, 1487, 1490)
# what the action keeps: offset, type, name
OWNED = ((8, 'b', 'pace'), (9, 'b', 'next pace'), (10, 'b', 'looks'), (11, 'b', 'series'), (12, 'f', 'strength'), (16, 'f', 'way'), (20, 'f', 'look x'), (28, 'f', 'look z'), (33, 'b', 'spin at'),
         (34, 'B', 'touched'), (35, 'B', 'swapped'), (40, 'f', 'turn'), (44, 'B', 'avoided'), (48, 'f', 'play speed'), (60, 'B', 'high'), (64, 'f', 'step way'), (68, 'f', 'facing after'),
         (76, 'b', 'bend from'), (77, 'b', 'bend to'), (890, 'B', 'manner'))
KEPT = ((9308, 'b', 'step'), (9309, 'b', 'step before'), (9311, 'b', 'turn class'), (3044, 'f', 'asked way'), (3052, 'f', 'goal way'), (9340, 'f', 'way before'),
        (9976, 'f', 'touch place x'), (9980, 'f', 'touch place y'), (9984, 'f', 'touch place z'), (10276, 'H', 'long touch rest'))
# and the dribble by the table of movements (action 93), which some of his steps go over into: its own data, and the action object's
TABLE_OWNED = ((1640, 'h', 'row'), (1500, 'h', 'clip'), (1502, 'B', 'touch'), (1503, 'B', 'mirrored'), (1508, 'f', 'play speed'), (1648, 'i', 'start frame'), (1446, 'h', 'frames'), (1652, 'h', 'frames to touch'),
         (1440, 'f', 'turn'), (1584, 'f', 'facing'), (1616, 'f', 'ball x'), (1620, 'f', 'ball y'), (1624, 'f', 'ball z'), (1628, 'f', 'place x'), (1632, 'f', 'place y'), (1636, 'f', 'place z'),
         (1672, 'i', 'from'), (1676, 'i', 'to'), (1664, 'i', 'asked from'), (1668, 'i', 'asked to'), (1680, 'i', 'pace'), (1644, 'f', 'ball kmh'), (1591, 'B', 'wish: begins'), (1592, 'f', 'wish: way'),
         (1596, 'f', 'wish: facing'), (1600, 'i', 'wish: kind'), (1604, 'B', 'wish: faces'), (1605, 'B', 'wish: slides'), (1606, 'B', 'wish: more ways'), (1607, 'B', 'wish: by skill'),
         (1608, 'B', 'wish: to place'), (1609, 'B', 'wish: feints'), (1612, 'i', 'wish: looks'), (1589, 'B', 'turns itself'), (1655, 'B', 'foot follows'), (1656, 'B', 'other foot'), (1657, 'B', 'reaches far'),
         (1658, 'B', 'may leave early'), (1659, 'B', 'keeps facing'), (1660, 'B', 'way was cut'), (1684, 'f', 'last way'), (1688, 'f', 'way at touch'), (1692, 'f', 'facing at touch'), (1700, 'f', 'trick way'),
         (1736, 'i', 'trick'), (1728, 'f', 'bent'), (1704, 'B', 'feints now'), (1705, 'B', 'by skill'), (1706, 'B', 'feints'), (1708, 'B', 'has stopped'), (1709, 'B', 'keeps row'), (1710, 'B', 'leaves late'),
         (1711, 'B', 'holds on'), (1712, 'B', 'may change'), (1713, 'B', 'with ball'), (1714, 'B', 'goes along'), (1715, 'B', 'follows ball'), (1716, 'B', 'waits'), (8, 'b', 'turns at'))
TABLE_KEPT = ((2761, 'b', 'shown as'), (9308, 'b', 'step'), (9309, 'b', 'step before'), (9311, 'b', 'turn class'), (3044, 'f', 'asked way'), (3052, 'f', 'goal way'), (9340, 'f', 'way before'), (15000, 'f', 'meant way'),
        (9976, 'f', 'touch place x'), (9980, 'f', 'touch place y'), (9984, 'f', 'touch place z'))
RESULT = struct.Struct('<7i3f2ifif2ii3fi6fiififiiiiiiifii')
# the kick a touch asks for (the action object's +9672)
KICK = ((32, 'f', 'aim x'), (36, 'f', 'aim y'), (40, 'f', 'aim z'), (88, 'i', 'method'), (92, 'f', 'rise'), (96, 'f', 'arrival speed'), (100, 'i', 'frames'), (104, 'f', 'arrival height'),
        (108, 'f', 'final rise'), (112, 'f', 'most speed'), (156, 'f', 'given x'), (160, 'f', 'given y'), (164, 'f', 'given z'), (216, 'i', 'has roll'), (220, 'f', 'roll'), (224, 'i', 'has side spin'),
        (228, 'f', 'side spin'), (264, 'f', 'spin transfer'), (268, 'B', 'real kick only'))


# routines that are not ported: what they are for, as far as it is known (docs/me/slice-b.md)
LEFT_OUT: dict[str, int] = {}
FIND_TRAP, BEGIN_TRAP, TRAP_ASKED = 0x1407999F0, 0x140795A40, 0x1407B35C9     # whether there is a trap for the ball; how it begins; where a dribble asks for one


def calls_of(m: MatchFrames, routine: int) -> list[int]:
    """The places the dribbling rules come back to from this routine."""
    lo, hi = 0x1407A3A30, 0x1407C8000
    code = m.read(lo, hi - lo)
    return [lo + i + 5 for i in range(len(code) - 5) if code[i] == 0xE8 and lo + i + 5 + get(code, i + 1, 'i') == routine]


def direction(x: float, z: float) -> float: return math.degrees(math.atan2(x, z)) % 360.0


class DribbleCase(Case):
    def __init__(self, m: MatchFrames, own: int, action: int) -> None:
        super().__init__(m)
        self.own, self.a, self.anim = own, action, m.pointer(action + 2568)
        self.asked: dict[str, object] = {}
        asked = self.asked
        self.trap_asked, self.trap_found = bytes(20), False          # what a trap for a high ball was asked for, and whether there is one
        m.on(TRAP_ASKED, lambda e: setattr(self, 'trap_asked', struct.pack('<i', 1) + m.read(m.reg('r9'), 16)))
        m.on(TRAP_ASKED + 5, lambda e: setattr(self, 'trap_found', m.reg('rax') & 0xff != 0))
        self.table = m.call(0x1406D9010, action + 3136, 93).rax        # where the dribble by the table has its own data
        self.turns = 0.0        # how often his touches have turned the ball of late, as the search weighs it (0x1407F4EA0)
        m.replace(0x1407F4EA0, lambda e: e.mu.reg_write(UC_X86_REG_XMM0, get(struct.pack('<f', self.turns), 0, 'I')))
        number = lambda bits: struct.unpack('<f', struct.pack('<I', bits & 0xffffffff))[0]
        x = lambda register: number(m.mu.reg_read(register))
        stack = lambda n, kind: get(m.read(m.reg('rsp') + 8 + 8 * n, struct.calcsize(kind)), 0, kind)
        short = lambda register: struct.unpack('<h', struct.pack('<H', m.reg(register) & 0xffff))[0]
        place = lambda at: struct.unpack('<3f', m.read(at, 12))
        sets = {struct.unpack('<I', m.read(RUN_BLENDS + 4 * n, 4))[0]: n for n in reversed(range(17))}
        of = lambda part, note: lambda e: note() if m.reg('rcx') == action + part else None
        def clip(): asked.pop('run', None), asked.update(clip=(short('rdx'), bool(m.reg('r9') & 0xff), stack(5, 'f'), stack(4, 'f'), x(UC_X86_REG_XMM2), stack(6, 'i')))
        def run(): asked.pop('clip', None), asked.update(run=(sets.get(m.reg('rdx') & 0xffffffff), bool(m.reg('r9') & 0xff), stack(5, 'f'), x(UC_X86_REG_XMM2)), pace=stack(6, 'f'))
        m.on(0x1406F0F70, of(0, clip))
        m.on(0x1406F14E0, of(0, run))
        def turn() -> None:     # a turn of one frame is how the original sets a direction at once
            if self.back_of_turn() != 'set': asked['spin'] = x(UC_X86_REG_XMM2), m.reg('r9') & 0xffffffff, bool(stack(6, 'i') & 0xff)
        m.on(0x141EB35A0, of(1232, turn))
        m.on(0x141EB39A0, of(1064, lambda: (asked.pop('straight', None), asked.update(glide=(*place(m.reg('rdx')), m.reg('r9') & 0xffffffff, *place(stack(4, 'Q')), *place(stack(5, 'Q'))), settle=0))))
        m.on(0x141EB3900, of(1064, lambda: asked.update(settle=short('rdx'))))
        m.on(0x141EB36E0, of(1064, lambda: asked.update(straight=(*place(m.reg('rdx')), m.reg('r9') & 0xffffffff))))
        m.on(0x141EB33C0, of(1232, lambda: (asked.pop('spin', None), None)))
        m.on(0x141EB33E0, of(1064, lambda: (asked.pop('glide', None), asked.pop('settle', None), asked.pop('straight', None))))
        m.on(0x141EB56D0, of(0, lambda: asked.update(facing=self.f(m.reg('rdx')))))
        m.on(0x141EB5760, of(0, lambda: asked.update(facing=x(UC_X86_REG_XMM1))))
        m.on(0x1407A4D30, lambda e: asked.update(judged=True))
        m.on(0x1407A6F30, lambda e: asked.update(touches=True))
        m.on(0x1406EEBB0, of(0, lambda: asked.update(leaves=m.reg('rdx') & 0xffffffff)))
        def pace(e) -> None:    # the blending of the run itself is left out
            anim = m.reg('rcx')
            if not ((self.i(anim + 400) | self.i(anim + 404)) and self.b(anim + 434)): return     # no run is playing: the original does nothing
            if anim == self.anim and 'run' not in asked: asked['pace'] = x(UC_X86_REG_XMM1)
            self.put(anim + 436, 'f', x(UC_X86_REG_XMM1))
        m.replace(0x141AF5100, pace)
        m.on(0x1406F4E60, of(0, lambda: asked.update({'clip speed': x(UC_X86_REG_XMM1)})))
        for name, routine in LEFT_OUT.items():                 # noted when they take the frame over
            for back in calls_of(m, routine): m.on(back, lambda e, name=name: asked.update(other=name) if m.reg('rax') & 0xff else None)
        m.on(0x1407A7085, lambda e: asked.update(meets=True))
        m.on(0x1404309C0, lambda e: asked.update(kicks=True) if m.reg('rcx') == action + 9672 else None)
        m.mu.ctl_flush_tb()

    def back_of_turn(self) -> str:
        """Who asks for the turn: 0x141EB56D0 or 0x141EB5760 themselves, or a rule."""
        back = self.m.pointer(self.m.reg('rsp'))
        return 'set' if 0x141EB56D0 <= back < 0x141EB5810 else 'rule'

    def data_of(self, i: int) -> int:
        """A player's data as the game's files have them."""
        m = self.m
        return m.call(0x141B59E20, m.call(0x140A3AF90, m.call(0x140A489D0, m.pointer(REGISTRY), int(10 < i < 22)).rax, i).rax).rax

    def more_facts(self, i: int) -> bytes:
        m, a = self.m, self.a
        abilities = self.abilities(i)
        out = struct.pack('<11i', *(self.b(abilities + n) for n in (23, 24, 25, 39, 43, 40, 53, 38, 52, 16)), self.i(abilities + 64) >> 3 & 1)
        for n in (1, int(self.rate * 4 / 60 + 0.5), int(self.rate * 6 / 60 + 0.5)): out += self.vector(self.call(0x141EB50B0, a, self.scratch + 4096, n)[0])
        side = struct.unpack('<b', m.read(m.pointer(self.registry + 40 * 0xA1 + 40 * (1 if 10 < i < 22 else 0)) + 596, 1))[0] & 0xffffffff
        w24 = m.pointer(m.pointer(a + INFO + 0x3008) + 24)
        part = self.touch_part()
        out += struct.pack('<fiiff', self.seconds, self.b(a + 9329), self.call(0x1406E79F0, a, part)[0] & 0xffffffff != 2, self.call(0x141AF32E0, self.anim)[1], self.call(0x1404C8E00, w24, side, i)[1])
        out += struct.pack('<5i', self.b(a + 10266), self.b(a + 10260), self.b(a + 10262), self.call(0x141AF4120, self.anim)[0] & 0xff,
                           self.call(0x141EB3320, a + 1064)[0] & 0xff)
        out += struct.pack('<iIi', self.b(a + 10261), self.i(DribbleCase.data_of(self, i) + 232) & 0xffffffff, self.i(abilities + 68) & 1)
        out += struct.pack('<3f', self.f(a + 1112), 0.0, self.f(a + 1116)) if self.f(a + 1136) > 0.1 else bytes(12)
        lunges = []
        for p in range(22):
            action = self.action(p)
            now, whole = struct.unpack('<2H', m.read(action + 26, 4))
            lunges.append(self.b(action + 1) in (11, 12) and now + 1 > whole >> 1)
        return out + m.read(m.pointer(self.registry + 10920), 8) + struct.pack('<f22i', self.clip_speed, *lunges)      # half the length and half the width of the pitch

    def command(self, i: int) -> int: return self.abilities(i) - 0x70

    def table_facts(self, i: int) -> bytes:
        m, a = self.m, self.a
        shared = m.pointer(a + INFO + 0x3008)
        w24, w224, shown, asked = m.pointer(shared + 24), m.pointer(shared + 224), self.action(i), self.command(i)
        kind, number = self.i(asked + 20), self.i(asked + 36) - 14 & 0xffffffff
        out = struct.pack('<ffii', self.f(w24 + 149460 + 4 * i), self.call(0x14044E0D0, w24, i)[1], self.i(self.call(0x140A3E190, w224, 0)[0] + 32), self.call(0x1406E6990, a)[0] & 0xffffffff)
        share = self.turns
        out += struct.pack('<ifffi', self.b(a + 2760) == 93, 0.0 if share == 1.0 else 6.0 - 2.0 * share, self.f(a + 15000), self.f(a + 9340), self.b(shown + 64))
        out += self.vector(shown + 112) + self.vector(shown + 148) + self.vector(shown + 196)
        out += struct.pack('<5if', kind == 18 and number <= 2, kind == 18 and number > 2, self.i(asked + 32) == 27, self.i(asked + 32) != 0, self.i(asked + 36), self.f(asked + 24))
        return out + struct.pack('<iif', get(m.read(shown + 52, 2), 0, 'h') in (63, 64), self.i(self.abilities(i) + 68) >> 6 & 1, self.f(m.pointer(self.registry + 10920) + 20))

    def touch_part(self) -> int:
        a, info = self.a, self.call(0x1406B0ED0)[0]
        return self.call(0x1406B0180, info, get(self.m.read(a + 2784, 2), 0, 'h') & 0xffffffff, self.b(a + 9330), self.b(a + 9329), 0)[0] & 0xff


class Situations(Makers):
    def __init__(self, c: DribbleCase, seed: int, steps: list[int]) -> None:
        super().__init__(c, seed)
        self.a, self.steps = c.a, steps
        places: list[int] = []      # where the animation keeps the speed of the clip he is in
        c.m.on(0x141AF33A9, lambda e: places.append(c.m.reg('rax') + 8 * c.m.reg('rcx') + 0x14))
        c.call(0x141AF3330, c.anim, 0, 0)
        self.speed_at = places[0]
        table = c.call(0x1406ABBA0)[0]
        self.table: dict[tuple[int, int], int] = {}
        self.at_rest = list(c.moves)
        tricks = c.call(0x1406B3910)[0]
        of_players = struct.unpack('<%dI' % c.b(tricks + 0x368), c.m.read(c.m.pointer(tricks + 0x360), 4 * c.b(tricks + 0x368)))
        self.own_touch = next((x + 0x361 & 0xffff for x in of_players if x >> 16 & 0x1f == 17), 5000)     # a player with first touches of his own (0x1406B3920)
        for row in sorted({*ROWS, *CATCHING_UP, *(row for rows in ROWS_OF.values() for row in rows)}):
            for column in range(18):
                c.put(c.scratch, 'ii', row, column)
                clip = struct.unpack('<h', struct.pack('<H', c.call(0x1406ABB30, table, c.scratch, c.scratch + 4, 0)[0] & 0xffff))[0]
                if clip >= 0: self.table[row, column] = clip

    def movement(self) -> None:
        """Where he is and how he moves."""
        c, r, a = self.c, self.r, self.a
        self.facing = facing = r.uniform(0, 360)
        place = r.uniform(-45, 45), 0.0, r.uniform(-30, 30)
        kmh = self.some(0.0, r.uniform(0, 6), r.uniform(5, 14), r.uniform(12, 25), r.uniform(20, 32))
        way = math.radians(self.angle(facing, self.some(4, 30, 90, 180)))
        length = kmh / 3.6 / c.rate
        self.put(a + 8, '3f', *place)
        self.put(a + 20, '3f', place[0] - length * math.sin(way), 0.0, place[2] - length * math.cos(way))
        self.put(a + 32, 'f', facing)
        self.put(a + 40, 'f', self.angle(facing, self.some(3, 60)))
        slower = r.uniform(0.7, 1.2)
        self.put(a + 764, '3f', length * slower * math.sin(way), 0.0, length * slower * math.cos(way))
        self.put(c.anim + 436, 'f', self.some(0.15, 0.3, 0.45, 0.55, 0.71, r.uniform(0, 1), kmh / 33.0))
        self.place, self.kmh = place, kmh

    def step(self) -> None:
        """The step he is in, and how long."""
        c, r, a, own = self.c, self.r, self.a, self.c.own
        now = self.some(*self.steps)
        steps = now in (3, 4, 5, 6, 9) or now in ROWS_OF or now in CLIPS_OF
        rows = {13: (1377, 1380), 22: CATCHING_UP, **ROWS_OF}.get(now, ROWS[:-2])
        (row, column), clip = r.choice([x for x in self.table.items() if x[0][0] in rows]) if steps or now in (13, 22) else ((0, 9), self.some(*RECEIVING) if now in (11, 23) else self.some(3077, 3011, 3133, 3145))
        if now in CLIPS_OF: clip = self.some(*CLIPS_OF[now])
        self.put(a + 9308, 'BB', now, self.some(0, 1, 3, 4, 7))
        self.put(a + 9311, 'B', column)
        if now == 0: self.put(a + 2763, 'b', self.some(2, 3, 66, 68, 73, 5, 7, 18, 72)), self.put(a + 9306, 'b', self.some(0, 1, 2, 3, 4))     # the action before, and how it ended
        self.put(a + 2784, 'h', clip)
        self.put(a + 9330, 'B', r.randrange(2))
        speed = self.some(1.0, r.uniform(0.93, 1.2))
        self.put(a + 852, 'h', clip)
        c.seconds = get(struct.pack('<f', self.some(r.randrange(0, 50) / c.rate * speed, r.uniform(0, 1.0))), 0, 'f')
        self.put(a + 860, 'f', c.seconds)
        self.put(a + 1052, 'f', 1.0 / c.rate)
        self.put(a + 9320, 'f', speed)
        c.clip_speed = get(struct.pack('<f', self.some(speed, speed, r.uniform(0.75, 1.1))), 0, 'f')
        self.put(self.speed_at, 'f', c.clip_speed)
        if c.b(a + 1056) == 0: self.put(a + 1056, 'B', 1)
        self.put(own + 48, 'f', speed)
        self.put(a + 9329, 'B', 0)
        self.put(a + 1240, 'i', self.some(0, 0, 2))
        self.put(a + 1072, 'i', self.some(0, 0, 2))
        self.put(a + 1112, 'ff', r.uniform(-0.03, 0.03), r.uniform(-0.03, 0.03))
        self.put(a + 1136, 'f', r.uniform(0.25, 0.75))
        if not steps: self.put(a + 10161, 'b', self.some(0, 8, 16, 0))
        for at in (10260, 10262, 10266): self.put(a + at, 'B', self.some(3, 15, 60, 100))
        self.put(a + 9988, '8i', *(self.some(0, 1, 2) for _ in range(8)))
        self.put(own + 8, '4b', self.some(0, 1, 2), self.some(0, 1, 2), self.some(0, 0, 1, 2, 3), self.some(0, 0, 0, 1, 2, 3, 4, 5, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16) if steps else 0)
        self.put(own + 16, 'f', self.facing)
        self.put(own + 33, 'b', self.some(-1, r.randrange(0, 20)))
        self.put(own + 34, 'BB', self.some(0, 2, 3), r.randrange(2))
        self.put(own + 40, 'f', r.uniform(-180, 180))
        self.put(own + 44, 'B', r.randrange(2))
        self.put(own + 56, 'i', -1)
        self.put(own + 64, 'ff', self.angle(self.facing, 20), self.angle(self.facing, 90))
        self.put(own + 76, 'bb', 0, 0)
        self.put(own + 890, 'B', r.random() < 0.03)
        way = self.angle(self.facing, self.some(3, 30, 90))
        self.put(a + 3044, 'f', way)
        self.put(a + 3052, 'f', way if r.random() < 0.7 else self.angle(way, 90))
        self.put(a + 9340, 'f', self.angle(self.facing, 60))
        self.put(a + 9976, '3f', self.place[0] + r.uniform(-1, 1), 0.1085, self.place[2] + r.uniform(-1, 1))
        self.put(a + 10276, 'H', self.some(0, 0, 30, 70))
        self.put(a + GENERATOR, 'I', r.randrange(2**31))
        self.now = now

    def ball(self) -> None:
        c, r = self.c, self.r
        side, ahead = self.some((0.15, 0.6), (0.4, 0.4), (0.6, 1.5), (1.5, 4.0))
        x, z = r.uniform(-side, side), r.uniform(-0.3, 1.0) * ahead
        angle = math.radians(self.facing)
        at = [self.place[0] + x * math.cos(angle) + z * math.sin(angle), 0.1085, self.place[2] - x * math.sin(angle) + z * math.cos(angle)]
        way = math.radians(self.angle(self.facing, self.some(4, 20, 90, 180)))
        kmh = self.some(0.0, r.uniform(0, 5), max(0.0, self.kmh + r.uniform(-6, 8)), r.uniform(5, 30))
        step, keeps = kmh / 3.6 / c.rate, r.uniform(0.97, 0.998)
        rise = r.uniform(0, 5) / c.rate if r.random() < 0.12 else 0.0
        if rise and r.random() < 0.5: at[1] += r.uniform(0, 1)
        self.put(c.path + 10564, 'f', math.degrees(way) % 360.0)
        self.put(c.path + 10568, '3f', step * math.sin(way) * c.rate, rise * c.rate, step * math.cos(way) * c.rate)
        data = bytearray(c.m.read(c.path + 136, 40 * 250))
        for i in range(250):
            struct.pack_into('<3f', data, 40 * i, *at)
            at = [at[0] + step * math.sin(way), at[1] + rise, at[2] + step * math.cos(way)]
            step *= keeps
            if rise or at[1] > 0.1085: rise -= 9.8 / c.rate / c.rate
            if at[1] < 0.1085: at[1], rise = 0.1085, (-rise * 0.6 if rise < -0.02 else 0.0)
        c.m.write(c.path + 136, bytes(data))

    def others(self, i: int) -> None:
        c, r = self.c, self.r
        w24 = c.m.pointer(c.m.pointer(self.a + INFO + 0x3008) + 24)
        lists, ways = w24 + 142924 + 200 * i + (0 if i > 10 else 88), w24 + 141524 + 5800 + 88 * i
        near = r.random() < 0.5
        far = sorted(self.some(r.uniform(0.6, 4), r.uniform(2, 15), r.uniform(8, 60)) if near else r.uniform(12, 60) for _ in range(11))
        for n, (other, distance) in enumerate(zip(r.sample(range(0 if i > 10 else 11, 11 if i > 10 else 22), 11), far)):
            self.put(lists + 8 * n, 'if', other, distance * distance)
            self.put(w24 + 142924 + 200 * i + 178 + other, 'B', n)      # and where to find him in the list
            self.put(ways + 4 * other, 'f', r.uniform(0, 360))
        abilities = c.abilities(i)
        for at in (23, 24, 25, 39, 40, 43): self.put(abilities + at, 'B', r.randrange(40, 100))
        for at in (38, 53): self.put(abilities + at, 'B', r.randrange(4))
        self.put(abilities + 52, 'B', r.randrange(2))
        self.put(abilities + 16, 'B', self.some(0, 0, 1, 2, 5))

    def in_the_way(self, i: int) -> None:
        """The opponents stand where the match says, half of the near ones in front of him; and what the rules about them read beside it. From numbers of its own."""
        c, r = self.c, random.Random(self.facing)
        w24 = c.m.pointer(c.m.pointer(self.a + INFO + 0x3008) + 24)
        lists, ways = w24 + 142924 + 200 * i + (0 if i > 10 else 88), w24 + 141524 + 5800 + 88 * i
        c.moves = list(self.at_rest)
        for n in range(11):
            other, distance = c.i(lists + 8 * n), math.sqrt(c.f(lists + 8 * n + 4))
            way = self.facing + r.uniform(-100, 100) if distance < 12 and r.random() < 0.5 else c.f(ways + 4 * other)
            self.put(ways + 4 * other, 'f', way % 360.0)
            data, goes = c.player_data(other), way + r.choice((0.0, 90.0, 180.0, 270.0)) + r.uniform(-45, 45)
            step = r.choice((0.0, r.uniform(0, 8), r.uniform(8, 30))) / 3.6 / c.rate
            self.put(data + 1372, '3f', self.place[0] + distance * math.sin(math.radians(way)), 0.0, self.place[2] + distance * math.cos(math.radians(way)))
            self.put(data + 1396, '3f', step * math.sin(math.radians(goes)), 0.0, step * math.cos(math.radians(goes)))
            self.put(data + 1364, 'f', (goes + r.choice((0.0, 0.0, 90.0, 180.0)) + r.uniform(-30, 30)) % 360.0)
            c.moves[other] = c.moving(other)
        abilities = c.abilities(i)
        self.put(abilities + 41, 'B', r.randrange(40, 100))
        self.put(abilities + 68, 'I', c.i(abilities + 68) & 0xfffffffe | (r.random() < 0.4))
        self.put(c.data_of(i) + 232, 'I', r.choice((5000, 5000, 5000, 5000, 1631, self.own_touch)))
        self.put(self.a + 10261, 'B', r.choice((0, 3, 6, 15, 60, 100)))

    def ball_and_him(self, i: int) -> None:
        """How the match says that the ball lies to him."""
        c, a = self.c, self.a
        w24 = c.m.pointer(c.m.pointer(a + INFO + 0x3008) + 24)
        x, z = (p - q for p, q in zip(struct.unpack('<2f', c.m.read(c.path + 136, 4) + c.m.read(c.path + 144, 4)), (self.place[0], self.place[2])))
        self.put(w24 + 149460 + 4 * i, 'f', math.degrees(math.atan2(-x, -z)) % 360.0)
        at, vector = c.scratch + 5120, c.scratch + 5160        # and to the goals, as it works that out itself (0x14045B090)
        for n, line in enumerate((-52.5, 52.5)):
            c.m.write(at, c.m.read(c.path + 136, 12) + struct.pack('<3f', line, 0.0, 0.0))
            c.call(0x140439E50, vector, at, at + 12), self.put(w24 + 141536 + 8 * n, 'f', c.f(vector))
        at = w24 + 0x24710 + 8 * (c.b(w24 + 0x247BE + i) + (11 if i >= 11 else 0))
        self.put(at, 'f', x * x + z * z)

    def request(self, request: bytes) -> bytes:
        c, r = self.c, self.r
        out = bytearray(request.ljust(ORDER, b'\0'))
        put = lambda at, kind, *v: struct.pack_into('<' + kind, out, at, *v)
        way = math.radians(self.angle(self.facing, self.some(3, 20, 60, 180)))
        put(32, '3f', self.place[0] + 5 * math.sin(way), 0.0, self.place[2] + 5 * math.cos(way))
        looks = self.some(0, 0, 0, 0, 0, 1, 2)
        put(80, 'i', looks)
        look = math.radians(self.angle(self.facing, 180))
        put(20, '3f', self.place[0] + 9 * math.sin(look), 0.0, self.place[2] + 9 * math.cos(look))
        put(1508, 'f', self.some(0.0, 0.3, 0.55, 0.71, 0.71, 1.0))
        put(100, 'i', self.some(0, 0, 0, 0, 0, 0, 0, 0, 1, 2))
        put(1475, 'BB', r.random() < 0.03, r.random() < 0.07)
        put(1488, 'f', self.some(-1.0, -1.0, -1.0, 0.5))
        put(4, 'i', self.some(*[2] * 9, 5))
        put(84, 'B', r.random() < 0.1)        # looks elsewhere
        put(2116, 'i', self.some(2, 2, 2, 2, 2, 26, 151))
        return bytes(out)


def stop_at_choice(m: MatchFrames, player: int, held: str) -> tuple[int, int, bytes]:
    """Steers the player and stops where the original chooses his step in the last of these frames: his own data, his action object, the request."""
    action, found = m.pointer(m.pointer(PLAYERS + 8 * player) + 2008), []
    take = lambda at, kind: struct.unpack('<' + kind, m.read(at, struct.calcsize('<' + kind)))
    last = False

    def cursor(e) -> None:
        first = m.pointer(m.pointer(REGISTRY) + 384)
        mine = next(i for i in range(ENTRIES) if take(first + ENTRY * i + 13, 'B')[0] == 0 and take(first + ENTRY * i + 32, 'I')[0] <= 21)
        if take(first + ENTRY * mine + 32, 'I')[0] != player: m.write(first + ENTRY * mine + 32, struct.pack('<I', player))

    def choose(e) -> None:
        if not last or found or m.reg('rdx') != action: return
        found.extend((m.reg('rcx'), action, m.read(m.pointer(m.reg('r8')), 2304)))
        m.mu.emu_stop()

    m.on(0x1404294C0, cursor)
    m.on(CHOOSE, choose)
    m.mu.ctl_flush_tb()
    frames = [part.split('*')[0] for part in held.split(',') for _ in range(int(part.split('*')[1]))]
    for n, now in enumerate(frames, 1):
        kind, degrees, strength = now.split(':')
        last = n == len(frames)
        m.messages[0] = struct.pack('<4BI', int(kind, 16), 0, 0, 0, round(float(degrees)) | int(strength) << 9)
        m.frame()
    if not found: raise RuntimeError('the player did not choose a step in the last frame')
    return found[0], found[1], found[2]


def ours(data: bytes, before: float) -> dict[str, object]:
    v = RESULT.unpack_from(data)
    out: dict[str, object] = {'missing': v[0] != 0, 'touches': v[1] != 0, 'ends_spin': v[2] != 0, 'ends_glide': v[3] != 0}
    if v[4]: out.update({'clip': (v[5], bool(v[6]), v[7], v[8], v[9], v[10])} if v[11] == 17 else {'run': (v[11], bool(v[6]), v[7], v[12])})
    if v[13]: out['spin'] = v[14], v[15], bool(v[16])
    if v[17]: out['glide'], out['settle'] = v[18:28], v[28]
    out['facing'], out['turns'] = v[30] if v[29] else before, v[29] != 0      # a turn may also lead to where he faces already
    if v[31]: out['pace'] = v[32]
    if v[33]: out['shown'] = v[34]
    if v[35]: out['leaves'] = v[36]
    if v[39]: out['clip speed'] = v[40]
    out['meets'], out['kicks'] = v[41] != 0, v[42] != 0
    return out


def load_port(library: str):
    port = ctypes.CDLL(os.path.abspath(library)).match_port_call
    port.restype = ctypes.c_char_p
    return port


class Verdict(NamedTuple):
    kind: str                       # equal, different, left
    note: object                    # the step after it, or why it was not compared
    differs: dict[str, tuple]
    asked: dict[str, object]
    mine: dict[str, object]
    calls: list                     # what the port got and what it made of it


def compare(port, m: MatchFrames, c: DribbleCase, i: int, own: int, action: int, order_at: int, order: bytes, watch=lambda on: None) -> Verdict:
    """One choice of a step by the port and by the original, from what the memory holds now. `order_at` holds the address of the request."""
    facts, more = c.facts(i, c.neighbours()), c.more_facts(i)
    given = m.read(action, OBJECT)
    m.call(EMPTY_RECORD, c.scratch + 4608)
    empty = m.read(c.scratch + 4608, KICK_RECORD)
    blocks = [given, order, facts, m.read(c.path, PATH), given[GENERATOR:GENERATOR + 4], bytes(RESULTS), CONSTANTS, m.read(own, OWN), DRIBBLE, more, empty, c.table_facts(i), m.read(c.table, TABLE_OWN), bytes(24)]
    c.asked.clear()
    c.trap_asked, c.trap_found = bytes(20), False
    watch(True)
    r = m.call(CHOOSE, own, action, order_at, max_insns=5_000_000)
    watch(False)
    blocks[13] = struct.pack('<i', c.trap_found) + bytes(20)        # the search itself is trap_check.py's
    buffers = [ctypes.create_string_buffer(b, len(b)) for b in blocks]
    error = port(b'dribble', (CBlock * len(blocks))(*(CBlock(ctypes.cast(b, ctypes.c_char_p), len(b)) for b in buffers)), ctypes.c_size_t(len(blocks)))
    calls = [(b, x.raw) for b, x in zip(blocks, buffers)]
    asked = dict(c.asked)
    left = lambda why, mine={}: Verdict('left', why, {}, asked, mine, calls)
    if error or not r.ok: return left((error or b'').decode() or 'original: ' + r.stop[:70])
    if not asked.pop('judged', False) and 'leaves' not in asked: return left('left before the choice')
    mine = ours(buffers[5].raw, get(given, 32, 'f'))
    by_table = asked.get('leaves') == mine.get('leaves') == 93
    if by_table: asked.pop('other', None)       # the rule that took the frame over is ported
    if mine.pop('missing') or 'other' in asked: return left('not ported: ' + str(asked.get('other')), mine)
    after, kept = m.read(action, OBJECT), m.read(own, OWN)
    if by_table and 'run' in asked and 'run' not in mine: return left('a run begins over the clip of the table', mine)          # named in DribbleRules::closing_in
    if by_table:
        differs = {name: (x, y) for table, a, b in ((TABLE_OWNED, m.read(c.table, TABLE_OWN), buffers[12].raw), (TABLE_KEPT, after, buffers[0].raw)) for at, kind, name in table if (x := get(a, at, kind)) != (y := get(b, at, kind))}
        if (x := get(after, GENERATOR, 'I')) != (y := get(buffers[4].raw, 0, 'I')): differs['random numbers'] = x, y
        return Verdict('different' if differs else 'equal', 'leaves for 93', differs, asked, mine, calls)
    if c.trap_asked != (trap := buffers[13].raw[4:]):
        x, y = (struct.unpack('<ifiif', t) for t in (c.trap_asked, trap))
        return Verdict('different', 'trap', {'trap asked for: whether, aim, pace, kind, height': (x, y)}, asked, mine, calls)
    if asked.get('leaves') == mine.get('leaves') == 7:
        if mine.get('clip', mine.get('run')) is None and ('run' in asked or 'clip' in asked): return left('a run begins over the trap', mine)     # named in DribbleRules::stop_step
        differs = {k: (asked.get(k), mine.get(k)) for k in ('clip', 'run', 'touches') if asked.get(k, False) != (mine.get(k) or False)}
        return Verdict('different' if differs else 'equal', 'leaves for a trap', differs, asked, mine, calls)
    if asked.get('leaves') == mine.get('leaves') is not None: return Verdict('equal', 'leaves', {}, asked, mine, [])
    theirs = {'touches': False, 'meets': False, 'kicks': False, 'facing': get(after, 32, 'f'), **{k: v for k, v in asked.items() if k not in ('facing', 'straight')}}
    theirs['kicks'] = theirs['kicks'] and get(after, 9672 + 88, 'i') != 9      # a step that begins in the frame of a touch takes the kick back
    if 'straight' in asked: theirs['glide'], theirs['settle'] = (*asked['straight'][:4], None, None, None, None, None, None), 0
    for name, at, begun in (('spin', 1240, mine.pop('turns') or 'spin' in mine), ('glide', 1072, 'glide' in mine)):   # is one at work afterwards
        ended = mine.pop('ends_' + name)
        if name == 'spin' and ended and not begun: theirs.pop('facing'), mine.pop('facing')     # a turn asked for and ended in one frame turns only the rules ('facing after')
        theirs['works: ' + name], mine['works: ' + name] = get(after, at, 'i') != 0, begun or (not ended and get(given, at, 'i') != 0)
    if 'run' not in theirs and 'clip' not in theirs and get(after, 2784, 'h') != get(given, 2784, 'h'): theirs['shown'] = get(after, 2784, 'h')
    if 'straight' in asked and 'glide' in mine: mine['glide'] = (*mine['glide'][:4], None, None, None, None, None, None)
    differs = {k: (theirs.get(k), mine.get(k)) for k in theirs.keys() | mine.keys() if theirs.get(k) != mine.get(k)}
    for table, a, b in ((OWNED, kept, buffers[7].raw), (KEPT, after, buffers[0].raw)):
        for at, kind, name in table:
            if (x := get(a, at, kind)) != (y := get(b, at, kind)): differs[name] = x, y
    if theirs['kicks'] and mine['kicks']:
        for at, kind, name in KICK:
            if (x := get(after, 9672 + at, kind)) != (y := get(buffers[0].raw, 9672 + at, kind)): differs['kick: ' + name] = x, y
        # What the ball takes of it, asked for at the contact (0x1407A5650).
        m.write(c.scratch + 4608, empty)
        m.call(TAKE_KICK, own, action, c.scratch + 4608, c.path)
        taken = m.read(c.scratch + 4608, KICK_RECORD)
        for at in range(0, KICK_RECORD, 4):
            if taken[at:at + 4] != buffers[10].raw[at:at + 4]: differs['ball: +%d' % at] = get(taken, at, 'f'), get(buffers[10].raw, at, 'f')
    if (x := get(after, GENERATOR, 'I')) != (y := get(buffers[4].raw, 0, 'I')): differs['random numbers'] = x, y
    return Verdict('different' if differs else 'equal', get(after, 9308, 'b'), differs, asked, mine, calls)


def main() -> None:
    library, exe, image, crt, player, held, cases = sys.argv[1:8]
    seed = int(sys.argv[8]) if len(sys.argv) > 8 else 1
    steps = [int(x) for x in sys.argv[9].split(',')] if len(sys.argv) > 9 and sys.argv[9] != '-' else list(STEPS)
    shown = {int(x) for x in sys.argv[10].split(',')} if len(sys.argv) > 10 and '=' not in sys.argv[10] and sys.argv[10] != '-' else set()
    store = next((x[6:] for x in sys.argv if x.startswith('store=')), '')
    port = load_port(library)
    m, i = MatchFrames(exe, image, crt), int(player)
    own, action, request = stop_at_choice(m, i, held)
    c = DribbleCase(m, own, action)
    m.define(c.scratch, bytes(8192), 'movement', 'results of the readers')
    order_at = m.synthetic('request', ORDER + 64)
    m.define(order_at, bytes(ORDER + 64), 'request', 'made up here')
    make = Situations(c, seed, steps)
    looking, has_trap = [False], [False]
    m.replace(FIND_TRAP, lambda e: e.reg('rax', int(has_trap[0])))      # made up
    m.replace(BEGIN_TRAP, lambda e: None)
    for spy in (x[4:] for x in sys.argv if x.startswith('spy=')):       # spy=<address>:<expression of f(at), i(at), q(at), r(register), x(number)>
        at, what = spy.split(':', 1)
        names = {'q': m.pointer, 'f': c.f, 'i': c.i, 'r': lambda name: m.mu.reg_read(getattr(x86_const, 'UC_X86_REG_' + name.upper())), 'x': lambda n: get(struct.pack('<I', m.mu.reg_read(UC_X86_REG_XMM0 + n) & 0xffffffff), 0, 'f')}
        m.on(int(at, 16), lambda e, at=at, what=what: looking[0] and print('   spy', at, what, eval(what, names)))
    m.mu.ctl_flush_tb()
    c.asked.clear()
    m.checkpoint()
    good, wrong, left, examples, stored = collections.Counter(), collections.defaultdict(collections.Counter), collections.Counter(), {}, []
    for n in range(int(cases)):
        m.rewind()
        c.asked.clear()
        make.before.clear()
        make.movement()
        make.step()
        make.ball()
        make.surroundings(i)
        make.others(i)
        make.in_the_way(i)
        make.ball_and_him(i)
        m.write(c.info + 4460, struct.pack('<i', 1))
        if make.r.random() < 0.97: m.write(c.m.pointer(c.m.pointer(action + INFO + 0x3008) + 24) + 155676, struct.pack('<i', i))   # he has the ball
        has_trap[0] = random.Random(n).random() < 0.5
        c.made['elapsed'] = int(c.rate * c.seconds + 0.5)
        m.write(action + 14200, struct.pack('<i', -1))      # his highest pace, kept for one frame, belongs to the made-up energy
        m.call(0x1406F99F0, action)
        order = bytearray(make.request(request))
        struct.pack_into('<Q', order, 2160, c.path)
        order = bytes(order)
        m.write(order_at, order)
        m.write(order_at + ORDER, struct.pack('<Q', order_at))
        given = m.read(action, OBJECT)
        own_before = m.read(own, OWN)
        now = make.now
        v = compare(port, m, c, i, own, action, order_at + ORDER, order, lambda on: looking.__setitem__(0, on and n in shown))
        if v.kind == 'left': left[now, v.note] += 1
        elif v.kind == 'equal':
            good[now, v.note] += 1
            if store and v.calls: stored.append(v.calls)
        else:
            for name in v.differs: wrong[now][name] += 1
            wrong[now]['cases'] += 1
            examples.setdefault((now, ' '.join(sorted(v.differs))[:80]), (n, v.differs))
        if n in shown:
            print('case', n, 'step', now, '->', v.note, 'made', c.made, 'order', {k: get(order, at, kind) for k, at, kind in (('speed', 1508, 'f'), ('looks', 80, 'i'), ('manner', 100, 'i'), ('work', 4, 'i'), ('next', 2116, 'i'))},
                  'long/chases', order[1475], order[1476])
            print('own', {name: get(own_before, at, kind) for at, kind, name in OWNED})
            print('clip', get(given, 2784, 'h'), 'mirrored', given[9330], 'seconds', c.seconds, 'column', given[9311], 'kmh', make.kmh)
            print('original', v.asked, '\nport    ', v.mine)
            for name, pair in v.differs.items(): print('   ', name, *pair)
    total = sum(good.values())
    bad = sum(w['cases'] for w in wrong.values())
    print('%d cases: %d equal, %d different, %d not compared' % (int(cases), total, bad, sum(left.values())))
    for now in steps:
        print('step', now, 'equal', sum(v for (s, _), v in good.items() if s == now), {e: v for (s, e), v in good.items() if s == now}, 'different', dict(wrong[now].most_common(9)))
    for key, count in left.most_common(12): print('   not compared', count, *key)
    for key, (n, differs) in sorted(examples.items(), key=lambda e: e[1][0])[:14]: print('   case', n, 'step', key[0], {k: v for k, v in list(differs.items())[:4]})
    if store and stored: write_calls(store, {'dribble': stored})


if __name__ == '__main__':
    if len(sys.argv) < 8: sys.exit(__doc__)
    main()
