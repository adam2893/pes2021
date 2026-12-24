#!/usr/bin/env python3
"""Spec: the retirement roll (Retirement_RollFlags 0x140FD0550) with its message to the manager (id 1) under emulation against the production port
(`oracle_prod retire`): the flagged players, the messages in order and the generator's state.

Per capture the user's club is changed (as ML_UserClub_Set writes it) to clubs drawn at random; the port's roll picks one club and generator state with a
message and one without, and the original runs those two. Replaced: Retirement_IsOnUserTrackerList 0x140FD0150 gives 0, as the port assumes (the lists are
not in EditData). The presentation block (owner +0x50) holds no match: 0x1415883D0, called after a user's player is flagged, orders the squads of the
match it holds.

usage: spec_retirement.py <exe> <oracle_prod> <edit.bin> <0: 30 June roll | 1: 31 December roll>
"""
from __future__ import annotations

import os
import random
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu  # noqa: E402
from spec_objectives import BLOCK, CLUB_JOB, TEAM_COUNT, TEAM_SIZE, TEAMS, u32  # noqa: E402
from spec_treble import FREE, RECORD, RECORDS, STORE, USER_CLUB, USER_FLAG  # noqa: E402
from state import Capture, define_mode_manager, define_static_globals, map_editdata  # noqa: E402

ROLL, ON_TRACKER, RNG_PTR = 0x140FD0550, 0x140FD0150, 0x1437066A8
PLAYER_COUNT, PLAYER_SIZE, FLAGS = 0xD0BCE8, 0x17C, 0x13C


def main() -> None:
    exe, driver, path, europe = sys.argv[1:5]
    raw, name = open(path, 'rb').read(), os.path.basename(path)
    team_at = {u32(raw, TEAMS + TEAM_SIZE * i): TEAMS + TEAM_SIZE * i for i in range(u32(raw, TEAM_COUNT))}
    captured, players = u32(raw, USER_CLUB), u32(raw, PLAYER_COUNT)
    clubs = [h for h, at in team_at.items() if raw[at + 0x41C] & 0x7F not in (0, 0x7B) and u32(raw, at + 0x420) & 0x1C000000 == 0]
    rnd, found, bad = random.Random(name), {}, 0
    with tempfile.TemporaryDirectory() as tmp:
        for n in range(60):
            club, seed = rnd.choice(clubs), [rnd.getrandbits(32) for _ in range(4)]
            b = bytearray(raw)
            b[team_at[captured] + USER_FLAG] = 0xFF
            b[team_at[club] + USER_FLAG] = raw[team_at[captured] + USER_FLAG]
            for at in (CLUB_JOB, USER_CLUB): struct.pack_into('<I', b, at, club)
            b[STORE:STORE + RECORD * RECORDS] = FREE * RECORDS
            open(tmp + '/edit.bin', 'wb').write(b)
            out = subprocess.run([driver, 'retire', tmp + '/edit.bin', exe, europe, *('%x' % s for s in seed)], capture_output=True, text=True, check=True).stdout.split('\n')
            port = {k: [l[2:] for l in out if l.startswith(k)] for k in 'FMS'}
            if bool(port['M']) not in found: found[bool(port['M'])] = (club, seed, bytes(b), port)
            if len(found) == 2: break
    for posts, (club, seed, b, port) in sorted(found.items()):
        e = Emu(exe, footprint=False)
        e.replace_allocator()
        base = map_editdata(e, Capture(name, path, 0x7FF4DA750010, 'any address: the code reaches EditData through the owner'), b)
        define_mode_manager(e); define_static_globals(e)
        owner = struct.unpack('<Q', e.read(0x143705E10, 8))[0]
        system = e.synthetic('system data', 0x40000)
        e.define(owner + 0x50, struct.pack('<Q', system), 'owner+0x50', 'the presentation block is owner +0x50 +0x35960 (probe 74)')
        e.define(system + BLOCK, struct.pack('<2I2H2I', 0, 0, 0xFFFF, 0xFFFF, 3, 0xFFFFFFFF), 'presentation block', 'no match, as in spec_objectives')
        state = e.synthetic('generator', 0x10)
        e.define(state, struct.pack('<4I', *seed), 'generator', 'the state the port starts from')
        e.define(RNG_PTR, struct.pack('<Q', state), 'generator pointer', 'Random_Xorshift128_StatePtr 0x1437066A8')
        e.replace(ON_TRACKER, lambda em: em.reg('rax', 0))
        r = e.call(ROLL, 0, int(europe), max_insns=2_000_000_000)
        if not r.ok: raise RuntimeError('%s: %s' % (name, r.stop))
        after = e.read(base, players * PLAYER_SIZE)
        store = [e.read(base + STORE + RECORD * i, RECORD) for i in range(RECORDS)]
        game = {'F': [str(i) for i in range(players) if (u32(after, i * PLAYER_SIZE + FLAGS) ^ u32(b, i * PLAYER_SIZE + FLAGS)) >> 26 & 1],
                'M': [str(u32(m, 4) & 0xFFFF) for m in store if u32(m, 0) == 1],
                'S': ['%08x %08x %08x %08x' % struct.unpack('<4I', e.read(state, 16))]}
        ok = game == port
        bad += not ok
        print(name, 'club %#x' % club, 'flagged', len(game['F']), 'messages', len(game['M']), 'equal' if ok else 'DIFFERENT %s' % [k for k in 'FMS' if game[k] != port[k]], flush=True)
    print('runs %d, mismatches %d' % (len(found), bad))
    sys.exit(bool(bad) or len(found) != 2)


if __name__ == '__main__':
    main()
