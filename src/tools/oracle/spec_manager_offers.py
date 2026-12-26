#!/usr/bin/env python3
"""Spec: the posts offered to the manager in the original program vs production (ml/manager_offers.h, `oracle_prod dayrules` command `offers`) on
captured states, with the manager in turn at clubs of every first league.

  clubs     UserCoachAgent_GenerateClubOffers 0x140FA21B0 on the six days of event 13, no offer open.
  pick      UserCoachAgent_PickOfferingClub 0x140FA5710 with one to three clubs left out, as the port's days use it (compared through whole days: the
            open offers of the fake inbox are given to the original as its left-out list).
  nations   0x140FA2D40 on 4 August 2021, 2022 and 2023, with and without a national team, his country drawn from the national teams.
  request   0x140FA4820 with a drawn club, his club drawn too.
Compared: the teams that offer in their order, the mails (id and team) and the generator's state.

Substitutions: the agent's shared object is an empty one (no open contracts); 0x140F9FF60, which puts an offer into the contract store, and
Manager_Messages_Post only record their arguments. How long an offer stands is therefore not compared here.

usage: spec_manager_offers.py <exe> <oracle_prod> <probe77 cap dir> [dump number...]
"""
from __future__ import annotations

import collections
import os
import random
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import TEB, Emu  # noqa: E402
from spec_awards import REG_COUNT, REG_SIZE, REGS, TODAY  # noqa: E402
from spec_day_rules import BASE, RUNTIME, TEAM_COUNT, TEAM_SIZE, TEAMS, USER_MARK, Driver, u32  # noqa: E402
from spec_scout_step import powf_square  # noqa: E402
from state import Capture, define_kickoff_table, define_mode_manager, define_static_globals, map_editdata  # noqa: E402

CLUBS, NATIONS, REQUEST = 0x140FA21B0, 0x140FA2D40, 0x140FA4820
CREATE_OFFER, POST = 0x140F9FF60, 0x1414DC4E0
AGENT, LOCK, UNLOCK = 0x140EE7280, 0x140EDF930, 0x140EDF710
CLUB_JOB, NATION_JOB, COUNTRY, RNG_PTR = 0x1798AB0, 0x1798AB4, 0x1789464, 0x1437066A8
CALENDAR, ROW, SLOTS = 0x16038A8 + 0x234, 0x2C4, 18
NO_TEAM = 0xFFFFFFFF
DAYS = ((5, 9), (6, 13), (6, 28), (11, 7), (12, 12), (12, 30))


