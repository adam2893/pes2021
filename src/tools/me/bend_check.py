#!/usr/bin/env python3
"""The bends of arms and trunk (formats/anim/bends.h) against the original's layer 0x141B17960, bit for bit, with made-up angles and poses in a frame of a match. Research tool.

Also tells which instructions write the layer's angles in the frame after it (where degrees become radians).

usage: bend_check.py <library> <exe> <image+state> <ucrtbase.img> <cases> <seed> [store=<file>]
"""
from __future__ import annotations

import ctypes
import math
import random
import struct
import sys

from unicorn import UC_HOOK_MEM_WRITE
from unicorn.x86_const import UC_X86_REG_RIP

from port_check import write_calls
from shape_live import Block, Play, call

LAYER, ANGLES, REST = 0x141B17960, 132, 232
RADIANS = struct.unpack('<f', struct.pack('<f', 0.017453292))[0]                         # of a degree
# Where the rig keeps the turn of each of our bones that the layer can change: part, offset.
PLACES = {0: (1, 0), 1: (2, 0), 8: (7, 0), 9: (8, 0), 10: (9, 0), 11: (10, 0), 13: (11, 112), 14: (11, 128), 15: (12, 0), 17: (13, 112), 18: (13, 128), 19: (14, 0)}
NOT_OURS = (2, 5, 8)                                                                      # leaning sideways: nothing in the port sets it
f32 = lambda x: struct.unpack('<f', struct.pack('<f', x))[0]


def turn(r: random.Random) -> bytes:
    q = [r.gauss(0, 1) for _ in range(4)]
    return struct.pack('<4f', *(x / math.sqrt(sum(y * y for y in q)) for x in q))


def main(library: str, exe: str, image: str, crt: str, cases: str, seed: str, store: str = '') -> int:
    port, play, r, kept = ctypes.CDLL(library), Play(exe, image, crt), random.Random(int(seed)), []
    port.match_port_call.argtypes, port.match_port_call.restype = [ctypes.c_char_p, ctypes.POINTER(Block), ctypes.c_size_t], ctypes.c_char_p
    m, seen, writers = play.m, [], {}

    def once() -> None:
        if seen: return
        layer, context = m.reg('rcx'), m.reg('rdx')
        rig = m.pointer(context + 32)
        count, ways = struct.unpack('<H', m.read(rig + 12, 2))[0], struct.unpack('<I', m.read(rig + 8, 4))[0]
        parts = [rig + x for x in struct.unpack(f'<{count}I', m.read(rig + ways, 4 * count))]
        place = {bone: parts[part] + at for bone, (part, at) in PLACES.items()}
        rest, angles, pose = m.read(m.pointer(layer + REST), 320), m.read(layer + ANGLES, 100), {b: m.read(at, 16) for b, at in place.items()}
        wrong = 0
        def work() -> None:
            nonlocal wrong
            for _ in range(int(cases)):
                degrees = [f32(r.choice((0, 0, r.uniform(-60, 60), r.uniform(-5, 5), r.randint(-180, 180)))) for _ in range(25)]
                for row in NOT_OURS: degrees[row] = 0.0
                degrees[4] = degrees[7] = degrees[1]
                before = [turn(r) if b in place else struct.pack('<4f', 0, 0, 0, 1) for b in range(20)]
                m.write(layer + ANGLES, struct.pack('<25f', *(f32(d * RADIANS) for d in degrees)))
                for b, at in place.items(): m.write(at, before[b])
                done = m.call(LAYER, layer, context)
                if not done.ok: raise SystemExit('the original stopped: ' + done.stop)
                after = [m.read(place[b], 16) if b in place else before[b] for b in range(20)]
                blocks = [rest, struct.pack('<25f', *degrees), b''.join(before)]
                got = call(port, b'bend', blocks)[2]
                kept.append([(blocks[0], blocks[0]), (blocks[1], blocks[1]), (blocks[2], b''.join(after))])
                if got != b''.join(after):
                    wrong += 1
                    if wrong < 6:
                        for b in range(20):
                            if got[16 * b:16 * b + 16] != after[b]: print('bone', b, struct.unpack('<4f', got[16 * b:16 * b + 16]), struct.unpack('<4f', after[b]), 'angles', [round(d, 1) for d in degrees])
        play.at_rest(work)
        m.write(layer + ANGLES, angles)
        for b, at in place.items(): m.write(at, pose[b])
        seen.append(wrong)
        def wrote(uc, kind, address, size, value, user) -> None: writers[uc.reg_read(UC_X86_REG_RIP)] = writers.get(uc.reg_read(UC_X86_REG_RIP), 0) + 1
        m.mu.hook_add(UC_HOOK_MEM_WRITE, wrote, None, layer + ANGLES, layer + ANGLES + 99)
        m.mu.ctl_flush_tb()
    play.stop_at(LAYER, once)
    for _ in range(3): play.frame()
    if not seen: sys.exit('the layer never ran')
    print(f'bends: {len(kept)} cases, {seen[0]} different'), print('angles written by', {hex(a): n for a, n in writers.items()})
    if store: write_calls(store, {'bend': kept[:400]})
    return bool(seen[0])


if __name__ == '__main__': sys.exit(main(*sys.argv[1:7], *(a[6:] for a in sys.argv[7:] if a.startswith('store='))))
