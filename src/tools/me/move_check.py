#!/usr/bin/env python3
"""The port of the movement rules against the original functions, with made-up situations in memory images of matches. Research tool.

Every case takes a player of the image, gives him a made-up movement (state, clip, speed, times), a made-up order and made-up surroundings (part of
play, last touch, energy...), lets the original's whole frame of movement run (0x1406B8340) and compares what it keeps and what it asks of the
animation with the port, byte for byte, random numbers included. The functions that carry out the wishes are replaced by recorders. With `parts` the
request builder and the state's rule run alone (0x1406B7560, 0x1406BA900), which shows sooner where a difference comes from.

usage: move_check.py <library> <exe> <image> <ucrtbase.img> <cases> [seed] [states, comma separated] [case to print] [parts] [store=<file>]
store: keeps the equal cases for tests/game/match_port_test.cpp.
"""
from __future__ import annotations

import collections
import ctypes
import math
import os
import random
import struct
import sys

from unicorn import UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_XMM0, UC_X86_REG_XMM1, UC_X86_REG_XMM2, UC_X86_REG_XMM3

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'oracle'))
from match_frames import MatchFrames  # noqa: E402
from outdated_board import OutdatedBoard, kept_values  # noqa: E402
from port_check import write_calls  # noqa: E402

REGISTRY, PLAYERS, FRAME_RATE = 0x1436F3DC8, 0x1436F3FC0, 0x14351AE54
TOP_PACE, CLEAR, BUILD, STEP = 0x1406F99F0, 0x1406B68D0, 0x1406B7560, 0x1406BA900
PATH, OBJECT, INFO, RUN, GENERATOR = 10604, 14336, 2744, 2752, 13008 + 16
FRAME, RUN_BLENDS = 0x1406B8340, 0x14344E0E0          # the whole frame; the number of the blended run for each set of clips
MOVE, ORDER = 1712, 1600                            # sizes of the working copy and the request
CONSTANTS = open(os.path.join(os.environ['PES_PRIVATE'], 'gameplay/constant/constant_player.raw'), 'rb').read()[77584:77664]  # freemove.o
DONE = (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23)  # states that are ported
# what the working copy keeps for the caller: offset, type, name
ALWAYS = ((92, 'f', 'turn_rest'), (96, 'f', 'goal'), (100, 'f', 'drift'), (104, 'f', 'time'), (108, 'f', 'limit'), (112, 'B', 'now.exact'), (116, 'f', 'now.speed'),
          (120, 'i', 'now.style'), (124, 'i', 'now.class'), (128, 'i', 'now.direction'), (132, 'B', 'was.exact'), (136, 'f', 'was.speed'), (140, 'i', 'was.style'), (144, 'i', 'was.class'),
          (148, 'i', 'was.direction'), (152, 'B', 'foot'), (156, 'f', 'start_way'), (160, 'f', 'start_seconds'), (164, 'f', 'stop_way'), (168, 'f', 'stop_seconds'), (172, 'f', 'change_way'),
          (176, 'f', 'change_seconds'), (180, 'f', 'clip_time'), (184, 'f', 'fade'), (296, 'f', 'pace'), (320, 'b', 'set'), (188, '?', 'new clip'), (224, '?', 'new state'), (232, '?', 'new facing'),
          (240, '?', 'spin'))
WITH_CLIP = ((192, 'h', 'clip'), (196, '?', 'mirrored'), (200, 'f', 'blend'), (204, 'f', 'from'), (212, 'f', 'play'), (216, 'i', 'start'), (220, 'i', 'run set'), (316, 'f', 'phase'))
WHEN = ((188, WITH_CLIP), (224, ((228, 'i', 'state'),)), (232, ((236, 'f', 'facing'),)), (240, ((244, 'f', 'spin to'), (248, 'i', 'spin frames'), (252, '?', 'spin long'))))
# the request as the builder leaves it (compared before the step)
BUILT = ((4, 'f', 'to target'), (12, 'f', 'to look'), (16, 'f', 'running'), (20, 'f', 'target side'), (24, 'f', 'turn'), (28, 'f', 'look side'), (32, 'i', 'turn index'), (36, 'i', 'want before'), (48, 'i', 'target index'),
         (52, 'i', 'look index'), (60, 'B', 'sharp'), (68, 'f', 'target distance'), (72, 'f', 'route distance'))


