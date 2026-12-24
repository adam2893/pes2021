#!/usr/bin/env python3
"""Spec: the owner objectives' conditions (OwnerObjective_CanActivate 0x140EC35A0 and OwnerObjective_Evaluate 0x140EC34B0, every id's Judge and
Request object) under emulation against the production port (ml::objective_classes, `oracle_prod objectives`) on edited EditData captures.

Per capture the managed club (EditData +0x1798AB0) is set in turn to the capture's own club and to clubs of every kind of league (one league,
split leagues, second divisions, leagues with two stages); per club the presentation block holds no match or one of the club's matches. Each state
also edits what the conditions read: the league streaks, the objective records, the setup's calendar type (as the setup stores it for that club) and the date
(days of the calendar events the conditions ask for). EditData +0x1795D24 ("the manager changed club", id 1) stays 0: the port has no club
change. Both sides get the same bytes. The captures need the runtime block of the same stop beside them (editNN_x.bin and
rtNN_x.bin): the positions of finished leagues are read from it.

Compared: the Judge's return value and output fields, the Request's result bytes, regulation and counter, at counters 0 to 5. The report counts,
per id, the states where the Judge fired and where the Request decided each way: a class whose branches never ran is listed.

usage: spec_objectives.py <exe> <oracle_prod> <classes.txt> <edit.bin>... [--states N] [--ids a,b,...]
"""
from __future__ import annotations

import collections
import os
import random
import re
import struct
import subprocess
import sys

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu  # noqa: E402
from state import Capture, define_kickoff_table, define_mode_manager, define_static_globals, map_editdata  # noqa: E402

CAN_ACTIVATE, EVALUATE, ALT_BELOW = 0x140EC35A0, 0x140EC34B0, 0x140EA19F0  # Random_GlobalAlt_Below: replaced by 0 (the port gets no generator)
RECORDS, RECORD_SIZE, IDS = 0x1434C4630, 0x38, 89
BLOCK, SIDES = 0x35960, 0x138  # owner +0x50 object: the presentation block and its two team records
TEAMS, TEAM_SIZE, TEAM_COUNT = 0xADF4BC, 0x690, 0xD0BCEC
REGS, REG_SIZE, REG_COUNT = 0xC12E9C, 0x314, 0xD0BCF4
MATCHES, MATCH_SIZE = 0xE9FF08, 0x254
OBJECTIVES, OBJECTIVE_SIZE = 0x1818404, 0x2C
WORLDS_BEST = 0x1824480  # the first published place of the World's player of the year
CALENDAR_TYPE, RATING = 0x1415762A0, 0x141519780  # Regulation_GetCalendarType, Team_GetRatingValue
TODAY, SETTING, CLUB_JOB, STREAKS = 0x1642A1C, 0x1795D20, 0x1798AB0, 0x17B5784
CALENDAR, ROW, SLOTS, NSLOTS = 0x16038A8, 0x2C4, 0x234, 18
# Request 1 (WeekLater) asks how long the manager has been at the club; its Judge never fires without a club change, so it is not ported.
NOT_PORTED = {('Q', 1)}


def date_words(d: int) -> bytes:
    """The two date fields of the career clock: {u16 day of the year from 0, u16 year, u32 days in the year, u16 year, u8 month, u8 day}."""
    import datetime
    year, month, day = d & 0xFFFF, d >> 16 & 0xFF, d >> 24
    first = datetime.date(year, 1, 1)
    return struct.pack('<HHIHBB', (datetime.date(year, month, day) - first).days, year, (datetime.date(year + 1, 1, 1) - first).days, year, month, day)


def u16(b, o): return struct.unpack_from('<H', b, o)[0]
def u32(b, o): return struct.unpack_from('<I', b, o)[0]


def qsort_values(e: Emu):
    """qsort of Team_GetRatingValue's 40 squad values with the comparator 0x14152CB10 (b - a on the 4-byte element): the element is its whole key,
    so the result does not depend on the algorithm. Any other comparator or size is refused (the run stops)."""
    base, n, size, cmp = e.reg('rcx'), e.reg('rdx'), e.reg('r8'), e.reg('r9')
    if cmp != 0x14152CB10 or size != 4: return False
    e.write(base, struct.pack('<%di' % n, *sorted(struct.unpack('<%di' % n, e.read(base, 4 * n)), reverse=True)))
    return None


