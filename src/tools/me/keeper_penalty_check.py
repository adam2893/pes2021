#!/usr/bin/env python3
"""What a goalkeeper decides at a penalty, against the original's functions, with made-up situations inside a frame of a match. Research tool (docs/me/slice-c.md).

usage: keeper_penalty_check.py <library> <exe> <image> <ucrtbase.img> <count> <seed> [<calls to write>]
keeper_penalty.h, decide_at_penalty against 0x142114940. What he could do about the ball gets made-up answers, as in save_decision_check.py; the choice between them, 0x142112A50, is the original's own.
"""
from __future__ import annotations

import collections
import random
import struct
import sys

from unicorn.x86_const import UC_X86_REG_XMM2

from command_check import MatchFrames, compare, into_a_frame
from save_check import WORLD, f32
from save_decision_check import GIVEN as DECISION, MEMORY, TABLE, Decides

PENALTY, THERE, HELPED, TAKES = 0x142114940, 0x140590C90, 0x140A55D40, 54
GIVEN = DECISION + '6iIi3f'
OUT = '<15i3fi3fIf'
PLAYERS_AT, SPARE = struct.calcsize('<' + MEMORY + '13i2f9f3f2i') // 4, struct.calcsize('<' + MEMORY + '13i2f9f3f2i' + 66 * 'i' + 22 * 'if' + '13i6i2i2i5i3f2i' + f'{5 * TABLE}i') // 4   # in GIVEN, in numbers


class Penalties(Decides):
    def __init__(self, m: MatchFrames, r: random.Random) -> None:
        super().__init__(m, r)
        self.generator = m.synthetic('generator', 64)
        m.define(self.generator, bytes(64), 'made up', 'made up')
        self.helped = self.there = 0
        self.asked = -1.0

        def there(e) -> None:
            self.asked, = struct.unpack('<f', struct.pack('<I', m.mu.reg_read(UC_X86_REG_XMM2) & 0xFFFFFFFF))
            m.reg('rax', self.there)
        m.replace(THERE, there), m.replace(HELPED, lambda e: m.reg('rax', self.helped)), m.mu.ctl_flush_tb()

    def penalty(self) -> bytes:
        r, m, put, pick = self.r, self.m, self.bodies.put, self.r.choice
        flip = lambda p: int(r.random() < p)
        given = list(struct.unpack(DECISION, self.situation()))
        rate = int(self.bodies.rate)
        # He was deciding on something; the taker is somewhere in his kick, often at the very frame.
        task = pick((0, 0, 62, 63, 67, 70, 72, 75, 77, 80, 85))
        given[0] = task
        put(self.order + 8, 'i', task)
        taker = pick((r.randrange(11, 22),) * 4 + (255, 0))
        if taker != 255:
            action, played = pick((TAKES, TAKES, TAKES, TAKES, 53, 8)), r.randrange(0, 30)
            touch = max(0, played + pick((14 * rate // 48,) * 3 + (14 * rate // 48 + pick((-1, 1)), 20, 0, -3)))
            put(self.table(6600, taker) + 1, 'B', action), put(self.table(6600, taker) + 26, '2h', played, touch)
            given[PLAYERS_AT + 3 * taker:PLAYERS_AT + 3 * taker + 3] = action, played, touch
        # He mostly is not at a save already.
        if flip(0.6): given[PLAYERS_AT] = action = pick((2, 3, 71)); put(self.table(6600, 0) + 1, 'B', action)
        if flip(0.6): given[struct.calcsize('<' + MEMORY) // 4] = asked = pick((2, 3, 71)); put(self.minds[0] + 20, 'i', asked)
        kind, ago, restart = pick((5, 5, 5, 5, 9, 1)), pick((0, 1, 2, 3, r.randrange(3, 20), r.randrange(3, 20))), pick((6, 6, 6, 0))
        put(self.log, 'i', kind), put(self.log + 16, 'i', self.now - ago), put(self.log + 28, 'i', restart), put(self.info + 5948, 'i', taker)
        self.helped, self.there, self.asked, number = flip(0.3), flip(0.5), -1.0, r.randrange(1 << 32)
        given[SPARE] = self.there
        guess = pick((0, 1, 2)), *(f32(r.uniform(-50, 50)) for _ in '012')
        put(self.order + 20, 'b', guess[0]), put(self.decided + 6536, '3f', *guess[1:]), put(self.generator + 12, 'I', number), put(self.decided + 6592, 'Q', self.generator)
        return struct.pack(GIVEN, *given, kind, self.now - ago, restart, self.now, taker, self.helped, number, *guess)


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str, store: str | None = None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(int(seed))
    into_a_frame(m)
    k, frames, seen = Penalties(m, r), [], collections.Counter()
    whole = lambda at, kind='i': struct.unpack('<' + kind, m.read(at, struct.calcsize('<' + kind)))
    for _ in range(int(count)):
        given = k.penalty()
        done = m.call(PENALTY, k.order, k.circumstances, k.decided, k.steers, k.minds[0])
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        task, got = *whole(k.order + 8), m.read(k.decided + 6549, 8)
        side, = whole(k.order + 20, 'b')
        out = task, got[0], got[1], got[3], got[4], *whole(k.decided + 4057, 'B'), got[6], got[7], got[5], got[2], *whole(k.decided + 2260), *whole(k.minds[0] + 5008, 'B'), *whole(k.minds[0] + 5019, 'B'), *k.looked
        seen[task] += 1; seen['asks for his side'] += k.asked >= 0
        frames.append((given, struct.pack(OUT, *out, *whole(k.decided + 6560, '3f'), side, *whole(k.decided + 6536, '3f'), *whole(k.generator + 12, 'I'), k.asked)))
    print({str(k): v for k, v in sorted(seen.items(), key=str)})
    return compare(library, 'keeper_penalty', [frames], GIVEN, OUT, store, [m.read(m.pointer(m.pointer(WORLD) + 0x2AA8), 88)])


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
