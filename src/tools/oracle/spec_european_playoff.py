#!/usr/bin/env python3
"""Spec: the clubs of a European play-off (regs 151 and 159) when a club of its slots already holds a European place.
Competition_Playoff_BuildEuropean (0x141346880) under emulation vs production ml::detail::european_playoff_clubs.

Replaced in the game: Competition_Qual_HasEuropeanPlace (0x141352FC0) gives random held clubs, Competition_Team_AtPosition (0x1415799E0) and
Competition_Standings_Get (0x14158B6F0) read random tables, Competition_Season_NewTempStep (0x141362480) gives none, the play-off counts as
not complete, and Competition_Season_SetEntrantsAndQueue (0x141343AF0) hands over the list. Fewer than two clubs: no play-off. The split league's own
table is the two groups' tables one after the other, then the first phase's clubs that are in neither (standings_table's rule in the port).

usage: spec_european_playoff.py <exe> <oracle_prod> <edit.bin> [--cases N]
"""
from __future__ import annotations

import os
import random
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu  # noqa: E402
from state import Capture, define_mode_manager, define_static_globals, map_editdata  # noqa: E402

BUILD, HELD, TEAM_AT, STANDINGS, TEMP_STEP, COMPLETE, QUEUE = 0x141346880, 0x141352FC0, 0x1415799E0, 0x14158B6F0, 0x141362480, 0x141546C70, 0x141343AF0
TEAMS, TEAM_SIZE, TEAM_COUNT = 0xADF4BC, 0x690, 0xD0BCEC
TABLE_SIZE, ROW, ROWS, REGULATION = 0x790, 20, 0x3C0, 0x788
NONE = 0xFFFFFFFF


def main() -> None:
    a = sys.argv[1:]
    cases = int(a[a.index('--cases') + 1]) if '--cases' in a else 400
    if '--cases' in a: del a[a.index('--cases'):a.index('--cases') + 2]
    exe, driver, path = a
    edit = open(path, 'rb').read()
    u = struct.unpack_from
    teams = [u('<I', edit, TEAMS + TEAM_SIZE * i)[0] for i in range(u('<I', edit, TEAM_COUNT)[0])]
    e = Emu(exe, footprint=False)
    e.replace_allocator()
    map_editdata(e, Capture('capture', path, 0x7FF4DA750010, 'any address: the code reaches EditData through the owner'), edit)
    define_mode_manager(e); define_static_globals(e)
    tables: dict[int, list[int]] = {}
    held: list[int] = []
    result: list[int] = []
    table_at, held_at = e.synthetic('table', TABLE_SIZE), e.synthetic('held clubs', 4 * 64)

    def standings(em) -> None:
        order = tables.get(em.reg('rcx') & 0xFFFF)
        if order is None: em.reg('rax', 0); return
        data = bytearray(TABLE_SIZE)
        for i, team in enumerate(order): struct.pack_into('<I', data, ROW * i, team)
        struct.pack_into('<I', data, ROWS, len(order)); struct.pack_into('<H', data, REGULATION, em.reg('rcx') & 0xFFFF)
        em.define(table_at, bytes(data), 'table', 'random table'); em.reg('rax', table_at)

    def team_at(em) -> None:
        out, reg, place = em.reg('rcx'), em.reg('rdx') & 0xFFFF, (em.reg('r8') & 0xFFFFFFFF) - 13
        order = tables.get(reg, [])
        em.write(out, struct.pack('<I', order[place] if 0 <= place < len(order) else NONE)); em.reg('rax', out)

    def held_places(em) -> None:
        em.define(held_at, struct.pack('<%dI' % len(held), *held) + bytes(256 - 4 * len(held)), 'held clubs', 'random')
        em.write(em.reg('rdx'), struct.pack('<3Q', held_at, held_at + 4 * len(held), held_at + 4 * len(held)))

    def queue(em) -> None:
        begin, end = struct.unpack('<2Q', em.read(em.reg('rdx'), 16))
        result[:] = struct.unpack('<%dI' % ((end - begin) // 4), em.read(begin, end - begin))

    e.replace(STANDINGS, standings); e.replace(TEAM_AT, team_at); e.replace(HELD, held_places); e.replace(QUEUE, queue)
    e.replace(TEMP_STEP, lambda em: em.reg('rax', 0)); e.replace(COMPLETE, lambda em: em.reg('rax', 0))
    rnd, wrong = random.Random(20261224), 0
    for reg in (151, 159):
        with tempfile.NamedTemporaryFile('w') as f:
            period = {int(x.split(':')[1]): int(x.split(':')[0]) for x in subprocess.run([driver, 'euplayoff', exe, path, str(reg), f.name], capture_output=True, text=True, check=True).stdout.split()}
        lines, want, counts = [], [], {}
        for _ in range(cases):
            pool = rnd.sample(teams, 14)
            tables.clear()
            first, second = rnd.choice((3, 4, 6)), rnd.choice((4, 6, 8))
            groups = rnd.sample(pool, first + second)
            tables[period[13]], tables[period[14]], tables[period[12]] = groups[:first], groups[first:], rnd.sample(pool, 14)
            tables[period[11]] = groups + [h for h in tables[period[12]] if h not in groups]
            held[:] = rnd.sample(pool, rnd.choice((0, 2, 4, 7, 10)))
            result.clear()
            r = e.call(BUILD, 0, reg, 0, max_insns=20_000_000)
            if not r.ok: raise RuntimeError('%d: %s %s' % (reg, r.stop, e.refused[-2:]))
            want.append(list(result))
            lines.append(' '.join('%x' % h for h in held) + ''.join(' | %d %s' % (k, ' '.join('%x' % h for h in v)) for k, v in tables.items() if k != period[11]))
            counts[len(result)] = counts.get(len(result), 0) + 1
        with tempfile.NamedTemporaryFile('w', suffix='.txt') as f:
            f.write('\n'.join(lines) + '\n'); f.flush()
            out = subprocess.run([driver, 'euplayoff', exe, path, str(reg), f.name], capture_output=True, text=True, check=True).stdout.splitlines()[1:]
        got = [[int(h, 16) for h in x.split()] for x in out]
        got = [g if len(g) > 1 else [] for g in got]
        bad = [i for i in range(cases) if got[i] != want[i]]
        wrong += len(bad)
        print('play-off %d: leagues %s, %d runs, lists by size %s, mismatches %d' % (reg, sorted(period.values()), cases, counts, len(bad)))
        for i in bad[:3]: print('  game', ['%x' % x for x in want[i]], 'port', ['%x' % x for x in got[i]], lines[i][:200])
    sys.exit(wrong != 0)


if __name__ == '__main__':
    main()
