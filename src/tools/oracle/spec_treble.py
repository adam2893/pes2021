#!/usr/bin/env python3
"""Spec: the message for a club that has won its league, its national cup and its continental cup in one season (0x140FC7290, ids 0x5D and 0x61)
under emulation against the production port (`oracle_prod objectives`, command `treble`) on edited EditData captures.

Per capture the user's club is, in turn, the winner of every first-division league, the winner of each half of a two-part one and one other club. Each is
run as it is and with the national cup, the continental cup, or both handed to it: in the records of the cup's matches and rounds and its team list, the club takes the
place of the cup's winner and the winner the club's. The league, the halves and the cups' state stay as captured. The store starts empty and the season's
mark clear, and set in one more run. No capture with the runtime block holds a finished two-part league, so on a season-end state one is made: a
finished league becomes the two-part one, two others its halves (regulation row: period and country), or two finished cups its championship play-offs
(they take the numbers the original's table links to league 119). Compared: the message id (or none) and the mark. The report counts the outcomes:
both ids must occur.

usage: spec_treble.py <exe> <oracle_prod> <edit.bin>...  (rtNN_x.bin of the same stop beside each capture)
"""
from __future__ import annotations

import collections
import os
import random
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu  # noqa: E402
from spec_objectives import CLUB_JOB, MATCHES, MATCH_SIZE, REG_COUNT, REG_SIZE, REGS, TEAM_COUNT, TEAM_SIZE, TEAMS, Driver, u16, u32  # noqa: E402
from state import Capture, define_kickoff_table, define_mode_manager, define_static_globals, map_editdata  # noqa: E402

TREBLE, NATIONAL_CUP, WINNER, COMPLETE, STANDINGS = 0x140FC7290, 0x141542CC0, 0x14151B3E0, 0x141546C70, 0x14158B6F0
STORE, RECORD, RECORDS, NOTED = 0x1798AB0 + 0x80A98, 0x38, 200, 0x181ED20
MATCH_COUNT = 13000
ROUNDS, ROUND_SIZE = 0xD65F64, 0x208  # the rounds' records with their pairs; a regulation's indices: row +0x88, their number +0x300 bits 19..24
SLOTS, SLOT_SIZE, SLOT_COUNT = 0x2EC, 0x14, 15  # a team's results per competition
USER_CLUB, USER_FLAG = 0x1787AD4, 0x41D  # as ML_UserClub_Set writes them, with the manager's club
FREE = struct.pack('<I3QI2HI2HI2HI', 0xFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFFFFFF, 0xFFFF, 0, 0xFFFFFFFF, 0, 0, 0xFFFF, 0xFFFF, 0, 0xFFFF)


