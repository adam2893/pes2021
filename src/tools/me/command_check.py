#!/usr/bin/env python3
"""The match engine's commands (player_command.h) against the original. Research tool, docs/me/slice-b.md B4.

usage: command_check.py pads <library> <exe> <image> <ucrtbase.img> <runs> <seed> [<calls to write>]
           made-up controllers: every frame the original's own unit for moving or dribbling (0x1408AC500) runs on the same history of buttons and sticks
       command_check.py orders <library> <calls to write, or -> <traces of request_trace.py> ...
           the requests the movement rules got in the running game, against the port's orders for the same messages and places
The calls are for tests/game/match_port_test.cpp.
"""
import collections
import ctypes
import json
import os
import random
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'oracle'))
from match_frames import MatchFrames  # noqa: E402
from move_check import into_a_frame  # noqa: E402
from port_check import write_calls  # noqa: E402

UNITS = {False: 0x14260E138, True: 0x14260E1D0}   # tables of the classes FreeMove and Dribble
STEP, CLOSE, HISTORY = 0x1408AC500, 0x1408B7160, 0x140A64790
NO_SKILL = 151


class Block(ctypes.Structure): _fields_ = [('data', ctypes.c_void_p), ('size', ctypes.c_size_t)]


def port(library: str, function: bytes, given: bytes, size: int) -> bytes:
    lib = ctypes.CDLL(library)
    lib.match_port_call.restype = ctypes.c_char_p
    parts = [ctypes.create_string_buffer(given, len(given)), ctypes.create_string_buffer(size)]
    wrong = lib.match_port_call(function, (Block * 2)(*(Block(ctypes.addressof(p), len(p)) for p in parts)), 2)
    if wrong: sys.exit(wrong.decode())
    return parts[1].raw


def compare(library: str, function: str, sequences: list, given: str, results: str, store: str | None) -> int:
    """sequences: per run the frames' packed input and the original's packed result."""
    wrong = count = 0
    calls = []
    for run, frames in enumerate(sequences):
        before, after = (b''.join(x) for x in zip(*frames))
        ours, size = port(library, function.encode(), before, len(after)), struct.calcsize(results)
        calls.append([(before, before), (bytes(len(after)), after)])
        for i, (put, want) in enumerate(frames):
            count += 1
            got = ours[i * size:(i + 1) * size]
            if got != want:
                wrong += 1
                if wrong < 6: print(function, 'run', run, 'frame', i, struct.unpack(given, put), 'original', struct.unpack(results, want), 'port', struct.unpack(results, got))
    print(f'{function}: {count} frames, {wrong} different')
    if store and not wrong: write_calls(store, {function: calls})
    return wrong != 0


def pads(library: str, exe: str, image: str, crt: str, runs: str, seed: str, store: str | None = None) -> int:
    m = MatchFrames(exe, image, crt)
    into_a_frame(m)
    r = random.Random(int(seed))
    history: list = []
    made_up = 'a unit for one player, as its constructor 0x1408AF110 leaves it, and a controller'
    record, unit, around = (m.synthetic(n, 128) for n in ('pad record', 'think unit', 'think context'))
    for at, name in ((record, 'pad'), (unit, 'unit'), (around, 'context')): m.define(at, bytes(128), name, made_up)

    def past(e) -> None:
        age = m.reg('rdx') & 0xFFFFFFFF
        m.write(record, history[-1 - age] if age < len(history) else bytes(20))
        m.reg('rax', record)
    m.replace(HISTORY, past)
    m.mu.ctl_flush_tb()
    m.write(around, struct.pack('<QQ20xi', 0, record, 5))
    seen, sequences = collections.Counter(), []
    for _ in range(int(runs)):
        with_ball, frames = r.random() < 0.6, []
        history.clear()
        m.write(unit, struct.pack('<Q4iB', UNITS[with_ball], 36, 0, 0, 0, 1).ljust(128, b'\0'))
        buttons, sticks = 0, [0.0, 0.0, 0.0, 0.0]
        for _ in range(24):
            if r.random() < 0.35: buttons = sum(1 << b for b in (9, 10, 11, 21) if r.random() < 0.3)
            for s in (0, 1):
                if r.random() < 0.3: sticks[2 * s], sticks[2 * s + 1] = r.uniform(0, 359.99), r.choice((0, 0, r.random(), r.uniform(0.05, 0.35), 1.0))
            history.append(struct.pack('<I4f', buttons, *sticks))
            m.write(unit + 25, b'\0'), m.write(unit + 60, struct.pack('<i', NO_SKILL))
            if with_ball: m.call(CLOSE, unit, around)
            done = m.call(STEP, unit, around, 0)
            if not done.ok: sys.exit('the original stopped: ' + done.stop)
            kind = done.rax & 0xFFFFFFFF
            direction, strength = struct.unpack_from('<2f', history[-1], 12 if kind == 74 else 4)
            # packed as in 0x1408B1490, 0x140A66210: class 15 (74) takes the second stick
            message = int(direction) & 0x1FF | (int(strength * 127.0) & 0x7F) << 9 | m.read(unit + 25, 1)[0] << 16 if kind else 0
            seen[kind] += 1
            frames.append((history[-1] + struct.pack('<i', with_ball), struct.pack('<2I', kind, message)))
        sequences.append(frames)
    print('frames by command:', dict(sorted(seen.items())))
    return compare(library, 'commands', sequences, '<I4fi', '<2I', store)


def orders(library: str, store: str, *traces: str) -> int:
    sequences: list = []
    for line in (json.loads(line) for trace in traces for line in open(trace)):
        kind, degrees, strength = line.get('held', line['case']).split(':')
        if line['frame'] == 1: sequences.append([])
        if 'target' not in line or (kind == 'none' and not sequences[-1]): continue   # what the computer had him do before is not known here
        message = (0, 0) if kind == 'none' else (int(kind, 16), int(degrees) | int(strength) << 9)
        sequences[-1].append((struct.pack('<2I3fi', *message, *line['place'], *line['style']),
                              struct.pack('<5i3f', line['number'], *line['kind'], *line['look_kind'], *line['style'], *line['speed'], line['target'][0], line['target'][2], *line['kmh'])))
    return compare(library, 'orders', [s for s in sequences if s], '<2I3fi', '<5i3f', None if store == '-' else store)


if __name__ == '__main__':
    if len(sys.argv) < 4: sys.exit(__doc__)
    sys.exit({'pads': pads, 'orders': orders}[sys.argv[1]](*sys.argv[2:]))
