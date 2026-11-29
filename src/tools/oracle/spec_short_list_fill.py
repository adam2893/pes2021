#!/usr/bin/env python3
"""Spec: FUN_1413624C0 (the short-list filler of the season routines: Competition_Season_YearRoutine 0x141358230 after
DrawRegulation69Pool with mode 1, FUN_1413598C0 for reg 106 with mode 0) under emulation on a probe dump.

The filler appends clubs to a caller list until it holds n: the teams of every league-type regulation
(Competition_LeagueRegulationList, table order) that passes the mode's predicate (mode 1: FUN_141577380, mode 0: the relocated
ordinary body 0x144B20F40), without duplicates, sorted by Competition_Season_SortRelatedByValue (relocated ordinary body
0x144ADF700), then taken from the back when not listed yet. No capture reaches it (every pool was long enough), so the list is
given here: empty, or a prefix of clubs. Writes one line per case: mode, n, the prefill and the game's result (hex handles), for
tests/game/short_list_fill_test.cpp (ml::fill_short_list on the World of the same dump).

usage: spec_short_list_fill.py <exe> <edit dump> <edit base hex> <out.tsv>
"""
from __future__ import annotations

import os
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu  # noqa: E402
from state import Capture, define_mode_manager, define_static_globals, map_editdata  # noqa: E402

FILL = 0x1413624C0


def run_case(e: Emu, mode: int, n: int, prefill: list[int]) -> list[int] | None:
    cap = max(n, len(prefill)) + 64
    buf = e.alloc(4 * cap)
    e.write(buf, b''.join(struct.pack('<I', h) for h in prefill))
    vec = e.alloc(24)
    e.write(vec, struct.pack('<QQQ', buf, buf + 4 * len(prefill), buf + 4 * cap))
    r = e.call(FILL, 0, vec, n, mode, max_insns=6_000_000_000)
    if not r.ok:
        print('mode %d n %d stopped: %s' % (mode, n, r.stop))
        return None
    b, en, _ = struct.unpack('<QQQ', e.read(vec, 24))
    return [struct.unpack_from('<I', e.read(b, en - b), 4 * i)[0] for i in range((en - b) // 4)]


def main() -> None:
    exe, dump, base, out = sys.argv[1], sys.argv[2], int(sys.argv[3], 16), sys.argv[4]
    edit = open(dump, 'rb').read()
    e = Emu(exe, footprint=False)
    e.replace_allocator()
    map_editdata(e, Capture('short list fill', dump, base, 'DAY line edit= of the probe log'), edit)
    define_mode_manager(e)
    define_static_globals(e)
    # a prefill: the first clubs of the club ranking (entries +0 handle, 16 bytes each), as a list already holding some clubs
    rank = [struct.unpack_from('<I', edit, 0x16705A8 + 16 * i)[0] for i in range(8)]
    lines = []
    for mode in (1, 0):
        for n, pre in ((12, []), (40, rank[1:6:2])):
            res = run_case(e, mode, n, pre)
            if res is None: sys.exit(1)
            lines.append('%d\t%d\t%s\t%s' % (mode, n, ','.join('%x' % h for h in pre), ','.join('%x' % h for h in res)))
            print('mode %d n %d prefill %d -> %d clubs' % (mode, n, len(pre), len(res)))
    with open(out, 'w') as f:
        f.write('# mode\tn\tprefill\tresult (FUN_1413624C0 under pesemu on %s)\n' % os.path.basename(dump))
        f.write('\n'.join(lines) + '\n')


if __name__ == '__main__':
    main()
