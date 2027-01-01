#!/usr/bin/env python3
"""Which save a goalkeeper chooses, against the original's functions, with made-up situations inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: save_decision_check.py <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
save_decision.h, decide_save against 0x142112A50. What he could do is not worked out here: each of those questions gets a made-up answer that depends on what is asked.
"""
from __future__ import annotations

import collections
import random
import struct
import sys

from unicorn.x86_const import UC_X86_REG_XMM0 as XMM0

from command_check import MatchFrames, compare, into_a_frame
from save_check import WORLD, f32
from save_judge_check import Judge

DECIDES, LOOK, KMH = 0x142112A50, 0x140582E10, 0x140477130
SNAPS, TACKLES, BLOCKS_LATE, LOOSE, BLOCKS, CLEARS, MAKESHIFT, SEES_OFF, TRIAL = 0x14058EC10, 0x140587F40, 0x140588CA0, 0x140587A60, 0x14058F600, 0x140585020, 0x1405863D0, 0x140506BA0, 0x1406B4580
FAST, KEEPS, TIMING, LATER = 0x14058F220, 0x14058F430, 0x140586A10, 0x14058BD90
POINTS, TABLE = 80, 8
MEMORY = '13i'
GIVEN = '<' + MEMORY + '13i2f' + '9f3f' + '2i' + 66 * 'i' + 22 * 'if' + '13i' + '6i2i2i5i3f2i' + f'{2 * TABLE}i{TABLE}i{2 * TABLE}ii{3 * TABLE}i{TABLE}i{TABLE}i{2 * TABLE}i' + f'{3 * POINTS}f'


