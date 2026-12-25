#!/usr/bin/env python3
"""Spec: rules of the user club's day that no capture shows, under emulation vs production (oracle_prod dayrules).

  train  MLUser_SkillTraining_DailyStep 0x1412E0CC0 with 0x1412DCAE0: a target skill, its progress and a number of days are set in one training
         entry of a captured EditData. Compared: the progress, the target, the player's skill field, and the message 0x34 (player and skill).
  terms  UserClub_Player_DeservesBetterTerms 0x140EE7A40 for every player of the user club at several offer values. Compared: the answer.

  bonus  the four clause conditions (slot +0x60 of the option classes: appearance 0x140F786E0, win 0x140F79C30, goal 0x140F795E0, clean sheet
         0x140F7A320) for players in the lineups of filed matches of every competition stage. Compared: which clauses pay. A clause reads
         its contract's player and the current match index only; both are given.

  outcome  Competition_Match_TeamOutcome 0x141510F00 for both clubs of filed matches, as played and with the match (and its other leg) set to 1-1.
         All matches of the play-offs 65, 84 and 85 are taken, whose level ties the league table decides.

For `terms` the runtime block (owner +0x78: the results the scorer tables read) comes from probe 77's rt77_N.bin beside edit77_N.bin; a state
without it runs `train` only.

Substitution (terms): the user tracker (UserClub_TrackerSlots and its locks) is not in the capture; it exists, and the offer value 0x140EEBDC0
is the number under test, which the port reads from one signed contract. The game reads the eleven of the season from its runtime block; the
port computes it from the same matches (ml::season_awards).

Every state with a complete league whose runtime block exists is run a second time as a prepared state: the user's mark (team record +0x41D) and
the manager record's club move to a club of the same league's relegation zone, and three players in training are injured. No capture has either case.

usage: spec_day_rules.py <exe> <oracle_prod> <edit.bin>... [--train N] [--bonus MATCHES] [--seed S]
"""
from __future__ import annotations

import collections
import os
import random
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu  # noqa: E402
from spec_scout_step import powf_square  # noqa: E402
from state import Capture, define_kickoff_table, define_mode_manager, define_static_globals, map_editdata  # noqa: E402

TRAIN, TERMS, GET_FIELD, GET_RECORD, TEAM_BY_KIND = 0x1412E0CC0, 0x140EE7A40, 0x1414C66C0, 0x1414BB2A0, 0x1414BB650
TRACKER, SLOT_COPY, SLOT_DROP, SLOT_HELD, SLOT_FIRST, LOCK, UNLOCK, OFFER_VALUE = (
    0x140EEE6A0, 0x140EDF3C0, 0x140EDF4E0, 0x140EDF7C0, 0x140EDF9C0, 0x140EDF930, 0x140EDF710, 0x140EEBDC0)
BASE, RUNTIME = 0x7FF4DA380010, 0x7FF4DD970010
TABLE, ENTRY, ENTRIES, KIND_COPY = 0x1676324 + 0x493EC, 0x170, 0x52, 0x1676324 + 0x768A4
STORE, MESSAGE, MESSAGES = 0x1798AB0 + 0x80A98, 0x38, 200
PLAYER_SIZE, DAYS_OUT, NONE = 0x17C, 0x148, 108
TEAMS, TEAM_SIZE, TEAM_COUNT, ROSTER, ROSTER_COUNT = 0xADF4BC, 0x690, 0xD0BCEC, 332, 1062
KIND_USER, USER_MARK, MANAGER = 0x1427E6F7A, 0x41D, 0x1798AB0
REASONS = {0x140EE7C1D: 'leading scorer', 0x140EE7CB2: 'most assists', 0x140EE7F1F: 'eleven of the season', 0x140EE7FBB: 'squad meter', 0x140EE8277: 'club relegated'}  # the exits with `yes`
CLAUSES = ((0x140F786E0, 1, 'appearance'), (0x140F79C30, 10, 'win'), (0x140F795E0, 100, 'goal'), (0x140F7A320, 1000, 'clean sheet'))
MATCHES, MATCH, MATCH_COUNT, SETUP = 0xE9FF08, 0x254, 13000, 0x35960
OUTCOME, PLAY_OFFS, GOALS = 0x141510F00, (65, 84, 85), 0x1C
LEAGUE, COMPLETE, ZONE = 0x141510280, 0x141546C70, 0x141546F40


