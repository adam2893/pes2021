#!/usr/bin/env python3
"""Spec: Competition_SuperCup_PickPair (0x14135C730) with Competition_SuperCup_SourceRegulations (0x141544680) run as the game's code,
and the position lookup FUN_141353B40 (args: ctx, &out handle, regulation u16, position, 1) replaced by a table of chosen answers.
Question (session 85, CPU audit exit 4): when the league champion is also the cup winner, which pair does the game build for
reg 97 (0x61), and, as controls, regs 86 (league runner-up into the last place) and 87 (cup runner-up into the last place)?
The read (FINDINGS session 85) predicts reg 97 -> {winner, winner}. Needs only the exe and the static global Team_InvalidHandle.

usage: spec_supercup_pickpair.py <exe>
"""
from __future__ import annotations

import os
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu  # noqa: E402

PICK_PAIR = 0x14135C730
AT_POSITION = 0x141353B40
INVALID = 0xFFFFFFFF
H1, H2, H3, H4 = 0x00010101, 0x00020202, 0x00030303, 0x00040404

# reg: (league, cup); replacement source from the rebuilt table (b5/c29/sc_table.py): reg 86 league 0x11 pos 0xE, 87 cup 0x19 pos 1.
CASES = [
    ('reg 97 double', 0x61, {(0x34, 0xD): H1, (0x37, 0): H1, (0x37, 1): H2, (0x34, 0xE): H3}),
    ('reg 97 distinct', 0x61, {(0x34, 0xD): H1, (0x37, 0): H2, (0x37, 1): H3, (0x34, 0xE): H4}),
    ('reg 86 double', 0x56, {(0x11, 0xD): H1, (0x17, 0): H1, (0x17, 1): H2, (0x11, 0xE): H3}),
    ('reg 87 double', 0x57, {(0x13, 0xD): H1, (0x19, 0): H1, (0x19, 1): H2, (0x13, 0xE): H3}),
]


def run(exe: str, reg: int, answers: dict) -> tuple[str, int, list[int], list]:
    e = Emu(exe, footprint=False)
    e.define(0x14351AE44, struct.pack('<I', INVALID), 'Team_InvalidHandle', '.data initial value 0xffffffff (seed data, confirmed)')
    e.replace_allocator()
    asked = []

    def at_position(em) -> None:
        key = (em.reg('r8') & 0xFFFF, em.reg('r9') & 0xFFFFFFFF)
        asked.append(key)
        em.write(em.reg('rdx'), struct.pack('<I', answers.get(key, INVALID)))
        em.reg('rax', em.reg('rdx'))
    e.replace(AT_POSITION, at_position)
    buf = e.alloc(0x40)
    vec = e.alloc(0x18)
    e.write(vec, struct.pack('<QQQ', buf, buf, buf + 0x40))
    r = e.call(PICK_PAIR, 0, reg, vec, max_insns=200000)
    b, en = struct.unpack('<QQ', e.read(vec, 16))
    pair = list(struct.unpack('<%dI' % ((en - b) // 4), e.read(b, en - b))) if en > b else []
    return r.stop, r.rax & 0xFF, pair, asked


# Every row of the port's table (season_lists.cpp): reg -> (league, cup); a double winner, all four answers distinct otherwise.
ROWS = {0x56: (0x11, 0x17), 0x57: (0x13, 0x19), 0x58: (0x14, 0x1A), 0x59: (0x12, 0x18), 0x5A: (0x15, 0x1B), 0x5B: (0x16, 0x1C),
        0x5C: (0x1E, 0x3B), 0x5F: (0x32, 0x35), 0x60: (0x33, 0x36), 0x61: (0x34, 0x37)}
for reg, (lg, cp) in ROWS.items():
    CASES.append(('row %d double' % reg, reg, {(lg, 0xD): H1, (cp, 0): H1, (cp, 1): H2, (lg, 0xE): H3}))


def main() -> None:
    for name, reg, ans in CASES:
        stop, ok, pair, asked = run(sys.argv[1], reg, ans)
        print('%-16s stop=%s ret=%d pair=%s asked=%s' % (name, stop, ok, ['%#x' % h for h in pair], ['(%#x,%#x)' % k for k in asked]))


if __name__ == '__main__':
    main()
