#!/usr/bin/env python3
"""Spec: Team_ComputeStrength (0x1413225D0) against the production club strength (club_ranking.h club_strength over team/rating.h
player_rating), on a captured EditData state, plus valid mutations and boundary cases.

Two separate checks, so an adapter error cannot pass as a gameplay difference:
  1. adapter: for every player, Player_GetField (0x1414C66C0, the game's own accessor) under emulation for ids 0..0x28 and 0x30
     against the production EditData adapter's decode (oracle_prod fields);
  2. function: the strength of each club under emulation against oracle_prod strength on the same bytes.

usage: spec_club_strength.py <exe> <oracle_prod> [--teams N] [--mutations N] [--seed S]
"""
from __future__ import annotations

import os
import random
import struct
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu, footprint_text  # noqa: E402
from state import PROBE61_BS, map_editdata  # noqa: E402

COMPUTE_STRENGTH, GET_FIELD = 0x1413225D0, 0x1414C66C0
TEAMS, TEAM_SIZE, TEAM_COUNT = 0xADF4BC, 0x690, 0xD0BCEC
PLAYER_SIZE, PLAYER_COUNT = 0x17C, 0xD0BCE8
FIELD_IDS = list(range(0x29)) + [0x30]
# Player record words the getters read (Player_GetField's switch, ids 0..0x28 and 0x30): dwords 1..10. Mutations stay inside them.
GETTER_DWORDS = range(1, 11)


def u32(b: bytes, o: int) -> int:
    return struct.unpack_from('<I', b, o)[0]


def clubs(edit: bytes) -> list[tuple[int, int]]:
    """(handle, team offset) of the club records, the ranking's set: +0x420 & 0x1C000000 == 0 and kind != 0x7B (FINDINGS 2026-11-05)."""
    out = []
    for i in range(u32(edit, TEAM_COUNT)):
        t = TEAMS + i * TEAM_SIZE
        if u32(edit, t + 0x420) & 0x1C000000 == 0 and edit[t + 0x41C] & 0x7F not in (0, 0x7B):
            out.append((u32(edit, t), t))
    return out


def oracle_fields(e: Emu, base: int, players: list[int], scratch: int) -> dict[int, list[int]]:
    out = {}
    for i in players:
        vals = []
        for f in FIELD_IDS:
            r = e.call(GET_FIELD, base + i * PLAYER_SIZE, f, scratch)
            if not r.ok: raise RuntimeError('Player_GetField %d/%#x: %s' % (i, f, r.stop))
            vals.append(u32(e.read(scratch, 4), 0))
        out[i] = vals
    return out


def prod(driver: str, args: list[str]) -> list[str]:
    return subprocess.run([driver] + args, check=True, capture_output=True, text=True).stdout.split('\n')


def run_state(e: Emu, base: int, exe: str, driver: str, edit: bytes, handles: list[tuple[int, int]], check_fields: list[int]) -> dict:
    e.write(base, edit)
    scratch = e.alloc(16)
    res = {'mismatch': [], 'stopped': [], 'equal': 0, 'field_mismatch': [], 'fields_checked': 0, 'footprint': None}
    with tempfile.NamedTemporaryFile(suffix='.bin', dir='private-reference/oracle', delete=False) as f:
        f.write(edit)
        path = f.name
    try:
        if check_fields:
            want = oracle_fields(e, base, check_fields, scratch)
            got = {}
            for line in prod(driver, ['fields', path]):
                c = line.split()
                if c: got[int(c[0])] = [int(x) for x in c[1:]]
            for i, w in want.items():
                g = got.get(i)
                g = None if g is None else [g[k] for k in FIELD_IDS]
                if g != w: res['field_mismatch'].append((i, w, g))
            res['fields_checked'] = len(want)
        p = {}
        for line in prod(driver, ['strength', path, exe] + ['%#x' % h for h, _ in handles]):
            c = line.split()
            if len(c) == 2: p[int(c[0], 16)] = int(c[1])
        for h, t in handles:
            r = e.call(COMPUTE_STRENGTH, 0, base + t)
            if res['footprint'] is None: res['footprint'] = footprint_text(r)
            if not r.ok:
                res['stopped'].append((h, r.stop))
                continue
            o = r.rax & 0xFFFFFFFF
            if o == p.get(h): res['equal'] += 1
            else: res['mismatch'].append((h, o, p.get(h)))
    finally:
        os.unlink(path)
    return res


