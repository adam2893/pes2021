#!/usr/bin/env python3
"""Spec: the competitions the user's club is paid for (Competition_UserClub_ListCompetitions 0x141522010), their place code
(Competition_Regulation_PlaceOfTeam 0x1415794C0) and prize (Finance_PrizeForStage 0x141566F10), and the play-off a league leads to (0x1414CA760,
0x1414CAA00), under emulation against the production port (`oracle_prod objectives`, command `prizes`) on EditData captures.

Per capture the user's club is the captured one and, in turn, clubs of every first-league regulation (EditData +0x1787AD4 and every team's +0x41D, as
ML_UserClub_Set writes them), with the runtime block of the same stop (editNN_x.bin and rtNN_x.bin side by side), and the date is the captured one and the last day of the season (30 June, 30 December) so that leagues have ended.

usage: spec_user_prizes.py <exe> <oracle_prod> <edit.bin>... [--clubs N per league]
"""
from __future__ import annotations

import collections
import os
import random
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu  # noqa: E402
from spec_objectives import DATE, REG_COUNT, REG_SIZE, REGS, TEAM_COUNT, TEAM_SIZE, TEAMS, Driver, u16, u32  # noqa: E402
from state import Capture, define_kickoff_table, define_mode_manager, define_static_globals, map_editdata  # noqa: E402

LIST, PLACE, PRIZE, PLAYOFF9, PLAYOFF10, COMPLETE = 0x141522010, 0x1415794C0, 0x141566F10, 0x1414CA760, 0x1414CAA00, 0x141546C70
USER_CLUB, USER_FLAG, SEASON = 0x1787AD4, 0x41D, 0x16F0724


def main() -> None:
    a = sys.argv[1:]
    per_league = 2
    if '--clubs' in a:
        i = a.index('--clubs'); per_league = int(a[i + 1]); del a[i:i + 2]
    exe = a[0]
    d = Driver(a[1], exe)
    count, bad = collections.Counter(), []
    for path in a[2:]:
        raw, name = open(path, 'rb').read(), os.path.basename(path)
        e = Emu(exe, footprint=False)
        e.replace_allocator()
        rt = os.path.join(os.path.dirname(path), name.replace('edit', 'rt', 1))
        base = map_editdata(e, Capture(name, path, 0x7FF4DA750010, 'any address: the code reaches EditData through the owner',
                                       {0x78: (rt, 0x7FF4F9880010, 'owner+0x78 runtime block of the same stop')}), raw)
        define_mode_manager(e); define_static_globals(e)
        define_kickoff_table(e)
        buf = e.synthetic('arguments', 0x60)
        e.define(buf, bytes(0x60), 'arguments', 'an empty vector, a date and two words')
        def call(fn, *args) -> int:
            r = e.call(fn, *args)
            if not r.ok: raise RuntimeError('%#x: %s' % (fn, r.stop))
            return r.rax
        d.ask('load ' + path)
        leagues = collections.defaultdict(list)
        for c in d.ask('clubs'): leagues[int(c[2])].append(int(c[1]))
        rnd = random.Random(name)
        clubs = [u32(raw, USER_CLUB)] + [h for l in leagues.values() for h in rnd.sample(l, min(per_league, len(l)))]
        team_at = {u32(raw, TEAMS + TEAM_SIZE * i): TEAMS + TEAM_SIZE * i for i in range(u32(raw, TEAM_COUNT))}
        def put(at: int, data: bytes) -> None:
            e.write(base + at, data); d.send('patch %x %s' % (at, data.hex()))
        today = u32(raw, DATE)
        year = today & 0xFFFF
        dates = [today] + [year | 6 << 16 | 30 << 24, year | 12 << 16 | 30 << 24]
        for n, club in enumerate(clubs):
            for at in team_at.values(): put(at + USER_FLAG, b'\xff')
            put(team_at[club] + USER_FLAG, b'\0')
            put(USER_CLUB, struct.pack('<I', club))
            for date in dates:
                put(DATE, struct.pack('<I', date))
                put(SEASON, struct.pack('<I', year - 1 | 7 << 16 | 1 << 24))
                rows = d.ask('prizes')
                port = [tuple(map(int, r[1:])) for r in rows if r[0] == 'P']
                e.write(buf, bytes(0x20) + struct.pack('<I', year - 1 | 7 << 16 | 1 << 24))
                call(LIST, buf, buf + 0x20)
                begin, end = struct.unpack('<2Q', e.read(buf, 16))
                game = []
                for (reg,) in struct.iter_unpack('<H', e.read(begin, end - begin)) if end > begin else ():
                    stage = call(PLACE, reg, club) & 0xFF
                    e.write(buf + 0x40, struct.pack('<2I', stage, club))
                    game.append((reg, stage, struct.unpack('<i', struct.pack('<I', call(PRIZE, reg, buf + 0x40, buf + 0x44) & 0xFFFFFFFF))[0]))
                count['lists'] += 1
                count['competitions'] += len(game)
                for reg, stage, prize in game: count['league places' if stage >= 12 else 'cup places'] += 1
                # A regulation whose last round is dated today or, with a moved date, not played: the game takes its place from the runtime record, which
                # the port leaves for the day it is complete. Only its listing is compared.
                unfinished = {reg for reg, _, _ in game if not call(COMPLETE, reg) & 0xFF}
                count['not complete'] += len(unfinished)
                game, port = ([(x[0],) if x[0] in unfinished else x for x in l] for l in (game, port))
                if game != port: bad.append((name, hex(club), hex(date), 'game', game, 'port', port))
                if n == 0 and date == today:
                    for r in rows:
                        if r[0] != 'L': continue
                        want = [call(f, int(r[1])) & 0xFFFF for f in (PLAYOFF9, PLAYOFF10)]
                        count['play-off links'] += 1
                        if [int(x) & 0xFFFF for x in r[2:]] != want: bad.append((name, 'play-off', r, want))
                        count['with a play-off'] += want != [0xFFFF, 0xFFFF]
        print(name, dict(count), 'mismatches', len(bad), flush=True)
    for x in bad[:8]: print(x)
    print('mismatches', len(bad))
    sys.exit(bool(bad))


if __name__ == '__main__':
    main()
