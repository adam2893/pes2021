#!/usr/bin/env python3
"""Spec: the conditions of the story scenes (function 2 of the 205 mode::offline::ScenarioJudge classes, addresses in docs/s1d-scenes.tsv) under
emulation against the production port (ml::scene_test, `oracle_prod scenes`) on edited EditData captures.

Per capture the managed club is set in turn to the capture's own club and to clubs of every kind of league; the match block (owner +0x50 +0x35960)
holds no match or one of the club's matches; the date moves to days of the calendar events the conditions ask for; the records of the scenes
shown before are set to every combination a condition reads. Both sides get the same bytes. The runtime block of the same stop lies beside each
capture (editNN_x.bin, rtNN_x.bin); its scene records are made here (0x88 bytes each from +0x39A9F0), as no capture of a running season holds them.

Compared: whether the scene is shown, the whole record it fills and the messages it posts. The report counts, per scene, the states where the
condition held: one that never held is listed.

usage: spec_scenes.py <exe> <oracle_prod | -> <scenes.tsv> <edit.bin>... [--states N] [--ids a,b-c,...] [--seed N] [--kinds situation,...]
       with - instead of the driver only the original runs (a survey of which scenes hold)
"""
from __future__ import annotations

import collections
import os
import random
import struct
import sys
import time

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu  # noqa: E402
from spec_objectives import (  # noqa: E402
    BLOCK, CALENDAR_TYPE, CLUB_JOB, MATCH_SIZE, MATCHES, OBJECTIVE_SIZE, OBJECTIVES, SETTING, SIDES, TEAM_COUNT, TEAM_SIZE, TEAMS, Driver, date_words, qsort_values, u32)
from spec_scout_step import powf_square  # noqa: E402
from state import Capture, define_kickoff_table, define_mode_manager, define_static_globals, map_editdata  # noqa: E402

REGS, REG_SIZE, REG_COUNT = 0xC12E9C, 0x314, 0xD0BCF4
RANKING, RANKING_SIZE, RANKING_COUNT = 0x16705A8, 0x10, 750  # team, ..., the ranking byte at +0xE
RUNTIME, SCENES, SCENE_SIZE, SCENE_COUNT = 0x7FF4F9880010, 0x39A9F0, 0x88, 206
TODAY, CALENDAR, ROW, SLOTS, NSLOTS = 0x1642A1C, 0x16038A8, 0x2C4, 0x234, 18
MESSAGES, MESSAGE_SIZE, MESSAGE_COUNT = 0x1798AB0 + 0x80A98, 0x38, 200
OWN_DAYS, EMPTY_DAY = 0x1642A30, bytes.fromhex('ffffffff3700000003000000ffffffff')  # by day of the year: match, regulation, round, leg, club
TITLE_STEPS = (0x14134BFB0, 0x14134EDC0)
STANDINGS = 0x14158B6F0  # (competition): its table
OPEN, SHOWN, LOCKED = 0, 1, 4
NO_DATE, NO_TEAM = 0xFFFF, 0xFFFFFFFF
TITLES, TITLE_SIZE = 0x1876C38, 0x98  # the titles the club plays for: competition, club, 0x37, seven outcomes of {index, state, state before, 0, 0}
OWN_CLUBS, DUTY, SCENE_ACTIVE, HISTORY, ENTRY, PLAYER_SIZE, IDS, OBJECTIVE_PAIRS = 0x17B578C, 0x1789474, 0x178947C, 0x17B59E0, 2020, 0x17C, 100, 0x1427FD7C0
LAST_MATCH = 0x17894B8
# The situations the conditions are about, one per state in turn; the calendar event of the day, or the matches left before a derby (first or second
# of the season).
EVENT_OF = {'opening': 1, 'new season': 1, 'mid-season': 6, 'season end': 0x20}
DERBY = {'derby -2': (2,), 'derby -1': (1,), 'derby': (0,), 'derby again -2': (2, True), 'derby again -1': (1, True), 'derby again': (0, True)}
KINDS = ['opening', 'new season', 'mid-season', 'season end', 'tournament', 'tournament end', 'league start', 'league started', 'three rounds', 'cup', *DERBY,
         'title race', 'rivals', 'second leg', 'final', 'groups', 'friendly', 'player of the year', 'ultimatum', 'last chance', 'before winter', 'any']


FRESH = bytes.fromhex(  # +0x10 on, the same in all 206 records at the career setup (probe 65)
    '00000000' '03000000' '03000000' 'ffff0000' '00000000' 'ffffffff' 'ffff0000' 'ffff0000' '00000000' '04000000' '0100ffff' 'ffffffff'
    'ffff000000000000' 'ffff000000000000' 'ffff000000000000' 'ffffffff' 'ffffffff' 'ffffffff' 'ffffffff' 'ffff0000' 'ffffffff' 'ffffffff'
    'ffffffff' 'ffffff00' 'ffff0000' 'ffff0000' 'ffff0000')


