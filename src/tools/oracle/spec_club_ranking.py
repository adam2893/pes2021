#!/usr/bin/env python3
"""Spec: the club ranking's rebuild (0x141322FB0, 0x1413235A0) and what it reads, against the production port (ml/club_rank_day.h,
competition_rules.cpp) on captures that hold EditData and the runtime block (probe 77).

Per state: Competition_Regulation_IsComplete of every regulation; every standings table (order and positions); Competition_Regulation_PlaceOfTeam of
every listed club of every complete regulation; then per user club (the captured one and the first clubs of every league, set as the user
club in the state): 0x141579380 for every competition code, the points 0x141519DE0 and the whole table after the rebuild.

usage: spec_club_ranking.py <exe> <oracle_prod> [--states 12345678] [--users N per league]
"""
from __future__ import annotations

import os
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu  # noqa: E402
from state import EDITDATA_SIZE, OWNER_GLOBAL, Capture, define_mode_manager, define_static_globals, map_editdata  # noqa: E402

P77 = 'private-reference/probe77/cap/'
IS_COMPLETE, STANDINGS, PLACE, PLACE_BY_CODE = 0x141546C70, 0x14158B6F0, 0x1415794C0, 0x141579380
USER_POINTS, REBUILD, USER_PART = 0x141519DE0, 0x141322FB0, 0x1413235A0
REGS, REG_SIZE, REG_COUNT = 0xC12E9C, 0x314, 0xD0BCF4
TEAMS, TEAM_SIZE, TEAM_COUNT = 0xADF4BC, 0x690, 0xD0BCEC
RANKING, RANK_COUNT = 0x16705A8, 0x1673488
CLUB_JOB = 0x1798AB0  # the manager's club, which EditData_FindTeamByKind returns first
FIRST_LEAGUE = (1, 6, 11, 49)


def u32(b, o): return struct.unpack_from('<I', b, o)[0]


def ranking(b: bytes) -> list[tuple]:
    """(handle, base, current, bonus, tier) by table position."""
    out = []
    for k in range(u32(b, RANK_COUNT)):
        h, _, base, cur, bonus, tier, _ = struct.unpack_from('<IihhhBB', b, RANKING + 16 * k)
        out.append((h, base, cur, bonus, tier))
    return out


class State:
    def __init__(self, exe: str, n: str) -> None:
        self.edit = open(P77 + 'edit77_%s.bin' % n, 'rb').read()
        self.e = e = Emu(exe, footprint=False)
        e.replace_allocator()
        cap = Capture('probe 77 dump ' + n, P77 + 'edit77_%s.bin' % n, 0x7FF4DA750010, 'any address: the code reaches EditData through the owner',
                      {0x78: (P77 + 'rt77_%s.bin' % n, 0x7FF4F9880010, 'owner+0x78 runtime block of the same stop')})
        self.base = map_editdata(e, cap)
        define_mode_manager(e)
        define_static_globals(e)
        self.arg = e.alloc(16)
        self.out = e.alloc(0x400)
        e.write(self.arg, bytes(16))
        self.held = bytearray(self.edit)
        self.regs = {struct.unpack_from('<h', self.edit, REGS + REG_SIZE * i)[0]: REGS + REG_SIZE * i for i in range(u32(self.edit, REG_COUNT))}

    def call(self, fn, *a) -> int:
        r = self.e.call(fn, *a)
        if not r.ok: raise RuntimeError('%#x%s: %s' % (fn, a, r.stop))
        return r.rax

    def live(self, reg: int) -> list[int]:
        o = self.regs[reg]
        return [u32(self.edit, o + 0x170 + 4 * k) for k in range(self.edit[o + 0x30A] & 0x7F)]

    def standings(self, reg: int) -> list[tuple[int, int]]:
        p = self.call(STANDINGS, reg)
        if p == 0: return []
        n = u32(self.e.read(p + 0x3C0, 4), 0)
        rows = self.e.read(p, 20 * n)
        return [struct.unpack_from('<Ii', rows, 20 * k) for k in range(n)]

    def with_user(self, team: int) -> bytes:
        """The state with `team` as the user club: the manager's club job and the control byte of the record."""
        b = bytearray(self.edit)
        struct.pack_into('<I', b, CLUB_JOB, team)
        for i in range(u32(b, TEAM_COUNT)):
            o = TEAMS + TEAM_SIZE * i
            if u32(b, o) == team: b[o + 0x41D] = 0
            elif b[o + 0x41D] != 0xFF: b[o + 0x41D] = 0xFF
        for i in range(0, EDITDATA_SIZE, 0x10000):  # only the changed pages of the state the emulator holds
            if b[i:i + 0x10000] != self.held[i:i + 0x10000]: self.e.write(self.base + i, bytes(b[i:i + 0x10000]))
        self.held = b
        return bytes(b)

    def rebuilt(self, old_rank: int) -> list[tuple]:
        """The table after the game's rebuild; the ranking region is put back afterwards."""
        self.e.write(self.out, struct.pack('<i', old_rank) + bytes(0x3FC))
        self.call(REBUILD, self.out, self.arg)
        self.call(USER_PART, self.out, self.arg)
        n = RANK_COUNT + 4 - RANKING
        out = ranking(bytes(RANKING) + self.e.read(self.base + RANKING, n))
        self.e.write(self.base + RANKING, bytes(self.held[RANKING:RANKING + n]))
        return out

    def next_open(self, reg: int) -> bool:
        """A later stage of the regulation's competition is still running: a place that goes through is then read from the runtime record."""
        i16 = lambda r, o: struct.unpack_from('<h', self.edit, self.regs[r] + o)[0]
        parent = i16(reg, 0x76)
        reg = parent if parent in self.regs else reg
        for _ in range(8):
            reg = i16(reg, 0x78)
            if reg == -1 or reg not in self.regs: return False
            if not self.call(IS_COMPLETE, reg) & 0xFF: return True
        return False


