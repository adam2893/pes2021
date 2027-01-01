#!/usr/bin/env python3
"""How far the whole of a goalkeeper goes up or down in a save (save_start.h, lift_in_save) against the original's 0x14075BDB0 inside a running frame.
Research tool.

usage: save_lift_check.py <library> <exe> <image> <ucrtbase.img> <cases> <seed> [store=<file>]
"""
from __future__ import annotations

import collections
import random
import struct
import sys

from unicorn.x86_const import UC_X86_REG_XMM1

from command_check import MatchFrames, compare, into_a_frame
from contact_check import Bodies
from duel_check import CLIP, SIZE, f32
from match_frames import PLAYERS

RULE, BEGINS, GOES, STRIDE = 0x14075BDB0, 0x141EB3830, 0x141EB3AE0, 12384
GIVEN = '<9i2fi2f'
RESULT = '<if3i'
SPECIAL = (1455, 1487, 1665, 1490, 1612, 1648, 1604, 1525, 1325, 1595, 1535, 1461)


def check(library: str, exe: str, image: str, crt: str, count: int, seed: int, store: str | None) -> int:
    m, r = MatchFrames(exe, image, crt), random.Random(seed)
    into_a_frame(m)
    bodies, frames, seen, got = Bodies(m, r), [], collections.Counter(), []
    put, pick = bodies.put, r.choice
    save, record, wanted = (m.synthetic(name, 4096) for name in ('save', 'record', 'wanted'))
    for at in (save, record, wanted): m.define(at, bytes(4096), 'made up', 'made up')
    short = lambda v: struct.unpack('<h', struct.pack('<H', v & 0xFFFF))[0]
    def begun(e) -> None:
        height = struct.unpack('<f', struct.pack('<I', m.mu.reg_read(UC_X86_REG_XMM1) & 0xFFFFFFFF))[0]
        got.append((height, short(m.reg('r8')), short(m.reg('r9')), struct.unpack('<h', m.read(m.reg('rsp') + 0x28, 2))[0]))
    m.replace(BEGINS, begun), m.replace(GOES, lambda e: None), m.mu.ctl_flush_tb()
    o = m.pointer(m.pointer(PLAYERS) + 2008)
    for _ in range(count):
        got.clear()
        clip = pick(SPECIAL) if r.random() < 0.2 else r.randrange(1303, 1712)
        kind, mirrored, size = pick((56, 57, 58, 59, 60, 61)), r.randrange(2), f32(r.uniform(0.9167, 1.0833))
        reach, height, depth = r.randrange(6), r.randrange(12), r.randrange(3)
        touch = r.randrange(1, 60)
        jumps = pick((0, 0, max(0, touch - r.randrange(1, 20)), r.randrange(60)))
        lands = pick((0, touch + r.randrange(1, 40), r.randrange(60)))
        up, hands, reaches = f32(pick((r.uniform(-0.6, 0.6), r.uniform(-0.15, 0.15), 0))), f32(size * r.uniform(-0.1, 2.8)), r.randrange(2)
        put(save + 8, 'i', kind), put(o + CLIP, 'H', clip), put(o + 9330, 'B', mirrored), put(o + STRIDE, 'f', size), put(o + SIZE, 'f', size)
        put(record, '3H', touch, jumps, lands), put(record + 12, 'f', up), put(record + 48, 'f', hands), put(record + 65, 'B', reaches), put(wanted, '3h', reach, height, depth)
        done = m.call(RULE, save, o, record, wanted)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        frames.append((struct.pack(GIVEN, kind, clip, mirrored, reach, height, depth, touch, jumps, lands, up, hands, reaches, size, bodies.rate), struct.pack(RESULT, len(got), *(got[0] if got else (0.0, 0, 0, 0)))))
        seen[len(got)] += 1
    print(dict(seen))
    return compare(library, 'save_lift', [frames], GIVEN, RESULT, store)


if __name__ == '__main__':
    arguments = [x for x in sys.argv[1:] if '=' not in x]
    stored = next((x.split('=', 1)[1] for x in sys.argv[1:] if x.startswith('store=')), None)
    sys.exit(check(*arguments[:4], int(arguments[4]), int(arguments[5]), stored))
