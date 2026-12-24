#!/usr/bin/env python3
"""Spec: the scorer tables, the season awards and the eleven of the month built by the original code on a captured state vs production.

Probe 77 shows finished tables, but its EditData holds the squads, standings and matches of the day of the dump, not of the day the tables were made.
Here the original builders run on that same EditData, so both sides see one state:

  scorers  CompeResult_GoalAssist_Build 0x140FBD080 for every competition with a runtime entry: all rows of both tables (player, team, value, rank).
           The captured tables are emptied first, so a competition the builder leaves alone counts as an empty table. The game asks the builder only
           for competitions with a match on the day (0x140FB8690): one without any match is compared with its captured table instead.
  awards   CompeResult_SeasonAwards 0x140FBFBE0 for every complete competition that gives awards, on the day of its last match: all entries in order.
  month    CompeResult_MonthlyEleven 0x140FC4DC0 on the date of the captured eleven: all entries in order.
  stars    Finance_Player_StarTerms 0x141568D00 for every player of class 5 or higher. It adds 0.10 for each league whose best player he is and 0.30 or
           0.15 for a player of the year (EditData +0x1824478); the second part is not ported and is counted apart. Production gets the best players
           of the captured award tables of the last finished seasons (0x14157C6A0): EditData does not hold those seasons' matches any more.

The builders' own object is never defined: a read of it stops the run. The runtime block (owner +0x78) is rt77_N.bin of the same stop.

usage: spec_awards.py <exe> <oracle_prod> <probe77 cap dir> [dump numbers...]
"""
from __future__ import annotations

import collections
import datetime
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu  # noqa: E402
from spec_day_rules import BASE, RUNTIME, Driver, u32  # noqa: E402
from spec_scout_step import powf_square  # noqa: E402
from state import Capture, define_kickoff_table, define_mode_manager, define_static_globals, map_editdata  # noqa: E402

BUILD, GOALS, ASSISTS, SEASON, AWARDS, MONTH = 0x140FBD080, 0x14158B690, 0x14158B670, 0x140FBFBE0, 0x14157C680, 0x140FC4DC0
STARS, FINISHED, CLASS, WINNERS, WINNER = 0x141568D00, 0x14157C6A0, 0x141517BC0, 0x1824478, 0x17D8
PLAYER_SIZE, PLAYER_COUNT = 0x17C, 0xD0BCE8
COMPLETE, HAS_TABLE = 0x141546C70, 0x141548320
REGS, REG_SIZE, REG_COUNT = 0xC12E9C, 0x314, 0xD0BCF4
MATCHES, MATCH, MATCH_COUNT = 0xE9FF08, 0x254, 13000
TODAY, MONTH_COPY, FREE = 0x1642A1C, 0x1836370, 14


def entries(b: bytes) -> list[tuple]:
    rows = [struct.unpack_from('<iI4xIHH', b, 4 + 20 * k) for k in range(92)]
    return [r for r in rows if r[0] != FREE]