def day(d: int) -> int:
    import datetime
    return datetime.date(d & 0xFFFF, d >> 16 & 0xFF, d >> 24).toordinal()


def words_of(d: int) -> int:
    import datetime
    x = datetime.date.fromordinal(d)
    return x.day << 24 | x.month << 16 | x.year


def day_index(d: int) -> int: return day(d) - day(0x01010000 | d & 0xFFFF)


def set_three(e: Emu, at: int, size: int) -> None:
    record, (first, last) = e.reg('rcx'), struct.unpack('<2Q', e.read(e.reg('rdx'), 16))
    if last > first: e.write(record + at, e.read(first, min(last - first, 3 * size)))


def posted_words(m: bytes) -> str:
    """A message without the bytes the scene's code leaves as they were on its stack: the padding of the player references, +0x2A and +0x30."""
    b = bytearray(m)
    for at, n in ((6, 2), (0xE, 2), (0x16, 2), (0x2A, 2), (0x30, 4)): b[at:at + n] = bytes(n)
    return b.hex()


def difference(game, port):
    if game[0] != port[0]: return ['shown: game %d, port %d' % (game[0], port[0])]  # 2: the port does not decide it
    a, b = bytes.fromhex(game[1]), bytes.fromhex(port[1])
    out = ['+%#x: game %s, port %s' % (o, a[o:o + 4].hex(), b[o:o + 4].hex()) for o in range(0, SCENE_SIZE, 4) if a[o:o + 4] != b[o:o + 4]]
    return out + (['messages: game %s, port %s' % (game[2], port[2])] if game[2] != port[2] else [])


