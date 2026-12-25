#!/usr/bin/env python3
"""A steered player followed in portable code (B-9 of docs/me/slice-b.md): the port starts from a frame of the real game, gets the same commands and
moves the player by itself, and the ball, if it is his. Research tool; the other players are where they were recorded.

usage: player_follow.py record <exe> <image> <ucrtbase.img> <player> <output.gz> <case>
       player_follow.py compare <match_port library> <recording.gz> [from=<frame>,...|steps] [frames=<n>] [lines=<every n-th>] [more]
A case is as in request_trace.py: <type, hex>:<degrees>:<strength>*<frames>,...
A recording has the memory of the player and the ball before every frame (SIZES), taken when his command arrives. compare starts at the frames given, or
at every frame in which the original has begun a new step (steps, the default), and goes on for so many frames (default 270).
more: with the lines the ball's place, speed, spin and aim, the pace of his run, the direction of his trunk and the seconds his clip has played.
Reads $PES_PRIVATE/gameplay/constant for the tuning values and $PES_DATA for the animation data.
"""
from __future__ import annotations

import ctypes
import gzip
import math
import os
import statistics
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..', 'oracle')]

# The last value of 'animation' is not of that object: the size of his body.
SIZES = {'command': 8, 'facts': 16, 'object': 15360, 'own': 1024, 'animation': 1024, 'ball': 704, 'path': 10608, 'abilities': 96, 'pitch': 72, 'players': 22 * 56}
RECORD = sum(SIZES.values())
REGISTRY, ENTRY, ENTRIES = 0x1436F3DC8, 116, 24
OUT = struct.Struct('<3f4i2i3ff3f3f3f3f')   # per frame, as match_port's follow writes it
KICKED = 660       # of the ball object
DRIBBLES = 4       # number of the action


def number(data: bytes, at: int, kind: str = 'i'): return struct.unpack_from('<' + kind, data, at)[0]


def record(exe: str, image: str, crt: str, player: str, output: str, case: str) -> None:
    from match_frames import PLAYERS, MatchFrames
    m, p = MatchFrames(exe, image, crt), int(player)
    a = m.pointer(m.pointer(PLAYERS + 8 * p) + 2008)
    known: dict = {'done': True}
    command = [bytes(8)]
    out = gzip.open(output, 'wb', 4)

    def other(registry: int, i: int) -> bytes:   # facing, place and step of a player as all others see him (at 0, 8, 32), kind and clip of his action
        his, act = m.pointer(registry + 40 * 0xBF + 40 * i), m.pointer(registry + 6600 + 40 * i)
        return m.read(his + 1364, 48) + struct.pack('<2i', m.read(act + 1, 1)[0], *struct.unpack('<H', m.read(act + 24, 2)))

    def command_comes(e) -> None:
        registry = m.pointer(REGISTRY)
        first = m.pointer(registry + 384)
        mine = next(first + ENTRY * i for i in range(ENTRIES) if m.read(first + ENTRY * i + 13, 1)[0] == 0 and number(m.read(first + ENTRY * i + 32, 4), 0, 'I') <= 21)
        if number(m.read(mine + 32, 4), 0, 'I') != p: m.write(mine + 32, struct.pack('<I', p))
        if known['done']: return
        known['done'] = True
        shared = m.pointer(a + 2744 + 0x3008)
        info, touch = m.pointer(registry + 624), m.pointer(shared + 224) + 1574552
        data = {'command': command[0], 'facts': m.read(info + 4504, 4) + m.read(touch + 16, 4) + m.read(m.pointer(shared + 24) + 155676, 4) + struct.pack('<i', p), 'object': m.read(a, SIZES['object']),
                'own': m.read(known['own'], SIZES['own']), 'animation': m.read(m.pointer(a + 2568), 1020) + m.read(m.pointer(m.pointer(a + 2568) + 240) + 192, 4), 'ball': m.read(known['ball'], SIZES['ball']), 'path': m.read(m.pointer(registry + 64), SIZES['path']),
                'players': b''.join(other(registry, i) for i in range(22)), 'abilities': m.read(m.pointer(registry + 8 * 5 * 0xF3 + 40 * p) + 0x70, SIZES['abilities']), 'pitch': m.read(m.pointer(registry + 10920), SIZES['pitch'])}
        out.write(b''.join(data[k] for k in SIZES))

    m.on(0x1404294C0, command_comes)
    m.on(0x140871DA0, lambda e: known.update(ball=m.reg('rcx')))
    m.mu.ctl_flush_tb()
    m.frame()   # to learn where the ball is
    known['own'] = m.call(0x1406D9010, a + 3136, DRIBBLES).rax
    m.rewind()
    for now in (part.split('*')[0] for part in case.split(',') for _ in range(int(part.split('*')[1]))):
        kind, degrees, strength = now.split(':')
        command[0] = struct.pack('<2I', int(kind, 16), round(float(degrees)) | int(strength) << 9) if kind != 'none' else bytes(8)
        if kind != 'none': m.messages[0] = struct.pack('<4B', int(kind, 16), 0, 0, 0) + command[0][4:]
        known['done'] = False
        if (end := m.frame()) != 'returned': sys.exit('the original stopped: ' + end)
    out.close()