# what the action object keeps of a whole frame
KEPT = ((10096, 'f', 'turn_rest'), (10100, 'f', 'goal'), (10104, 'f', 'drift'), (10108, 'f', 'time'), (10112, 'f', 'limit'), (10120, 'B', 'now.exact'), (10124, 'f', 'now.speed'),
        (10128, 'i', 'now.style'), (10132, 'i', 'now.class'), (10136, 'i', 'now.direction'), (10140, 'B', 'was.exact'), (10144, 'f', 'was.speed'), (10148, 'i', 'was.style'),
        (10152, 'i', 'was.class'), (10156, 'i', 'was.direction'), (10160, 'B', 'foot'), (10161, 'b', 'set'), (10164, 'f', 'pace'), (10168, 'f', 'start_way'), (10172, 'f', 'start_seconds'),
        (10176, 'f', 'stop_way'), (10180, 'f', 'stop_seconds'), (10184, 'f', 'change_way'), (10188, 'f', 'change_seconds'), (10192, 'f', 'clip_time'), (10196, 'f', 'fade'),
        (14156, 'f', 'steer'), (14160, 'f', 'turn_scale'), (9308, 'b', 'state'), (9309, 'b', 'state before'), (2784, 'h', 'clip'), (9330, 'B', 'mirrored'), (9320, 'f', 'play speed'), (3052, 'f', 'way'))


single = lambda v: struct.unpack('<f', struct.pack('<f', v))[0]
SIZES = [single(cm / 180) for cm in range(155, 204) if single(single(cm / 180) * 180) == cm]   # of a body; whole centimetres that come back the same from the port's height

class CBlock(ctypes.Structure): _fields_ = [('data', ctypes.c_char_p), ('size', ctypes.c_size_t)]


def get(data: bytes, at: int, kind: str): return struct.unpack_from('<' + kind, data, at)[0]