def main() -> None:
    exe, driver, *paths = sys.argv[1:]
    d = Driver(driver, exe)
    count, bad = collections.Counter(), []
    for path in paths:
        raw, name = open(path, 'rb').read(), os.path.basename(path)
        e = Emu(exe, footprint=False)
        e.replace_allocator()
        rt = os.path.join(os.path.dirname(path), name.replace('edit', 'rt', 1))
        base = map_editdata(e, Capture(name, path, 0x7FF4DA750010, 'any address: the code reaches EditData through the owner',
                                       {0x78: (rt, 0x7FF4F9880010, 'owner+0x78 runtime block of the same stop')}), raw)
        define_mode_manager(e); define_static_globals(e); define_kickoff_table(e)
        buf = e.synthetic('out', 0x10)
        e.define(buf, bytes(0x10), 'out', 'a team handle')

        def call(fn, *args) -> int:
            r = e.call(fn, *args)
            if not r.ok: raise RuntimeError('%s %#x: %s' % (name, fn, r.stop))
            return r.rax

        def winner(reg: int) -> int:
            call(WINNER, buf, reg)
            return u32(e.read(buf, 4), 0)

        edited: dict[int, bytes] = {}

        def put(at: int, data: bytes) -> None:
            edited[at] = raw[at:at + len(data)]
            e.write(base + at, data); d.send('patch %x %s' % (at, data.hex()))

        table: list[tuple[int, bytes]] = []  # standings rows changed in the runtime block

        def restore() -> None:
            while table: e.write(*table.pop())
            for at, data in list(edited.items()): put(at, data)
            edited.clear()

        d.ask('load ' + path)
        team_at = {u32(raw, TEAMS + TEAM_SIZE * i): TEAMS + TEAM_SIZE * i for i in range(u32(raw, TEAM_COUNT))}
        captured = u32(raw, USER_CLUB)
        regs = {u16(raw, REGS + REG_SIZE * i): REGS + REG_SIZE * i for i in range(u32(raw, REG_COUNT))}
        parts = collections.defaultdict(list)  # regulation -> itself and the regulations under it
        for reg, at in regs.items():
            top = reg
            while top in regs and u16(raw, regs[top] + 0x76) in regs: top = u16(raw, regs[top] + 0x76)
            parts[top].append(reg)
        matches = collections.defaultdict(list)
        for i in range(MATCH_COUNT):
            at = MATCHES + MATCH_SIZE * i
            matches[u16(raw, at + 4)].append(at)
        rounds = collections.defaultdict(list)
        for reg, at in regs.items():
            for k in range(u32(raw, at + 0x300) >> 19 & 0x3F): rounds[reg].append(ROUNDS + ROUND_SIZE * u32(raw, at + 0x88 + 4 * k))

        def slot(club: int, *reg: int) -> int:  # the club's first entry for a competition (0xFFFF: a free one)
            at = [team_at[club] + SLOTS + SLOT_SIZE * k for k in range(SLOT_COUNT)]
            return next(a for a in at if u16(e.read(base + a, 2), 0) in reg)

        def give(cup: int, club: int) -> None:
            old = winner(cup)
            for reg in parts[cup]:
                teams = [regs[reg] + 0x170 + 4 * k for k in range(raw[regs[reg] + 0x30A] & 0x7F)]
                for at in teams + [m + side for m in matches[reg] for side in (0x14, 0x18)] + [m + k for m in rounds[reg] for k in range(0, ROUND_SIZE - 4, 4)]:
                    h = u32(raw, at)
                    if h in (old, club): put(at, struct.pack('<I', club if h == old else old))
            if u32(raw, regs[cup] + 0x84) == 1:
                mine, his = slot(club, cup, 0xFFFF), slot(old, cup)
                if mine != his:
                    a, b = e.read(base + mine, SLOT_SIZE), e.read(base + his, SLOT_SIZE)
                    put(mine, b); put(his, a)
                rows = call(STANDINGS, cup)
                for at in range(rows, rows + 20 * u32(e.read(rows + 960, 4), 0), 20):
                    h = u32(e.read(at, 4), 0)
                    if h in (old, club): table.append((at, e.read(at, 4))); e.write(at, struct.pack('<I', club if h == old else old))
            count['cups given' if winner(cup) == club else 'cups without a winner'] += 1

        clubs = collections.defaultdict(list)
        for c in d.ask('clubs'):
            if int(c[4]) == 1: clubs[int(c[2]), int(c[3]), int(c[5])].append(int(c[1]))
        halves = collections.defaultdict(list)  # country -> the regulations of the halves and the play-offs
        for reg, at in regs.items():
            if (u32(raw, at + 0x308) >> 23 & 0x3F) in (7, 8, 9, 10): halves[u32(raw, at + 0x30C) >> 7 & 0x3F].append(reg)

        def start(club: int, noted: bool = False) -> None:
            put(team_at[captured] + USER_FLAG, b'\xff')
            put(team_at[club] + USER_FLAG, raw[team_at[captured] + USER_FLAG:][:1])
            for at in (CLUB_JOB, USER_CLUB): put(at, struct.pack('<I', club))
            put(STORE, FREE * RECORDS)
            put(NOTED, struct.pack('<I', u32(raw, NOTED) & ~(1 << 29) | noted << 29))

        def compare(kind: str, *what) -> None:
            call(TREBLE)
            game = u32(e.read(base + STORE, 4), 0)
            game = (0 if game == 0xFF else game, u32(e.read(base + NOTED, 4), 0) >> 29 & 1)
            port = tuple(map(int, d.ask('treble')[0][1:]))
            count[kind] += 1
            count['%#x' % game[0] if game[0] else 'none'] += 1
            if game != port: bad.append((name, kind, *what, 'game', game, 'port', port))

        known = {h for v in clubs.values() for h in v}
        rnd = random.Random(name)
        for (league, period, area), members in clubs.items():
            for club in {h for reg in [league] + (halves[area] if period == 6 else []) if (h := winner(reg)) in members} | {rnd.choice(members)}:
                cups = [c for c in (call(NATIONAL_CUP, league) & 0xFFFF, 4, 10, 16) if c in parts]
                for given in ([], cups[:1], cups[1:], cups, None):
                    restore()
                    start(club, given is None)
                    for cup in cups if given is None else given: give(cup, club)
                    compare('captured', 'league', league, 'club %#x' % club, 'given', given)

        def row(reg: int, period: int, area: int) -> None:
            at = regs[reg]
            put(at + 0x308, struct.pack('<I', u32(raw, at + 0x308) & ~(0x3F << 23) | period << 23))
            put(at + 0x30C, struct.pack('<I', u32(raw, at + 0x30C) & ~(0x3F << 7) | area << 7))

        def renumber(a: int, b: int) -> None:
            for x, y in ((a, b), (b, a)):
                put(regs[x], struct.pack('<H', y))
                for at in matches[x]: put(at + 4, struct.pack('<H', y))
                for at in rounds[x]:  # its number, and those in the references {regulation, round} of the pairs
                    for k in range(0, ROUND_SIZE - 4, 4):
                        if u16(raw, at + k) == x and (k == 0 or 0x2D <= u16(raw, at + k + 2) < 0x80): put(at + k, struct.pack('<H', y))
                for at in regs.values():
                    if u16(raw, at + 0x76) == x: put(at + 0x76, struct.pack('<H', y))

        restore()
        done = [r for r in regs if call(COMPLETE, r) & 0xFF]
        single = [r for r in done if u32(raw, regs[r] + 0x84) == 1 and any(k[0] == r and k[1] == 1 for k in clubs)]
        for league in single if len(single) > 2 and 4 in done and 119 in regs else []:
            area, cup = u32(raw, regs[league] + 0x30C) >> 7 & 0x3F, call(NATIONAL_CUP, league) & 0xFFFF
            if cup not in done: continue
            others = {'halves': [r for r in single if r > league][:2],
                      'play-offs': [c for c in done if c not in (cup, 4) and u32(raw, regs[c] + 0x84) == 3 and winner(c) in known][:2]}
            members = next(v for k, v in clubs.items() if k[0] == league)
            for kind, two in others.items():
                if len(two) < 2: continue
                for club in (winner(league), rnd.choice(members)):
                    for given in ([cup, 4], [cup, 4, two[0]], [cup, 4, two[1]], [cup, 4, *two], [4, *two]):
                        restore()
                        start(club)
                        for c in given: give(c, club)
                        for r, period in zip([league, *two], (6, 7, 8) if kind == 'halves' else (6, 9, 10)): row(r, period, area)
                        if kind == 'play-offs':
                            for x, y in zip([league, *two], (119, 160, 161)): renumber(x, y)
                        compare(kind, 'league', league, two, 'club %#x' % club, 'given', given)
                        restore()
        print(name, dict(count), 'mismatches', len(bad), flush=True)
    for x in bad[:8]: print(x)
    print('mismatches', len(bad))
    d.send('quit')
    sys.exit(bool(bad) or not (count['0x5d'] and count['0x61']))


if __name__ == '__main__':
    main()