def main() -> None:
    exe, driver, folder = sys.argv[1:4]
    seen, bad = collections.Counter(), 0
    for n in [int(x) for x in sys.argv[4:]] or range(1, 9):
        path = os.path.join(folder, 'edit77_%d.bin' % n)
        raw, runtime = open(path, 'rb').read(), open(os.path.join(folder, 'rt77_%d.bin' % n), 'rb').read()
        d = Driver(driver, path, exe)
        e = Emu(exe, footprint=False)
        e.replace_allocator()
        e.import_handlers['powf'] = powf_square
        base = map_editdata(e, Capture('probe 77 dump %d' % n, path, BASE, 'any address: the code reaches EditData through the owner', {
            0x78: (os.path.join(folder, 'rt77_%d.bin' % n), RUNTIME, 'runtime block of the same stop')}), raw)
        define_mode_manager(e); define_static_globals(e); define_kickoff_table(e)

        def set_today(year: int, month: int, day: int) -> None:  # {u16 day of the year from 0, u16 year, u32 days in the year, u16 year, u8 month, u8 day}
            first = datetime.date(year, 1, 1)
            e.write(base + TODAY, struct.pack('<HHIHBB', (datetime.date(year, month, day) - first).days, year, (datetime.date(year + 1, 1, 1) - first).days, year, month, day))

        builder = e.synthetic('builder object', 0x100)
        vec, items = e.alloc(0x20), e.alloc(0x400)

        def run(fn: int, regs: list[int], what: str) -> None:
            e.write(items, struct.pack('<%dH' % len(regs), *regs)); e.write(vec, struct.pack('<3Q', items, items + 2 * len(regs), items + 2 * len(regs)))
            c = e.call(fn, builder, vec)
            if not c.ok: print('stopped', n, what, c.stop, e.refused[-2:]); sys.exit(1)

        def compare(kind: str, reg: int, game: list, port: list) -> None:
            nonlocal bad
            seen[kind + ': compared'] += 1; seen[kind + ': rows'] += len(game); seen[kind + ': empty'] += not game
            if game != port:
                bad += 1; seen[kind + ': DIFFERENT'] += 1
                at = next((k for k, (a, b) in enumerate(zip(game, port)) if a != b), min(len(game), len(port)))
                if bad <= 20: print('DIFFERS', n, kind, 'competition', reg, 'rows', len(game), len(port), 'first', at, game[at:at + 2], port[at:at + 2])

        regs = [struct.unpack_from('<H', raw, REGS + REG_SIZE * i)[0] for i in range(u32(raw, REG_COUNT))]
        regs = [r for r in regs if e.call(GOALS, r).rax and e.call(HAS_TABLE, r).rax & 0xFF]
        last = {}
        for i in range(MATCH_COUNT):
            o = MATCHES + i * MATCH
            if struct.unpack_from('<H', raw, o)[0] == 0xFFFF: continue
            reg, date = u32(raw, o + 4) & 0xFFFF, struct.unpack_from('<HBB', raw, o + 8)  # year, month, day
            if date[2] and date > last.get(reg, (0, 0, 0)): last[reg] = date
        captured = {(r, g): u32(e.read(e.call(g, r).rax + 0x320, 4), 0) for r in regs for g in (GOALS, ASSISTS)}
        for r in regs:
            for getter in (GOALS, ASSISTS): e.write(e.call(getter, r).rax + 0x320, bytes(4))
        run(BUILD, regs, 'scorers')
        for reg in regs:
            for kind, getter in ((0, GOALS), (1, ASSISTS)):
                at = e.call(getter, reg).rax
                block = e.read(at, 0x328)
                game = [struct.unpack_from('<I4xIiH', block, 20 * k) for k in range(u32(block, 0x320))]
                port = d.ask('scorers %d %d' % (reg, kind))
                if reg not in last and captured[reg, getter] == 0: game = []; seen['scorers: no match yet, captured table empty'] += 1
                compare('scorers', reg, game, list(zip(*[iter(port)] * 4)))

        best = []
        for reg in regs:
            at = e.call(FINISHED, reg).rax
            if at: best += [x for r in entries(e.read(at, 4 + 92 * 20)) if r[0] == 0 for x in (reg, r[1])]
        port = dict(zip(*[iter(d.ask('stars %d %s' % (len(best) // 2, ' '.join(map(str, best)))))] * 2))
        of_year = collections.Counter()
        for k in range(6):
            kind, ref = struct.unpack_from('<I4xQ', raw, WINNERS + k * WINNER)
            if kind < 4 and ref >> 32: of_year[ref & 0xFFFF] += 30 if kind == 0 else 15
        for i in range(u32(raw, PLAYER_COUNT)):
            ref = struct.unpack_from('<Q', raw, i * PLAYER_SIZE + 0x2C)[0]
            if not ref >> 32 or e.call(CLASS, base + i * PLAYER_SIZE).rax & 0xFFFFFFFF < 5: continue
            c = e.call(STARS, ref)
            if not c.ok: print('stopped', n, 'stars', i, c.stop, e.refused[-2:]); sys.exit(1)
            game = round(struct.unpack('<f', struct.pack('<I', c.xmm0 & 0xFFFFFFFF))[0] * 100)
            state = u32(raw, i * PLAYER_SIZE + 0x13C) & 0xF
            ours = 0 if state in (1, 3) else port.get(i, 0)
            years = 0 if state in (1, 3) else of_year[i]
            seen['stars: players'] += 1; seen['stars: best of a league'] += ours > 0; seen['stars: player of the year, not ported'] += years > 0
            if game != ours + years: bad += 1; print('DIFFERS', n, 'stars', i, 'game', game, 'port', ours, 'of the year', years)

        rebuilt = e.read(RUNTIME, len(runtime))
        for reg in regs:
            if reg not in last or e.call(COMPLETE, reg).rax & 0xFF == 0: continue
            port = d.ask('awards %d' % reg)
            at = e.call(AWARDS, reg).rax
            if not at:
                seen['awards: competition gives none'] += 1
                if port: bad += 1; print('DIFFERS', n, 'awards', reg, 'the game gives none', port[:5])
                continue
            for k in range(92): e.write(at + 4 + 20 * k, struct.pack('<iII', FREE, 0xFFFF, 0) + e.read(at + 16 + 20 * k, 8))  # as on the day before
            set_today(*last[reg])
            run(SEASON, [reg], 'awards')
            compare('awards', reg, entries(e.read(at, 4 + 92 * 20)), list(zip(*[iter(port)] * 5)))
            e.write(base, raw); e.write(RUNTIME, rebuilt)

        month = struct.unpack_from('<H', raw, MONTH_COPY)[0]
        if month != 0xFFFF:
            set_today(*struct.unpack_from('<HBB', raw, MONTH_COPY + 0x744))
            run(MONTH, [month], 'month')
            game, before = entries(e.read(base + MONTH_COPY, 4 + 92 * 20)), entries(raw[MONTH_COPY:MONTH_COPY + 4 + 92 * 20])
            compare('month', month, game, list(zip(*[iter(d.ask('month %d' % month))] * 5)))
            print('  month, dump %d competition %d: original on this state %s the captured eleven' % (n, month, 'gives' if game == before else 'does not give'))
        print('dump %d done, %d different' % (n, bad), flush=True)
    for k, v in sorted(seen.items()): print('  %6d  %s' % (v, k))
    print('different %d' % bad)
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()