class Frame:
    def __init__(self, data: bytes) -> None:
        self.data, at = {}, 0
        for name, size in SIZES.items(): self.data[name], at = data[at:at + size], at + size
        a, ball = self.data['object'], self.data['ball']
        self.place, self.facing = struct.unpack_from('<3f', a, 8), number(a, 32, 'f')
        self.action, self.step, self.clip, self.mirrored = a[2761], number(a, 9308, 'b'), number(a, 2784, 'h'), a[9330]
        self.ball, self.speed = struct.unpack_from('<3f', ball, 100), math.hypot(*struct.unpack_from('<3f', ball, 112))
        self.touch = bool(ball[KICKED] & 16)
        self.velocity, self.spin, self.pace = struct.unpack_from('<3f', ball, 112), struct.unpack_from('<3f', ball, 124), number(self.data['animation'], 436, 'f')
        self.aim = struct.unpack_from('<3f', ball, 36)
        self.trunk = number(a, 40, 'f')
        self.seconds = next((number(a, 860 + 20 * row, 'f') for row in range(min(number(a, 1056), 10)) if number(a, 852 + 20 * row) == self.clip), 0.0)


class Block(ctypes.Structure): _fields_ = [('data', ctypes.c_void_p), ('size', ctypes.c_size_t)]


def compare(library: str, path: str, *options: str) -> None:
    choice = dict(x.split('=', 1) for x in options if '=' in x)
    data = gzip.open(path, 'rb').read()
    frames = [Frame(data[at:at + RECORD]) for at in range(0, len(data) - RECORD + 1, RECORD)]
    lib = ctypes.CDLL(os.path.abspath(library))
    lib.match_port_call.restype = ctypes.c_char_p
    from ball_follow import first_call
    from dribble_check import CONSTANTS, DRIBBLE
    ball_section = bytes(first_call(os.path.join(os.environ['PES_PRIVATE'], 'me/follow/squads.bin'))[0])
    starts = [int(x) for x in choice['from'].split(',')] if 'from' in choice else [k for k in range(12, len(frames) - 27) if (frames[k].step, frames[k].clip) != (frames[k + 1].step, frames[k + 1].clip)]
    length, every, results = int(choice.get('frames', 270)), int(choice.get('lines', 0)), []
    for start in starts:
        first, run = frames[start], frames[start:start + length + 1]
        steps = b''.join(struct.pack('<3f', *(x - y for x, y in zip(frames[start - i].place, frames[start - i - 1].place))) if start > i else bytes(12) for i in range(10))
        d = first.data
        _, _, owner, player = struct.unpack('<4i', d['facts'])
        ball = {k: d[k] if owner == player else b''.join(f.data[k] for f in run[:-1]) for k in ('ball', 'path')}
        parts = [d['object'], d['own'], d['animation'], ball['ball'], ball['path'], d['abilities'], b''.join(f.data['command'] for f in run[:-1]), d['facts'] + steps, d['pitch'], ball_section, CONSTANTS, DRIBBLE,
                 bytes(OUT.size * (len(run) - 1)), b''.join(f.data['players'] for f in run[:-1])]
        parts = [ctypes.create_string_buffer(x, len(x)) for x in parts]
        wrong = lib.match_port_call(b'follow', (Block * len(parts))(*(Block(ctypes.addressof(p), len(p)) for p in parts)), len(parts))
        if wrong: sys.exit(wrong.decode())
        apart = same = 0
        reached = missing = None
        most, touches = 0.0, [[], []]
        off: list[float] = []
        for n, f in enumerate(run[1:]):
            x, z, facing, action, step, clip, mirrored, touch, left_out, *at, speed, vx, vy, vz, sx, sy, sz, ax, ay, az, pace, trunk, seconds = OUT.unpack_from(parts[-2].raw, OUT.size * n)
            off.append(math.dist((x, z), (f.place[0], f.place[2])))
            ball_off = math.dist(at, f.ball)
            same += clip == f.clip and mirrored == f.mirrored
            if reached is None and (clip, mirrored) != (f.clip, f.mirrored): reached = n
            if left_out and missing is None: missing = n
            for who, touched in enumerate((touch, f.touch)):
                if touched: touches[who].append(n)
            if every and (n % every == every - 1 or touch != f.touch):
                print(f'  {n:4d} {number(f.data["command"], 0):3x} off {off[-1] * 100:6.1f} cm {abs((facing - f.facing + 180) % 360 - 180):6.2f} deg, ball {ball_off * 100:6.1f} cm | original {f.action}/{f.step:2d} {f.clip:4d}{"m" * f.mirrored:1s} {f.speed * 3.6:5.1f} '
                      f'{"touch" if f.touch else "":5s} | port {action}/{step:2d} {clip:4d}{"m" * mirrored:1s} {speed * 3.6:5.1f} {"touch" if touch else "":5s}{" NOT PORTED" if left_out else ""}')
                if 'more' in options:
                    print('       original', *('%.4f' % v for v in (*f.ball, *f.velocity, *f.spin, *f.aim, f.pace, f.trunk, f.seconds)), '\n       port    ', *('%.4f' % v for v in (*at, vx, vy, vz, sx, sy, sz, ax, ay, az, pace, trunk, seconds)))
        print(f'from {start:3d} ({first.action}/{first.step} clip {first.clip}): {len(run) - 1} frames, same clip in {same}, the first {len(run) - 1 if reached is None else reached}; not ported from {missing}; off after 27, 54, 135 and at the end: '
              + ', '.join(f'{off[n] * 100:.1f}' if n < len(off) else '-' for n in (26, 53, 134, len(off) - 1)) + f' cm; touches original {touches[1][:9]} port {touches[0][:9]}')
        results.append((len(run) - 1 if reached is None else reached, off))
    if len(results) > 1: print('median of the frames with the same clips from the start:', statistics.median(r[0] for r in results))


if __name__ == '__main__':
    if len(sys.argv) < 4: sys.exit(__doc__)
    {'record': record, 'compare': compare}[sys.argv[1]](*sys.argv[2:])