def main() -> None:
    a = sys.argv[1:]
    def option(name, default):
        if name not in a: return default
        i = a.index(name); v = a[i + 1]; del a[i:i + 2]
        return v
    states, seed = int(option('--states', '40')), option('--seed', '0')
    kinds = option('--kinds', ','.join(KINDS)).split(',')
    spans = [[int(v) for v in x.split('-')] for x in option('--ids', '').split(',') if x]
    only = {i for s in spans for i in range(s[0], s[-1] + 1)}
    exe, driver, table = a[:3]
    rows = [l.rstrip('\n').split('\t') for l in open(table) if l[0].isdigit()]
    tests = {int(r[0]): int(r[2], 16) for r in rows if r[3] == 'career' and (not only or int(r[0]) in only)}
    series = {int(r[0]): int(r[5]) for r in rows}
    following = {int(r[0]): 0x27 if r[6] == 'end' else int(r[6]) for r in rows}
    names = {int(r[0]): r[1] for r in rows} | {-1: 'title races'}
    of_series = collections.defaultdict(list)
    for i, s in series.items(): of_series[s].append(i)
    fresh = b''.join(struct.pack('<4I', i, series.get(i, 0x28), following.get(i, 0x28), LOCKED if i < 205 and rows[i][7] == 'locked' else 5 if i == 205 else OPEN) + FRESH
                     for i in range(SCENE_COUNT))
    d = Driver(driver, exe, 'scenes') if driver != '-' else None
    tried: collections.Counter = collections.Counter()
    held, bad, total = collections.Counter(), collections.defaultdict(list), 0
    stops: collections.Counter = collections.Counter()
    spent: collections.Counter = collections.Counter()
    for path in a[3:]:
        name, raw = os.path.basename(path), open(path, 'rb').read()
        e = Emu(exe, footprint=False)
        e.replace_allocator()
        rt = os.path.join(os.path.dirname(path), name.replace('edit', 'rt', 1))
        base = map_editdata(e, Capture(name, path, 0x7FF4DA750010, 'any address: the code reaches EditData through the owner',
                                       {0x78: (rt, RUNTIME, 'owner+0x78 runtime block of the same stop')}), raw)
        owner = struct.unpack('<Q', e.read(0x143705E10, 8))[0]
        system = e.synthetic('system data', 0x40000)
        e.define(owner + 0x50, struct.pack('<Q', system), 'owner+0x50', 'the match block is owner +0x50 +0x35960 (probe 74)')
        e.define(system + BLOCK, bytes(0x14), 'match block', 'set before every state')
        e.define(system + BLOCK + SIDES, bytes(2 * TEAM_SIZE), 'match block sides', 'the two team records, set before every state')
        e.define(RUNTIME + SCENES, fresh, 'scene records', 'as the career setup leaves them (probe 65), then set per state')
        define_mode_manager(e); define_static_globals(e); define_kickoff_table(e)
        for at in (0x1436FCD48, 0x1436FCD58):  # offer table and tracker: no capture holds these objects; the code tests the pointers for null
            e.define(at, bytes(16), 'no negotiation objects', 'the state without any negotiation')
        e.import_handlers['qsort'] = qsort_values
        e.import_handlers['powf'] = powf_square
        # Two of the record's setters lie in relocated bodies that are not on the list: they do as their listed siblings (0x1414DBD30, 0x1414DBE50)
        # and copy up to three elements of a vector (the PS4 build's reading).
        e.replace(0x1414DBDC0, lambda em: set_three(em, 0x7C, 4))
        e.replace(0x1414DBE10, lambda em: set_three(em, 0x64, 2))
        # The lister of players (0x141520CB0) fetches the menu stack first and uses it for the kinds the menus ask for only: any read of it stops.
        e.define(0x143705E20, struct.pack('<Q', 0x7FF000000000), 'the menu stack object', 'an address nothing is mapped at')
        judge, workspace = e.synthetic('judge', 8), e.synthetic('title workspace', 0x5000)
        e.define(workspace, bytes(0x5000), 'title workspace', 'cleared by its own reset 0x14134D810 before every use')
        pairs = [struct.unpack('<3i', e.read(OBJECTIVE_PAIRS + 12 * k, 12)) for k in range(17)]
        rnd = random.Random(name + seed)
        if d: d.ask('load ' + path)
        team_at = {u32(raw, TEAMS + TEAM_SIZE * i): TEAMS + TEAM_SIZE * i for i in range(u32(raw, TEAM_COUNT))}
        matches = collections.defaultdict(list)
        for i in range(13000):
            o = MATCHES + MATCH_SIZE * i
            if struct.unpack_from('<H', raw, o)[0] == 0xFFFF: continue
            word, date, home, away = u32(raw, o + 4), u32(raw, o + 8), u32(raw, o + 0x14), u32(raw, o + 0x18)
            for club in {home, away}: matches[club].append((i, word, date, word >> 16 & 0xFFF, home, away))
        own = u32(raw, CLUB_JOB)
        clubs = [own] * 3 + rnd.sample(sorted(c for c in matches if c in team_at and len(matches[c]) > 20), 12)
        days = collections.defaultdict(list)
        for row in range(365):
            for slot in range(NSLOTS):
                v = struct.unpack_from('<Q', raw, CALENDAR + ROW * row + SLOTS + 8 * slot)[0]
                if v & 0xFFFF != 0xFFFF and v >> 32 & 0xFFFF != 0xFFFF: days[v & 0xFFFF].append(v >> 32)
        edited: dict[int, bytes] = {}
        tables: list[tuple[int, bytes]] = []  # the runtime's tables a state has changed, as they were
        def put(at: int, data: bytes) -> None:
            edited[at] = data
            e.write(base + at, data)
            if d: d.send('patch %x %s' % (at, data.hex()))
        free_message = next(k for k in range(MESSAGE_COUNT - 1, -1, -1) if u32(raw, MESSAGES + MESSAGE_SIZE * k) != 45)
        league = {int(r[0]): int(r[1]) for r in d.ask('leagues')} if d else {}
        known = d.ask('derbies') if d else []
        derbies, rival_matches = ({int(r[0]) for r in known if r[k] == '1'} for k in (1, 2))
        rows_of = {u32(raw, REGS + REG_SIZE * i) & 0xFFFF: REGS + REG_SIZE * i for i in range(u32(raw, REG_COUNT))}
        def period_of(reg): return u32(raw, rows_of[reg] + 0x308) >> 23 & 0x3F if reg in rows_of else 0
        def division_of(reg): return u32(raw, rows_of[reg] + 0x304) >> 30 if reg in rows_of else 0
        def relegates(reg): return reg in rows_of and struct.unpack_from('<H', raw, rows_of[reg] + 0x7E)[0] != 0xFFFF
        def parent_of(reg): return u32(raw, rows_of[reg] + 0x76) & 0xFFFF
        entries = next(i for i in range(200) if u32(raw, HISTORY + ENTRY * i + 4) == NO_DATE)  # the manager's history, one entry per season
        every = [(club, k, m) for club in sorted(matches) if club in team_at and len(matches[club]) > 20
                 for k, m in enumerate(sorted((m for m in matches[club] if m[2] & 0xFFFF != 0xFFFF and m[4] in team_at and m[5] in team_at), key=lambda m: day(m[2])))]
        by_club = collections.defaultdict(list)
        for club, _, m in every: by_club[club].append(m)
        # A manager's club has one match on a day of the year at most (his day table in 57 captures); a computer club's two seasons may share days.
        one_a_day = {club: len({day_index(m[2]) for m in ms}) == len(ms) for club, ms in by_club.items()}
        def pick(test):
            """A club and the place in its season of a match that passes the test, clubs equally likely."""
            found = collections.defaultdict(list)
            for club, k, m in every:
                if test(club, k, m): found[club].append(k)
            if not found: return None
            club = rnd.choice(sorted(found))
            return club, rnd.choice(found[club])
        def reg_of(m): return m[1] & 0xFFFF
        def k_of(m): return max(by_club[club].index(m) - 1, 0)  # the match before
        league_clubs = collections.defaultdict(set)
        for club, _, x in every: league_clubs[reg_of(x)].add(club)
        def ahead_of_derby(steps, second=False):
            def test(club, k, m):
                later = [x for x in by_club[club][k:] if x[0] in derbies]
                if not later: return False
                before = [x for x in by_club[club][:k] if x[0] in derbies and {x[4], x[5]} == {later[0][4], later[0][5]}]
                return bool(before) == second and [x[0] for x in by_club[club][k:] if second or reg_of(x) == reg_of(later[0])].index(later[0][0]) == steps
            return test
        for n in range(states):
            for at, data in list(edited.items()): put(at, raw[at:at + len(data)])
            edited.clear()
            for at, data in tables: e.write(at, data)
            tables.clear()
            records = bytearray(fresh)
            def show(series_ids, date, team=NO_TEAM, teams=(), **fields):
                o = SCENE_SIZE * rnd.choice(list(series_ids))
                struct.pack_into('<I', records, o + 0xC, SHOWN)
                struct.pack_into('<I', records, o + 0x14, rnd.choice((0, 1, 2, 3)))
                struct.pack_into('<Q', records, o + 0x1C, fields.get('player', rnd.choice(squad)))
                struct.pack_into('<IH2xI', records, o + 0x24, team, fields.get('reg', reg_of(m) if m else 0xFFFF), date)
                records[o + 0x39] = fields.get('changed', 0)
                struct.pack_into('<3Q', records, o + 0x40, *rnd.sample(squad, 3))
                for k, h in enumerate(teams): struct.pack_into('<I', records, o + 0x58 + 4 * k, h)
            kind = kinds[n % len(kinds)]
            club = clubs[n % len(clubs)]
            pair, race, keys = None, [], ()
            m, today, since = None, u32(raw, TODAY + 8), None
            def play(found):
                """Today is that match's day, or a day on which the club has none."""
                nonlocal club, m, today
                if not found: return None
                club, k = found
                m = by_club[club][k]
                today = m[2]
                return k
            def fill_squad(): return [struct.unpack_from('<Q', raw, team_at[club] + 0x14C + 8 * k)[0] for k in range(raw[team_at[club] + 0x426] & 0x7F)]
            if kind == 'any':
                known = [x for x in by_club[club]]
                m = rnd.choice(known) if known and rnd.random() < 0.8 else None
                today = m[2] if m and rnd.random() < 0.6 else rnd.choice(days[rnd.choice(sorted(days))]) if rnd.random() < 0.8 else today
            elif kind in EVENT_OF:
                today = rnd.choice(days.get(EVENT_OF[kind]) or [today])
                if kind == 'mid-season' and rnd.random() < 0.7:  # an objective that fits the club's kind of league
                    level, keys = rnd.choice(((1, (4, 5, 10)), (2, (6, 9)), (11, (8,))))
                    club = rnd.choice(sorted(h for h, r in league.items() if h in by_club and (period_of(r) == 11 if level == 11 else division_of(r) == level and (level == 2 or relegates(r)))) or [club])
            elif kind == 'player of the year': today = rnd.choice(days.get(rnd.randrange(27, 31)) or [today])
            elif kind == 'tournament': play(pick(lambda c, k, x: 105 <= reg_of(x) <= 107 and x[3] == 0))
            elif kind == 'tournament end':
                last = play(pick(lambda c, k, x: 105 <= reg_of(x) <= 107 and k + 1 < len(by_club[c]) and reg_of(by_club[c][k + 1]) != reg_of(x)))
                if last is not None: since, today, m = by_club[club][last][2], by_club[club][last + 1][2], None
            elif kind == 'league start': play(pick(lambda c, k, x: reg_of(x) < 100 and x[3] == 0))
            elif kind == 'league started':
                k = play(pick(lambda c, k, x: k > 0 and by_club[c][k - 1][3] == 0 and reg_of(by_club[c][k - 1]) < 100))
                if k is not None: since = by_club[club][k - 1][2]
            elif kind == 'three rounds': play(pick(lambda c, k, x: reg_of(x) < 100 and x[3] == 3))
            elif kind == 'cup': play(pick(lambda c, k, x: x[3] >= 0x2E and sum(1 for y in by_club[c][k + 1:k + 4] if day(y[2]) - day(x[2]) <= 7) >= 2))
            elif kind in ('ultimatum', 'last chance'):  # the day after the sixth or seventh match of the league, or after another
                rounds = 5 if kind == 'ultimatum' else 6
                k = play(pick(lambda c, k, x: k > 0 and by_club[c][k - 1][3] == rounds and (reg_of(by_club[c][k - 1]) < 100 or rnd.random() < 0.1)))
            elif kind == 'before winter':  # two weeks before the winter window, a day or two on either side
                eve = day(rnd.choice(days[6])) - 14
                today, since = (words_of(eve + rnd.choice(x)) for x in ((0, 1, 1, 2, 2, 3), (-3, -1, 0, 0, 0, 1)))
                keys = rnd.choice(((3,), (5,)))
                groups = sorted({c for c, _, x in every if reg_of(x) in rows_of and parent_of(reg_of(x)) in (3, 5, 9, 15)})
                club = rnd.choice(groups if keys == (3,) and groups else sorted(h for h in league if h in by_club) or [club])
            elif kind in DERBY: step = play(pick(ahead_of_derby(*DERBY[kind])))
            elif kind == 'title race': play(pick(lambda c, k, x: k > 0 and period_of(reg_of(x)) in (1, 8, 13, 14, 15) and x[3] > 3))
            elif kind == 'rivals': play(pick(lambda c, k, x: x[0] in rival_matches and one_a_day[c]))
            elif kind == 'second leg': play(pick(lambda c, k, x: x[1] >> 28 & 3 == 1))
            elif kind == 'groups': play(pick(lambda c, k, x: reg_of(x) in rows_of and parent_of(reg_of(x)) in (3, 5, 9)))
            elif kind in ('final', 'friendly'): play(pick(lambda c, k, x: x[3] >= 0x2E and c in league))
            squad = fill_squad()
            put(CLUB_JOB, struct.pack('<I', club))
            if club != own:  # the manager's mark in the team records and the days of the club's matches
                put(team_at[own] + 0x41D, b'\xff')
                put(team_at[club] + 0x41D, raw[team_at[own] + 0x41D:team_at[own] + 0x41E])
                table = bytearray(EMPTY_DAY * 365)
                for x in by_club[club]: struct.pack_into('<2H3I', table, 16 * day_index(x[2]), x[0], reg_of(x), x[3], x[1] >> 28 & 3, club)
                put(OWN_DAYS, bytes(table))
            put(TODAY, date_words(today))
            if since is not None: put(DUTY, struct.pack('<I', since))
            if kind == 'opening': put(SCENE_ACTIVE, b'\0')
            if kind in ('opening', 'new season', 'mid-season', 'season end', 'final', 'before winter'):  # one season objective (one or two records), active or decided
                block = bytearray(raw[OBJECTIVES:OBJECTIVES + OBJECTIVE_SIZE * IDS])
                for k in range(IDS):
                    if block[OBJECTIVE_SIZE * k + 0x24] == 0: struct.pack_into('<I', block, OBJECTIVE_SIZE * k, 0)
                if rnd.random() < 0.95:
                    pair = rnd.choice([p for p in pairs if p[0] in keys] or pairs)
                    for i in pair[1:]:
                        if i <= 0: continue
                        o = OBJECTIVE_SIZE * i
                        struct.pack_into('<2I', block, o, rnd.choice((1, 2, 3, 3)) if kind == 'season end' else 1, today)
                        struct.pack_into('<H', block, o + 0xC, rnd.choice((4, 6, 10, 16, 0xFFFF)))
                        struct.pack_into('<I', block, o + 0x20, rnd.randrange(1, 18) << 6)
                        block[o + 0x24] = 0
                put(OBJECTIVES, bytes(block))
            if club in league:  # as the setup stores it (0x1412695B0): the calendar type of the club's league, 1 for type 5
                c = e.call(CALENDAR_TYPE, league[club])
                if not c.ok: raise RuntimeError('calendar type: %s' % c.stop)
                put(SETTING, struct.pack('<I', 1 if c.rax & 0xFFFFFFFF == 5 else c.rax & 0xFFFFFFFF))
            if kind == 'league start' and entries > 1:
                put(HISTORY + ENTRY * (entries - 2) + 0xC, struct.pack('<I', rnd.choice((club, clubs[0], NO_TEAM))))
                begun = u32(raw, OWN_CLUBS + 4)
                for ref in squad:
                    if rnd.random() < 0.3: put(PLAYER_SIZE * (ref & 0xFFFF) + 0x168, struct.pack('<I', rnd.choice((begun, today, 0x010107E4))))
            for s, ids in of_series.items():  # any scenes shown before, then those the situation is about
                if kind == 'any' and rnd.random() < 0.6 or kind != 'any' and rnd.random() < 0.1:
                    show([i for i in ids if i != 148], rnd.choice((today, u32(raw, TODAY + 8))), rnd.choice(m[4:6]) if m else NO_TEAM, [m[4] if m[5] == club else m[5]] if m else [])
            def only_series(series, *args, **fields):
                for i in of_series[series]: struct.pack_into('<I', records, SCENE_SIZE * i + 0xC, OPEN)
                show([i for i in of_series[series] if i != 148], *args, **fields)  # 148 is never shown
            if kind == 'season end': only_series(2, days[6][0] if days.get(6) else today, changed=rnd.choice((0, 1)))
            if kind == 'tournament end':
                at = [MATCHES + MATCH_SIZE * x[0] + 0x24 + 0x110 * side + 16 * k for x in by_club[club] if 105 <= reg_of(x) <= 107 for side in (0, 1) for k in range(17)
                      if x[4 + side] == club]
                star = rnd.choice([p for p in (struct.unpack_from('<Q', raw, o)[0] for o in at) if p >> 32] or squad)
                only_series(4, since or today, player=star)
                rating = rnd.choice((40, 62, 66, 80))  # how he played in it
                for o in at:
                    if struct.unpack_from('<Q', raw, o)[0] == star and u32(raw, o + 0xC) >> 7 & 0x7F: put(o + 0xC, struct.pack('<I', u32(raw, o + 0xC) & ~(0x7F << 7) | rating << 7))
            if kind == 'league started': only_series(6, since or today)
            if kind in DERBY and step is not None:
                season = by_club[club]
                rival = next(x[4] if x[5] == club else x[5] for x in season[step:] if x[0] in derbies)
                series = {'derby -2': (), 'derby -1': (22,), 'derby': (22, 23), 'derby again -2': (22,), 'derby again -1': (22, 25), 'derby again': (22, 25, 26)}[kind]
                for back, s in enumerate(reversed(series if len(DERBY[kind]) < 2 else series[1:]), 1):
                    x = season[max(step - back, 0)]
                    only_series(s, x[2], rival if s == 25 else x[4] if x[5] == club else x[5], [rival])
                if len(DERBY[kind]) == 2: only_series(22, today, NO_TEAM, [rival])
            rec, reg, leg, rd = (m[0], reg_of(m), m[1] >> 28 & 3, m[3]) if m else (0xFFFF, 0xFFFF, 3, 0xFFFFFFFF)
            def ranked(teams, values):  # any ranking byte, so that every pairing comes up
                for k in range(RANKING_COUNT):
                    if u32(raw, RANKING + RANKING_SIZE * k) in teams: put(RANKING + RANKING_SIZE * k + 14, bytes([rnd.choice(values)]))
            continental = [r for r in rows_of if period_of(r) == 22]
            def slots_of(reg):
                return {h: team_at[h] + 0x2EC + 20 * k for h in league_clubs[reg] for k in range(15) if struct.unpack_from('<H', raw, team_at[h] + 0x2EC + 20 * k)[0] == reg}
            def league_table(reg, slots, points, played, wins):
                """Gives the league these points: the clubs' own counts and the runtime's table."""
                c = e.call(STANDINGS, reg)  # the runtime's table: {club, place, points | wins << 8 | draws << 14 | losses << 20, ...} per row
                if not c.ok or not c.rax: raise RuntimeError('standings: %s' % c.stop)
                table = [e.read(c.rax + 20 * k, 20) for k in range(48)]
                tables.append((c.rax, b''.join(table)))
                for h, at in slots.items(): put(at + 2, bytes([points[h], played[h], wins[h], 0, played[h] - wins[h]]))
                lines = sorted((r for r in table if u32(r, 0) in slots), key=lambda r: -points[u32(r, 0)])
                for k, r in enumerate(lines):
                    h = u32(r, 0)
                    e.write(c.rax + 20 * k, r[:4] + struct.pack('<2I', k + 1, points[h] | wins[h] << 8 | played[h] - wins[h] << 20) + r[12:])
            def rounds_of(reg, slots): return (u32(raw, rows_of[reg] + 0x308) >> 29) * (len(slots) - 1)
            def apart(slots, low, leaders=()):
                """Points without ties, as the runtime's order among clubs level on points is the game's own work; these clubs near the top."""
                values = sorted(rnd.sample(range(low, low + len(slots) + 6), len(slots)))
                order = rnd.sample(sorted(slots), len(slots))
                for h in leaders: order.remove(h); order.insert(len(order) - rnd.randrange(5), h)
                return dict(zip(order, values))
            def result(x, side, outcome):
                """The match of day-table entry x ended so for the club on `side`: 0 won, 1 drawn, 2 lost."""
                o, goals = MATCHES + MATCH_SIZE * x[0], ((2, 0), (1, 1), (0, 2))[outcome]
                put(o + 4, struct.pack('<I', x[1] | 1 << 30))
                put(o + 0x1C, bytes([goals[side], 0, 0, goals[1 - side], 0, 0]))
            if kind == 'opening':
                ranked([club], (7, 8, 9))
                if rnd.random() < 0.3: put(MESSAGES + MESSAGE_SIZE * free_message, struct.pack('<I', 45))
            if kind in ('mid-season', 'final') and league.get(club) in rows_of:
                own_league = league[club]
                slots = slots_of(own_league)
                if club in slots:
                    full = rounds_of(own_league, slots)
                    points = apart(slots, 24)
                    if 4 in keys: points[club] = rnd.randrange(16, 24)
                    played = {h: full if kind == 'final' else full // 2 for h in slots}
                    league_table(own_league, slots, points, played, {h: 8 if full >= 16 else 0 for h in slots})
                    race = ['points, his club first', [points[h] for h in sorted(slots, key=lambda h: (h != club, -points[h]))]]
            if kind == 'three rounds' and m:
                slots = slots_of(reg)
                if club in slots:
                    wins = {h: rnd.choice((0, 1, 2)) for h in slots}
                    wins[club] = rnd.choice((2, 3, 3))
                    league_table(reg, slots, {h: 3 * w for h, w in wins.items()}, dict.fromkeys(slots, 3), wins)
            if kind in DERBY and len(DERBY[kind]) == 2 and step is not None:
                back = 3 - DERBY[kind][0]
                for h in (club, rival):  # the first derby and the matches of the days the scenes were shown on, with any result
                    for x in [x for x in by_club[h] if x[0] in derbies and {x[4], x[5]} == {club, rival} and day(x[2]) < day(today)][:1] if h == club else []:
                        result(x, x[5] == club, rnd.choice((0, 1, 1, 2)))
                    shown_on = {season[max(step - b, 0)][2] for b in range(1, back)}
                    for x in by_club[h]:
                        if x[2] in shown_on and day(x[2]) < day(today): result(x, x[5] == h, rnd.choice((0, 0, 1, 2)))
                slots = slots_of(league.get(club, 0))
                if club in slots and rival in slots:
                    full = rounds_of(league[club], slots)
                    points = apart(slots, 24, (club, rival))
                    left = rnd.choice((4, 8, 12))
                    league_table(league[club], slots, points, dict.fromkeys(slots, max(full - left, 0)), dict.fromkeys(slots, min(8, max(full - left, 0))))
            if kind in ('ultimatum', 'last chance') and k is not None:
                last, slots = by_club[club][k - 1], slots_of(league.get(club, 0))
                put(LAST_MATCH, struct.pack('<H', last[0]))
                result(last, last[5] == club, rnd.choice((0, 0, 1, 2)))
                if kind == 'last chance': only_series(34, last[2], reg=rnd.choice((reg_of(last),) * 4 + (reg_of(m),)))
                elif club in slots:
                    ranked([club], (2, 3, 4, 5, 6, 7, 8, 9))
                    points = {h: rnd.randrange(19) for h in slots}
                    points[club] = rnd.randrange(9)
                    league_table(league[club], slots, points, dict.fromkeys(slots, 6), dict.fromkeys(slots, 0))
                    race = ['points', points[club]]
            if kind == 'before winter' and keys == (5,):
                slots = slots_of(league[club])
                if club in slots: league_table(league[club], slots, apart(slots, 10), dict.fromkeys(slots, 14), dict.fromkeys(slots, 4))
            if kind == 'second leg': reg, rd = rnd.choice(continental), 52
            if kind == 'final':
                reg, leg, rd = rnd.choice((4, 6, 10, 16, *continental)), rnd.choice((0, 1, 2, 2)), 53
                ranked(m[4:6], (5, 7, 8, 9))
            if kind == 'groups':
                rd = rnd.choice((0, 0, 0, 1))
                ranked(league_clubs[reg], (7, 8, 9, 9))
            if kind == 'friendly':
                reg = 103
                for ref in rnd.sample(squad, 4): put(PLAYER_SIZE * (ref & 0xFFFF) + 0x13F, bytes([raw[PLAYER_SIZE * (ref & 0xFFFF) + 0x13F] | 4]))
            if kind == 'title race':  # a close race near its end, and what the club knew of it before
                slots = slots_of(reg)
                full = rounds_of(reg, slots)
                points = {h: 60 + rnd.randrange(4 if h == club else 0, 9) for h in slots}
                points[club if rnd.random() < 0.6 else rnd.choice(sorted(slots))] += rnd.choice((0, 0, 4, 8, 24, 36, 40))
                put(rows_of[reg] + 0x2F8, struct.pack('<I', rnd.choice((0, 2, 3))))  # what decides between clubs level on points
                played = {h: max(full - rnd.choice((1, 2, 3, 3, 3, 4)), 0) for h in slots}
                race = ['points and matches left, his club first', [(points[h], full - played[h]) for h in sorted(slots, key=lambda h: (h != club, -points[h]))]]
                league_table(reg, slots, points, played, dict.fromkeys(slots, 0))
                for k in range(7): put(TITLES + TITLE_SIZE * k, b'\xff\xff')
                if rnd.random() < 0.9:
                    now = rnd.choice((0, 0, 1, 3))
                    put(TITLES, struct.pack('<2HIi', reg, 0, club, 55) + b''.join(struct.pack('<5I', j, now if j == 0 else 4, rnd.choice((0, now)) if j == 0 else 4, 0, 0) for j in range(7)))
                put(DUTY, struct.pack('<I', rnd.choice((by_club[club][k_of(m)][2], today))))
            e.write(system + BLOCK, struct.pack('<2I2H2I', 0, 0, rec, reg, leg, rd))
            if m: e.write(system + BLOCK + SIDES, b''.join(raw[team_at[h]:team_at[h] + TEAM_SIZE] for h in m[4:6]))
            what = (name, n, kind, 'club %#x' % club, *(['objective key and ids', pair] if pair else []), 'today %d-%02d-%02d' % (today & 0xFFFF, today >> 16 & 0xFF, today >> 24), 'block', (rec, reg, leg, rd), *race)
            tried[kind] += 1
            port = {}
            if d:
                for i in range(205): d.send('record %d %s' % (i, records[SCENE_SIZE * i:SCENE_SIZE * (i + 1)].hex()))
                for r in d.ask('run %d %d %d %d' % (rec, reg, leg, rd)): port[int(r[0])] = (int(r[1]), r[2], [posted_words(bytes.fromhex(x)) for x in r[3:]])
            messages = e.read(base + MESSAGES, MESSAGE_SIZE * MESSAGE_COUNT)
            for i, fn in tests.items():
                e.write(RUNTIME + SCENES, bytes(records))
                e.write(base + MESSAGES, messages)
                began = time.time()
                c = e.call(fn, judge, timeout_us=60_000_000)
                spent[i] += time.time() - began
                if not c.ok: stops[i, c.stop.split('\n')[0][:150]] += 1; continue
                shown = int(c.rax & 0xFF != 0)
                after = e.read(RUNTIME + SCENES, len(records))
                now = e.read(base + MESSAGES, len(messages))
                posted = [posted_words(now[o:o + MESSAGE_SIZE]) for o in range(0, len(messages), MESSAGE_SIZE) if now[o:o + MESSAGE_SIZE] != messages[o:o + MESSAGE_SIZE]]
                held[i] += shown; total += 1
                others = [k for k in range(205) if k != i and after[SCENE_SIZE * k:SCENE_SIZE * (k + 1)] != records[SCENE_SIZE * k:SCENE_SIZE * (k + 1)]]
                if others: bad[i].append((what, 'the original writes other records', others))
                if i in port:
                    want = (shown, after[SCENE_SIZE * i:SCENE_SIZE * (i + 1)].hex(), posted)
                    if port[i][0] != shown or shown and port[i] != want: bad[i].append((what, *difference(want, port[i])))
            if kind == 'title race' and d and m:  # the title races after today's match: the day step's part, then the one after the match
                want = {}
                before = e.read(base + TITLES, 7 * TITLE_SIZE)
                for fn in TITLE_STEPS:
                    c = e.call(fn, workspace, timeout_us=60_000_000)
                    if not c.ok: stops[-1, c.stop.split('\n')[0][:150]] += 1; break
                else:
                    after = e.read(base + TITLES, 7 * TITLE_SIZE)
                    for o in range(0, len(after), TITLE_SIZE):
                        if after[o:o + 2] != b'\xff\xff' and u32(after, o + 0x10) != 4: want[struct.unpack_from('<H', after, o)[0]] = (u32(after, o + 0x10), u32(after, o + 0x14))
                    got = {int(r[0]): (int(r[1]), int(r[2])) for r in d.ask('titles')}
                    total += 1; held[-1 - max((v[0] for v in want.values()), default=0)] += 1
                    if got != want: bad[-1].append((what, 'title races: game', want, 'port', got))
                e.write(base + TITLES, before)
        print(name, 'comparisons so far', total, 'different', sum(map(len, bad.values())), flush=True)
    for (i, stop), n in sorted(stops.items()): print('stopped %4d x scene %d %s: %s' % (n, i, names[i], stop))
    print('scenes that held:', ' '.join('%d:%d' % (i, held[i]) for i in sorted(tests) if held[i]))
    if held[-1] + held[-2] + held[-4]: print('title races compared: still open %d, lost %d, won %d' % (held[-1], held[-2], held[-4]))
    print('scenes that never held:', ' '.join('%d' % i for i in sorted(tests) if not held[i]))
    for i, l in sorted(bad.items()):
        print('scene %d %s: %d different' % (i, names[i], len(l)))
        for x in l[:2]: print('   ', *x)
    print('situations:', ' '.join('%s:%d' % x for x in tried.items()))
    print('slowest, seconds:', ' '.join('%d:%.1f' % x for x in spent.most_common(8)))
    print('comparisons', total, 'different', sum(map(len, bad.values())))
    sys.exit(1 if bad or stops else 0)


if __name__ == '__main__':
    main()