class Driver:
    def __init__(self, path: str, exe: str, mode: str = 'objectives') -> None:
        self.p = subprocess.Popen([path, mode, exe], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def send(self, line: str) -> None: self.p.stdin.write(line + '\n')

    def ask(self, line: str) -> list[list[str]]:
        self.send(line); self.p.stdin.flush()
        rows = []
        while True:
            s = self.p.stdout.readline()
            if not s: raise RuntimeError('driver ended')
            if s == 'end\n': return rows
            rows.append(s.split())


def event_days(b: bytes, kinds: tuple[int, ...]) -> dict[int, int]:
    out = {}
    for d in range(365):
        for s in range(NSLOTS):
            v = struct.unpack_from('<Q', b, CALENDAR + ROW * d + SLOTS + 8 * s)[0]
            if v & 0xFFFF in kinds: out[v & 0xFFFF] = v >> 32
    return out


def main() -> None:
    a = sys.argv[1:]
    def option(name, default):
        if name not in a: return default
        i = a.index(name); v = a[i + 1]; del a[i:i + 2]
        return v
    states = int(option('--states', '40'))
    only = {int(x) for x in option('--ids', '').split(',') if x}
    exe, driver, classes = a[:3]
    judges, requests = {}, {}
    for line in open(classes):
        m = re.match(r'\s*([0-9a-f]{9})\s+\S+@Owner\w+Task(Judge|Request)@.*users (.*)', line)
        if m:
            for user in m[3].split():
                (judges if m[2] == 'Judge' else requests)[int(user.split('/')[0])] = int(m[1], 16)
    d = Driver(driver, exe)
    seen, bad, missing, total = collections.defaultdict(collections.Counter), collections.defaultdict(list), set(), 0
    for path in a[3:]:
        name, raw = os.path.basename(path), open(path, 'rb').read()
        e = Emu(exe, footprint=False)
        e.replace_allocator()
        rt = os.path.join(os.path.dirname(path), name.replace('edit', 'rt', 1))
        cap = Capture(name, path, 0x7FF4DA750010, 'any address: the code reaches EditData through the owner',
                      {0x78: (rt, 0x7FF4F9880010, 'owner+0x78 runtime block of the same stop')})
        base = map_editdata(e, cap, raw)
        owner = struct.unpack('<Q', e.read(0x143705E10, 8))[0]
        system = e.synthetic('system data', 0x40000)
        e.define(owner + 0x50, struct.pack('<Q', system), 'owner+0x50', 'the presentation block is owner +0x50 +0x35960 (probe 74)')
        e.define(system + BLOCK, bytes(0x14), 'presentation block', 'set before every call')
        e.define(system + BLOCK + SIDES, bytes(2 * TEAM_SIZE), 'presentation block sides', "the two sides' team records (Match_GetTeamHandleAt 0x1414C1180), set before every call")
        define_mode_manager(e); define_static_globals(e); define_kickoff_table(e)
        # The records table as the game builds it at startup (probe 62b): object pointers, the definition's flag, the latch. The objects hold a
        # vtable and their output fields.
        table = bytearray(RECORD_SIZE * IDS)
        obj = {}
        for i in range(IDS):
            for slot, kind in ((0x10, judges), (0x18, requests)):
                if i not in kind: continue
                va = e.synthetic('condition object', 0x28)
                e.define(va, struct.pack('<Q', kind[i]) + bytes(0x20), 'condition object %d' % i, 'class of the id, probe 62b')
                obj[i, slot] = va
                struct.pack_into('<Q', table, RECORD_SIZE * i + slot, va)
            struct.pack_into('<I', table, RECORD_SIZE * i + 0x30, 1 if i < 41 else 2 if i < 55 else 0)
        e.define(RECORDS, bytes(table), 'objective records', 'pointers from the classes of probe 62b, flags from OwnerObjective_DefinitionTable_Init')
        e.replace(ALT_BELOW, lambda em: em.reg('rax', 0))
        e.import_handlers['qsort'] = qsort_values
        out = e.synthetic('out', 0x40)
        e.define(out, bytes(0x40), 'out', 'caller buffer')
        rnd = random.Random(name)
        d.ask('load ' + path)
        league = {}
        for c in d.ask('clubs'): league.setdefault(int(c[1]), (int(c[2]), int(c[3]), int(c[4]), int(c[5])))
        for h, row in {int(c[1]): c for c in d.ask('clubs')}.items():  # the rating the ranks are made of (Team_GetRatingValue, type 6)
            e.write(out, struct.pack('<3I', h, 6, 0))
            r = e.call(RATING, out, out + 4, out + 8)
            if not r.ok: raise RuntimeError('rating of %#x: %s' % (h, r.stop))
            total += 1
            seen['R', 0]['equal' if r.rax & 0xFF == int(row[6]) else 'differs'] += 1
            if r.rax & 0xFF != int(row[6]): bad['R', 0].append((name, hex(h), 'league', int(row[2]), 'game', r.rax & 0xFF, 'port', int(row[6])))
        by_kind = collections.defaultdict(list)
        for h, (reg, period, top, area) in league.items(): by_kind[period, top, reg if period != 1 or top == 2 else 0].append(h)
        own = u32(raw, CLUB_JOB)
        clubs = ([own] if own in league else []) + [rnd.choice(v) for v in by_kind.values() for _ in range(2)]
        days = event_days(raw, (0x20, 0x1B))
        team_at = {u32(raw, TEAMS + TEAM_SIZE * i): TEAMS + TEAM_SIZE * i for i in range(u32(raw, TEAM_COUNT))}
        edited: dict[int, bytes] = {}
        def put(at: int, data: bytes) -> None:
            edited[at] = data
            e.write(base + at, data); d.send('patch %x %s' % (at, data.hex()))
        for n in range(states):
            for at, data in list(edited.items()): put(at, raw[at:at + len(data)])
            edited.clear()
            club = clubs[n % len(clubs)]
            put(CLUB_JOB, struct.pack('<I', club))
            # As the setup stores it (Competition_MLSetup_BuildRankings 0x1412695B0): the calendar type of the club's league, 1 for type 5.
            r = e.call(CALENDAR_TYPE, league[club][0])
            if not r.ok: raise RuntimeError('calendar type: %s' % r.stop)
            put(SETTING, struct.pack('<I', 1 if r.rax & 0xFFFFFFFF == 5 else r.rax & 0xFFFFFFFF))
            wins, losses = rnd.choice((0, 4, 9, 14, 19, 24, 29, 34, 39, 44)), rnd.choice((0, 3, 6))
            if rnd.random() < 0.5: wins = 0
            put(STREAKS, struct.pack('<IH', u32(raw, STREAKS) & ~0xFFF | wins, losses))
            for i in (7, 8, 9, 42, 43, 44, 45, 86, 87):
                at = OBJECTIVES + OBJECTIVE_SIZE * i
                put(at, struct.pack('<I', rnd.choice((0, 1, 2, 3))))
                put(at + 0xC, struct.pack('<H', rnd.choice({7: (83, 84, 85, 0xFFFF)}.get(i, (4, 6, 10, 16, 34, 0xFFFF)))))
            put(OBJECTIVES + OBJECTIVE_SIZE * 86 + 0x20, struct.pack('<I', rnd.randrange(1, 20) << 6))
            if days and rnd.random() < 0.5: put(TODAY, date_words(rnd.choice(list(days.values()))))
            if rnd.random() < 0.3:  # the World's player of the year is one of the club's (id 40)
                squad = [struct.unpack_from('<Q', raw, team_at[club] + 332 + 8 * k)[0] for k in range(11)]
                put(WORLDS_BEST, struct.pack('<Q', rnd.choice(squad)))
            mine = [list(map(int, r[1:])) for r in d.ask('matches %d' % club)]
            mine = [x for x in mine if all(h in team_at for h in struct.unpack_from('<2I', raw, MATCHES + MATCH_SIZE * x[0] + 0x14))]  # both sides known
            m = rnd.choice(mine) if mine and rnd.random() < 0.85 else None
            if m and rnd.random() < 0.5:  # the rounds the conditions name: the first match, or one of a cup
                pick = [x for x in mine if x[2] == 0 or x[2] >= 0x2E]
                m = rnd.choice(pick) if pick else m
            rec, reg, rd, leg = m[:4] if m else (0xFFFF, 0xFFFF, 0xFFFFFFFF, 3)
            block = struct.pack('<2I2H2I', 0, 0, rec, reg, leg, rd)
            e.write(system + BLOCK, block)
            if m:
                home, away = struct.unpack_from('<2I', raw, MATCHES + MATCH_SIZE * rec + 0x14)
                e.write(system + BLOCK + SIDES, b''.join(raw[team_at[h]:team_at[h] + TEAM_SIZE] for h in (home, away)))
            port = collections.defaultdict(dict)
            for r in d.ask('run %d %d %d %d' % (rec, reg, leg, rd)):
                if r[2] == '-': missing.add((r[0], int(r[1]))); continue
                port[r[0], int(r[1])][int(r[2]) if r[0] == 'Q' else 0] = tuple(map(int, r[3:] if r[0] == 'Q' else r[2:]))
            what = (name, n, 'club %#x' % club, 'league', league.get(club), 'block', (rec, reg, rd, leg))
            for i in range(IDS):
                if only and i not in only: continue
                if i in judges:
                    struct.pack_into('<I', table, RECORD_SIZE * i + 0x34, 0)
                    e.write(RECORDS + RECORD_SIZE * i + 0x34, bytes(4))
                    r = e.call(CAN_ACTIVATE, 0, i, out)
                    if not r.ok: raise RuntimeError('judge %d: %s (%s)' % (i, r.stop, what))
                    o = e.read(obj[i, 0x10], 0x28)
                    fires = int(r.rax & 0xFF != 0)
                    seen['J', i][fires] += 1; total += 1
                    want = (fires, u32(o, 8), struct.unpack_from('<Q', o, 0xC)[0], u16(o, 0x14), u32(o, 0x18), o[0x1C], u32(o, 0x20))
                    if ('J', i) in port:
                        got = port['J', i][0]
                        # The day step reads the outputs of a Judge that fired.
                        if got[7]: seen['J', i]['port: unsupported (game: %d)' % fires] += 1
                        elif got[0] != want[0] or fires and got[:7] != want: bad['J', i].append((what, 'game', want, 'port', got))
                if i in requests and i in judges:
                    for k in range(6 if i in (41, 42, 43, 45) else 1):
                        e.write(out, struct.pack('<2I', 0, k))
                        r = e.call(EVALUATE, 0, i, out, out + 4)
                        if not r.ok: raise RuntimeError('request %d: %s (%s)' % (i, r.stop, what))
                        o = e.read(out, 8)
                        want = (o[0], o[1], u16(o, 2), u32(o, 4))
                        seen['Q', i]['achieved' if o[0] else 'failed' if o[1] else 'open' if want[3] == k else 'stage'] += 1; total += 1
                        if ('Q', i) in port:
                            got = port['Q', i][k]
                            if got[4]: seen['Q', i]['port: unsupported (game: %s)' % ('achieved' if o[0] else 'failed' if o[1] else 'nothing')] += 1
                            elif got[:4] != want: bad['Q', i].append((what, 'counter', k, 'game', want, 'port', got[:4]))
        print(name, 'states', states, 'clubs', len(clubs), 'comparisons so far', total, 'mismatches', sum(map(len, bad.values())), flush=True)
    for key in sorted(seen, key=lambda k: (k[1], k[0])):
        note = 'NOT PORTED' if key in missing else '%d MISMATCHES' % len(bad[key]) if bad[key] else 'equal'
        print(*key, dict(seen[key]), note)
        for x in bad[key][:2]: print('   ', x)
    print('comparisons %d, mismatches %d, classes not ported %s' % (total, sum(map(len, bad.values())), sorted(missing)))
    d.send('quit')
    sys.exit(bool(any(bad.values()) or missing - NOT_PORTED))


if __name__ == '__main__':
    main()
