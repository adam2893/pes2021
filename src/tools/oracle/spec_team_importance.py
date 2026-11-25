#!/usr/bin/env python3
"""Spec: Player_TeamImportance (0x14156FDB0, third argument 0) and Player_AgeCurveClass (0x141531AB0) under emulation against production
ml::team_importance (float bits) and ml::age_curve_class, for every squad player of a sample of clubs on probe 64 A (the remap's entry,
where the squad meter is filled), the user club included. Inputs of the production side: the same EditData through the production
adapter (platform::load_ml_world) and the exe tables.

usage: spec_team_importance.py <exe> <oracle_prod> [--every N]
"""
from __future__ import annotations

import os
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu  # noqa: E402
from state import PROBE64_A, define_mode_manager, define_static_globals, map_editdata  # noqa: E402

TEAM_IMPORTANCE, AGE_CURVE_CLASS = 0x14156FDB0, 0x141531AB0
TEAMS, TEAM_SIZE, TEAM_COUNT = 0xADF4BC, 0x690, 0xD0BCEC


def u32(b: bytes, o: int) -> int: return struct.unpack_from('<I', b, o)[0]


def main() -> None:
    exe, driver = sys.argv[1], sys.argv[2]
    every = int(sys.argv[sys.argv.index('--every') + 1]) if '--every' in sys.argv else 12
    edit = open(PROBE64_A.edit_path, 'rb').read()
    clubs = []
    for i in range(u32(edit, TEAM_COUNT)):
        t = TEAMS + i * TEAM_SIZE
        user = edit[t + 0x41D] != 0xFF
        if u32(edit, t + 0x420) & 0x1C000000 == 0 and edit[t + 0x41C] & 0x7F not in (0, 0x7B) and (user or len(clubs) % every == 0 or True):
            clubs.append((i, t, user))
    picked = [c for k, c in enumerate(clubs) if c[2] or k % every == 0]
    pairs = []
    for i, t, _ in picked:
        n = struct.unpack_from('<H', edit, t + 0x426)[0] & 0x7F
        for j in range(n): pairs.append((struct.unpack_from('<Q', edit, t + 0x14C + 8 * j)[0], u32(edit, t)))

    e = Emu(exe, footprint=False)
    e.replace_allocator()
    map_editdata(e, PROBE64_A)
    define_mode_manager(e)
    define_static_globals(e)
    ref, team, flag = e.alloc(8), e.alloc(8), e.alloc(8)
    e.write(flag, b'\0' * 8)
    game = []
    for r, h in pairs:
        e.write(ref, struct.pack('<Q', r))
        e.write(team, struct.pack('<I', h))
        a = e.call(TEAM_IMPORTANCE, ref, team, flag, max_insns=50_000_000)
        b = e.call(AGE_CURVE_CLASS, ref, max_insns=50_000_000)
        game.append(('stopped: %s' % a.stop) if not a.ok else (a.xmm0 & 0xFFFFFFFF, None if not b.ok else b.rax & 0xFFFFFFFF))
    with tempfile.TemporaryDirectory(dir='private-reference/oracle/scratch') as tmp:
        p = tmp + '/pairs.txt'
        open(p, 'w').write(''.join('%d %x\n' % (r & 0xFFFF, h) for r, h in pairs))
        out = subprocess.run([driver, 'importance', PROBE64_A.edit_path, exe, p], capture_output=True, text=True, check=True).stdout.split('\n')
    prod = [tuple(int(x, 16) for x in l.split()) for l in out if l.strip()]
    eq_imp = eq_cls = stopped = 0
    shown = 0
    for (r, h), g, q in zip(pairs, game, prod):
        if isinstance(g, str): stopped += 1; continue
        eq_imp += g[0] == q[0]
        eq_cls += g[1] == q[1]
        if (g[0] != q[0] or g[1] != q[1]) and shown < 10:
            shown += 1
            print('  player %d team %#x: game %08x class %s, production %08x class %d' % (r & 0xFFFF, h, g[0], g[1], q[0], q[1]))
    print('%d clubs (user club included), %d squad players: importance %d equal, age-curve class %d equal, %d stopped (instruction limit)'
          % (len(picked), len(pairs), eq_imp, eq_cls, stopped))


if __name__ == '__main__':
    main()
