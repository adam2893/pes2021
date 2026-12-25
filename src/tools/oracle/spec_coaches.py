#!/usr/bin/env python3
"""Spec: the coach market and the coach of the year of the original program vs production (ml/coaches.h, `oracle_prod dayrules` commands `market` and
`coachyear`) on captured states.

  market    the computer's moves 0x140FA1AF0: the standings come from the runtime block of the same stop. Compared: every move (coach, new club, old club,
            days from today) and the generator's state. As captured, and with the manager at the last club of another country's first league.
  year      the day of the coach of the year: 0x140FD87D0 (today's finals), then on event 41 0x140FD8860 (2020) or 0x140FD91A0, on event 42 0x140FD8490 and
            0x140FD9450. The noted winners are set to drawn coaches: the manager, coaches of clubs and of national teams, none. Compared: the whole
            block and the generator's state.

Substitutions (market): a league without a match has no positions yet, and the original then reads the last finished table (0x14158B710), which is in
the runtime block only; it gets the league's present table instead, as the port does. A career draws on 1 July and 1 January by the tables taken before
the year's builds, where no such league exists. 0x140F9FF60, which puts a move into the contract store and the agents' queue, only records its arguments. What follows it is compared
with captures (tests/game/coaches_test.cpp).

usage: spec_coaches.py <exe> <oracle_prod> <probe77 cap dir> [dump number...]
"""
from __future__ import annotations

import collections
import datetime
import os
import random
import struct
import sys
import tempfile

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu  # noqa: E402
from spec_awards import REG_COUNT, REG_SIZE, REGS, TODAY  # noqa: E402
from spec_day_rules import BASE, MANAGER, RUNTIME, TEAM_COUNT, TEAM_SIZE, TEAMS, USER_MARK, Driver, u32  # noqa: E402
from spec_scout_step import powf_square  # noqa: E402
from state import Capture, define_kickoff_table, define_mode_manager, define_static_globals, map_editdata  # noqa: E402

MARKET, CREATE_MOVE, TABLE, LAST_TABLE = 0x140FA1AF0, 0x140F9FF60, 0x14158B6F0, 0x14158B710
FINALS, DECIDE_FIRST, DECIDE, PUBLISH, SET_YEAR = 0x140FD87D0, 0x140FD8860, 0x140FD91A0, 0x140FD8490, 0x140FD9450
BLOCK, BLOCK_SIZE, WINNERS, RNG_PTR = 0x182D388, 0x6C, 0x24, 0x1437066A8
MATCHES, MATCH, MATCH_COUNT = 0xE9FF08, 0x254, 13000
NO_COACH, NO_TEAM, NO_ID = 0xFFFF, 0xFFFFFFFF, 0xFFFFFFFF
SEEDS = 4


def block_of(b: bytes) -> list[int]:
    out = []
    for at in (0, 0x14):
        out += [struct.unpack_from('<H', b, at)[0], u32(b, at + 8), u32(b, at + 12)]
    out.append(u32(b, 0x10))
    for at in range(WINNERS, BLOCK_SIZE, 0x18):
        coach = struct.unpack_from('<H', b, at)[0]
        out += [coach, int(coach != NO_COACH and b[at + 0x14] != 0xFF)]
    return out