def owner_of(e: Emu) -> int: return struct.unpack('<Q', e.read(0x143705E10, 8))[0]


def u32(b, o: int) -> int: return struct.unpack_from('<I', b, o)[0]


class Driver:
    def __init__(self, path: str, edit: str, exe: str):
        self.p = subprocess.Popen([path, 'dayrules', edit, exe], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def ask(self, line: str) -> list[int]:
        self.p.stdin.write(line + '\n'); self.p.stdin.flush()
        row = self.p.stdout.readline().split()
        if not row: raise RuntimeError('the driver ended')
        return [int(x) for x in row[1:]]


def main() -> None:
    args = sys.argv[1:]
    opt = {}
    for k in ('--train', '--bonus', '--seed'):
        if k in args: i = args.index(k); opt[k] = int(args[i + 1]); del args[i:i + 2]
    exe, driver, edits = args[0], args[1], args[2:]
    seen, bad, total = collections.Counter(), 0, 0

    def verdict(what: str, game, port) -> None:
        nonlocal bad, total
        total += 1
        if game != port:
            bad += 1
            if bad <= 12: print('DIFFERS', what, 'game', game, 'port', port)

    states = [(os.path.basename(p), p, p) for p in edits]
    folder = tempfile.TemporaryDirectory()
    for name, path, origin in states:
        rnd = random.Random('%s %d' % (name, opt.get('--seed', 1)))
        raw = open(path, 'rb').read()
        d = Driver(driver, path, exe)
        e = Emu(exe, footprint=False)
        e.replace_allocator()
        e.import_handlers['powf'] = powf_square
        runtime = origin.replace('edit77_', 'rt77_')
        blocks = {0x78: (runtime, RUNTIME, 'owner+0x78 runtime block captured with this EditData; its address in the game is not needed (no word of the dump looks like a pointer)')}
        has_runtime = runtime != origin and os.path.exists(runtime)
        base = map_editdata(e, Capture(name, path, BASE, 'any address: the code reaches EditData through the owner', blocks if has_runtime else {}), raw)
        define_mode_manager(e); define_static_globals(e); define_kickoff_table(e)
        store = bytearray(raw[STORE:STORE + MESSAGE * MESSAGES])
        for k in range(MESSAGES): struct.pack_into('<I', store, k * MESSAGE, 0xFF)
        e.write(base + STORE, bytes(store))
        out = e.alloc(0x40)

        entries = [k for k in range(ENTRIES) if u32(raw, TABLE + k * ENTRY + 4)]
        cases = []
        for k in entries:
            ref = struct.unpack_from('<Q', raw, TABLE + k * ENTRY)[0]
            hurt = raw[(ref & 0xFFFF) * PLAYER_SIZE + DAYS_OUT] != 0
            cases.append((not hurt, rnd.random(), k, ref))
        for _, _, k, ref in sorted(cases)[:3] + rnd.sample(cases, min(len(cases), opt.get('--train', 12))):
            rec = e.call(GET_RECORD, base, ref).rax
            open_fields = []
            for f in range(60, NONE):
                e.write(out, bytes(8))
                if e.call(GET_FIELD, rec, f, out).ok and u32(e.read(out, 4), 0) == 0: open_fields.append(f)
            for done, days in ((0, 1), (rnd.randrange(9000), rnd.choice((1, 2, 7))), (rnd.randrange(9600, 10000), rnd.choice((1, 3)))):
                field = rnd.choice(open_fields)
                at = base + TABLE + k * ENTRY
                table = e.read(base + TABLE, ENTRY * ENTRIES)
                player = e.read(rec, PLAYER_SIZE)
                for j in range(ENTRIES): e.write(base + TABLE + j * ENTRY + 0x154, struct.pack('<I', NONE))
                e.write(at + 0x154, struct.pack('<I', field)); e.write(at + 0x16 + 2 * field, struct.pack('<h', done))
                c = e.call(TRAIN, 0, days)  # the first argument (the component) is not read
                if not c.ok: seen['train stopped: %s' % c.stop] += 1; print('stopped', name, k, c.stop); sys.exit(1)
                e.write(out, bytes(8)); e.call(GET_FIELD, rec, field, out)
                posted = [e.read(base + STORE + j * MESSAGE, MESSAGE) for j in range(MESSAGES)]
                posted = [m for m in posted if u32(m, 0) == 0x34]
                game = [struct.unpack('<h', e.read(at + 0x16 + 2 * field, 2))[0], u32(e.read(at + 0x154, 4), 0), u32(e.read(out, 4), 0), len(posted),
                        struct.unpack_from('<Q', posted[0], 4)[0] if posted else 0, struct.unpack_from('<H', posted[0], 0x28)[0] if posted else 0]
                verdict('%s train entry %d field %d done %d days %d' % (name, k, field, done, days), game, d.ask('train %d %d %d %d' % (k, field, done, days)))
                seen['train: ' + ('learned' if posted else 'no session (injured)' if game[0] == done else 'progress')] += 1
                e.write(base + TABLE, table); e.write(rec, player); e.write(base + STORE, bytes(store))

        system = e.synthetic('system data', SETUP + 0x20)
        e.define(owner_of(e) + 0x50, struct.pack('<Q', system), 'owner+0x50', 'system data: only the current match index (+0x35968) is read')
        e.define(system + SETUP + 8, bytes(2), 'match index', 'set before every call')
        option, contract = e.alloc(0x100), e.alloc(0x20)
        e.write(option, bytes(0x100)); e.write(option + 0xE0, struct.pack('<Q', contract))
        filed = collections.defaultdict(list)  # by leg, with extra time or penalties, and by regulation type: all kinds of match are met
        for i in range(MATCH_COUNT):
            o = MATCHES + i * MATCH
            if struct.unpack_from('<H', raw, o)[0] != 0xFFFF and u32(raw, o + 4) >> 30 & 1:
                goals = raw[o + 0x1C:o + 0x22]
                filed[raw[o + 0x22], any(goals[1:3] + goals[4:6]), goals[0] == goals[3], u32(raw, o + 4) & 0xFFFF].append(i)
        kinds = sorted(filed)
        for kind in rnd.sample(kinds, min(len(kinds), opt.get('--bonus', 40))):
            i = rnd.choice(filed[kind]); o = MATCHES + i * MATCH
            lineup = [o + 0x24 + 16 * s for s in range(34) if u32(raw, o + 0x28 + 16 * s)]
            for at in rnd.sample(lineup, min(len(lineup), 6)):
                e.write(contract + 4, raw[at:at + 8]); e.write(system + SETUP + 8, struct.pack('<H', i))
                paid = 0
                for fn, worth, clause in CLAUSES:
                    c = e.call(fn, option)
                    if not c.ok: print('stopped', name, clause, i, c.stop, e.refused[-2:]); sys.exit(1)
                    if c.rax & 0xFF: paid += worth; seen['bonus: ' + clause] += 1
                got = d.ask('bonus %d %d' % (i, u32(raw, at) & 0xFFFF))
                verdict('%s bonus match %d %s player %d' % (name, i, kind, u32(raw, at) & 0xFFFF), paid, got[0])
                seen['bonus: nothing'] += not paid
                seen['bonus: port reports an issue'] += got[1] > 0
        legs = {}
        for group in filed.values():
            for i in group:
                o = MATCHES + i * MATCH
                legs[u32(raw, o + 4) & 0xFFFFFFF, u32(raw, o + 0x14), u32(raw, o + 0x18)] = i
        picked = [i for kind in kinds for i in (filed[kind] if kind[3] in PLAY_OFFS else [rnd.choice(filed[kind])])]
        for i in picked if has_runtime else []:
            o = MATCHES + i * MATCH
            home, away = u32(raw, o + 0x14), u32(raw, o + 0x18)
            other = legs.get((u32(raw, o + 4) & 0xFFFFFFF, away, home), -1) if u32(raw, o + 4) >> 28 & 3 != 2 else -1
            for level in (0, 1):
                if level:
                    for j in (i, other):
                        if j >= 0: e.write(base + MATCHES + j * MATCH + GOALS, bytes((1, 0, 0, 1, 0, 0)))
                game = []
                for h in (home, away):
                    c = e.call(OUTCOME, i, h)
                    if not c.ok: print('stopped', name, 'outcome', i, c.stop, e.refused[-2:]); sys.exit(1)
                    game.append(c.rax & 0xFFFFFFFF)
                port = d.ask('outcome %d %d %d' % (i, other, level))
                reg = u32(raw, o + 4) & 0xFFFF
                if port == [-1, -1]: seen['outcome: not modelled, competition %d' % reg] += 1; continue
                verdict('%s outcome match %d competition %d leg %d other %d level %d' % (name, i, reg, u32(raw, o + 4) >> 28 & 3, other, level), game, port)
                seen['outcome: %s%s' % ('play-off, ' if reg in PLAY_OFFS else '', 'level' if level else 'as played')] += 1
            for j in (i, other):
                if j >= 0: e.write(base + MATCHES + j * MATCH + GOALS, raw[MATCHES + j * MATCH + GOALS:MATCHES + j * MATCH + GOALS + 6])
        if not has_runtime: print('%s: no runtime block, terms not run' % name); continue
        value, why = [0], []
        def back(result):
            def f(em): em.reg('rax', result(em))
            return f
        e.replace(TRACKER, back(lambda em: em.reg('rcx')))
        e.replace(SLOT_COPY, back(lambda em: em.reg('rcx')))
        e.replace(SLOT_DROP, back(lambda em: 0))
        e.replace(SLOT_HELD, back(lambda em: 1))
        e.replace(SLOT_FIRST, back(lambda em: 0))
        e.replace(OFFER_VALUE, back(lambda em: value[0]))
        for at, reason in REASONS.items(): e.on(at, lambda em, reason=reason: why.append(reason))
        e.define(out, struct.pack('<I', 3) + bytes(12), 'arguments', 'EditData_FindTeamByKind(edit, out, kind of the user club, 3)')
        user = u32(e.read(e.call(TEAM_BY_KIND, base, out + 8, KIND_USER, out).rax, 4), 0)
        team = next(TEAMS + TEAM_SIZE * i for i in range(u32(raw, TEAM_COUNT)) if u32(raw, TEAMS + TEAM_SIZE * i) == user)
        for i in range(raw[team + ROSTER_COUNT] & 0x7F):
            ref = struct.unpack_from('<Q', raw, team + ROSTER + 8 * i)[0]
            for value[0] in (0, 1, rnd.randrange(1000, 60000)):
                c = e.call(TERMS, ref)
                if not c.ok: print('stopped', name, hex(ref), c.stop, e.refused[-2:]); sys.exit(1)
                game = c.rax & 0xFF
                verdict('%s terms player %d value %d' % (name, ref & 0xFFFF, value[0]), [game], d.ask('terms %d %d' % (ref & 0xFFFF, value[0])))
                seen['terms: %s' % ('asks, ' + why[-1] if game else 'silent')] += 1
                why.clear()
        print('%s done: %d cases, %d different' % (name, total, bad), flush=True)
        if path != origin: continue
        e.write(out, bytes(4)); e.write(out + 8, struct.pack('<I', user))
        league = e.call(LEAGUE, out + 8, out).rax & 0xFFFF
        if e.call(COMPLETE, league).rax & 0xFF == 0: continue
        for i in range(u32(raw, TEAM_COUNT)):
            other = TEAMS + TEAM_SIZE * i
            if other == team or e.call(ZONE, league, u32(raw, other)).rax & 0xFF == 0: continue
            edit = bytearray(raw)
            edit[other + USER_MARK], edit[team + USER_MARK] = raw[team + USER_MARK], raw[other + USER_MARK]
            edit[MANAGER:MANAGER + 4] = raw[other:other + 4]
            for k in entries[:3]: edit[(u32(raw, TABLE + k * ENTRY) & 0xFFFF) * PLAYER_SIZE + DAYS_OUT] = 10
            prepared = os.path.join(folder.name, name)
            with open(prepared, 'wb') as f: f.write(edit)
            states.append((name + ' prepared', prepared, origin))
            break
    for k, v in sorted(seen.items()): print('  %5d  %s' % (v, k))
    print('cases %d, different %d' % (total, bad))
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()
