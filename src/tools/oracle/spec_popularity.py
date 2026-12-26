#!/usr/bin/env python3
"""Spec: the popularity awards by the original's own code (ML_FameAwards_OnEvent 0x141320710 with everything it calls) vs production
(ml::popularity_awards_day, `oracle_prod dayrules` command `popularity`) on captured states.

Each state is a dump of probe 77 with its runtime block, on every day of its calendar that gives awards (events 6, 21, 25, 27 to 30). Variants of a dump,
given to both sides as the same EditData bytes: as captured, and with the popularity of every player at 1,000, so that the limit of 3,000 hides
nothing, and with UEFA's player of the year as the World's too, whom no capture has on his day (2 December). Each day starts from the unchanged state. Compared: the popularity of every player after the day.

The competitions' award tables come from the runtime block. Production holds one table per competition, the newest: where the running season has none
yet it is given the last season's, which it has to leave alone.

Dumps 7 and 8 are of 1 and 2 July: the next Club World Cup is filed and not played, and its old table still stands as the running one. No day with awards
comes before that cup is played in December, so on those two states its table is taken away on both sides.

usage: spec_popularity.py <exe> <oracle_prod> <probe77 cap dir> [dump number...]
"""
from __future__ import annotations

import collections
import datetime
import os
import struct
import sys
import tempfile

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu  # noqa: E402
from spec_awards import AWARDS, FINISHED, FREE, HAS_TABLE, REG_COUNT, REG_SIZE, REGS, TODAY, entries  # noqa: E402
from spec_day_rules import BASE, RUNTIME, Driver, u32  # noqa: E402
from spec_players_of_year import CALENDAR, NSLOTS, RECORD, RECORDS, ROW, SLOTS  # noqa: E402
from state import Capture, define_kickoff_table, define_mode_manager, define_static_globals, map_editdata  # noqa: E402

ON_EVENT, EVENTS = 0x141320710, (6, 21, 25, 27, 28, 29, 30)
CLUB_WORLD_CUP = 1
PLAYERS, PLAYER, FIELD = 0xD0BCE8, 380, 316  # count, record size, the word that holds the popularity (bits 6 to 17)


def popularity(b: bytes, n: int) -> list[int]:
    return [u32(b, PLAYER * i + FIELD) >> 6 & 0xFFF for i in range(n)]


def main() -> None:
    exe, driver, folder = sys.argv[1:4]
    seen, bad = collections.Counter(), 0
    for n in map(int, sys.argv[4:] or range(1, 9)):
        raw = open(os.path.join(folder, 'edit77_%d.bin' % n), 'rb').read()
        rt = os.path.join(folder, 'rt77_%d.bin' % n)
        count = u32(raw, PLAYERS)
        level = bytearray(raw)
        for i in range(count):
            at = PLAYER * i + FIELD
            struct.pack_into('<I', level, at, u32(raw, at) & ~(0xFFF << 6) | 1000 << 6)
        world, uefa = (next(RECORDS + RECORD * k for k in range(6) if u32(raw, RECORDS + RECORD * k) == kind) for kind in (0, 1))
        level[world + 8:world + 24] = raw[uefa + 8:uefa + 24]  # first place published
        for name, edit in (('as captured', raw), ('all at 1,000', bytes(level))):
            with tempfile.TemporaryDirectory() as tmp:
                path = os.path.join(tmp, 'edit.bin')
                open(path, 'wb').write(edit)
                d = Driver(driver, path, exe)
                e = Emu(exe, footprint=False)
                e.replace_allocator()
                base = map_editdata(e, Capture('probe 77 dump %d, %s' % (n, name), path, BASE, 'any address: the code reaches EditData through the owner', {
                    0x78: (rt, RUNTIME, 'runtime block of the same stop')}), edit)
            define_mode_manager(e); define_static_globals(e); define_kickoff_table(e)
            tables: list[int] = []
            for i in range(u32(edit, REG_COUNT)):
                reg = struct.unpack_from('<H', edit, REGS + REG_SIZE * i)[0]
                if not e.call(HAS_TABLE, reg).rax & 0xFF: continue
                running, last = (entries(e.read(at, 4 + 92 * 20)) if at else [] for at in (e.call(f, reg).rax for f in (AWARDS, FINISHED)))
                if n >= 7 and reg == CLUB_WORLD_CUP and running:
                    at = e.call(AWARDS, reg).rax
                    for k in range(92): e.write(at + 4 + 20 * k, struct.pack('<i', FREE))
                    seen['tables taken away'] += 1
                    continue
                seen['tables of the running season'] += bool(running); seen['tables of the last season only'] += not running and bool(last)
                for r in running or last: tables += [reg, r[0], r[1]]
            days = {}
            for row in range(365):
                for k in range(NSLOTS):
                    kind, _, date = struct.unpack_from('<HHI', edit, CALENDAR + row * ROW + SLOTS + 8 * k)
                    if kind in EVENTS: days.setdefault((date, row), []).append(kind)
            before = popularity(edit, count)
            for (date, row), kinds in sorted(days.items(), key=lambda x: x[0][1]):
                year = date & 0xFFFF
                e.write(base, edit[:PLAYER * count])
                e.write(base + TODAY, struct.pack('<HHII', row, year, 366 if year % 4 == 0 else 365, date))
                c = e.call(ON_EVENT, 0)
                if not c.ok: print('stopped', n, name, kinds, c.stop, e.refused[-2:]); sys.exit(1)
                game = popularity(e.read(base, PLAYER * count), count)
                port = d.ask('popularity %d %d %s' % (date, len(tables) // 3, ' '.join(map(str, tables))))
                off = [(i, before[i], a, b) for i, (a, b) in enumerate(zip(game, port)) if a != b]
                moved = sum(a != b for a, b in zip(game, before))
                seen['days'] += 1; seen['players changed'] += moved
                if len(port) != count or off:
                    bad += 1
                    print('DIFFERS', n, name, datetime.date(year, date >> 16 & 0xFF, date >> 24), kinds, 'players', len(off), 'of', moved, off[:6])
                else: seen['event %s: players, %s' % (kinds, name)] += moved
        print('dump %d done, %d different' % (n, bad), flush=True)
    for k, v in sorted(seen.items()): print('  %6d  %s' % (v, k))
    print('different %d' % bad)
    sys.exit(1 if bad or not seen['players changed'] else 0)


if __name__ == '__main__':
    main()
