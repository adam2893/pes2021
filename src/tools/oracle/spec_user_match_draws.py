#!/usr/bin/env python3
"""Spec: the user-match pass's list shuffle FUN_141551080 (from ML_UserMatch_Prepare 0x1415251E0) under emulation, on every match record
of a probe dump: the number of Random_Xorshift128_Next draws it makes (its list of 5-id groups shuffled by 0x14475A050 -> 0x14475D910).

The draws do not depend on the generator's values except through the MSVC rejection retry (probability below 2^-29 per draw), so Next
is replaced by a counter that steps a xorshift128 from a fixed state (a stated substitution: the count is what is compared).
FUN_1414C1F00 (writes up to five ids into the presentation block owner+0x50 +0x35960) is replaced by a recorder: the block is not
EditData and is not compared. Game kind 9 (mode id 0x13, state.define_mode_manager).

Output: one line per match record with an id: <record index> <regulation id> <home handle hex> <Next count>.
usage: spec_user_match_draws.py <exe> <edit dump> <edit base hex> <out.tsv>
"""
from __future__ import annotations

import os
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu  # noqa: E402
from state import Capture, define_mode_manager, define_static_globals, map_editdata  # noqa: E402

PASS_SHUFFLE = 0x141551080
NEXT = 0x141587690          # Random_Xorshift128_Next
WRITE_ID = 0x1414C1F00      # (block, id, index): presentation block write
MATCHES, MATCH_SIZE, MATCH_COUNT = 0xE9FF08, 0x254, 13000


def main() -> None:
    exe, dump, base, out = sys.argv[1], sys.argv[2], int(sys.argv[3], 16), sys.argv[4]
    edit = open(dump, 'rb').read()
    cap = Capture('user-match pass', dump, base, 'DAY line edit= of the probe log')
    e = Emu(exe, footprint=False)
    e.replace_allocator()
    map_editdata(e, cap, edit)
    define_mode_manager(e)
    define_static_globals(e)
    # owner+0x50 (system data): only the presentation block at +0x35960 is reached, through WRITE_ID (replaced)
    sysd = e.synthetic('owner+0x50 system data', 0x40000)
    owner = struct.unpack('<Q', e.read(0x143705E10, 8))[0]
    e.define(owner + 0x50, struct.pack('<Q', sysd), 'owner+0x50', 'synthetic: FUN_141551080 only adds 0x35960 and passes it to FUN_1414C1F00 (replaced)')
    s = [0x13A31A65, 0x159A55E5, 0x1F123BB5, 0x05491333]  # any fixed state (probe 64 A words)
    n = [0]

    def nxt(em):
        t = (s[0] ^ (s[0] << 11)) & 0xFFFFFFFF
        s[0], s[1], s[2] = s[1], s[2], s[3]
        s[3] = (s[3] ^ (s[3] >> 19) ^ t ^ (t >> 8)) & 0xFFFFFFFF
        n[0] += 1
        em.reg('rax', s[3])
    e.replace(NEXT, nxt)
    e.replace(WRITE_ID, lambda em: None)
    arg = e.alloc(16)
    rows = []
    for i in range(MATCH_COUNT):
        o = MATCHES + i * MATCH_SIZE
        mid = struct.unpack_from('<H', edit, o)[0]
        if mid == 0xFFFF: continue
        reg = struct.unpack_from('<I', edit, o + 4)[0] & 0xFFFF
        home = struct.unpack_from('<I', edit, o + 0x14)[0]
        e.write(arg, struct.pack('<I', mid))
        n[0] = 0
        r = e.call(PASS_SHUFFLE, arg, max_insns=5_000_000)
        rows.append('%d %d %x %s\n' % (i, reg, home, n[0] if r.ok else 'stopped:' + str(r.stop)))
        if i % 500 == 0: print(i, rows[-1].strip(), file=sys.stderr, flush=True)
    open(out, 'w').write(''.join(rows))
    print(len(rows), 'records;', sum('stopped' in x for x in rows), 'stopped')


if __name__ == '__main__':
    main()