def main() -> None:
    exe, driver, folder = sys.argv[1:4]
    seen, bad, rnd = collections.Counter(), 0, random.Random(20251225)
    for n in map(int, sys.argv[4:] or range(1, 9)):
        path, rt = (os.path.join(folder, '%s77_%d.bin' % (k, n)) for k in ('edit', 'rt'))
        raw = open(path, 'rb').read()
        teams = [TEAMS + i * TEAM_SIZE for i in range(u32(raw, TEAM_COUNT))]
        handle = {u32(raw, o): o for o in teams}
        ref = {o: struct.unpack_from('<HxxI', raw, o + 0x28C) for o in teams}
        user = next(o for o in teams if raw[o + USER_MARK] != 0xFF)
        last = None  # the last club of the current list of a first league the manager is not in
        for i in range(u32(raw, REG_COUNT)):
            r = REGS + REG_SIZE * i
            live = [h for h in struct.unpack_from('<%dI' % (raw[r + 0x30A] & 0x7F), raw, r + 0x170) if h in handle]
            if u32(raw, r + 0x308) >> 23 & 0x3F == 1 and len(live) > 3 and u32(raw, user) not in live:
                last = sorted(live, key=lambda h: next((struct.unpack_from('<B', raw, handle[h] + 0x2EC + 20 * k + 2)[0] for k in range(15)
                                                       if struct.unpack_from('<H', raw, handle[h] + 0x2EC + 20 * k)[0] == struct.unpack_from('<H', raw, r)[0]), 0))[0]
                break
        moved = bytearray(raw); moved[MANAGER:MANAGER + 4] = struct.pack('<I', last)
        for name, edit in (('as captured', raw), ('manager at a last club', bytes(moved))):
            with tempfile.TemporaryDirectory() as tmp:
                p = os.path.join(tmp, 'edit.bin'); open(p, 'wb').write(edit)
                d = Driver(driver, p, exe)
                e = Emu(exe, footprint=False)
                e.replace_allocator()
                e.import_handlers['powf'] = powf_square
                base = map_editdata(e, Capture('probe 77 dump %d, %s' % (n, name), p, BASE, 'any address: the code reaches EditData through the owner', {
                    0x78: (rt, RUNTIME, 'runtime block of the same stop')}), edit)
            define_mode_manager(e); define_static_globals(e); define_kickoff_table(e)
            state = e.synthetic('generator', 0x10)
            e.define(RNG_PTR, struct.pack('<Q', state), 'generator pointer', 'Random_Xorshift128_StatePtr 0x1437066A8')
            e.define(state, bytes(16), 'generator', 'set before every case')
            rng = lambda: list(struct.unpack('<4I', e.read(state, 16)))
            today = struct.unpack_from('<HHIHBB', edit, TODAY)
            day0 = datetime.date(today[3], today[4], today[5]).toordinal()
            moves = []

            def record(em) -> None:
                to, old, coach, date = em.reg('rdx'), em.reg('r8'), em.reg('r9'), u32(em.read(em.reg('rsp') + 0x28, 4), 0)
                moves.extend([struct.unpack('<H', em.read(coach, 2))[0], u32(em.read(to, 4), 0), u32(em.read(old, 4), 0),
                              datetime.date(date & 0xFFFF, date >> 16 & 0xFF, date >> 24).toordinal() - day0])
                em.reg('rax', 0)
            e.replace(CREATE_MOVE, record)
            tables = {}  # filled below, before the replacement is used

            def present_table(em) -> None:
                seen['market: league without a match'] += 1
                em.reg('rax', tables[em.reg('rcx') & 0xFFFF])
            for i in range(u32(raw, REG_COUNT)):
                reg = struct.unpack_from('<H', raw, REGS + REG_SIZE * i)[0]
                if reg != 0xFFFF: tables[reg] = e.call(TABLE, reg).rax
            e.replace(LAST_TABLE, present_table)

            def verdict(what: str, game: list, port: list) -> None:
                nonlocal bad
                seen[what.split(':')[0]] += 1
                if game != port:
                    bad += 1
                    if bad <= 12: print('DIFFERS dump', n, name, what, '\n   game', game, '\n   port', port)

            for _ in range(SEEDS):
                seed = [rnd.getrandbits(32) for _ in range(4)]
                e.write(state, struct.pack('<4I', *seed)); moves.clear()
                c = e.call(MARKET, 1)
                if not c.ok: print('stopped', n, name, 'market', c.stop, e.refused[-2:]); sys.exit(1)
                seen['market: moves'] += len(moves) // 4
                verdict('market', moves + rng(), d.ask('market %d %d %d %d %d' % (today[3] | today[4] << 16 | today[5] << 24, *seed)))
            if name != 'as captured': continue

            titles = e.synthetic('coach of the year', 0x40)
            finals = set()  # day rows with a match of the three competitions or their stages
            parent = {struct.unpack_from('<H', raw, REGS + REG_SIZE * i)[0]: struct.unpack_from('<H', raw, REGS + REG_SIZE * i + 0x76)[0] for i in range(u32(raw, REG_COUNT))}
            for i in range(MATCH_COUNT):
                o = MATCHES + MATCH * i
                reg = u32(raw, o + 4) & 0xFFFF
                y, m, dd = struct.unpack_from('<HBB', raw, o + 8)
                if reg in parent and y == today[3] and (reg in (1, 4, 35) or parent[reg] in (1, 4, 35)): finals.add((datetime.date(y, m, dd) - datetime.date(y, 1, 1)).days)
            nations = [o for o in teams if u32(raw, o + 0x420) >> 26 & 7 == 1]
            cases = [(row, 0) for row in sorted(finals)] + [(rnd.randrange(365), ev) for ev in (0, 41, 42) for _ in range(6)] + [(320, 41)] * 24
            for k, (row, event) in enumerate(cases):
                year = 2020 if event == 41 and k % 3 == 0 else today[3]
                day = datetime.date(year, 1, 1) + datetime.timedelta(row)
                block = bytearray(raw[BLOCK:BLOCK + BLOCK_SIZE])
                for at in range(WINNERS, BLOCK_SIZE, 0x18):
                    o = rnd.choice([user, None, rnd.choice(teams), rnd.choice(nations)])
                    coach, control = (ref[o], raw[o + USER_MARK]) if o else ((NO_COACH, NO_ID), 0xFF)
                    struct.pack_into('<HHI', block, at, coach[0], 0, coach[1]); block[at + 0x14] = control
                seed = [rnd.getrandbits(32) for _ in range(4)]
                e.write(state, struct.pack('<4I', *seed)); e.write(base + BLOCK, bytes(block))
                e.write(base + TODAY, struct.pack('<HHIHBB', row, year, 366 if year % 4 == 0 else 365, year, day.month, day.day))
                for f in (FINALS,) + {41: (DECIDE_FIRST if year == 2020 else DECIDE,), 42: (PUBLISH, SET_YEAR)}.get(event, ()):
                    c = e.call(f, titles)
                    if not c.ok: print('stopped', n, 'year', hex(f), c.stop, e.refused[-2:]); sys.exit(1)
                game = block_of(e.read(base + BLOCK, BLOCK_SIZE)) + rng()
                port = d.ask('coachyear %d %d %s' % (year | day.month << 16 | day.day << 24, event, ' '.join(map(str, block_of(block) + seed))))
                seen['year: a winner noted'] += event == 0 and game[7:13] != block_of(block)[7:13]
                verdict('year event %d%s: row %d' % (event, ' in 2020' if year == 2020 else '', row), game, port)
        print('dump %d done, %d different' % (n, bad), flush=True)
    for k, v in sorted(seen.items()): print('  %6d  %s' % (v, k))
    print('different %d' % bad)
    sys.exit(1 if bad or not seen['market'] else 0)


if __name__ == '__main__':
    main()