def main() -> None:
    exe, driver, folder = sys.argv[1:4]
    seen, bad = collections.Counter(), 0
    for n in map(int, sys.argv[4:] or range(1, 9)):
        rnd = random.Random(20251225 + n)
        path, rt = (os.path.join(folder, '%s77_%d.bin' % (k, n)) for k in ('edit', 'rt'))
        raw = open(path, 'rb').read()
        d = Driver(driver, path, exe)
        e = Emu(exe, footprint=False)
        e.replace_allocator()
        e.import_handlers['powf'] = powf_square
        base = map_editdata(e, Capture('probe 77 dump %d' % n, path, BASE, 'any address: the code reaches EditData through the owner', {
            0x78: (rt, RUNTIME, 'runtime block of the same stop')}), raw)
        define_mode_manager(e); define_static_globals(e); define_kickoff_table(e)
        state = e.synthetic('generator', 0x10)
        e.define(RNG_PTR, struct.pack('<Q', state), 'generator pointer', 'Random_Xorshift128_StatePtr 0x1437066A8')
        e.define(state, bytes(16), 'generator', 'set before every case')
        agent, me = e.synthetic('agent with an empty inbox', 0x200), e.synthetic('component', 0x200)
        request = e.synthetic('request', 0x10)
        e.define(agent, bytes(0x200), 'agent', 'stated substitution: no contracts'); e.define(me, bytes(0x200), 'component', 'only +0xC8 is read')
        e.define(me + 0xC8, struct.pack('<Q', request), 'request pointer', 'read in 0x140FA4820')
        e.define(request, bytes(0x10), 'request', 'set before every case')
        slots, local = e.synthetic('thread storage pointers', 0x200), e.synthetic('thread storage', 0x200)
        e.define(TEB + 0x58, struct.pack('<Q', slots), 'thread storage pointer', 'x64 ABI'); e.define(slots, struct.pack('<Q', local) * 64, 'thread storage pointers', 'one block')
        e.define(0x1437067A0, bytes(4), 'TLS index of the module', 'set by the loader; every slot above leads to the same block')
        e.define(local + 0x58, bytes(4), 'allocator kind', '0x1403FB710, 0x1403FB730: swapped around container growth; the allocator is replaced')
        made, mails, has_agent = [], [], [True]

        block = e.synthetic('count block of the agent handle', 0x18)  # count, object +8, dead flag +0x10 (ModeHandle_Copy, _IsAlive)
        e.define(block, bytes(0x18), 'count block', 'set when a handle is made')

        def give_agent(em) -> None:
            em.write(block, struct.pack('<QQQ', 1000, agent if has_agent[0] else 0, 0))
            em.write(em.reg('rcx'), struct.pack('<Q', block)); em.reg('rax', em.reg('rcx'))

        def record(em) -> None:
            made.append(u32(em.read(em.reg('rdx'), 4), 0)); em.reg('rax', 0)

        def post(em) -> None:
            arg = u32(em.read(em.reg('r8'), 4), 0)
            team = struct.unpack('<Q', em.read(em.reg('rsp') + 0x40, 8))[0]
            mails.extend([arg, u32(em.read(team, 4), 0)]); em.reg('rax', 1)
        e.replace(AGENT, give_agent); e.replace(CREATE_OFFER, record); e.replace(POST, post)
        for f in (LOCK, UNLOCK): e.replace(f, lambda em: em.reg('rax', 0))

        teams = {u32(raw, o): o for o in (TEAMS + i * TEAM_SIZE for i in range(u32(raw, TEAM_COUNT)))}
        national = [h for h, o in teams.items() if u32(raw, o + 0x420) >> 26 & 7 == 1]
        country = {h: struct.unpack_from('<H', raw, teams[h] + 0x418)[0] for h in national}
        leagues = []
        for i in range(u32(raw, REG_COUNT)):
            r = REGS + REG_SIZE * i
            live = [h for h in struct.unpack_from('<%dI' % (raw[r + 0x30A] & 0x7F), raw, r + 0x170) if h in teams]
            if u32(raw, r + 0x308) >> 23 & 0x3F in (1, 6, 11) and len(live) > 3: leagues.append(live)
        year = struct.unpack_from('<H', raw, TODAY + 8)[0]
        marked = [o for o in teams.values() if raw[o + USER_MARK] != 0xFF]  # EditData_FindTeamByKind kind 3 looks for the mark, kinds 0 and 1 for the posts
        mark = raw[marked[0] + USER_MARK:marked[0] + USER_MARK + 1]

        def case(what: str, fn: int, date: tuple[int, int, int], event: int, club: int, nation: int, land: int, asked: int = 0) -> None:
            nonlocal bad
            y, m, dd = date
            word = y | m << 16 | dd << 24
            row = (0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334)[m - 1] + dd - 1
            seed = [rnd.getrandbits(32) for _ in range(4)]
            made.clear(); mails.clear()
            e.write(state, struct.pack('<4I', *seed))
            for o in marked: e.write(base + o + USER_MARK, b'\xff')
            marked[:] = [teams[club]]; e.write(base + teams[club] + USER_MARK, mark)
            e.write(base + CLUB_JOB, struct.pack('<II', club, nation)); e.write(base + COUNTRY, struct.pack('<H', land))
            e.write(base + TODAY, struct.pack('<HHIHBB', row, y, 366 if y % 4 == 0 else 365, y, m, dd))
            at = base + CALENDAR + ROW * row
            e.write(at, struct.pack('<HHI', event, 0xFFFF, word) + struct.pack('<HHI', 0xFFFF, 0xFFFF, NO_TEAM) * (SLOTS - 1))
            e.write(request, struct.pack('<II', asked or NO_TEAM, word))
            has_agent[0] = fn != REQUEST
            c = e.call(fn, me)
            e.write(at, raw[CALENDAR + ROW * row:CALENDAR + ROW * row + 8 * SLOTS])
            if not c.ok: print('stopped', n, what, date, club >> 14, c.stop, e.refused[-2:]); sys.exit(1)
            first = list(dict.fromkeys(made))
            club_list, nation_list = ([], first) if fn == NATIONS else (first, [])
            game = [len(club_list), *club_list, len(nation_list), *nation_list, len(mails) // 2, *mails, *struct.unpack('<4I', e.read(state, 16))]
            port = d.ask('offers %d %d %d %d %d 0 %d %d %d %d %d' % (word, event, club, nation, land, asked, *seed))
            seen[what] += 1; seen[what + ': offers'] += len(first); seen[what + ': refusals'] += mails[::2].count(60)
            if game != port:
                bad += 1
                if bad <= 10: print('DIFFERS dump', n, what, date, 'club', club >> 14, 'nation', nation >> 14, 'land', land, '\n   game', game, '\n   port', port)

        for live in leagues:
            for m, dd in DAYS: case('clubs %d.%d.' % (dd, m), CLUBS, (year, m, dd), 13, rnd.choice(live), NO_TEAM, 0x1FF)
        clubs = [h for live in leagues for h in live]
        for y in (2021, 2022, 2023, 2025):
            for _ in range(12):
                case('nations %d' % y, NATIONS, (y, 8, 4), 12, rnd.choice(clubs), rnd.choice([NO_TEAM, rnd.choice(national)]), country[rnd.choice(national)])
        for _ in range(60): case('request', REQUEST, (year, 11, 17), 0, *(lambda a, b: (a, NO_TEAM, 0x1FF, b))(*rnd.sample(clubs, 2)))
        print('dump %d done, %d different' % (n, bad), flush=True)
    for k, v in sorted(seen.items()): print('%7d  %s' % (v, k))
    print('%d different' % bad)
    sys.exit(bad != 0)


if __name__ == '__main__':
    main()