class Decides(Judge):
    """And the answers to everything that he asks before he decides."""

    def __init__(self, m: MatchFrames, r: random.Random) -> None:
        super().__init__(m, r)
        self.steers, self.made = m.synthetic('steers', 64), m.synthetic('made', 64)
        for at in (self.steers, self.made): m.define(at, bytes(64), 'made up', 'made up')
        put, reg = self.bodies.put, m.reg
        fifth = lambda n: m.pointer(reg('rsp') + 0x28 + 8 * n)
        whole = lambda at: struct.unpack('<i', m.read(at, 4))[0]
        low = lambda name: reg(name) & 0xFF

        def look(e) -> None:
            mind, a = fifth(0), self.answers['plan']
            self.looked = whole(reg('rcx')), m.read(reg('rdx'), 1)[0]
            put(mind + 4868, '3i', self.now, a[0], a[1]), put(mind + 4880, '3B', a[2], a[3], a[4]), put(mind + 4892, 'i3B', *a[5:9]), put(mind + 4900, 'iB', *a[9:11]), put(mind + 4905, 'B', a[11]), put(mind + 4908, 'i', a[12])

        def snaps(e) -> None: a = self.answers['snap'][3 * m.read(reg('r9'), 1)[0]:]; put(reg('rcx'), 'i', a[1]), put(reg('rdx'), 'h', a[2]), reg('rax', a[0])
        def tackles(e) -> None: a = self.answers['tackle']; put(reg('rcx'), 'i', a[1]), reg('rax', a[0])
        def loose(e) -> None:
            a = self.answers['loose']
            if a[0]: put(reg('rcx'), 'i', a[1])
            reg('rax', a[0])
        def late(e) -> None:
            a = self.answers['late']
            put(reg('rcx'), 'i', a[1]), put(reg('r8'), '3f', *a[5:8]), put(reg('r9'), 'B', a[3]), put(fifth(0), 'B', a[2]), put(fifth(1), 'B', a[4]), reg('rax', a[0])
        def clears(e) -> None: a = self.answers['clears'][2 * (whole(reg('r8')) % TABLE):]; put(reg('r9'), 'B', a[1]), reg('rax', a[0])
        def later(e) -> None:
            a = self.answers['later'][3 * (whole(reg('r8')) % TABLE):]
            put(reg('rcx'), 'i', a[1]), put(fifth(6), 'B', a[2]), reg('rax', a[0])
        def timing(e) -> None: a = self.answers['timing'][2 * ((reg('r8') & 0xFFFFFFFF) % TABLE):]; put(fifth(0), 'i', a[1]), reg('rax', a[0])
        for at, f in ((LOOK, look), (SNAPS, snaps), (TACKLES, tackles), (LOOSE, loose), (BLOCKS_LATE, late), (CLEARS, clears), (LATER, later), (TIMING, timing),
                      (BLOCKS, lambda e: reg('rax', self.answers['blocks'][0])), (MAKESHIFT, lambda e: reg('rax', self.answers['makeshift'][whole(reg('rdx')) % TABLE])),
                      (SEES_OFF, lambda e: reg('rax', self.answers['sees off'][TABLE * low('rdx') + low('r8') % TABLE])), (TRIAL, lambda e: reg('rax', self.answers['picks up'][0])),
                      (FAST, lambda e: reg('rax', self.answers['fast'][low('r8') % TABLE])), (KEEPS, lambda e: reg('rax', self.answers['keeps'][low('r8') % TABLE]))): m.replace(at, f)
        m.mu.ctl_flush_tb()

    def answer(self) -> None:
        """What he could do. Mostly nothing, so that he goes on asking."""
        r, pick = self.r, self.r.choice
        flip = lambda p: int(r.random() < p)
        often = pick((0.1, 0.3, 0.6))
        frame = lambda: pick((-1, 0, 0, r.randrange(1, 60), r.randrange(60, 100)))
        self.answers = {
            'plan': (pick((-1, frame(), 28, 82)), r.randrange(0, 60), flip(0.2), flip(often), flip(0.2), frame(), flip(0.3), flip(often), flip(0.3), frame(), flip(often), flip(0.2), r.randrange(0, 250)),
            'snap': [v for _ in '01' for v in (flip(often), frame(), r.randrange(0, 3))], 'loose': (flip(often), r.randrange(1, 28)), 'tackle': (flip(often / 2), frame()),
            'late': (flip(often / 2), frame(), flip(0.5), flip(0.5), flip(0.5), *(f32(r.uniform(-50, 50)) for _ in '012')), 'blocks': (flip(often / 2),),
            'picks up': (flip(0.3),), 'clears': [v for _ in range(TABLE) for v in (flip(often / 2), flip(0.5))], 'makeshift': [flip(often / 2) for _ in range(TABLE)],
            'sees off': [flip(often / 2) for _ in range(2 * TABLE)], 'later': [v for _ in range(TABLE) for v in (flip(often), frame(), flip(0.3))],
            'fast': [flip(0.2) for _ in range(TABLE)], 'keeps': [flip(0.5) for _ in range(TABLE)], 'timing': [v for _ in range(TABLE) for v in (pick((67, 67, 68, 70)), pick((0, 0, r.randrange(1, 40))))]}

    def situation(self) -> bytes:
        r, m, put, pick = self.r, self.m, self.bodies.put, self.r.choice
        flip = lambda p: int(r.random() < p)
        s = self.make()
        self.answer()
        half, post = self.half
        lists, mind, order, decided = self.lists, self.minds[0], self.order, self.decided
        scene = pick(('shot', 'shot', 'by', 'plain', 'plain', 'line'))
        # The ball: at his goal, past it, or somewhere else.
        end = -s['side'] * (half + pick((0.05, 0.5, 3)))
        across, up = {'shot': (r.uniform(-1, 1) * post, r.uniform(0.1, 2.5)), 'by': (r.uniform(-1, 1) * 9, r.uniform(0.1, 6))}.get(scene, (r.uniform(-1, 1) * 20, 0.11))
        start = -s['side'] * (half - r.uniform(0, 25)), r.uniform(0.11, pick((0.3, 2))), r.uniform(-15, 15)
        flies = pick((r.randrange(4, 30), r.randrange(20, 79)))
        if scene in ('shot', 'by'): points = [tuple(f32(a + (b - a) * min(1, n / flies)) for a, b in zip(start, (end, up, across))) for n in range(POINTS)]
        elif scene == 'line':   # rolls behind him, right before the goal
            start = -s['side'] * (half - r.uniform(-0.1, 0.9)), 0.11, r.uniform(-3, 3)
            points = [tuple(f32(v) for v in (start[0] - s['side'] * 0.005 * n, 0.11, start[2])) for n in range(POINTS)]
        else: points = [struct.unpack('<3f', m.read(self.ball + 136 + 40 * n, 12)) for n in range(POINTS)]
        for n in range(250): put(self.ball + 136 + 40 * n, '3f', *points[min(n, POINTS - 1)])
        velocity = tuple(f32((b - a) * self.bodies.rate) for a, b in zip(points[0], points[1]))
        put(self.ball + 10568, '3f', *velocity)
        # What he and the others do.
        place = tuple(f32(v) for v in (points[0][0] + s['side'] * r.uniform(-0.2, 0.9), 0, points[0][2] + r.uniform(-0.5, 0.5))) if scene == 'line' else s['place']
        if flip(0.3): place = tuple(f32(v) for v in (-s['side'] * (half - r.uniform(12, 22)), 0, r.uniform(-24, 24)))
        aim = tuple(f32(v) for v in pick((place, (-s['side'] * (half - r.uniform(12, 22)), 0, r.uniform(-24, 24)))))
        fast = pick((0, 0.04, 0.12))
        step = tuple(f32(v) for v in (r.uniform(-fast, fast), 0, r.uniform(-fast, fast)))
        does = []
        for p in range(22):
            played = r.randrange(0, 40)
            action = pick((2, 2, 3, 55, 7, 8, 8, 11, 56, 58, 61, 69, 71, 72, 16)) if p == 0 else pick((2, 2, 4, 4, 5, 6, 7, 8, 9, 10, 25, 56, 16))
            touch = pick((0, played, r.randrange(1, 60)))
            put(self.table(6600, p) + 1, 'B', action), put(self.table(6600, p) + 26, '2h', played, touch)
            does += [action, played, touch]
        clip, asked = pick((2013, 1889, 1897, 1910, 4212, 1845, 900, r.randrange(1, 4390))), pick((2, 2, 2, 2, 3, 8, 8, 9, 35, 58, 72, r.randrange(0, 94)))
        put(self.table(6600, 0) + 24, 'H', clip), put(mind + 20, 'i', asked)
        work = pick((0, 62, 62, 63, 63, 77, 67, 75, 85))
        data = self.data(0)
        put(data + 4, 'B', 1), put(data + 24, '3f', *aim), put(data + 1372, '3f', *place), put(data + 1396, '3f', *step), put(data + 1456, 'i', r.randrange(0, 6)), put(data + 1364, 'f', s['facing']), put(data + 1488, 'i', work)
        # Who is at the ball, and when.
        rows = []
        for team in (0, 1):
            who = list(range(11 * team, 11 * team + 11))
            r.shuffle(who)
            late = pick((5, 60, 200, 400))
            frames = sorted(f32(r.uniform(0, late)) for _ in who)
            if flip(0.05): who = [255] * 11
            for i, (p, t) in enumerate(zip(who, frames)):
                put(lists + 149568 + 88 * team + 8 * i, 'if', p, t), rows.extend((p, t))
                if p != 255: put(lists + 149568 + 178 + p, 'B', i)
            if who[0] == 255:   # nobody there: the original then reads the frames where he stood the last time
                for i, p in enumerate(range(11 * team, 11 * team + 11)): put(lists + 149568 + 178 + p, 'B', i), put(lists + 149568 + 88 * team + 8 * i + 4, 'f', 0.0); rows[-22 + 2 * i + 1] = 0.0
        owner, following = pick((255, 255, r.randrange(1, 11), r.randrange(11, 22), 0)), pick((255, 0, r.randrange(1, 11), r.randrange(11, 22)))
        put(lists + 155676, 'i', owner), put(lists + 149564, 'i', following)
        squared = f32(pick((r.uniform(0, 1.2), r.uniform(0, 60), r.uniform(0, 900))))
        put(lists + 149438, 'B', 4), put(lists + 149264 + 8 * 4, 'f', squared)
        # What the laws and the user allow.
        may, may_pick, user, listens, command = flip(0.75), flip(0.5), flip(0.25), flip(0.7), pick((0, 0, 59, 15, 128 + 59, 250))
        steered, bound = int(user and listens), int(listens and command < 0xF8 and command & 0x7F in (15, 59))
        put(lists + 152058, '4B', may, 0, may_pick, 0)
        put(self.users + 32, 'i', 0 if user else 9), put(self.made, 'B', command), put(self.circumstances + 40, 'Q', self.made if listens else 0), put(self.steers, 'B', steered)
        self.now = r.randrange(1, 4000)
        phase, reaction = pick((1, 1, 1, 1, 1, 2, 3)), pick((0, 0, r.randrange(1, 20)))
        put(self.info + 4504, 'i', self.now), put(self.info + 4460, 'i', phase), put(self.squad[0] + 1700, 'i', reaction)
        # His memory: from the last frame, of which only he and his task are fresh.
        before = [pick((0, 0, 0, 62, 77, 85)), r.randrange(0, 200), flip(0.5), flip(0.5), flip(0.5), 0, flip(0.5), r.randrange(0, 250), flip(0.5), flip(0.5), r.randrange(0, 9), 0, 0]
        lets_come, looked = flip(0.2), flip(0.15)
        put(order + 8, 'i', before[0]), put(decided + 6525, 'B', 0), put(decided + 6549, '8B', before[1], before[2], before[9], before[3], before[4], before[8], before[6], before[7])
        put(decided + 4057, 'B', 0), put(decided + 2260, 'i', before[10]), put(decided + 6560, '3f', 0, 0, 0), put(decided + 6572, 'B', lets_come)
        put(mind + 5008, 'B', 0), put(mind + 5019, 'B', 0)
        for at in (4912, 4924, 4952, 4980, 4992, 4868): put(mind + at, 'i', self.now - 1)
        self.looked = -1, 0
        a = self.answers
        if looked:   # the look has been taken in this frame already
            v = a['plan']
            put(mind + 4868, '3i', self.now, v[0], v[1]), put(mind + 4880, '3B', v[2], v[3], v[4]), put(mind + 4892, 'i3B', *v[5:9]), put(mind + 4900, 'iB', *v[9:11]), put(mind + 4905, 'B', v[11]), put(mind + 4908, 'i', v[12])
        done = m.call(KMH, data)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        kmh = struct.unpack('<f', struct.pack('<I', m.mu.reg_read(XMM0) & 0xFFFFFFFF))[0]
        late = a['late']
        return struct.pack(GIVEN, *before, asked, reaction, may, may_pick, user, steered, bound, lets_come, owner, following, phase, looked, 0, kmh, squared, *place, *step, *aim, *velocity, clip, work, *does, *rows, *a['plan'],
                           *a['snap'], *a['loose'], *a['tackle'], *late, a['blocks'][0], a['picks up'][0], *a['clears'], *a['makeshift'], *a['sees off'], 0, *a['later'], *a['fast'], *a['keeps'], *a['timing'], *(v for p in points for v in p))


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen = Decides(m, r), [], collections.Counter()
    for _ in range(int(count)):
        given = k.situation()
        done = m.call(DECIDES, k.order, k.circumstances, k.decided, k.steers, k.minds[0])
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        task, = struct.unpack('<i', m.read(k.order + 8, 4))
        got = m.read(k.decided + 6549, 8)
        out = [task, got[0], got[1], got[3], got[4], m.read(k.decided + 4057, 1)[0], got[6], got[7], got[5], got[2], struct.unpack('<i', m.read(k.decided + 2260, 4))[0], m.read(k.minds[0] + 5008, 1)[0], m.read(k.minds[0] + 5019, 1)[0], *k.looked]
        seen[task] += 1
        frames.append((given, struct.pack('<15i', *out) + m.read(k.decided + 6560, 12)))
    print(dict(sorted(seen.items())))
    return compare(library, 'save_decision', [frames], GIVEN, '<15i3f', store, [m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 88)])


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
