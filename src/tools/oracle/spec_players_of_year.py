#!/usr/bin/env python3
"""Spec: the players of the year by the original driver (mode::offline::EventSpecialTitleListener's day step 0x140FC6CB0) vs production
(ml::players_of_year_day, `oracle_prod dayrules` command `year`) on captured states.

Each state is a dump of probe 77 with its runtime block, on every day of the calendar that has a step: the last round day of competition 4 and the
events 41 to 46. Variants of a dump, given to both sides as the same EditData bytes: as captured; without any earlier award (the first year of a
career: by rating); and the user at a club of another region (his own zone never goes by rating). The steps of one variant run in the order of the
calendar year on one state, so a later step finds what an earlier one decided or noted.

Compared after every step: year, published and decided places (player, club, votes), the noted players of all four kinds, and the generator's state.

The best players of the leagues come from the runtime block's award tables. The game has two readers of them: of the running season, for the
continental awards, and of the last season that has ended with all its parts, for the World's. They differ for a part of a split season until its
last part has ended; production holds one table per competition (World::awards, the newest), so each step is given the table its reader finds.

Declared, not run: 0x140FC7150 (relocated, not on the list) is taken as `the three decided places hold a player`, its reading in the PS4 build; the five
calls for the coach of the year (0x140FD87D0, 0x140FD8860, 0x140FD91A0, 0x140FD8490, 0x140FD9450) return at once: they are compared by
spec_coaches.py.

usage: spec_players_of_year.py <exe> <oracle_prod> <probe77 cap dir> [dump number[:first letters of a variant]...]
       The World's two steps run on the captured state only: they read nothing the variants change and take a minute, for the ratings of all players.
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
from spec_awards import AWARDS, COMPLETE, FINISHED, GOALS, HAS_TABLE, REG_COUNT, REG_SIZE, REGS, TODAY, entries  # noqa: E402
from spec_day_rules import BASE, MANAGER, RUNTIME, TEAM_COUNT, TEAM_SIZE, TEAMS, USER_MARK, Driver, u32  # noqa: E402
from spec_scout_step import powf_square  # noqa: E402
from state import Capture, define_kickoff_table, define_mode_manager, define_static_globals, map_editdata  # noqa: E402

LISTENER, STEP, DECIDED_ALL, COACH = 0x1445B10C0, 0x140FC6CB0, 0x140FC7150, (0x140FD87D0, 0x140FD8860, 0x140FD91A0, 0x140FD8490, 0x140FD9450)
RECORDS, RECORD, KINDS, RNG_PTR = 0x1824478, 0x17D8, 4, 0x1437066A8
CALENDAR, ROW, SLOTS, NSLOTS = 0x16038A8, 0x2C4, 0x234, 18
DAYS_OF, WORLD = (41, 42, 43, 44, 45, 46), (41, 42)
SEED = (0x12345678, 0x9ABCDEF0, 0x0F1E2D3C, 0x4B5A6978)
NO_PLAYER = 0xFFFFFFFF


def state_of(b: bytes) -> list[int]:
    out = []
    for k in range(KINDS):
        r = b[k * RECORD:(k + 1) * RECORD]
        out.append(u32(r, 4))
        for at in (8, 0x18, 0x28, 0x38, 0x48, 0x58):
            ref, team, votes = struct.unpack_from('<QIi', r, at)
            out += [ref & 0xFFFF, team, votes] if ref >> 32 else [NO_PLAYER, None, None]
        noted = [struct.unpack_from('<QIiH', r, 0x68 + 20 * i) for i in range(300)]
        noted = [n for n in noted if n[0] >> 32]
        out.append(len(noted))
        for ref, _, points, reg in noted: out += [ref & 0xFFFF, points, reg]
    return out


def same(game: list, port: list) -> bool:
    return len(game) == len(port) and all(a is None or a == b for a, b in zip(game, port))


def variants(raw: bytes):
    yield 'as captured', raw
    clean = bytearray(raw)
    for k in range(6):
        for at in (8, 0x18, 0x28, 0x38, 0x48, 0x58): struct.pack_into('<QIi', clean, RECORDS + k * RECORD + at, 0xFFFF, 0xFFFFFFFF, 0)
    yield 'no award yet', bytes(clean)
    teams = {u32(raw, TEAMS + i * TEAM_SIZE): TEAMS + i * TEAM_SIZE for i in range(u32(raw, TEAM_COUNT))}
    user = next(o for o in teams.values() if raw[o + USER_MARK] != 0xFF)
    for region, name in ((5, 'user in South America'), (2, 'user in Asia')):
        for i in range(u32(raw, REG_COUNT)):
            r = REGS + REG_SIZE * i
            if u32(raw, r + 0x300) >> 25 & 0xF != region or u32(raw, r + 0x308) >> 23 & 0x3F not in (1, 6, 12): continue
            other = next((teams[h] for h in struct.unpack_from('<%dI' % (raw[r + 0x30A] & 0x7F), raw, r + 0x170) if h in teams), None)
            if other is None or other == user: continue
            edit = bytearray(clean)
            edit[other + USER_MARK], edit[user + USER_MARK] = raw[user + USER_MARK], raw[other + USER_MARK]
            edit[MANAGER:MANAGER + 4] = raw[other:other + 4]
            yield name, bytes(edit)
            break


def main() -> None:
    exe, driver, folder = sys.argv[1:4]
    seen, bad = collections.Counter(), 0
    for spec in sys.argv[4:] or map(str, range(1, 9)):
        n, _, only = spec.replace('_', ' ').partition(':'); n = int(n)
        raw = open(os.path.join(folder, 'edit77_%d.bin' % n), 'rb').read()
        rt = os.path.join(folder, 'rt77_%d.bin' % n)
        year = struct.unpack_from('<H', raw, TODAY + 2)[0]
        for name, edit in variants(raw):
            if not name.startswith(only): continue
            with tempfile.TemporaryDirectory() as tmp:
                path = os.path.join(tmp, 'edit.bin')
                open(path, 'wb').write(edit)
                d = Driver(driver, path, exe)
                e = Emu(exe, footprint=False)
                e.replace_allocator()
                e.import_handlers['powf'] = powf_square
                base = map_editdata(e, Capture('probe 77 dump %d, %s' % (n, name), path, BASE, 'any address: the code reaches EditData through the owner', {
                    0x78: (rt, RUNTIME, 'runtime block of the same stop')}), edit)
            define_mode_manager(e); define_static_globals(e); define_kickoff_table(e)
            state = e.synthetic('generator', 0x10)
            e.define(state, struct.pack('<4I', *SEED), 'generator', 'the state the port starts from')
            e.define(RNG_PTR, struct.pack('<Q', state), 'generator pointer', 'Random_Xorshift128_StatePtr 0x1437066A8')
            listener = e.synthetic('listener', 0x40)
            c = e.call(LISTENER, listener)
            if not c.ok: print('stopped', n, 'constructor', c.stop, e.refused[-2:]); sys.exit(1)
            titles = struct.unpack('<Q', e.read(listener + 16, 8))[0]
            uefa = base + RECORDS + next(k for k in range(6) if u32(edit, RECORDS + k * RECORD) == 1) * RECORD
            e.replace(DECIDED_ALL, lambda em: em.reg('rax', int(all(u32(em.read(uefa + at + 4, 4), 0) for at in (0x38, 0x48, 0x58)))))
            for f in COACH: e.replace(f, lambda em: em.reg('rax', 0))
            best = {False: [], True: []}  # by whether the World's step asks: the last finished season, or the running one of a complete competition
            for i in range(u32(edit, REG_COUNT)):
                reg = struct.unpack_from('<H', edit, REGS + REG_SIZE * i)[0]
                if not e.call(GOALS, reg).rax or not e.call(HAS_TABLE, reg).rax & 0xFF: continue
                tables = {}
                for world in best:
                    at = e.call(FINISHED if world or not e.call(COMPLETE, reg).rax & 0xFF else AWARDS, reg).rax
                    tables[world] = [x for r in entries(e.read(at, 4 + 92 * 20)) if r[0] == 0 for x in (reg, r[1], r[4])] if at else []
                    best[world] += tables[world]
                seen['competitions whose two tables name different best players'] += tables[False] != tables[True]
            events = collections.defaultdict(list)
            for row in range(366):
                for k in range(NSLOTS):  # {type u16, parameter u16, date u32}
                    kind, _, date = struct.unpack_from('<HHI', edit, CALENDAR + row * ROW + SLOTS + 8 * k)
                    if kind in DAYS_OF and date & 0xFFFF == year and (name == 'as captured' or kind not in WORLD): events[row].append(kind)
            events[150 - 1].append(0)  # the last round day of competition 4, 30 May
            for row in sorted(events):
                day = datetime.date(year, 1, 1) + datetime.timedelta(row)
                e.write(base + TODAY, struct.pack('<HHIHBB', row, year, 366 if year % 4 == 0 else 365, year, day.month, day.day))
                before = e.read(base + RECORDS, KINDS * RECORD)
                seed = struct.unpack('<4I', e.read(state, 16))
                c = e.call(STEP, titles)
                if not c.ok: print('stopped', n, name, day, events[row], c.stop, e.refused[-2:]); sys.exit(1)
                after = e.read(base + RECORDS, KINDS * RECORD)
                game = state_of(after) + list(struct.unpack('<4I', e.read(state, 16)))
                port = d.ask('year %d %d %d %d %d %d %s' % (year | day.month << 16 | day.day << 24, *seed, len(best[41 in events[row]]) // 3, ' '.join(map(str, best[41 in events[row]]))))
                seen['steps'] += 1; seen['event %s' % events[row]] += 1; seen['event %s: something written' % events[row]] += before != after
                seen['event %s: draws made' % events[row]] += seed != tuple(game[-4:])
                if not same(game, port):
                    bad += 1
                    at = next((k for k, (a, b) in enumerate(zip(game, port)) if a is not None and a != b), min(len(game), len(port)))
                    print('DIFFERS', n, name, day, events[row], 'word', at, 'of', len(game), len(port), game[at:at + 6], port[at:at + 6])
        print('dump %d done, %d different' % (n, bad), flush=True)
    for k, v in sorted(seen.items()): print('  %6d  %s' % (v, k))
    print('different %d' % bad)
    sys.exit(1 if bad or not seen['steps'] else 0)


if __name__ == '__main__':
    main()
