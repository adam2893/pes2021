#!/usr/bin/env python3
"""What the original chooses for a steered player with the ball. Research tool for dribbling (docs/me/slice-b.md, B5).

usage: dribble_trace.py <exe> <image> <ucrtbase.img> <player> <output> <functions, hex, comma separated, or -> <case> ...
A case is as in request_trace.py: <type, hex>:<degrees>:<strength>*<frames>,... The image is taken back before each.
Output: <output>.jsonl, one line per frame (state, clip, and which of the functions ran), and <output>.bin, one record per choice of a step (0x1407B37D0):
the action's own data, the player's action object, the request and the ball before, and the first two after (SIZES).
"""
import json
import os
import struct
import sys
from collections import Counter

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'oracle'))
from match_frames import PLAYERS, MatchFrames  # noqa: E402

CHOOSE, REGISTRY, ENTRY, ENTRIES = 0x1407B37D0, 0x1436F3DC8, 116, 24
SIZES = {'own': 1024, 'object': 15360, 'request': 2304, 'ball': 10240}


def main(exe: str, image: str, crt: str, player: str, output: str, functions: str, *cases: str) -> None:
    m = MatchFrames(exe, image, crt)
    p = int(player)
    body = m.pointer(PLAYERS + 8 * p)
    action = m.pointer(body + 2008)
    take = lambda at, kind: struct.unpack('<' + kind, m.read(at, struct.calcsize('<' + kind)))
    ran: Counter = Counter()
    open_call: dict = {}
    records = open(output + '.bin', 'wb')

    def cursor(e) -> None:
        first = m.pointer(m.pointer(REGISTRY) + 384)
        mine = next(i for i in range(ENTRIES) if take(first + ENTRY * i + 13, 'B')[0] == 0 and take(first + ENTRY * i + 32, 'I')[0] <= 21)
        if take(first + ENTRY * mine + 32, 'I')[0] != p: m.write(first + ENTRY * mine + 32, struct.pack('<I', p))

    def choose(e) -> None:
        if m.reg('rdx') != action: return
        own, request = m.reg('rcx'), m.pointer(m.reg('r8'))
        records.write(m.read(own, SIZES['own']) + m.read(action, SIZES['object']) + m.read(request, SIZES['request']) + m.read(m.pointer(request + 2160), SIZES['ball']))
        open_call.update(own=own, back=m.pointer(m.reg('rsp')))
        ran['choices'] += 1
        if open_call['back'] not in hooked:
            hooked.add(open_call['back'])
            m.on(open_call['back'], done)
            m.mu.ctl_flush_tb()

    def done(e) -> None:
        if not open_call: return
        records.write(m.read(open_call['own'], SIZES['own']) + m.read(action, SIZES['object']))
        open_call.clear()

    hooked: set = set()
    m.on(0x1404294C0, cursor)
    m.on(CHOOSE, choose)
    for va in [] if functions == '-' else functions.split(','):
        m.on(int(va, 16), lambda e, va=va: ran.update([va]) if open_call else None)
    m.mu.ctl_flush_tb()
    with open(output + '.jsonl', 'w') as out:
        for case in cases:
            m.rewind()
            held = [part.split('*')[0] for part in case.split(',') for _ in range(int(part.split('*')[1]))]
            for n, now in enumerate(held, 1):
                kind, degrees, strength = now.split(':')
                ran.clear()
                if kind != 'none': m.messages[0] = struct.pack('<4BI', int(kind, 16), 0, 0, 0, round(float(degrees)) | int(strength) << 9)
                state = m.frame()
                records.flush()
                print(json.dumps({'held': now, 'frame': n, 'end': state, 'number': m.action(p).kind, 'step': take(action + 9308, 'b')[0], 'clip': take(action + 2784, 'h')[0], 'mirrored': take(action + 9330, 'B')[0],
                                  'place': take(body + 1572, '3f'), 'facing': take(action + 32, 'f')[0], 'ran': dict(ran)}), file=out, flush=True)


if __name__ == '__main__':
    if len(sys.argv) < 8: sys.exit(__doc__)
    main(*sys.argv[1:])
