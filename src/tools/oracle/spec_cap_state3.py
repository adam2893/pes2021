#!/usr/bin/env python3
"""Spec: MLSetup_CapState3Players (0x14126B340, K9-R7) under emulation, against the rule ml::cap_state3_players ports.

No capture reaches the cap (at most 32 state-3 records on vanilla data), so the dump is edited: every k-th record in use is
set to state 3 (record +0x13C low nibble) until N records have it. The function then runs on that state, and the records it
moves to state 2 are compared with the rule:
  the state-3 records in record order (record +0x2C ref valid); when more than 40, an exchange sort (for i, for j > i: swap
  when rating[v] < rating[j], v being the entry at i when the inner loop started) by Player_GetRatingByRef(ref, 0xD, 2) (0x1414E2480, run in the emulator), then every entry
  from index 40 on gets state 2 (+0x13C & ~0xD | 2) and team slot 0 cleared.

usage: spec_cap_state3.py <exe> <edit dump> <edit base hex> [N ...]
"""
from __future__ import annotations

import os
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu  # noqa: E402
from state import Capture, define_mode_manager, define_static_globals, map_editdata  # noqa: E402

STUB, RATING = 0x14126B340, 0x1414E2480
REC, NREC = 0x17C, 0xD0BCE8


def rule(order: list[int], rating: dict[int, int]) -> list[int]:
    """Indices (record numbers) the cap moves to state 2, in the sorted order."""
    l = list(order)
    if len(l) <= 40: return []
    for i in range(len(l)):
        v = l[i]  # read once before the inner loop (uStack_68): later comparisons use it even after a swap moved it
        for j in range(i + 1, len(l)):
            if rating[v] < rating[l[j]]: l[i], l[j] = l[j], l[i]
    return l[40:]


def run(exe: str, dump: str, base: int, n_target: int) -> bool:
    edit = bytearray(open(dump, 'rb').read())
    nrec = struct.unpack_from('<I', edit, NREC)[0]
    in_use = [i for i in range(min(nrec, 0x7531)) if struct.unpack_from('<I', edit, i * REC + 0x2C + 4)[0] != 0]
    have = [i for i in in_use if edit[i * REC + 0x13C] & 0xF == 3]
    k = max(1, len(in_use) // max(1, n_target))
    for i in in_use[::k]:
        if len(have) >= n_target: break
        if edit[i * REC + 0x13C] & 0xF != 3:
            edit[i * REC + 0x13C] = (edit[i * REC + 0x13C] & 0xF0) | 3
            have.append(i)
    order = sorted(have)
    e = Emu(exe, footprint=False)
    e.replace_allocator()
    map_editdata(e, Capture('cap state 3', dump, base, 'DAY line edit= of the probe log (edited: state nibbles)'), bytes(edit))
    define_mode_manager(e)
    define_static_globals(e)
    ref_p, code_p = e.alloc(16), e.alloc(16)
    rating = {}
    for i in order:
        e.write(ref_p, bytes(edit[i * REC + 0x2C:i * REC + 0x34]))
        e.write(code_p, struct.pack('<I', 0xD))
        r = e.call(RATING, ref_p, code_p, 2, max_insns=2_000_000)
        if not r.ok: print('rating stopped at record %d: %s' % (i, r)); return False
        rating[i] = r.rax & 0xFF
    r = e.call(STUB, max_insns=2_000_000_000)
    if not r.ok: print('cap stopped: %s' % r); return False
    after = e.read(base, len(edit))
    moved = [i for i in order if after[i * REC + 0x13C] & 0xF == 2]
    other = [i for i in range(min(nrec, 0x7531)) if i not in set(order) and after[i * REC + 0x13C] != edit[i * REC + 0x13C]]
    want = rule(order, rating)
    w13c = sum(struct.unpack_from('<I', after, i * REC + 0x13C)[0] == (struct.unpack_from('<I', edit, i * REC + 0x13C)[0] & 0xFFFFFFF2) | 2 for i in moved)
    nties = len(order) - len(set(rating.values()))
    ok = sorted(moved) == sorted(want) and not other and w13c == len(moved)
    print('%s N=%d: state-3 records %d, game moved %d, rule moves %d, equal %s, other records changed %d, rating ties %d, '
          '+0x13C exact %d of %d, ratings at the cut: %s' % (os.path.basename(dump), n_target, len(order), len(moved), len(want), sorted(moved) == sorted(want),
                                      len(other), nties, w13c, len(moved), sorted(rating[i] for i in want)[-3:] if want else '-'))
    return ok


def main() -> None:
    exe, dump, base = sys.argv[1], sys.argv[2], int(sys.argv[3], 16)
    ns = [int(x) for x in sys.argv[4:]] or [40, 41, 60, 200]
    ok = all([run(exe, dump, base, n) for n in ns])
    sys.exit(0 if ok else 1)


if __name__ == '__main__':
    main()