class Case:
    """The facts a port gets: read from the image with the original's own readers."""

    def __init__(self, m: MatchFrames) -> None:
        self.m, self.world = m, m.pointer(m.pointer(PLAYERS) + 0)
        self.registry = m.pointer(REGISTRY)
        self.info, self.path = m.pointer(self.registry + 624), m.pointer(self.registry + 64)
        self.rate = self.f(FRAME_RATE)
        self.scratch = m.synthetic('movement', 8192)
        self.kinds: dict[tuple[int, int], bool] = {}
        self.moves = [self.moving(p) for p in range(22)]
        self.made: dict[str, int] = {}              # what replaced readers return
        self.board = OutdatedBoard(m)
        for name, address in (('energy', 0x140A58550), ('short', 0x140A581C0), ('elapsed', 0x1406E6960), ('takes', 0x140A638C0), ('covers', 0x140A62960),
                              ('wet', 0x140A3F560), ('staged', 0x1423E7FD0), ('gets_pass', 0x140A54130), ('number', 0x140A62D90)):
            m.replace(address, lambda e, name=name: e.reg('rax', self.made[name]))
        m.replace(0x14044E020, lambda e: e.mu.reg_write(UC_X86_REG_XMM0, struct.unpack('<I', struct.pack('<f', self.made['team_frames']))[0]))
        m.mu.ctl_flush_tb()

    def record(self, watch=None) -> None:
        """Puts recorders in the place of what a frame of movement asks for: clips, turns, lean. Gestures and the estimate of the way to a stop are left out.
        watch: how to listen instead; everything runs then (move_live.py)."""
        m, asked = self.m, {}
        self.asked: dict[str, object] = asked
        number = lambda bits: struct.unpack('<f', struct.pack('<I', bits & 0xffffffff))[0]
        x = lambda register: number(m.mu.reg_read(register))
        stack = lambda n, kind: get(m.read(m.reg('rsp') + 8 + 8 * n, 4), 0, kind)      # argument n, counted from 0
        short = lambda register: struct.unpack('<h', struct.pack('<H', m.reg(register) & 0xffff))[0]
        def clip(e) -> None:
            asked['clip'] = (short('rdx'), x(UC_X86_REG_XMM2), bool(m.reg('r9') & 0xff), stack(4, 'f'), stack(5, 'f'), stack(6, 'i'))
        def run(e) -> None:
            asked['run'] = (m.reg('rdx') & 0xffffffff, x(UC_X86_REG_XMM2), bool(m.reg('r9') & 0xff), stack(5, 'f'), stack(6, 'f'), stack(7, 'i'))
        def spin(e) -> None:
            asked['spin'] = (x(UC_X86_REG_XMM2), m.reg('r9') & 0xffffffff, bool(stack(6, 'i') & 0xff))
        recorders = {0x1406F0F70: clip, 0x1406F14E0: run, 0x141EB35A0: spin, 0x141EB56D0: lambda e: asked.update(facing=self.f(m.reg('rdx'))),
                     0x1406FB4C0: lambda e: asked.update(lean=x(UC_X86_REG_XMM1)), 0x1406FB820: lambda e: asked.update(lean_2=x(UC_X86_REG_XMM1)),
                     0x141AF5100: lambda e: asked.update(blended=x(UC_X86_REG_XMM1))}
        for address in (0x141EB26F0, 0x141EB3910): recorders[address] = lambda e: asked.update(other=True)     # turns that no state asks for
        if watch is None:
            for address in (0x141EB3AE0, 0x1406CBB40, 0x1406D1760, 0x1406F0AA0, 0x1406E5F70): recorders[address] = lambda e: None
            recorders[0x140708750] = lambda e: e.reg('rax', 0)     # nobody moves as a goalkeeper does in front of his goal: not ported
        for address, call in recorders.items(): (watch or m.replace)(address, call)
        m.mu.ctl_flush_tb()

    def f(self, at: int) -> float: return struct.unpack('<f', self.m.read(at, 4))[0]
    def i(self, at: int) -> int: return struct.unpack('<i', self.m.read(at, 4))[0]
    def b(self, at: int) -> int: return self.m.read(at, 1)[0]
    def put(self, at: int, kind: str, *values) -> None: self.m.write(at, struct.pack('<' + kind, *values))

    def call(self, address: int, *arguments: int, floats: tuple[float, ...] = ()) -> tuple[int, float]:
        """Floats go to the registers of their own positions: (None, x) is the second argument."""
        for register, value in zip((UC_X86_REG_XMM0, UC_X86_REG_XMM1, UC_X86_REG_XMM2, UC_X86_REG_XMM3), floats):
            if value is not None: self.m.mu.reg_write(register, struct.unpack('<I', struct.pack('<f', value))[0])
        r = self.m.call(address, *arguments, max_insns=3_000_000)
        if not r.ok: raise RuntimeError('%#x: %s' % (address, r.stop))
        return r.rax, struct.unpack('<f', struct.pack('<I', r.xmm0 & 0xffffffff))[0]

    def vector(self, at: int) -> bytes: return self.m.read(at, 12)
    def player_data(self, p: int) -> int: return self.m.pointer(self.registry + 40 * 0xBF + 40 * p)
    def action(self, p: int) -> int: return self.m.pointer(self.registry + 6600 + 40 * p)
    def abilities(self, p: int) -> int: return self.m.pointer(self.registry + 8 * 5 * 0xF3 + 40 * p) + 0x70

    def kind_is(self, reader: int, kind: int) -> bool:
        """What the original says about a kind of action."""
        if (reader, kind) not in self.kinds: self.kinds[reader, kind] = bool(self.call(reader, kind)[0] & 0xff)
        return self.kinds[reader, kind]

    def moving(self, p: int) -> bytes:
        """Of a player as the others see him; no case changes this."""
        data, slow = self.player_data(p), 0.6944444 / self.rate
        v = struct.unpack('<3f', self.vector(self.call(0x140A6C6D0, data, self.scratch + 4096, floats=(None, None, slow))[0]))
        length = struct.unpack('<f', struct.pack('<f', math.sqrt(math.fsum(x * x for x in v))))[0]
        return self.vector(data + 1372) + self.vector(data + 1396) + struct.pack('<fff', self.f(data + 1364), self.call(0x140458740, data, floats=(None, slow))[1], length * self.rate * 3600 / 1000) + self.vector(data + 1456)[:4]

    def measured(self, i: int, action: int) -> None:
        """The match has its distances from a little beside where everybody and the ball are now. He himself is where his movement has him."""
        at = self.player_data(i) + 1372
        before = self.vector(at)
        self.m.write(at, self.vector(action + 8)), self.board.fill(), self.m.write(at, before)

    def neighbours(self) -> bytes:
        out = b''
        for p in range(22):
            action = self.action(p)
            kind = self.b(action + 1)
            out += self.moves[p] + struct.pack('<iiiffi', self.i(self.player_data(p) + 1488), kind, struct.unpack('<H', self.m.read(action + 24, 2))[0], self.f(action + 200), self.f(action + 292), not self.kind_is(0x140A6E4B0, kind))
            out += struct.pack('<ii', self.b(self.abilities(p) + 40), self.i(action + 8) >> 27 & 1)
        return out

    def facts(self, i: int, neighbours: bytes) -> bytes:
        m, info, world = self.m, self.info, self.world
        obj = m.pointer(PLAYERS + 8 * i)
        a = m.pointer(obj + 2008)
        shared = m.pointer(a + INFO + 0x3008)
        w24, touch = m.pointer(shared + 24), m.pointer(shared + 224) + 1574552
        relaxed = m.pointer(self.registry + 424)
        team = 1 if 10 < i < 22 else 0
        data = self.player_data(i) if i < 22 else 0
        kind, by_team, frame = self.i(touch), self.i(touch + 4), self.i(touch + 16)
        by = 255 if by_team == 2 else self.call(0x140A62E40, m.pointer(self.registry + 40 * 0xA3 + 40 * by_team), struct.unpack('<Q', m.read(touch + 4, 8))[0])[0] & 0xffffffff
        pitch, environment = m.pointer(self.registry + 10920), m.pointer(self.registry + 704)
        scene_flag = m.pointer(self.registry + 944) != 0 and self.made['staged'] != 0
        out = struct.pack('<5i', self.i(info + 4460), self.i(info + 4504), self.i(info + 4516), self.i(info + 5460), self.b(info + 6005))
        out += struct.pack('<5i', self.b(info + 4564) != 0, self.b(environment + 18) in (1, 2) and self.made['wet'] != 0, self.b(w24 + 153904) != 0, scene_flag,
                           -1 if self.i(relaxed + 136) != 0 else self.i(relaxed + 4))
        out += struct.pack('<3f', self.f(pitch + 24), self.f(pitch + 28), self.f(pitch + 16)) + self.vector(w24 + 149548) + struct.pack('<f', self.rate)
        out += struct.pack('<ifiiii', self.i(w24 + 155676), self.f(self.path + 10564), kind, by, frame, self.i(w24 + 153916)) + self.vector(self.path + 10568) + struct.pack('<3f', *(x * 0.0625 for x in struct.unpack('<3h', m.read(touch + 92, 6))))
        abilities = self.abilities(i) if i < 22 else 0
        ability = lambda n: self.b(abilities + n) if i < 22 else 0
        anim = m.pointer(a + 2568)
        out += struct.pack('<ifBBBBi', i, self.f(m.pointer(anim + 240) + 192), ability(39), ability(43), ability(21), self.made['short'], self.i(data + 1488) if data else 0)
        out += struct.pack('<ifiiif', self.made['energy'], self.f(a + 15128) * 180.0, self.b(a + 2761), self.made['elapsed'], struct.unpack('<b', m.read(a + 9306, 1))[0],
                           self.call(0x1406EA750, a + RUN)[1])
        settled = data != 0 and self.i(data + 1496) == 5 and self.i(data + 1500) == 5
        out += struct.pack('<8i', self.made['takes'], self.made['covers'] == i, settled, i < 22 and self.b(info + 5960 + i) != 0, self.made['may_run'], self.b(a + 2763), self.b(a + 9307),
                           self.b(a + 10260) < 20 or self.b(a + 10262) < 20)
        team_data = m.pointer(self.registry + 40 * 0xA1 + 40 * team)
        side = struct.unpack('<b', m.read(team_data + 596, 1))[0]
        kmh = self.call(0x1406EA110, a + RUN, 1)[1]
        to_line = self.call(0x140439F90, w24, side & 0xffffffff, i)[1] if i < 22 else 0.0
        out += struct.pack('<4f2if', kmh, float(self.made['team_frames']), side, self.f(w24 + (64 if team else 84)), self.b(team_data + 597) != 0, self.made['gets_pass'], to_line)
        out += struct.pack('<iii', self.b(a + 10266), ability(40), ability(41))
        out += self.vector(self.call(0x140A76240, data)[0]) if data else bytes(12)
        out += self.vector(a + 764)
        for joint in (3, 6, 10): out += self.vector(self.call(0x141EB51A0, a, self.scratch + 4096, joint)[0])
        out += neighbours
        lists, ways = w24 + 142924 + (200 * i if i < 22 else 0) + (0 if team else 88), w24 + 141524 + 5800 + (88 * i if i < 22 else 0)
        for n in range(11):
            other, square = struct.unpack('<if', m.read(lists + 8 * n, 8))
            known = 0 <= other < 22
            out += struct.pack('<iffi', other, square, self.f(ways + 4 * other) if known else 0.0, known and self.kind_is(0x140A6E090, self.b(self.action(other) + 1)))
        contact = data + 1552
        out += struct.pack('<i', self.i(contact) if data else 255) + (self.vector(contact + 60) if data else bytes(12)) + struct.pack('<i', self.b(contact + 81) if data else 0)
        flags = [self.b(m.pointer(self.registry + 40 * 0xA1 + 40 * t) + 46816) for t in (0, 1)]
        slot = i % 11 if i < 22 else 0
        wanted = self.i(team_data + 120) == i or self.i(team_data + 632 + 64 * slot) == 50 or self.b(team_data + 47300 + slot) != 0
        keeper = self.call(0x140A62690, self.world, team)[0] & 0xffffffff
        out += struct.pack('<3i', keeper == i, any(flags) or (i < 22 and self.made['number'] == 115894), wanted)
        return out + struct.pack('<2f', self.call(0x1406FAB90, a)[1], self.call(0x1406FAE00, a)[1]) + struct.pack('<180fi', *kept_values(m, w24), 1)


