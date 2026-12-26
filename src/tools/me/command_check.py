#!/usr/bin/env python3
"""The match engine's commands (player_command.h) against the original. Research tool, docs/me/slice-b.md B4.

usage: command_check.py pads <library> <exe> <image> <ucrtbase.img> <runs> <seed> [<calls to write>]
           made-up controllers: every frame the original's own unit for moving or dribbling (0x1408AC500) runs on the same history of buttons and sticks
       command_check.py kicks <library> <exe> <image> <ucrtbase.img> <player with the ball> <runs> <seed> [<calls to write>]
           the same for the kick buttons: the original's manager of a user's units (0x1408B1CF0) with all of them, made-up places and a player who takes
           the commands after a while, kicks and goes on
       command_check.py aims <library> <exe> <image> <ucrtbase.img> <player with the ball> <count> <seed> [<calls to write>]
           where a kick is to go: the original's 0x1409F8030 on made-up commands without a receiver, the player at made-up places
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
import pesemu  # noqa: E402
from match_frames import MatchFrames  # noqa: E402
from move_check import into_a_frame  # noqa: E402
from player_follow import GAUGE  # noqa: E402
from port_check import write_calls  # noqa: E402

UNITS = {False: 0x14260E138, True: 0x14260E1D0}   # tables of the classes FreeMove and Dribble
STEP, CLOSE, HISTORY = 0x1408AC500, 0x1408B7160, 0x140A64790
NO_SKILL = 151
MANAGER, MANAGER_SIZE, MESSAGE, TO_PITCH, REGISTRY = 0x1408B1CF0, 6144, 0, 0x1408ABB70, 0x1436F3DC8
DIRECTION = 0x14046F230
LINE, BEARINGS, BY_GOAL, FLAGS, FILL, BALL_NOW, RECEIVERS, TASKS = 52.56, 0x140A71260, 0x140A714A0, 0x1426484F0, 0x1409F8030, 0x140A57800, (0x1421071F0, 0x1405C66D0, 0x140976050), (18, 21, 22, 24, 25)
ACTIONS = {0x50: 8, 0x51: 8, 0x52: 9, 0x53: 9, 0x55: 10, 0x57: 8, 0x58: 8}   # of the commands to kick


def f32(x: float) -> float: return struct.unpack('<f', struct.pack('<f', x))[0]


class Block(ctypes.Structure): _fields_ = [('data', ctypes.c_void_p), ('size', ctypes.c_size_t)]


def port(library: str, function: bytes, given: bytes, size: int, others: list[bytes], result_at: int) -> bytes:
    lib = ctypes.CDLL(library)
    lib.match_port_call.restype = ctypes.c_char_p
    parts = [ctypes.create_string_buffer(x, len(x)) for x in (given, *others)]
    parts.insert(result_at, ctypes.create_string_buffer(size))
    wrong = lib.match_port_call(function, (Block * len(parts))(*(Block(ctypes.addressof(p), len(p)) for p in parts)), len(parts))
    if wrong: sys.exit(wrong.decode())
    return parts[result_at].raw


def compare(library: str, function: str, sequences: list, given: str, results: str, store: str | None, others: list[bytes] = [], result_at: int = 1, near: float = 0) -> int:
    """sequences: per run the frames' packed input and the original's packed result. near: differences that do not count."""
    wrong = count = 0
    calls = []
    for run, frames in enumerate(sequences):
        before, after = (b''.join(x) for x in zip(*frames))
        ours, size = port(library, function.encode(), before, len(after), others, result_at), struct.calcsize(results)
        call = [(x, x) for x in (before, *others)]
        call.insert(result_at, (bytes(len(after)), after))
        calls.append(call)
        rounded = []
        for i, (put, want) in enumerate(frames):
            count += 1
            got = ours[i * size:(i + 1) * size]
            if got != want: rounded.append(i)
            if got != want and not (near and all(abs(a - b) <= near for a, b in zip(struct.unpack(results, got), struct.unpack(results, want)))):
                wrong += 1
                if wrong < 12: print(function, 'run', run, 'frame', i, struct.unpack(given, put), 'original', struct.unpack(results, want), 'port', struct.unpack(results, got))
        if rounded and not wrong:   # each command on its own: only those equal to the last bit are kept
            keep = lambda data, part: b''.join(data[i * part:(i + 1) * part] for i in range(len(frames)) if i not in rounded)
            before, after = keep(before, struct.calcsize(given)), keep(after, size)
            call[1 if result_at == 0 else 0], call[result_at] = (before, before), (bytes(len(after)), after)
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


def kicks(library: str, exe: str, image: str, crt: str, player: str, runs: str, seed: str, store: str | None = None) -> int:
    m, who, given = MatchFrames(exe, image, crt), int(player), []
    m.on(MANAGER, lambda e: given or given.append([m.reg(x) for x in ('rcx', 'rdx', 'r8', 'r9')]))
    m.mu.ctl_flush_tb()
    into_a_frame(m, MANAGER)
    pesemu.STACK_SIZE //= 2                      # the calls start further down than the frame's own
    r, history = random.Random(int(seed)), []
    pads_at = m.synthetic('controller', 4096)
    m.define(pads_at, bytes(4096), 'controller', 'made-up buttons and sticks')

    def past(e) -> None:
        age = m.reg('rdx') & 0xFFFFFFFF
        m.write(pads_at + 32 * (age % 128), history[-1 - age] if age < len(history) else bytes(20))
        m.reg('rax', pads_at + 32 * (age % 128))
    m.replace(HISTORY, past)
    m.on(TO_PITCH, lambda e: m.write(m.reg('rsp') + 0x28, bytes(4)))   # a camera that turns no stick
    m.mu.ctl_flush_tb()
    registry, table = m.pointer(REGISTRY), given[0][2]
    his, act, live = (m.pointer(registry + at + 40 * who) for at in (40 * 0xBF, 6600, 8 * 5 * 0xF3))
    pitch, flags = m.read(m.pointer(registry + 10920), 72), struct.unpack('<I', m.read(act + 8, 4))[0]
    fresh, empty = m.read(given[0][0], MANAGER_SIZE), m.read(table, 64)
    seen, sequences = collections.Counter(), []
    for _ in range(int(runs)):
        m.write(given[0][0], fresh)
        history.clear()
        frames, buttons, stick = [], 0, [0.0, 0.0]
        place, facing = (r.uniform(-52, 52), 0.0, r.uniform(-33, 33)), r.uniform(0, 359.99)
        action, frame, touch, coming, heard = 4, 0, 0, -1, 0
        for _ in range(40):
            if r.random() < 0.25: buttons = r.choice((0, 0, *(1 << b for b in (12, 13, 13, 14, 15)))) | sum(1 << b for b in (8, 9, 10) if r.random() < 0.2)   # no sprint: it leads to the super cancel, protected code
            if r.random() < 0.2: stick = [r.uniform(0, 359.99), r.choice((0.0, r.random(), 1.0, 1.0))]
            history.append(struct.pack('<I4f', buttons, *stick, 0, 0))
            m.write(his + 1364, struct.pack('<f', facing)), m.write(his + 1372, struct.pack('<3f', *place))
            m.write(act + 1, bytes([action])), m.write(act + 26, struct.pack('<2H', frame, touch)), m.write(table, empty)
            m.write(act + 8, struct.pack('<I', flags & ~0x30 | (0x20 if action != 4 and 0 < touch <= frame else 0)))     # 0x20: the ball is gone
            m.write(live + 5384, bytes([heard])), m.write(live + 20, struct.pack('<i', coming >= 0))
            put = history[-1] + struct.pack('<4f4i', place[0], place[2], facing, 1.0 if who < 11 else -1.0, action, frame, touch, coming >= 0)
            done = m.call(MANAGER, *given[0])
            if not done.ok: sys.exit('the original stopped: ' + done.stop)
            message = m.read(table + MESSAGE, 16)
            heard = kind = message[0] & 0x7F if message[0] < 0xF8 else 0
            if kind == 0x5B: break                         # the feint of a second kick button: package B8
            if 0 < kind < 80 and kind != 9: kind = 0      # to move
            seen['%x' % kind] += 1
            said = struct.unpack_from('<hBBB', message, 4) if kind >= 80 else (0, 0, 0, 0)
            frames.append((put, struct.pack('<5i', kind, *said)))
            # What he makes of it: he waits, kicks, and moves on.
            if kind >= 80:
                last = kind
                if coming < 0 and (action == 4 or frame > touch): coming = r.choice((0, 0, r.randrange(1, 12)))
            if action != 4: frame += 1
            if coming == 0: action, frame, touch = ACTIONS[last], 0, r.choice((0, r.randrange(4, 25)))
            coming = max(coming - 1, -1)
            if frame > 28: action, frame, touch = 4, 0, 0
        sequences.append(frames)
    print('frames by command:', dict(sorted(seen.items())))
    return compare(library, 'kick_buttons', sequences, '<I4f4f4i', '<5i', store, [pitch, GAUGE])


def aims(library: str, exe: str, image: str, crt: str, player: str, count: str, seed: str, store: str | None = None) -> int:
    m, who, r = MatchFrames(exe, image, crt), int(player), random.Random(int(seed))
    m.messages[0] = struct.pack('<4BHBBIBB', 0x52, 0, 0, 0, 90, 127, 40, 1, 255, who)
    into_a_frame(m, FILL, lambda: struct.unpack('<i', m.read(m.reg('rcx') + 4, 4))[0] == who)
    think, request = m.reg('rcx'), m.reg('rdx')
    pesemu.STACK_SIZE //= 2                      # the calls start further down than the frame's own
    for search in RECEIVERS: m.replace(search, lambda e: m.reg('rax', 255))
    m.mu.ctl_flush_tb()
    registry, before = m.pointer(REGISTRY), m.read(request, 2304)
    goal = m.call(BY_GOAL, m.pointer(m.pointer(think + 56) + 24), 1 if who < 11 else 255).rax
    to_goal = goal + 8 * (m.read(goal + 178 + who, 1)[0] + (11 if who > 10 else 0)) + 4
    bearing = m.call(BEARINGS, m.pointer(m.pointer(think + 56) + 24), 1 if who < 11 else 255).rax + 4 * who
    way_at = m.synthetic('way', 16)
    m.define(way_at, bytes(16), 'way', 'from the goal to a made-up place')
    his = lambda i: m.pointer(registry + 40 * 0xBF + 40 * i)
    ball, pitch, path = m.read(m.call(BALL_NOW, m.pointer(registry + 64)).rax, 12), m.read(m.pointer(registry + 10920), 72), []
    for i in range(22):
        if (i < 11) == (who < 11): continue
        place, step = struct.unpack('<3f', m.read(his(i) + 1372, 12)), struct.unpack('<3f', m.read(his(i) + 1396, 12))
        kind = m.read(m.pointer(registry + 6600 + 40 * i) + 1, 1)[0]
        soon = 12 if struct.unpack('<I', m.read(FLAGS + 4 * kind, 4))[0] & 0x610003B else 0     # 0.22 s are 12 frames
        path.append(struct.pack('<6f', *place, *(a + soon * b for a, b in zip(place, step))))
    frames, side = [], 1.0 if who < 11 else -1.0
    small, area, wide = struct.unpack_from('<3f', pitch, 20)     # half the goal area's width, the penalty area's line and half its width
    for _ in range(int(count)):
        task = r.choice(TASKS)
        way, stick, power = r.uniform(0, 359.99), r.choice((0.0, r.random(), 1.0, 1.0)), r.randrange(128) / 127
        flags = r.choice((0, 0, 1)) | r.choice((0, 0, 8, 16))
        place, facing = (r.uniform(-52, 52), 0.0, r.uniform(-33, 33)), r.uniform(0, 359.99)
        if task == 18 and not flags & 1 and side * place[0] >= area - 10 and abs(place[2]) > (small - wide) * 0.3 + wide: continue   # a cross to a receiver: slice D
        q = bytearray(before)
        struct.pack_into('<i', q, 0, task), struct.pack_into('<3fi', q, 1516, way, stick, power, 0), struct.pack_into('<i', q, 1536, 255)
        q[1845], q[1846] = 2, (1 if flags & 8 else 2 if flags & 16 else 0) if task == 25 else (2 if flags & 16 and task == 24 else 0)
        q[1848] = flags & 1 | (0 if stick else 2)
        struct.pack_into('<6f', q, 1560, 0, -1, 0, 0, -1, 0)
        m.write(request, bytes(q)), m.write(his(who) + 1364, struct.pack('<f', facing)), m.write(his(who) + 1372, struct.pack('<3f', *place))
        m.write(to_goal, struct.pack('<f', f32(f32(f32(place[2]) ** 2) + f32(f32(f32(place[0]) - side * f32(LINE)) ** 2))))
        m.write(way_at, struct.pack('<3f', place[0] - side * LINE, 0, place[2]))
        m.call(DIRECTION, way_at, way_at + 12)
        m.write(bearing, m.read(way_at + 12, 4))
        done = m.call(FILL, think, request, 0)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        frames.append((struct.pack('<i3fi3ffif', task, way, stick, power, flags, *place, facing, 1, side), m.read(request + 1560, 24)))
    return compare(library, 'kick_orders', [frames], '<i3fi3ffif', '<6f', store, [ball, pitch, b''.join(path)], 4, 1e-4)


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
    sys.exit({'pads': pads, 'kicks': kicks, 'aims': aims, 'orders': orders}[sys.argv[1]](*sys.argv[2:]))
