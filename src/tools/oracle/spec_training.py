#!/usr/bin/env python3
"""Spec: the user's training rules for every training kind, the player-chosen ones included. PlayerDev_TrainingAmount (0x141534290),
PlayerDev_TrainingCapPairs (0x14153F950) and PlayerDev_TrainingApply (0x14153FA50) under emulation vs production ml::training_amount,
training_cap_pairs and training_apply (oracle_prod training).

A capture has only kinds 0..21 (the game sets the default kind); 0x16 (the seven custom weights) and 0x17..0x1D (one weighted group) need
the training menu. Here the entry's kind (+0xF8) and weights (+0xFC..+0x102) of the players in the user training table are edited: every
kind for every held player, with weights from the menu's range and beyond it.

usage: spec_training.py <exe> <oracle_prod> <edit.bin> [--players N] [--seed S]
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
from state import Capture, define_mode_manager, define_static_globals, map_editdata  # noqa: E402

AMOUNT, CAP_PAIRS, APPLY = 0x141534290, 0x14153F950, 0x14153FA50
PLAYER_SIZE, TABLE, ENTRY, ENTRIES = 0x17C, 0x1676324 + 0x493EC, 0x170, 82


def signed(b: bytes) -> list[int]: return list(struct.unpack('<%db' % len(b), b))


def main() -> None:
    exe, driver, path = sys.argv[1:4]
    opt = lambda k, d: int(sys.argv[sys.argv.index(k) + 1]) if k in sys.argv else d
    r = random.Random(opt('--seed', 1))
    edit = open(path, 'rb').read()
    held = []
    for slot in range(ENTRIES):
        ref, player = struct.unpack_from('<2I', edit, TABLE + slot * ENTRY)
        if player: held.append((slot, ref & 0xFFFF))
    held = held[:opt('--players', ENTRIES)]
    cases = [(slot, idx, kind, [r.randrange(-3, 12) for _ in range(7)] if kind >= 0x16 else [0] * 7) for slot, idx in held for kind in range(0x1E)]

    e = Emu(exe, footprint=False)
    e.replace_allocator()
    base = map_editdata(e, Capture('training', path, 0x7FF4DA750010, ''))
    define_mode_manager(e)
    define_static_globals(e)
    arg = e.alloc(0x40)
    game, stopped = [], 0
    for slot, idx, kind, weights in cases:
        entry, rec = base + TABLE + slot * ENTRY, base + idx * PLAYER_SIZE
        e.write(entry + 0xF8, struct.pack('<i7b', kind, *weights))
        e.write(arg, edit[TABLE + slot * ENTRY:TABLE + slot * ENTRY + 8])
        out = []
        for ability in range(64):
            e.write(arg + 0x10, struct.pack('<I', ability))
            c = e.call(AMOUNT, arg, arg + 0x10, arg + 0x20, 0x1E, 0, max_insns=1_000_000)
            out.append(struct.unpack('<i', struct.pack('<I', c.rax & 0xFFFFFFFF))[0] if c.ok else None)
        for f in (CAP_PAIRS, APPLY):
            e.write(rec, edit[idx * PLAYER_SIZE:(idx + 1) * PLAYER_SIZE])
            c = e.call(f, rec, max_insns=20_000_000)
            out += signed(e.read(rec + 0x151, 4)) if c.ok else [None] * 4
            if not c.ok: stopped += 1; print('stopped', hex(f), c)
        e.write(rec, edit[idx * PLAYER_SIZE:(idx + 1) * PLAYER_SIZE])
        e.write(entry, edit[TABLE + slot * ENTRY:TABLE + (slot + 1) * ENTRY])
        game.append(out)
    with tempfile.NamedTemporaryFile('w', suffix='.txt') as f:
        f.write(''.join('%d %d %s\n' % (idx, kind, ' '.join(map(str, w))) for _, idx, kind, w in cases))
        f.flush()
        out = subprocess.run([driver, 'training', exe, path, f.name], capture_output=True, text=True, check=True).stdout.split('\n')
    port = [[int(x) for x in line.split()] for line in out if line.strip()]
    assert len(port) == len(game)
    bad, by_kind = 0, {}
    for (slot, idx, kind, weights), g, q in zip(cases, game, port):
        before = signed(edit[idx * PLAYER_SIZE + 0x151:idx * PLAYER_SIZE + 0x155])
        t = by_kind.setdefault('custom' if kind == 0x16 else 'weighted' if kind > 0x16 else 'default', [0, 0, 0])
        t[0] += 1
        t[1] += any(g[:64])
        t[2] += g[68:72] != before
        if g != q:
            bad += 1
            if bad <= 8: print('record %d kind %d %s: game %s, port %s' % (idx, kind, weights, g[64:], q[64:]), [(a, x, y) for a, (x, y) in enumerate(zip(g[:64], q[:64])) if x != y][:5])
    print('%s: %d players, %d cases, %d mismatches, %d stopped' % (os.path.basename(path), len(held), len(cases), bad, stopped))
    for k, (n, amounts, moved) in by_kind.items(): print('  %-8s %d cases, amounts in %d, scores moved in %d' % (k, n, amounts, moved))


if __name__ == '__main__':
    main()
