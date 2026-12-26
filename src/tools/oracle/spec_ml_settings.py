#!/usr/bin/env python3
"""Spec: the readers of the ML General Settings under emulation, for every menu value, on EditData dumps of normal play (settings audit, row 29).

  status  Calendar_TransferWindowStatus (0x14150D990): each date of a year from the dump's day, stops 0 / 1 / 5 / 31, against
          ml::event_day_status. The match part (0x14151CC70) is answered with "none" on both sides.
  turn    Calendar_IsWindowMonthTurn (0x141577530) with every date of a year as today, against ml::window_month_turn; the match part runs.
  gate    ComAgent_DailyWorkGate (0x141571900) with the first-window byte 1 and 0, against World::scene_active && ml::first_window_open.
  terms   what the negotiation byte (0..4) adds inside UserClub_RenewalScore, ComAgent_PlayerAcceptBase and ComAgent_ClubAcceptBase: the value
          minus the value at setting 2. The callees that read the agents' club plans and
          the search's sale object (heap objects no dump holds) return 0, so only the
          difference is a result; values at the 0 / 100 clamp are left out.

The other side is `settings_port` (settings_port.cpp beside this file): one line per case. usage: spec_ml_settings.py <exe> <settings_port> <edit.bin>...
"""
from __future__ import annotations

import collections
import datetime
import os
import struct
import subprocess
import sys

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu  # noqa: E402
from state import Capture, define_mode_manager, define_static_globals, map_editdata  # noqa: E402

BASE = 0x7FF4DA750010  # any base: the functions reach EditData through the owner global, a stale pointer would stop the run
STATUS, GATE, MATCH_PART, TURN = 0x14150D990, 0x141571900, 0x14151CC70, 0x141577530
SCORE, PLAYER_BASE, CLUB_BASE = 0x140F7F230, 0x140F7E320, 0x140F7EB40
PLAN_CALLEES = {0x140F7D4D0: 'ComAgent_ClubPlanByteTerm', 0x140F7CB50: 'ComAgent_PlanFlagWeightTerm', 0x140F7CC70: 'plan flags of a player',
                0x140F7C240: 'morale minus squad meter', 0x140F7C100: 'league slot term', 0x140F7C310: 'related club term', 0x140EE9800: 'offer scouted',
                0x140F80920: 'PlayerSearch_SaleObjectHoldsPlayer', 0x140F80A10: 'sale object holds the player (club side)'}
STOPS, FREQ, NEGOTIATION, FIRST_WINDOW = 0x1789480, 0x1789485, 0x1789486, 0x1789488
TODAY, TEAMS, TEAM_SIZE, TEAM_COUNT = 0x1642A24, 0xADF4BC, 0x690, 0xD0BCEC


def word(d: datetime.date) -> int: return d.year | d.month << 16 | d.day << 24


def main() -> None:
    exe, port, dumps = sys.argv[1], sys.argv[2], sys.argv[3:]
    total = collections.Counter()
    for path in dumps:
        edit = bytearray(open(path, 'rb').read())
        want = collections.defaultdict(dict)
        for line in subprocess.run([port, path, exe], capture_output=True, text=True, check=True).stdout.splitlines():
            kind, a, b, v = line.split()
            want[kind][int(a), int(b, 16)] = v
        e = Emu(exe, footprint=False)
        e.replace_allocator()
        map_editdata(e, Capture(os.path.basename(path), path, BASE, 'synthetic base'), bytes(edit))
        define_mode_manager(e)
        define_static_globals(e)
        date, out = e.alloc(8), e.alloc(16)
        stop = collections.Counter()

        def zero(em): em.reg('rax', 0)

        def put(off: int, fmt: str, v: int): e.write(BASE + off, struct.pack(fmt, v))

        def run(fn: int, *args: int):
            r = e.call(fn, *args, max_insns=20_000_000)
            if not r.ok: stop['%x: %s' % (fn, r.stop)] += 1
            return r.rax & 0xFFFFFFFF if r.ok else None
        # negotiation terms first (their own replacements), then the calendar functions
        t0 = struct.unpack_from('<I', edit, TODAY)[0]
        day0 = datetime.date(t0 & 0xFFFF, t0 >> 16 & 0xFF, t0 >> 24)
        for (_, d), v in want['turn'].items():
            put(TODAY, '<I', d)
            e.write(date, struct.pack('<I', d))
            got = run(TURN, date)
            total['turn ' + ('stopped' if got is None else 'equal' if (got & 0xFF) == int(v) else 'DIFFERENT')] += 1
            if got is not None and got & 0xFF: total['turn days'] += 1
            if got is not None and (got & 0xFF) != int(v) and total['turn DIFFERENT'] <= 8: print('  turn %08X: game %d, port %s' % (d, got & 0xFF, v))
        put(TODAY, '<I', t0)
        e.replace(MATCH_PART, zero)
        for (stops, d), v in want['status'].items():
            put(STOPS, '<I', stops)
            e.write(date, struct.pack('<I', d))
            got = run(STATUS, date, 0, out)
            total['status ' + ('stopped' if got is None else 'issue' if v == '?' else 'equal' if got == int(v) else 'DIFFERENT')] += 1
            if got is not None and v != '?' and got != int(v) and total['status DIFFERENT'] <= 8: print('  status stops %d %08X: game %d, port %s' % (stops, d, got, v))
        put(STOPS, '<I', struct.unpack_from('<I', edit, STOPS)[0])
        for (fw, d), v in want['gate'].items():
            put(FIRST_WINDOW, 'B', fw)
            got = run(GATE, d, 0)
            total['gate ' + ('stopped' if got is None else 'issue' if v == '?' else 'equal' if (got & 0xFF) == int(v) else 'DIFFERENT')] += 1
        put(FIRST_WINDOW, 'B', edit[FIRST_WINDOW])
        for a in PLAN_CALLEES: e.replace(a, zero)
        user = [TEAMS + i * TEAM_SIZE for i in range(struct.unpack_from('<I', edit, TEAM_COUNT)[0]) if edit[TEAMS + i * TEAM_SIZE + 0x41D] != 0xFF]
        for t in user[:1]:
            handle = struct.unpack_from('<I', edit, t)[0]
            n = struct.unpack_from('<H', edit, t + 0x426)[0] & 0x7F
            refs = [struct.unpack_from('<Q', edit, t + 0x14C + 8 * j)[0] for j in range(n)]
            for name, fn, args in (('score', SCORE, ()), ('player', PLAYER_BASE, ()), ('club', CLUB_BASE, (0,))):
                for r in refs:
                    vals = []
                    for s in range(5):
                        put(NEGOTIATION, 'B', s)
                        v = run(fn, r, handle, *args)
                        vals.append(None if v is None else v - (1 << 32) if v >> 31 else v)
                    if None in vals: total[name + ' stopped'] += 1; continue
                    if name != 'score' and (min(vals) <= 0 or max(vals) >= 100): total[name + ' clamped'] += 1; continue
                    total['%s setting terms %s' % (name, [v - vals[2] for v in vals])] += 1
        print('%s (%s): %d stops %s' % (os.path.basename(path), day0, sum(stop.values()), dict(stop.most_common(4))))
    for k, v in sorted(total.items()): print('%-60s %d' % (k, v))
    print('MXCSR 0x1F80 (Windows default); settings bytes written by this spec; match part and plan callees answered as stated above')
    sys.exit(1 if any('DIFFERENT' in k for k in total) else 0)


if __name__ == '__main__':
    main()