def mutate(edit: bytearray, rng: random.Random, team_off: int) -> str:
    """One valid mutation of a club's roster players: an ability field re-drawn inside its bit width, or a boundary value.
    Abilities are 7-bit (40..99 on real players: Player.bin range), position flags 2-bit, field 0x30 3-bit."""
    n = struct.unpack_from('<H', edit, team_off + 0x426)[0] & 0x7F
    k = rng.randrange(n)
    p = (struct.unpack_from('<Q', edit, team_off + 0x14C + 8 * k)[0] & 0xFFFF) * PLAYER_SIZE
    kind = rng.choice(['ability', 'ability_edge', 'posflag', 'f30', 'f30_edge'])
    if kind.startswith('ability'):
        d, sh = 1 + rng.randrange(6), 7 * rng.randrange(4)
        v = rng.choice([40, 99]) if kind == 'ability_edge' else rng.randrange(40, 100)
        w = u32(edit, p + 4 * d)
        struct.pack_into('<I', edit, p + 4 * d, (w & ~(0x7F << sh)) | v << sh)
        return '%s d%d<<%d=%d' % (kind, d, sh, v)
    if kind == 'posflag':
        sh = 2 * rng.randrange(8)
        w = u32(edit, p + 32)
        struct.pack_into('<I', edit, p + 32, (w & ~(3 << sh)) | rng.randrange(3) << sh)
        return 'posflag %d' % sh
    v = rng.choice([0, 7]) if kind == 'f30_edge' else rng.randrange(8)
    w = u32(edit, p + 24)
    struct.pack_into('<I', edit, p + 24, (w & ~(7 << 28)) | v << 28)
    return '%s=%d' % (kind, v)


def main() -> None:
    exe, driver = sys.argv[1], sys.argv[2]
    opt = lambda k, d: int(sys.argv[sys.argv.index(k) + 1]) if k in sys.argv else d
    nteams, nmut, seed = opt('--teams', 1000), opt('--mutations', 0), opt('--seed', 1)
    edit = open(PROBE61_BS.edit_path, 'rb').read()
    cl = clubs(edit)[:nteams]
    t0 = time.time()
    e = Emu(exe)
    e.replace_allocator()
    base = map_editdata(e, PROBE61_BS, edit)
    players = sorted({struct.unpack_from('<Q', edit, t + 0x14C + 8 * k)[0] & 0xFFFF for _, t in cl
                      for k in range(struct.unpack_from('<H', edit, t + 0x426)[0] & 0x7F)})
    r = run_state(e, base, exe, driver, edit, cl, players)
    print('captured state: clubs %d, equal %d, mismatch %d, stopped %d; adapter fields checked for %d players, mismatching %d (%.0fs)' %
          (len(cl), r['equal'], len(r['mismatch']), len(r['stopped']), r['fields_checked'], len(r['field_mismatch']), time.time() - t0))
    for x in r['mismatch'][:5] + r['stopped'][:5] + r['field_mismatch'][:5]: print('  ', x)
    print(r['footprint'])
    rng = random.Random(seed)
    tot = {'equal': 0, 'mismatch': 0, 'stopped': 0, 'field_mismatch': 0}
    for m in range(nmut):
        ed = bytearray(edit)
        h, t = rng.choice(cl)
        desc = [mutate(ed, rng, t) for _ in range(1 + rng.randrange(4))]
        ps = [struct.unpack_from('<Q', ed, t + 0x14C + 8 * k)[0] & 0xFFFF for k in range(struct.unpack_from('<H', ed, t + 0x426)[0] & 0x7F)]
        r = run_state(e, base, exe, driver, bytes(ed), [(h, t)], ps)
        for k in tot: tot[k] += r[k] if k == 'equal' else len(r[k])
        if r['mismatch'] or r['stopped'] or r['field_mismatch']:
            print('  mutation %d team %#x %s -> %s' % (m, h, desc, r['mismatch'] or r['stopped'] or r['field_mismatch'][:1]))
    if nmut: print('mutations: %d states; %s' % (nmut, tot))


if __name__ == '__main__':
    main()
