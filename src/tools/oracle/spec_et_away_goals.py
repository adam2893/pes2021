#!/usr/bin/env python3
"""Spec: 0x144ADC450 (relocated ordinary body, stub 0x14151C240; called by MatchSim_ExtraTime 0x141332A90 for a leg-1 tie and by
ML_UserMatch_Prepare) under emulation, on every match record of a probe dump, against the production rule used by ml_day.cpp's match block
(the et_away_goals argument of match::sim_cpu_match): match +4 bit 28 set, the regulation found, not (reg 10 or 0x4E with match +4 bits
16-27 == 0x35), then the regulation's +0x304 bit 6; else 0.

ExtraTime itself also requires match +4 & 0x30000000 == 0x10000000 (leg 1); the production rule takes leg == 1, so records with bits
28-29 == 3 are tallied separately (the function alone is compared on every record).

usage: spec_et_away_goals.py <exe> <edit dump> <edit base hex> [<edit dump> <edit base hex> ...]
"""
from __future__ import annotations

import os
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu  # noqa: E402
from state import Capture, define_mode_manager, define_static_globals, map_editdata  # noqa: E402

STUB = 0x14151C240
MATCHES, MATCH_SIZE, MATCH_COUNT = 0xE9FF08, 0x254, 13000
REGS, REG_SIZE, REG_COUNT = 0xC12E9C, 0x314, 0xD0BCF4


def port(edit: bytes, o: int) -> int:
    w = struct.unpack_from('<I', edit, o + 4)[0]
    if not (w >> 28 & 1): return 0
    reg = struct.unpack_from('<h', edit, o + 4)[0]
    for i in range(struct.unpack_from('<I', edit, REG_COUNT)[0]):
        r = REGS + i * REG_SIZE
        if struct.unpack_from('<h', edit, r)[0] == reg:
            if reg in (10, 0x4E) and (w & 0xFFF0000) == 0x350000: return 0
            return struct.unpack_from('<I', edit, r + 0x304)[0] >> 6 & 1
    return 0


def run(exe: str, dump: str, base: int) -> None:
    edit = open(dump, 'rb').read()
    e = Emu(exe, footprint=False)
    e.replace_allocator()
    map_editdata(e, Capture('et away goals', dump, base, 'DAY line edit= of the probe log'), edit)
    define_mode_manager(e)
    define_static_globals(e)
    n = eq = ones = stopped = leg3 = 0
    bad = []
    for i in range(MATCH_COUNT):
        o = MATCHES + i * MATCH_SIZE
        mid = struct.unpack_from('<H', edit, o)[0]
        if mid == 0xFFFF: continue
        r = e.call(STUB, mid, max_insns=2_000_000)
        if not r.ok: stopped += 1; continue
        g, q = r.rax & 0xFF, port(edit, o)
        n += 1
        eq += g == q
        ones += g == 1
        leg3 += (struct.unpack_from('<I', edit, o + 4)[0] >> 28 & 3) == 3
        if g != q and len(bad) < 5: bad.append('record %d id %d: game %d, port %d' % (i, mid, g, q))
    print('%s: %d of %d equal (%d return 1), %d stopped, %d records with bits 28-29 == 3 %s' % (os.path.basename(dump), eq, n, ones, stopped, leg3, bad))


def main() -> None:
    exe = sys.argv[1]
    for k in range(2, len(sys.argv), 2): run(exe, sys.argv[k], int(sys.argv[k + 1], 16))


if __name__ == '__main__':
    main()