class Makers:
    """Made-up inputs. Everything written into the image is put back after the case."""

    KINDS = (0, 1, 2, 5, 29, 30, 31, 32, 33, 36, 40, 47, 50, 51, 52, 53, 54, 62, 63, 112, 114)

    def __init__(self, c: Case, seed: int) -> None:
        self.c, self.r = c, random.Random(seed)
        self.before: list[tuple[int, bytes]] = []
        self.clips: dict[int, set[tuple[int, int]]] = collections.defaultdict(set)   # that lead to a state; the cases themselves find more

    def put(self, at: int, kind: str, *values) -> None:
        self.before.append((at, self.c.m.read(at, struct.calcsize('<' + kind))))
        self.c.put(at, kind, *values)

    def restore(self) -> None:
        for at, data in reversed(self.before): self.c.m.write(at, data)
        self.before.clear()

    def some(self, *values): return self.r.choice(values)
    def angle(self, middle: float, wide: float) -> float: return (middle + self.r.uniform(-wide, wide)) % 360.0

    def surroundings(self, i: int) -> None:
        c, r = self.c, self.r
        keeps = c.call(0x140A62690, c.world, 1 if 10 < i < 22 else 0)[0] & 0xffffffff == i      # 0x140A638C0 asks the same of one player
        c.made = {'energy': self.some(100, 60, 19, 3), 'short': self.some(100, 60, 19, 8, 0), 'elapsed': r.randrange(0, 90), 'may_run': r.random() < 0.3, 'takes': (r.random(), keeps)[1],
                  'covers': self.some(i, 255) if i < 22 else 255, 'team_frames': self.some(0, 100, 500), 'wet': r.random() < 0.3, 'staged': r.random() < 0.05, 'gets_pass': r.random() < 0.3, 'number': self.some(115894, *[7] * 15)}
        size = random.Random(str(c.made)).choice(SIZES)   # 155 to 203 cm; from its own numbers, so that the other values of a seed stay as they were
        self.put(self.a + 15128, 'f', size)
        if i < 22: self.put(c.abilities(i) + 49, 'B', round(size * 180))
        now = c.i(c.info + 4504)
        self.put(c.info + 4460, 'i', self.some(1, 1, 1, 1, 1, 2, 3))
        self.put(c.info + 4516, 'i', self.some(5, 100, 400))
        self.put(c.info + 5460, 'i', r.randrange(0, 9))
        self.put(c.info + 4564, 'i', self.some(0, 1))
        self.put(c.info + 6005, 'B', self.some(0, 0, 0, 0, 0, 0, 11, 24))
        run_on = c.m.pointer(c.registry + 384)      # a list of players; its first entry counts
        self.put(run_on + 32, 'i', i)
        self.put(run_on + 13, 'B', not c.made['may_run'])
        self.put(c.m.pointer(c.registry + 40 * 0xA1 + 40 * (1 if 10 < i < 22 else 0)) + 597, 'B', r.random() < 0.6)
        shared = c.m.pointer(self.a + INFO + 0x3008)
        w24, touch = c.m.pointer(shared + 24), c.m.pointer(shared + 224) + 1574552
        self.put(w24 + 153904, 'B', r.random() < 0.25)
        self.put(w24 + 153916, 'i', now + self.some(-50, 0, 60, 400))
        self.put(w24 + 155676, 'i', self.some(255, 255, r.randrange(22), r.randrange(22)))
        by = r.randrange(22)
        self.put(touch, 'iii', self.some(0, 1, 2, 3, 9, 10, 12, 13, 14), by // 11, c.i(c.m.pointer(c.registry + 40 * 0xA3 + 40 * (by // 11)) + 4 + 4 * (by % 11)))
        self.put(touch + 16, 'i', now - self.some(2, 8, 15, 30, 60, 300))
        for p in range(22):
            if r.random() < 0.2: self.put(c.action(p) + 1, 'B', self.some(17, 18, 0, 3, 74))
            if r.random() < 0.2: self.put(c.action(p) + 24, 'H', self.some(930, 931, 1217, 1219))
        self.put(touch + 92, '3h', *(r.randrange(-300, 300) for _ in range(3)))
        for p in range(22):
            self.put(c.action(p) + 8, 'I', c.i(c.action(p) + 8) & 0xf7ffffff | r.randrange(2) << 27)
            self.put(c.abilities(p) + 40, 'B', r.randrange(40, 100))
        for t in (0, 1):
            team = c.m.pointer(c.registry + 40 * 0xA1 + 40 * t)
            self.put(team + 46816, 'B', r.random() < 0.05)
            self.put(team + 120, 'i', self.some(255, 255, 255, i))
            self.put(team + 632 + 64 * (i % 11), 'i', self.some(0, 5, 5, 50))
            self.put(team + 47300, '11B', *(r.random() < 0.2 for _ in range(11)))

    def player(self, i: int, state: int) -> None:
        c, r, a = self.c, self.r, self.a
        place = list(struct.unpack('<3f', c.vector(a + 8)))
        near = r.random()
        if near < 0.3:                              # near the ball
            ball = struct.unpack('<3f', c.vector(c.path + 136))
            place = [ball[0] + r.uniform(-4, 4), 0.0, ball[2] + r.uniform(-4, 4)]
        elif near < 0.6 and i < 22:                 # behind or beside an opponent
            other = r.randrange(11) + (0 if i > 10 else 11)
            at = struct.unpack('<3f', c.vector(c.player_data(other) + 1372))
            place = [at[0] + r.uniform(-1.2, 1.2), 0.0, at[2] + r.uniform(-1.2, 1.2)]
            w24 = c.m.pointer(c.m.pointer(a + INFO + 0x3008) + 24)
            self.put(w24 + 142924 + 200 * i + (0 if i > 10 else 88), 'if', other, (at[0] - place[0]) ** 2 + (at[2] - place[2]) ** 2)
            self.put(w24 + 142924 + 200 * i + 178 + other, 'B', 0)      # his rank: other rules find the distance by it
            self.put(w24 + 141524 + 5800 + 88 * i + 4 * other, 'f', math.degrees(math.atan2(at[0] - place[0], at[2] - place[2])) % 360.0)
        facing = r.uniform(0, 360)
        direction = self.some(0, 0, 0, 5) if state in (3, 9, 10) else r.randrange(10)
        self.sprints = state == 3 and r.random() < 0.4  # at the pace he may keep: only there its limits show
        kmh = r.uniform(23, 33) if self.sprints else self.some(0.0, r.uniform(0, 6), r.uniform(5, 14), r.uniform(12, 33))
        way = math.radians(self.angle(facing + (0, 45, 90, 135, 180, 0, -45, -90, -135, -180)[direction], 12.0))
        length = kmh * 1000 / 3600 / c.rate
        self.put(a + 8, '3f', *place)
        self.put(a + 20, '3f', place[0] - length * math.sin(way), 0.0, place[2] - length * math.cos(way))
        self.put(a + 32, 'f', facing)
        faster = r.uniform(0.5, 1.5)
        self.put(a + 764, '3f', length * faster * math.sin(way), 0.0, length * faster * math.cos(way))
        self.put(a + 40, 'f', self.angle(facing, self.some(3, 60)))
        known = sorted(self.clips[state])
        clip, mirrored = r.choice(known) if known and r.random() < 0.9 else (r.randrange(4389), r.randrange(2))
        if r.random() < 0.01: clip = 3038           # leans like a run
        self.put(a + 2784, 'h', clip)
        self.put(a + 9330, 'B', mirrored)
        self.put(a + 2761, 'B', self.some(0, 1, 5, 74, c.b(a + 2761)))
        self.put(a + 2763, 'B', self.some(0, 1, 80, 82))
        self.put(a + 9306, 'bB', r.randrange(-1, 5), r.randrange(4))
        self.put(a + 9308, 'BB', state, r.randrange(24) if r.random() < 0.7 else 5)
        for at in (10260, 10262, 10266): self.put(a + at, 'B', self.some(3, 15, 100))
        style = self.some(0, 0, 0, 1, 2, 3, 4, 5, 6, 7)
        self.put(a + 10096, '5f', r.uniform(-180, 180), r.uniform(0, 360), r.uniform(-60, 60), *((0.05, 0.4) if r.random() < 0.3 else (r.uniform(0, 3), r.uniform(0, 1))))
        for at in (10120, 10140): self.put(a + at, 'ifiii', r.randrange(2), r.uniform(0, 28), style, r.randrange(0 if state == 3 else -1, 4), direction)
        self.put(a + 10160, 'Bb', r.randrange(2), self.some(0, 0, 6, 7, r.randrange(17)))
        self.put(a + 1240, 'i', self.some(0, 0, 2))
        lean = c.m.pointer(c.m.pointer(c.m.pointer(a + 2568) + 280) + 184)
        self.put(lean + 208, '2f', *(self.some(0.0, r.uniform(-3, 3), r.uniform(-20, 20)) for _ in range(2)))
        self.put(a + 10164, 'f', r.uniform(0.72, 0.93) if self.sprints else self.some(r.uniform(0, 1), kmh / 33.0))
        self.put(a + 10168, '8f', *(r.uniform(0, 2) for _ in range(8)))
        self.put(a + 14117, 'B', 0)
        self.put(a + 14200, 'i', -1)                # his highest pace is worked out again
        self.put(a + GENERATOR, 'I', r.randrange(2**31))
        if i < 22:
            abilities = c.abilities(i)
            for at in (21, 39, 40, 41, 43): self.put(abilities + at, 'B', r.randrange(40, 100))
            for at in (1496, 1500): self.put(c.player_data(i) + at, 'i', self.some(5, 5, 1))
            self.put(c.player_data(i) + 1488, 'i', self.some(0, 1, 2, 5, 50))
        if i < 22 and near < 0.6 and r.random() < 0.6:  # somebody pushes him
            other = r.randrange(22) if near < 0.3 else other
            self.put(c.player_data(i) + 1552, 'i', other)
            self.put(c.player_data(i) + 1552 + 60, '3f', r.uniform(-0.1, 0.1), 0.0, r.uniform(-0.1, 0.1))
            self.put(c.player_data(i) + 1552 + 81, 'B', r.random() < 0.8)
        self.facing, self.place, self.way, self.style = facing, place, math.degrees(way), style

    def order(self) -> bytes:
        c, r = self.c, self.r
        out = bytearray(ORDER)
        put = lambda at, kind, *v: struct.pack_into('<' + kind, out, at, *v)
        middle = self.some(self.facing, self.way, self.way)
        if self.sprints: middle = self.facing
        way, far = math.radians(self.angle(middle, 5 if self.sprints else self.some(5, 50, 180))), 20.0 if self.sprints else self.some(0.0, 0.3, 1.0, 2.2, 5.0, 20.0)
        put(0, 'i', self.some(*self.KINDS) if r.random() < 0.95 else r.randrange(120))
        look = math.radians(self.angle(self.facing, self.some(10, 60, 180)))
        ball = struct.unpack('<3f', c.vector(c.path + 136))
        put(20, '3f', *(ball if r.random() < 0.3 else (self.place[0] + 9 * math.sin(look), 0.0, self.place[2] + 9 * math.cos(look))))
        target = self.place[0] + far * math.sin(way), 0.0, self.place[2] + far * math.cos(way)
        put(32, '3f', *target)
        speed = 4 if self.sprints else self.some(0, 1, 2, 3, 4, 4)
        put(84, 'iii', self.some(0, 0, 1, 2), self.style if r.random() < 0.7 else r.randrange(9), speed)
        put(96, 'i', 0 if r.random() < 0.97 else self.some(*range(34, 42), *range(47, 51)))
        if r.random() < 0.3:
            put(104 + 4, 'B', 2)
            put(104 + 24, '3f', *target)
            put(104 + 36, '3f', target[0] + r.uniform(-5, 5), 0.0, target[2] + r.uniform(-5, 5))
        put(1468, '7B', r.random() < 0.2, self.some(0, 0, 1, 3), r.random() < 0.1, r.random() < 0.1, r.random() < 0.1, r.randrange(2), r.randrange(2))
        put(1477, 'B', r.random() < 0.3)
        put(1480, 'f', self.some((0, 5, 11, 16, 28)[speed], r.uniform(0, 28)))
        return bytes(out)


def into_a_frame(m: MatchFrames, there: int = 0x1406B8340, when=lambda: True) -> None:
    """The surroundings are only reachable while a frame runs: run one up to the first player's movement (or another function) and stay there."""
    reached = []
    def stop(uc, address, size, user) -> None:
        if reached or not when(): return
        uc.emu_stop()
        reached.append(address)
    hook = m.mu.hook_add(UC_HOOK_CODE, stop, begin=there, end=there)
    try: m.frame()
    except RuntimeError: pass
    m.mu.hook_del(hook)
    if not reached: raise RuntimeError('no player moved in this frame')


def wishes(m: MatchFrames, ours: bytes, pace: float) -> dict[str, object]:
    """What the port asks of the body, in the form the recorders keep it."""
    out: dict[str, object] = {'clip': None, 'run': None, 'facing': None, 'spin': None, 'blended': pace, 'lean': get(ours, 308, 'f'), 'lean_2': get(ours, 312, 'f')}
    if ours[188]:
        clip, fade, first, play, how, run_set, phase = (get(ours, at, kind) for at, kind in ((192, 'h'), (200, 'f'), (204, 'f'), (212, 'f'), (216, 'i'), (220, 'i'), (316, 'f')))
        if run_set == 17: out['clip'] = clip, first, bool(ours[196]), play, fade, how
        else: out['run'] = struct.unpack('<I', m.read(RUN_BLENDS + 4 * run_set, 4))[0], phase, bool(ours[196]), fade, pace, how
    if ours[232]: out['facing'] = get(ours, 236, 'f')
    if ours[240]: out['spin'] = get(ours, 244, 'f'), get(ours, 248, 'i'), bool(ours[252])
    return out


def main() -> None:
    library, exe, image, crt, cases = sys.argv[1:6]
    seed = int(sys.argv[6]) if len(sys.argv) > 6 else 1
    states = [int(x) for x in sys.argv[7].split(',')] if len(sys.argv) > 7 and sys.argv[7] != '-' else list(DONE)
    shown, parts = int(sys.argv[8]) if len(sys.argv) > 8 else -1, 'parts' in sys.argv[9:]
    store = next((x[6:] for x in sys.argv[9:] if x.startswith('store=')), '')
    stored: list[list[tuple[bytes, bytes]]] = []
    port = ctypes.CDLL(os.path.abspath(library)).match_port_call
    port.restype = ctypes.c_char_p
    m = MatchFrames(exe, image, crt)
    into_a_frame(m)
    c = Case(m)
    if not parts: c.record()
    make = Makers(c, seed)
    work, request = m.synthetic('working copy', 4096), m.synthetic('request', 4096)
    m.define(request, bytes(4096), 'request', 'made up here')
    good, wrong, failed = collections.Counter(), collections.defaultdict(collections.Counter), collections.Counter()
    examples: dict[tuple[int, str], str] = {}
    for n in range(int(cases)):
        i, state = make.r.randrange(22), make.r.choice(states)
        make.a = a = m.pointer(m.pointer(PLAYERS + 8 * i) + 2008)
        kept = m.read(a, OBJECT)
        try:
            make.surroundings(i)
            make.player(i, state)
            order = make.order()
            m.write(request, order)
            facts = c.facts(i, c.neighbours())
            given = m.read(a, OBJECT)
            blocks = [given, order, facts, m.read(c.path, PATH), given[GENERATOR:GENERATOR + 4], bytes(MOVE), CONSTANTS]
            buffers = [ctypes.create_string_buffer(b, len(b)) for b in blocks]
            error = port(b'move' if parts else b'move_frame', (CBlock * len(blocks))(*(CBlock(ctypes.cast(b, ctypes.c_char_p), len(b)) for b in buffers)), ctypes.c_size_t(len(blocks)))
            if error:
                failed[state, error.decode()] += 1
                continue
            ours = buffers[5].raw
            c.call(TOP_PACE, a)
            built: list[tuple[str, object, object]] = []
            if parts:
                c.call(CLEAR, work)
                c.call(BUILD, a, work, request)
                block = m.read(work, MOVE)
                built = [(name, get(block, at, kind), get(ours, at, kind)) for at, kind, name in BUILT]
                r = m.call(STEP, a, work, request, max_insns=3_000_000)
            else:
                c.asked.clear()
                r = m.call(FRAME, a, request, max_insns=3_000_000)
            if not r.ok:
                failed[state, r.stop[:80]] += 1
                continue
            number, ended = m.read(a + GENERATOR, 4), get(given, 1240, 'i') != 0 and c.i(a + 1240) == 0
            if parts:
                theirs = m.read(work, MOVE)
                fields = list(ALWAYS)
                for flag, more in WHEN:
                    if theirs[flag]: fields += more
                values = built + [(name, get(theirs, at, kind), get(ours, at, kind)) for at, kind, name in fields]
                values += [('want', get(theirs, 36, 'i'), get(ours, 400, 'i')), ('way', c.f(a + 3052), get(ours, 404, 'f')), ('other turns', theirs[253] | theirs[264], 0)]
                to = get(theirs, 228, 'i') if theirs[224] else -1
                if theirs[188]: make.clips[to if to >= 0 else state].add((get(theirs, 192, 'h'), theirs[196]))
            else:
                theirs, kept_by_us = m.read(a, OBJECT), buffers[0].raw
                values = [(name, get(theirs, at, kind), get(kept_by_us, at, kind)) for at, kind, name in KEPT]
                values += [(name, c.asked.get(name), x) for name, x in wishes(m, ours, get(kept_by_us, 10164, 'f')).items()]
                values += [('other turns', c.asked.get('other', False), False)]
                to = theirs[9308]
                if 'clip' in c.asked or 'run' in c.asked: make.clips[to].add((get(theirs, 2784, 'h'), theirs[9330]))
            values += [('random', number, buffers[4].raw), ('spin ended', ended, get(given, 1240, 'i') != 0 and bool(ours[408]))]
            differ = [name for name, x, y in values if x != y]
            if n == shown:
                print('state', state, 'player', i, 'made', c.made, 'order', struct.unpack_from('<i', order), struct.unpack_from('<4i', order, 84), order[1468:1478].hex(), 'action', m.read(a + 2761, 3)[::2].hex(),
                      'clip', get(given, 2784, 'h'), given[9330], 'now', struct.unpack_from('<ifiii', given, 10120), 'phase', c.i(c.info + 4460), 'pace', get(given, 10164, 'f'))
                print('\n'.join('%-16s %r %r%s' % (*v, '' if v[1] == v[2] else '   <--') for v in values))
            if differ:
                wrong[state][', '.join(differ[:5])] += 1
                examples.setdefault((state, ', '.join(differ[:5])), 'case %d: %s' % (n, '; '.join('%s %.12r/%.12r' % v for v in values if v[1] != v[2])[:190]))
            else:
                good[state, to] += 1
                if store: stored.append([(b, x.raw) for b, x in zip(blocks, buffers)])
        finally:
            make.restore()
            m.write(a, kept)
    if store: write_calls(store, {'move' if parts else 'move_frame': stored})
    for state in sorted(set(states)):
        there = {to: count for (of, to), count in sorted(good.items()) if of == state}
        print('state %2d: %d equal, %d not; went to %s' % (state, sum(there.values()), wrong[state].total(), there))
        for text, count in wrong[state].most_common(6): print('   %4d  %s | %s' % (count, text, examples[state, text]))
    for (state, why), count in failed.most_common(8): print('failed in state', state, count, why)
    sys.exit(bool(failed or any(w for w in wrong.values())))


if __name__ == '__main__':
    main()
