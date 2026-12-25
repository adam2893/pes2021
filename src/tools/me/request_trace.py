#!/usr/bin/env python3
"""What the game asks of a steered player's movement for given messages of a controller. Research tool for the commands (docs/me/slice-b.md, B4).

usage: request_trace.py <exe> <image> <ucrtbase.img> <player> <frames> <output> <case> ...
A case is <type, hex>:<degrees>:<strength 0 to 127>, or none:0:0; or several of them with their own numbers of frames: 34:90:127*60,none:0:0*20
Puts the cursor of the first controller on the player. For every case the image is taken back and so many frames run with it. One line per frame (JSON): the message,
the player's state before the frame, and the request as the movement rules get it (0x1406B8340). The first line of each part has his whole state, for command_check.py follow.
"""
import json
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'oracle'))
from match_frames import PLAYERS, MatchFrames  # noqa: E402

MOVES, REGISTRY, ENTRY, ENTRIES = 0x1406B8340, 0x1436F3DC8, 116, 24
FIELDS = {'kind': (0, 'i'), 'way': (12, '2f'), 'look': (20, '3f'), 'target': (32, '3f'), 'points': (108, 'B'), 'point_1': (116, '3f'), 'point_2': (128, '3f'), 'look_kind': (84, 'i'), 'style': (88, 'i'),
          'speed': (92, 'i'), 'gesture': (96, 'i'), 'sharp': (1468, '9B'), 'exact': (1477, 'B'), 'kmh': (1480, 'f')}


def main(exe: str, image: str, crt: str, player: str, frames: str, output: str, *cases: str) -> None:
    m = MatchFrames(exe, image, crt)
    p = int(player)
    body = m.pointer(PLAYERS + 8 * p)
    action = m.pointer(body + 2008)
    take = lambda at, kind: struct.unpack('<' + kind, m.read(at, struct.calcsize('<' + kind)))
    seen: dict = {}
    begun: list = []

    def cursor(e) -> None:
        first = m.pointer(m.pointer(REGISTRY) + 384)
        mine = next(i for i in range(ENTRIES) if take(first + ENTRY * i + 13, 'B')[0] == 0 and take(first + ENTRY * i + 32, 'I')[0] <= 21)
        seen['cursor'] = take(first + ENTRY * mine + 32, 'I')[0]
        if seen['cursor'] != p: m.write(first + ENTRY * mine + 32, struct.pack('<I', p))

    def whole(e) -> None:   # the player's own state and what his running depends on, for a port that starts from here (match_port "follow")
        registry = m.pointer(REGISTRY)
        live = m.pointer(registry + 8 * 5 * 0xF3 + 40 * p) + 0x70
        seen['object'] = m.read(action, 14168).hex()
        seen['traits'] = [*take(m.pointer(m.pointer(action + 2568) + 240) + 192, 'f'), *(m.read(live + n, 1)[0] for n in (39, 43, 21)), take(action + 15128, 'f')[0] * 180.0]

    def request(e) -> None:
        if m.reg('rcx') == action and not begun: whole(e), begun.append(1)
        if m.reg('rcx') == action: seen.update({k: take(m.reg('rdx') + at, kind) for k, (at, kind) in FIELDS.items()}, facing=take(action + 32, 'f'), place=take(body + 1572, '3f'),
                                               state=take(action + 9308, 'b'), pace=take(action + 10164, 'f'), clip=take(action + 2784, 'h'), mirrored=take(action + 9330, 'B'), before=take(body + 1488, 'i'))
    m.on(0x1404294C0, cursor)
    m.on(MOVES, request)
    m.mu.ctl_flush_tb()
    with open(output, 'w') as out:
        for case in cases:
            m.rewind()
            begun.clear()
            parts = [part.split('*') for part in case.split(',')]
            held = [part[0] for part in parts for _ in range(int(part[1]) if len(part) > 1 else int(frames))]
            for n, now in enumerate(held, 1):
                kind, degrees, strength = now.split(':')
                seen.clear()
                if n > 1 and now != held[n - 2]: begun.clear()
                if kind != 'none': m.messages[0] = struct.pack('<4BI', int(kind, 16), 0, 0, 0, round(float(degrees)) | int(strength) << 9)
                state = m.frame()
                print(json.dumps({'case': case, 'held': now, 'frame': n, 'end': state, 'number': m.action(p).kind, **seen}), file=out, flush=True)


if __name__ == '__main__':
    if len(sys.argv) < 8: sys.exit(__doc__)
    main(*sys.argv[1:])