def port(driver: str, edit: bytes) -> dict:
    with tempfile.NamedTemporaryFile(suffix='.bin', dir='private-reference/oracle', delete=False) as f: f.write(edit)
    try: lines = subprocess.run([driver, 'ranking', f.name], check=True, capture_output=True, text=True).stdout.split('\n')
    finally: os.unlink(f.name)
    out = {k: {} for k in 'CTPQ'}
    out['R'] = []
    for ln in lines:
        c = ln.split()
        if not c: continue
        if c[0] == 'C': out['C'][int(c[1])] = int(c[2])
        elif c[0] in 'TP': out[c[0]][int(c[1])] = [tuple(map(int, x.split(':'))) for x in c[2:]]
        elif c[0] == 'Q': out['Q'][int(c[1])] = int(c[3])
        elif c[0] == 'U': out['U'] = int(c[1])
        else: out['R'].append(tuple(map(int, c[1:])))
    return out


def main() -> int:
    exe, driver = sys.argv[1], sys.argv[2]
    opt = lambda k, d: sys.argv[sys.argv.index(k) + 1] if k in sys.argv else d
    total_bad = 0
    for n in opt('--states', '12345678'):
        s = State(exe, n)
        p = port(driver, s.edit)
        bad = {k: [] for k in 'CTPQUR'}
        count = dict.fromkeys(bad, 0)
        running = []

        def cmp(kind, key, game, ours):
            count[kind] += 1
            if game != ours: bad[kind].append((key, game, ours))

        for r in s.regs:
            if r == -1: continue
            done = s.call(IS_COMPLETE, r) & 0xFF
            cmp('C', r, done, p['C'][r])
            game = s.standings(r)
            if any(pos != -1 for _, pos in game): cmp('T', r, game, p['T'][r])  # -1 in every row: not sorted yet, no match played
            if done and s.next_open(r): running.append(r)
            elif done:
                ours = dict(p['P'].get(r, []))
                for h in s.live(r): cmp('P', (r, hex(h)), s.call(PLACE, r, h) & 0xFF, ours.get(h))
        codes = sorted({u32(s.edit, o + 0x80) for o in s.regs.values()})
        users = [next(u32(s.edit, TEAMS + TEAM_SIZE * i) for i in range(u32(s.edit, TEAM_COUNT)) if s.edit[TEAMS + TEAM_SIZE * i + 0x41D] != 0xFF)]
        for r, o in s.regs.items():
            if u32(s.edit, o + 0x308) >> 23 & 0x3F not in FIRST_LEAGUE: continue
            # A running league without a played match has position -1 everywhere; the game's rule then reads outside its table of steps.
            if s.call(IS_COMPLETE, r) & 0xFF or any(p != -1 for _, p in s.standings(r)): users += s.live(r)[:int(opt('--users', '1'))]
        for u in dict.fromkeys(users):
            edit = s.with_user(u)
            q = port(driver, edit)
            old = [x[0] for x in ranking(edit)].index(u) + 1
            for c in codes: cmp('Q', (c, hex(u)), s.call(PLACE_BY_CODE, c, u) & 0xFF, q['Q'].get(c))
            # The game asks for the points only once the club's league is complete (and reads outside its tables before a half has started).
            if any(u in s.live(r) and s.call(IS_COMPLETE, r) & 0xFF for r, o in s.regs.items() if u32(edit, o + 0x308) >> 23 & 0x3F in FIRST_LEAGUE):
                cmp('U', hex(u), s.call(USER_POINTS, s.arg) & 0xFFFFFFFF, q['U'])
            game = s.rebuilt(old)
            cmp('R', hex(u), [k for k in range(len(game)) if k >= len(q['R']) or game[k] != q['R'][k]][:5], [])
        names = dict(C='complete', T='standings', P='places', Q='places by code', U='user points', R='tables after the rebuild')
        scores = '; '.join('%s %d/%d' % (names[k], count[k] - len(bad[k]), count[k]) for k in bad)
        print('dump %s: %s; places not compared (next stage running): regs %s' % (n, scores, running))
        for k in bad:
            for x in bad[k][:4]: print('   %s %s' % (names[k], str(x)[:300]))
            total_bad += len(bad[k])
    print('mismatches: %d' % total_bad)
    return 1 if total_bad else 0


if __name__ == '__main__':
    sys.exit(main())
