#!/usr/bin/env python3
"""Spec: the conditions of the story scenes (function 2 of the 205 mode::offline::ScenarioJudge classes, addresses in docs/s1d-scenes.tsv) under
emulation against the production port (ml::scene_test, `oracle_prod scenes`) on edited EditData captures.

Per capture the managed club is set in turn to the capture's own club and to clubs of every kind of league; the match block (owner +0x50 +0x35960)
holds no match or one of the club's matches; the date moves to days of the calendar events the conditions ask for; the records of the scenes
shown before are set to every combination a condition reads. Both sides get the same bytes. The runtime block of the same stop lies beside each
capture (editNN_x.bin, rtNN_x.bin); its scene records are made here (0x88 bytes each from +0x39A9F0), as no capture of a running season holds them.

Compared: whether the scene is shown, the whole record it fills and the messages it posts. The report counts, per scene, the states where the
condition held: one that never held is listed.

usage: spec_scenes.py <exe> <oracle_prod | -> <scenes.tsv> <edit.bin>... [--states N] [--ids a,b,...] [--seed N]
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
    BLOCK, CLUB_JOB, MATCH_SIZE, MATCHES, SIDES, TEAM_COUNT, TEAM_SIZE, TEAMS, Driver, qsort_values, u32)
from spec_scout_step import powf_square  # noqa: E402
from state import Capture, define_kickoff_table, define_mode_manager, define_static_globals, map_editdata  # noqa: E402

RUNTIME, SCENES, SCENE_SIZE, SCENE_COUNT = 0x7FF4F9880010, 0x39A9F0, 0x88, 206
TODAY, CALENDAR, ROW, SLOTS, NSLOTS = 0x1642A1C, 0x16038A8, 0x2C4, 0x234, 18
MESSAGES, MESSAGE_SIZE, MESSAGE_COUNT = 0x1798AB0 + 0x80A98, 0x38, 200
OPEN, SHOWN, SIBLING, LOCKED = 0, 1, 3, 4


FRESH = bytes.fromhex(  # +0x10 on, the same in all 206 records at the career setup (probe 65)
    '00000000' '03000000' '03000000' 'ffff0000' '00000000' 'ffffffff' 'ffff0000' 'ffff0000' '00000000' '04000000' '0100ffff' 'ffffffff'
    'ffff000000000000' 'ffff000000000000' 'ffff000000000000' 'ffffffff' 'ffffffff' 'ffffffff' 'ffffffff' 'ffff0000' 'ffffffff' 'ffffffff'
    'ffffffff' 'ffffff00' 'ffff0000' 'ffff0000' 'ffff0000')


def date_words(d: int) -> bytes:
    """The two date fields of the career clock: {u16 day of the year from 0, u16 year, u32 days in the year, u16 year, u8 month, u8 day}."""
    import datetime
    year, month, day = d & 0xFFFF, d >> 16 & 0xFF, d >> 24
    first = datetime.date(year, 1, 1)
    return struct.pack('<HHIHBB', (datetime.date(year, month, day) - first).days, year, (datetime.date(year + 1, 1, 1) - first).days, year, month, day)


def main() -> None:
    a = sys.argv[1:]
    def option(name, default):
        if name not in a: return default
        i = a.index(name); v = a[i + 1]; del a[i:i + 2]
        return v
    states, seed = int(option('--states', '40')), option('--seed', '0')
    only = {int(x) for x in option('--ids', '').split(',') if x}
    exe, driver, table = a[:3]
    rows = [l.rstrip('\n').split('\t') for l in open(table) if l[0].isdigit()]
    tests = {int(r[0]): int(r[2], 16) for r in rows if r[3] == 'career' and (not only or int(r[0]) in only)}
    series = {int(r[0]): int(r[5]) for r in rows}
    following = {int(r[0]): 0x27 if r[6] == 'end' else int(r[6]) for r in rows}
    names = {int(r[0]): r[1] for r in rows}
    of_series = collections.defaultdict(list)
    for i, s in series.items(): of_series[s].append(i)
    fresh = b''.join(struct.pack('<4I', i, series.get(i, 0x28), following.get(i, 0x28), LOCKED if i < 205 and rows[i][7] == 'locked' else 5 if i == 205 else OPEN) + FRESH
                     for i in range(SCENE_COUNT))
    d = Driver(driver, exe, 'scenes') if driver != '-' else None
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
        judge = e.synthetic('judge', 8)
        rnd = random.Random(name + seed)
        if d: d.ask('load ' + path)
        team_at = {u32(raw, TEAMS + TEAM_SIZE * i): TEAMS + TEAM_SIZE * i for i in range(u32(raw, TEAM_COUNT))}
        matches = collections.defaultdict(list)
        for i in range(13000):
            o = MATCHES + MATCH_SIZE * i
            if struct.unpack_from('<H', raw, o)[0] == 0xFFFF: continue
            word, date, home, away = u32(raw, o + 4), u32(raw, o + 8), u32(raw, o + 0x14), u32(raw, o + 0x18)
            for club in {home, away}: matches[club].append((i, word, date, u32(raw, o + 0x10), home, away))
        clubs = [u32(raw, CLUB_JOB)] * 3 + rnd.sample(sorted(c for c in matches if c in team_at and len(matches[c]) > 20), 12)
        days = collections.defaultdict(list)
        for row in range(365):
            for slot in range(NSLOTS):
                v = struct.unpack_from('<Q', raw, CALENDAR + ROW * row + SLOTS + 8 * slot)[0]
                if v & 0xFFFF != 0xFFFF and v >> 32 & 0xFFFF != 0xFFFF: days[v & 0xFFFF].append(v >> 32)
        edited: dict[int, bytes] = {}
        def put(at: int, data: bytes) -> None:
            edited[at] = data
            e.write(base + at, data)
            if d: d.send('patch %x %s' % (at, data.hex()))
        messages = raw[MESSAGES:MESSAGES + MESSAGE_SIZE * MESSAGE_COUNT]
        for n in range(states):
            for at, data in list(edited.items()): put(at, raw[at:at + len(data)])
            edited.clear()
            club = clubs[n % len(clubs)]
            put(CLUB_JOB, struct.pack('<I', club))
            known = [m for m in matches[club] if m[4] in team_at and m[5] in team_at]
            m = rnd.choice(known) if known and rnd.random() < 0.8 else None
            today = m[2] if m and m[2] & 0xFFFF != 0xFFFF and rnd.random() < 0.6 else rnd.choice(days[rnd.choice(sorted(days))]) if rnd.random() < 0.8 else u32(raw, TODAY + 8)
            put(TODAY, date_words(today))
            rec, reg, leg, rd = (m[0], m[1] & 0xFFFF, m[1] >> 28 & 3, m[3] & 0xFF) if m else (0xFFFF, 0xFFFF, 3, 0xFFFFFFFF)
            e.write(system + BLOCK, struct.pack('<2I2H2I', 0, 0, rec, reg, leg, rd))
            if m: e.write(system + BLOCK + SIDES, b''.join(raw[team_at[h]:team_at[h] + TEAM_SIZE] for h in m[4:6]))
            records = bytearray(fresh)
            squad = [struct.unpack_from('<Q', raw, team_at[club] + 0x14C + 8 * k)[0] for k in range(raw[team_at[club] + 0x426] & 0x7F)]
            for s, ids in of_series.items():
                if rnd.random() < 0.4: continue
                o = SCENE_SIZE * rnd.choice(ids)
                struct.pack_into('<I', records, o + 0xC, SHOWN)
                struct.pack_into('<I', records, o + 0x14, rnd.choice((0, 1, 2, 3)))
                struct.pack_into('<Q', records, o + 0x1C, rnd.choice(squad))
                struct.pack_into('<I', records, o + 0x24, rnd.choice(m[4:6]) if m else 0xFFFFFFFF)
                struct.pack_into('<H', records, o + 0x28, reg)
                struct.pack_into('<I', records, o + 0x2C, rnd.choice((today, u32(raw, TODAY + 8))))
                struct.pack_into('<3Q', records, o + 0x40, *rnd.sample(squad, 3))
                if m: struct.pack_into('<I', records, o + 0x58, m[4] if m[5] == club else m[5])
            what = (name, n, 'club %#x' % club, 'today %d-%02d-%02d' % (today & 0xFFFF, today >> 16 & 0xFF, today >> 24), 'block', (rec, reg, leg, rd))
            port = {}
            if d:
                for i in range(205): d.send('record %d %s' % (i, records[SCENE_SIZE * i:SCENE_SIZE * (i + 1)].hex()))
                for r in d.ask('run %d %d %d %d' % (rec, reg, leg, rd)): port[int(r[0])] = (int(r[1]), r[2], r[3:])
            for i, fn in tests.items():
                e.write(RUNTIME + SCENES, bytes(records))
                e.write(base + MESSAGES, messages)
                began = time.time()
                c = e.call(fn, judge)
                spent[i] += time.time() - began
                if not c.ok: stops[i, c.stop.split('\n')[0][:150]] += 1; continue
                shown = int(c.rax & 0xFF != 0)
                after = e.read(RUNTIME + SCENES, len(records))
                now = e.read(base + MESSAGES, len(messages))
                posted = [now[o:o + MESSAGE_SIZE].hex() for o in range(0, len(messages), MESSAGE_SIZE) if now[o:o + MESSAGE_SIZE] != messages[o:o + MESSAGE_SIZE]]
                held[i] += shown; total += 1
                others = [k for k in range(205) if k != i and after[SCENE_SIZE * k:SCENE_SIZE * (k + 1)] != records[SCENE_SIZE * k:SCENE_SIZE * (k + 1)]]
                if others: bad[i].append((what, 'the original writes other records', others))
                if i in port:
                    want = (shown, after[SCENE_SIZE * i:SCENE_SIZE * (i + 1)].hex(), posted)
                    if port[i][0] != shown or shown and port[i] != want: bad[i].append((what, 'game', want, 'port', port[i]))
        print(name, 'comparisons so far', total, 'different', sum(map(len, bad.values())), flush=True)
    for (i, stop), n in sorted(stops.items()): print('stopped %4d x scene %d %s: %s' % (n, i, names[i], stop))
    print('scenes that held:', ' '.join('%d:%d' % (i, held[i]) for i in sorted(tests) if held[i]))
    print('scenes that never held:', ' '.join('%d' % i for i in sorted(tests) if not held[i]))
    for i, l in sorted(bad.items()):
        print('scene %d %s: %d different' % (i, names[i], len(l)))
        for x in l[:2]: print('   ', *x)
    print('slowest, seconds:', ' '.join('%d:%.1f' % x for x in spent.most_common(8)))
    print('comparisons', total, 'different', sum(map(len, bad.values())))
    sys.exit(1 if bad or stops else 0)


if __name__ == '__main__':
    main()
