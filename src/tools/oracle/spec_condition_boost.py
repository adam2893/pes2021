#!/usr/bin/env python3
"""Spec: ML_UserClub_ConditionBoost (0x14153E490) under emulation against the production port (ml::detail::boost_user_club) on EditData
captures: the generator's words after the call and every squad player's condition level.

Per capture and generator seed four states run, each on one of the user club's matches from the capture's date on: as captured; with 1 to 3
squad players in development phase 15 (trait 10); with players of the club's last match in phase 21 (traits 14 and 6) and their ratings there
set around the limit of 6.0; and with both. The changes are written into the capture for both sides. One line per capture, with the
number of runs with a trait-10 player and of trait-6 shuffles that ran.

usage: spec_condition_boost.py <exe> <oracle_prod> <edit.bin>... [--seeds N]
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
from state import Capture, define_mode_manager, define_static_globals, map_editdata  # noqa: E402

BOOST, SHUFFLES = 0x14153E490, (0x140F19F60, 0x140FAB800)  # Std_ShuffleU64 (twice per boost) and trait 6's shuffle
GEN_PTR = 0x1437066A8
PLAYERS, PLAYER_SIZE = 0, 0x17C
TEAMS, TEAM_SIZE, TEAM_COUNT = 0xADF4BC, 0x690, 0xD0BCEC
MATCHES, MATCH_SIZE, MATCH_COUNT = 0xE9FF08, 0x254, 13000
DATE = 0x1642A24


def u16(b, o): return struct.unpack_from('<H', b, o)[0]
def u32(b, o): return struct.unpack_from('<I', b, o)[0]
def order(date: int) -> tuple: return date & 0xFFFF, date >> 16 & 0xFF, date >> 24


class Case:
    def __init__(self, edit: bytes) -> None:
        self.b = edit
        self.user = next(t for t in (TEAMS + TEAM_SIZE * i for i in range(u32(edit, TEAM_COUNT))) if edit[t + 0x41D] != 0xFF)
        self.club = u32(edit, self.user)
        self.squad = [struct.unpack_from('<Q', edit, self.user + 0x14C + 8 * k)[0] for k in range(u16(edit, self.user + 0x426) & 0x7F)]
        mine = [(order(u32(edit, o + 8)), i, o) for i in range(MATCH_COUNT) for o in [MATCHES + MATCH_SIZE * i]
                if u16(edit, o) != 0xFFFF and self.club in (u32(edit, o + 0x14), u32(edit, o + 0x18)) and u16(edit, o + 8) != 0xFFFF]
        today = order(u32(edit, DATE))
        self.next = {}  # the first match from today on in every regulation: leagues, cups and friendlies
        for m in sorted(mine):
            if m[0] >= today: self.next.setdefault(u16(edit, m[2] + 4), m)
        self.next = list(self.next.values())
        self.last = max((m for m in mine if m[0] < today and m[0][0] == today[0]), default=None)

    def player(self, ref: int) -> int: return PLAYERS + PLAYER_SIZE * (ref & 0xFFFF)

    def state(self, kind: int, rnd: random.Random) -> bytes:
        b = bytearray(self.b)
        if kind & 1:
            for ref in rnd.sample(self.squad, rnd.randint(1, 3)):
                b[self.player(ref) + 0x150] = 15
                b[self.player(ref) + 0x147] = b[self.player(ref) + 0x147] & 0xF8 | rnd.randint(0, 4)
        if kind & 2 and self.last:
            entries = [e for s in range(34) for e in [self.last[2] + 0x24 + 16 * s]
                       if struct.unpack_from('<Q', b, e)[0] in self.squad and u32(b, e + 0xC) >> 22 & 1]
            for e in rnd.sample(entries, min(3, len(entries))):
                b[self.player(struct.unpack_from('<Q', b, e)[0]) + 0x150] = 21
                struct.pack_into('<I', b, e + 0xC, u32(b, e + 0xC) & ~0x3F80 | rnd.choice((0, 45, 59, 60, 70)) << 7)
        return bytes(b)


def main() -> None:
    a = sys.argv[1:]
    seeds = int(a[a.index('--seeds') + 1]) if '--seeds' in a else 3
    if '--seeds' in a: del a[a.index('--seeds'):a.index('--seeds') + 2]
    exe, driver, total, wrong = a[0], a[1], 0, 0
    for path in a[2:]:
        c = Case(open(path, 'rb').read())
        name = os.path.basename(path)
        if not c.next: print(name, 'no user match left: skipped'); continue
        e = Emu(exe, footprint=False)
        e.replace_allocator()
        base = map_editdata(e, Capture(name, path, 0x7FF4DA750010, 'any address: the code reaches EditData through the owner'), c.b)
        define_mode_manager(e)
        define_static_globals(e)
        gen = e.synthetic('generator', 16)
        e.define(GEN_PTR, struct.pack('<Q', gen), 'generator pointer', 'Random_Xorshift128_Next reads its state through [0x1437066A8]')
        e.define(gen, bytes(16), 'generator words', 'set before every call')
        shuffles = [0]
        def count(em): shuffles[0] += 1
        for va in SHUFFLES: e.on(va, count)
        seen, bad, held = collections.Counter(), [], c.b
        rnd = random.Random(name)
        for run in range(4 * seeds):
            b = c.state(run % 4, rnd)
            words = [rnd.getrandbits(32) for _ in range(4)]
            # Write only what the state changes, and what the last call changed.
            for ref in c.squad: e.write(base + c.player(ref), b[c.player(ref):c.player(ref) + PLAYER_SIZE])
            if c.last: e.write(base + c.last[2], b[c.last[2]:c.last[2] + MATCH_SIZE])
            e.write(gen, struct.pack('<4I', *words))
            shuffles[0] = 0
            match = c.next[run // 4 % len(c.next)] if run % 4 else c.next[(run // 4 + 1) % len(c.next)]
            r = e.call(BOOST, u16(b, match[2]))
            if not r.ok: raise RuntimeError('%s run %d: %s' % (name, run, r.stop))
            want = struct.unpack('<4I', e.read(gen, 16)), [e.read(base + c.player(ref) + 0x147, 1)[0] & 7 for ref in c.squad]
            with tempfile.NamedTemporaryFile(suffix='.bin') as f:
                f.write(b); f.flush()
                p = subprocess.run([driver, 'boost', exe, f.name, str(match[1]), *map(str, words)], capture_output=True, text=True)
            if p.returncode: raise RuntimeError(p.stderr)
            rows = [line.split() for line in p.stdout.splitlines()]
            got = tuple(int(x) for x in rows[1][1:]), [int(x[2]) for x in rows[2:]]
            total += 1
            leaders = [b[c.player(ref) + 0x147] & 7 for ref in c.squad if b[c.player(ref) + 0x150] == 15]
            seen['trait 10'] += bool(leaders)
            seen['no boost' if rows[0][1] == '-2' else 'derby' if rows[0][2] == '1' else 'boost'] += 1
            seen['trait 6 shuffles'] += shuffles[0] - 2 if shuffles[0] else 0
            if got != want:
                bad.append(('run %d' % run, 'regulation %d' % u16(b, match[2] + 4), 'port N %s' % rows[0][1], 'generator %s' % ('equal' if got[0] == want[0] else 'differs'),
                            [('%#x' % (r & 0xFFFF), 'phase %d' % b[c.player(r) + 0x150], b[c.player(r) + 0x147] & 7, 'game %d port %d' % (y, x))
                             for r, x, y in zip(c.squad, got[1], want[1]) if x != y][:4]))
        wrong += len(bad)
        print(name, 'club %#x' % c.club, 'regulations', [u16(c.b, m[2] + 4) for m in c.next], 'last', c.last and c.last[:2], 'mismatches', len(bad), dict(seen), bad[:4], flush=True)
    print('runs %d, mismatches %d' % (total, wrong))
    sys.exit(wrong != 0)


if __name__ == '__main__':
    main()
