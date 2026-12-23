#!/usr/bin/env python3
"""Spec: the knockout rounds of the national teams' tournaments (group regulations 34 World Cup, 41 Europe, 44 America, 104 Asia) under emulation
against the production port (ml::national_knockout_entrants).

The game's list builder (Competition_Groups_TopTwo 0x141346180, or 0x141345320 with the best third-placed teams) runs on random group tables, then
Competition_Season_DrawByRegulation (0x14155A600) puts the list into bracket order. Replaced: Competition_Standings_Get (0x14158B6F0) returns the
random tables, and Competition_Season_SetEntrantsAndQueue (0x141343AF0) returns at once, since the list and the draw are what is compared.
Also compared: the knockout's match days (Competition_Calendar_GetRoundDates 0x14157F810).

usage: spec_national_knockouts.py <exe> <oracle_prod> <edit.bin> [--cases N]
"""
from __future__ import annotations

import os
import random
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu, UC_X86_REG_RAX, UC_X86_REG_RCX  # noqa: E402
from state import Capture, define_mode_manager, define_static_globals, map_editdata  # noqa: E402

STANDINGS, QUEUE, TOP_TWO, WITH_THIRDS, DRAW, DATES = 0x14158B6F0, 0x141343AF0, 0x141346180, 0x141345320, 0x14155A600, 0x14157F810
REGULATIONS, REGULATION_SIZE, REGULATION_COUNT = 0xC12E9C, 0x314, 0xD0BCF4
TEAMS, TEAM_SIZE, TEAM_COUNT = 0xADF4BC, 0x690, 0xD0BCEC
TABLE_SIZE, ROW, ROWS, REGULATION = 0x790, 20, 0x3C0, 0x788


def main() -> None:
    a = sys.argv[1:]
    cases = int(a[a.index('--cases') + 1]) if '--cases' in a else 200
    if '--cases' in a: del a[a.index('--cases'):a.index('--cases') + 2]
    exe, driver, path = a
    edit = open(path, 'rb').read()
    u = struct.unpack_from
    rows = [REGULATIONS + REGULATION_SIZE * i for i in range(u('<I', edit, REGULATION_COUNT)[0])]
    teams = [u('<I', edit, TEAMS + TEAM_SIZE * i)[0] for i in range(u('<I', edit, TEAM_COUNT)[0])]
    e = Emu(exe, footprint=False)
    e.replace_allocator()
    map_editdata(e, Capture('capture', path, 0x7FF4DA750010, 'any address: the code reaches EditData through the owner'), edit)
    define_mode_manager(e)
    define_static_globals(e)
    tables: dict[int, int] = {}
    e.replace(STANDINGS, lambda em: em.mu.reg_write(UC_X86_REG_RAX, tables[em.mu.reg_read(UC_X86_REG_RCX) & 0xFFFF]))
    e.replace(QUEUE, lambda em: None)
    vector = e.synthetic('list', 24)

    def table(reg: int, order: list[int]) -> None:
        if reg not in tables: tables[reg] = e.synthetic('table %d' % reg, TABLE_SIZE)
        data = bytearray(TABLE_SIZE)
        for i, team in enumerate(order): struct.pack_into('<I', data, ROW * i, team)
        struct.pack_into('<I', data, ROWS, len(order))
        struct.pack_into('<H', data, REGULATION, reg)
        e.define(tables[reg], bytes(data), 'table', 'random group table')

    def run(fn: int, *args: int) -> None:
        r = e.call(fn, *args)
        if not r.ok: raise RuntimeError('%#x: %s' % (fn, r.stop))

    def items(size: int) -> bytes:
        begin, end = struct.unpack('<2Q', e.read(vector, 16))
        assert (end - begin) % size == 0
        return e.read(begin, end - begin) if end > begin else b''

    rnd, wrong = random.Random(20261223), 0
    for groups in (34, 41, 44, 104):
        children = [u('<H', edit, o)[0] for o in rows if u('<H', edit, o + 0x76)[0] == groups]
        knockout = next(u('<H', edit, o + 0x78)[0] for o in rows if u('<H', edit, o)[0] == groups)
        lines, want, thirds = [], [], set()
        for _ in range(cases):
            picked = rnd.sample(teams, 4 * len(children))
            ranking = rnd.sample(picked, len(picked))
            for i, reg in enumerate(children): table(reg, picked[4 * i:4 * i + 4])
            table(groups, ranking)
            e.define(vector, bytes(24), 'empty list', 'std::vector')
            run(WITH_THIRDS if groups in (41, 104) else TOP_TWO, 0, groups, vector, 0)
            run(DRAW, knockout, vector, 0)
            data = items(4)
            want.append(['%x' % x for x in struct.unpack('<%dI' % (len(data) // 4), data)])
            lines.append(' '.join('%x' % x for x in picked + ranking))
            thirds.add(''.join(chr(65 + i) for i in range(len(children)) if '%x' % picked[4 * i + 2] in want[-1]))
        e.define(vector, bytes(24), 'empty list', 'std::vector')
        run(DATES, knockout, vector)
        data = items(12)
        days = ' '.join('%d:%x:%d' % struct.unpack_from('<iII', data, i) for i in range(0, len(data), 12))
        with tempfile.NamedTemporaryFile('w', suffix='.txt') as f:
            f.write('\n'.join(lines) + '\n'); f.flush()
            p = subprocess.run([driver, 'nations', exe, path, str(groups), f.name], capture_output=True, text=True, check=True)
        out = p.stdout.splitlines()
        got = [x.split() for x in out[1:]]
        bad = [i for i in range(cases) if got[i] != want[i]]
        wrong += len(bad) + (out[0].split() != days.split())
        print('regulations %d to %d: %d groups, %d entrants, %d runs, mismatches %d, sets of qualified thirds %d, match days %s (%s)' %
              (groups, knockout, len(children), len(want[0]), cases, len(bad), len(thirds), 'equal' if out[0].split() == days.split() else 'DIFFER ' + out[0], days))
        for i in bad[:2]: print('  game', want[i], 'port', got[i])
    sys.exit(wrong != 0)


if __name__ == '__main__':
    main()
