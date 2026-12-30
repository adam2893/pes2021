#!/usr/bin/env python3
"""The match engine's commands (player_command.h) against the original. Research tool, docs/me/slice-b.md B4.

usage: command_check.py pads <library> <exe> <image> <ucrtbase.img> <runs> <seed> [<calls to write>]
           made-up controllers: every frame the original's own unit for moving or dribbling (0x1408AC500) runs on the same history of buttons and sticks
       command_check.py kicks <library> <exe> <image> <ucrtbase.img> <player with the ball> <runs> <seed> [<calls to write>]
           the same for the kick buttons: the original's manager of a user's units (0x1408B1CF0) with all of them, made-up places and a player who takes
           the commands after a while, kicks and goes on
       command_check.py hands <library> <exe> <image> <ucrtbase.img> <goalkeeper who has caught the ball there> <runs> <seed> [<calls to write>]
           the same for a goalkeeper with the ball in his hands: also the button that has him drop it, and the punt that comes by itself
       command_check.py stops <library> <exe> <image> <ucrtbase.img> <player with the ball> <runs> <seed> [<calls to write>]
           the sprint button while both sticks rest, and what he faces then
       command_check.py aims <library> <exe> <image> <ucrtbase.img> <player with the ball> <count> <seed> [<calls to write>]
           where a kick is to go: the original's 0x1409F8030 on made-up commands without a receiver, the player at made-up places
       command_check.py borders <library> <exe> <image> <ucrtbase.img> <player> <count> <seed> [<calls to write>]
           where he gets when he is sent into a goal or off the pitch: the original's 0x140516740 on made-up places
       command_check.py orders <library> <calls to write, or -> <traces of request_trace.py> ...
           the requests the movement rules got in the running game, against the port's orders for the same messages and places
       command_check.py traps <library> <exe> <image with a ball that comes> <ucrtbase.img> <player it comes to> <count> <seed> [<calls to write>]
           whether he may take the ball and how he wants to go on: the original's 0x1409FA400 and 0x1409F8A50 on made-up commands, places and touches
       command_check.py gestures <library> <exe> <image> <ucrtbase.img> <player with the ball> <runs> <seed> [<calls to write>]
           made-up moves of both sticks and taps of the buttons: the skill move that the original's unit Feint (0x1408B5400) finds in them, frame by frame
       command_check.py skills <library> <exe> <image> <ucrtbase.img> <player with the ball> <count> <seed> [<calls to write>]
           what is asked of him after a command for a skill move: the original's 0x14094EA20 on made-up commands, places, ways and frames
The calls are for tests/game/match_port_test.cpp.
"""
import collections
import ctypes
import json
import math
import os
import random
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'oracle'))
import pesemu  # noqa: E402
from match_frames import MatchFrames  # noqa: E402
from dribble_check import DRIBBLE  # noqa: E402
from move_check import into_a_frame  # noqa: E402
from player_follow import FEINT, GAUGE, GESTURES  # noqa: E402
from port_check import write_calls  # noqa: E402

UNITS = {False: 0x14260E138, True: 0x14260E1D0}   # tables of the classes FreeMove and Dribble
STEP, CLOSE, HISTORY = 0x1408AC500, 0x1408B7160, 0x140A64790
KEEPS_OUT = 0x140516740
NO_SKILL, SKILL_UNIT, SKILL_ORDER, USER_OF = 151, 0x1408B5400, 0x14094EA20, 0x14043B870
MANAGER, MANAGER_SIZE, MESSAGE, TO_PITCH, REGISTRY = 0x1408B1CF0, 6144, 0, 0x1408ABB70, 0x1436F3DC8
DIRECTION = 0x14046F230
LINE, BEARINGS, BY_GOAL, FLAGS, FILL, BALL_NOW, RECEIVERS, TASKS = 52.56, 0x140A71260, 0x140A714A0, 0x1426484F0, 0x1409F8030, 0x140A57800, (0x1421071F0, 0x1405C66D0, 0x140976050), (18, 21, 22, 24, 25)
ACTIONS = {0x50: 8, 0x51: 8, 0x52: 9, 0x53: 9, 0x55: 10, 0x57: 8, 0x58: 8, 0x5B: 18}   # of the commands to kick, and of the feint
OF_HANDS = {0x50: 65, 0x52: 66, 0x53: 66, 0x57: 65, 0x5B: 3, 21: 68}   # the same with the ball in his hands
STOPS, LOOKS = 0x14260E268, 0x1409F2990
SUPER_CANCEL, LAST_TOUCHES = 0x14260E430, 0x140A3E190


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
                if wrong < int(os.environ.get("SHOW", 12)): print(function, 'run', run, 'frame', i, struct.unpack(given, put), 'original', struct.unpack(results, want), 'port', struct.unpack(results, got))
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


def stops(library: str, exe: str, image: str, crt: str, player: str, runs: str, seed: str, store: str | None = None) -> int:
    """The unit MoveStopFront on made-up controllers, then what he faces in each case (0x1409F2990)."""
    m, who, r, history = MatchFrames(exe, image, crt), int(player), random.Random(int(seed)), []
    into_a_frame(m, LOOKS, lambda: struct.unpack('<i', m.read(m.reg('rcx') + 4, 4))[0] == who)
    think, mind, request, his = (m.reg(x) for x in ('rcx', 'rdx', 'r8', 'r9'))
    pesemu.STACK_SIZE //= 2                      # the calls start further down than the frame's own
    shared, record, unit, around = m.pointer(think + 56), *(m.synthetic(n, 4096) for n in ('controller', 'think unit', 'think context'))
    for at, name in ((record, 'controller'), (unit, 'unit'), (around, 'context')): m.define(at, bytes(4096), name, 'made up')

    def past(e) -> None:
        age = m.reg('rdx') & 0xFFFFFFFF
        m.write(record + 32 * (age % 100), history[-1 - age] if age < len(history) else bytes(20)), m.reg('rax', record + 32 * (age % 100))
    m.replace(HISTORY, past)
    m.mu.ctl_flush_tb()
    m.write(around, struct.pack('<QQ20xi', shared, record, who))
    world, ball = m.pointer(shared + 24), m.pointer(m.pointer(REGISTRY) + 64)
    let_go, owner, side = world + 152056 + (who > 10), world + 155676, 1.0 if who < 11 else -1.0
    bearing, way_at = m.call(BEARINGS, world, 1 if who < 11 else 255).rax + 4 * who, unit + 1024
    seen, sequences, faced = collections.Counter(), [], []
    for _ in range(int(runs)):
        frames, sprint, stick, turns, often = [], 0, [0.0] * 4, r.random() < 0.9, r.choice((0.05, 0.15, 0.4))
        history.clear(), m.write(unit, struct.pack('<Q4iB', STOPS, 46, 0, 0, 0, 1).ljust(128, b'\0')), m.write(let_go, bytes([not turns]))
        for _ in range(60):
            if r.random() < often: sprint ^= 1 << 11
            if r.random() < 0.08: stick = [r.uniform(0, 359.99), r.choice((0.0, 0.0, 1e-7, 0.05, 1.0)), r.uniform(0, 359.99), r.choice((0.0, 0.0, 0.0, 0.5))]
            history.append(struct.pack('<I4f', sprint, *stick))
            done = m.call(m.pointer(STOPS + 8 * 8), unit, around, 0)
            if not done.ok: sys.exit('the original stopped: ' + done.stop)
            seen[kind := done.rax & 0xFFFFFFFF] += 1
            frames.append((history[-1] + struct.pack('<i', turns), struct.pack('<i', kind)))
        sequences.append(frames)
        place, facing, has = [f32(r.uniform(-52, 52)), 0.0, f32(r.uniform(-33, 33))], f32(r.uniform(0, 359.99)), r.random() < 0.7
        kind = r.choice((18, 19, 19))
        m.write(his + 1364, struct.pack('<f', facing)), m.write(his + 1372, struct.pack('<3f', *place)), m.write(owner, struct.pack('<i', who if has else 255))
        m.write(way_at, struct.pack('<3f', place[0] - side * LINE, 0, place[2])), m.call(DIRECTION, way_at, way_at + 12), m.write(bearing, m.read(way_at + 12, 4))
        m.write(request, struct.pack('<2i12x3f', kind - 9, 4, *place).ljust(80, b'\0') + struct.pack('<2i', kind - 17, 0)), m.write(request + 1508, bytes(4))
        done = m.call(LOOKS, think, mind, request, his)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        faced.append((struct.pack('<2if3f', kind, has, facing, *place) + struct.pack('<f', side), m.read(request + 20, 12) + m.read(request + 80, 8) + m.read(request + 4, 4)))
    print('frames by command:', dict(sorted(seen.items())))
    path, pitch = m.read(ball, 10608), m.read(m.pointer(m.pointer(REGISTRY) + 10920), 72)
    return compare(library, 'stops', sequences, '<I4fi', '<i', store) | compare(library, 'faces', [faced], '<2if3ff', '<3f3i', store, [path, pitch])


def hands(*given: str) -> int: return kicks(*given, held=True)


def kicks(library: str, exe: str, image: str, crt: str, player: str, runs: str, seed: str, store: str | None = None, held: bool = False) -> int:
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
    if held: m.replace(m.pointer(SUPER_CANCEL + 17 * 8), lambda e: m.reg('rax', 0))   # it leads to protected code: never open
    m.mu.ctl_flush_tb()
    registry, table = m.pointer(REGISTRY), given[0][2]
    clock = m.pointer(registry + 624) + 4504
    if held:
        m.write(given[0][1] + 44, struct.pack('<I', who)), m.write(m.pointer(given[0][1] + 8), struct.pack('<I', 1))   # his side has the ball
        m.write(m.pointer(given[0][1] + 16), bytes([2 * (who > 10)]))   # and the user plays for it
        touched = struct.unpack('<i', m.read(m.call(LAST_TOUCHES, m.pointer(m.pointer(given[0][1]) + 224), 0).rax + 16, 4))[0]
    his, act, live = (m.pointer(registry + at + 40 * who) for at in (40 * 0xBF, 6600, 8 * 5 * 0xF3))
    pitch, flags = m.read(m.pointer(registry + 10920), 72), struct.unpack('<I', m.read(act + 8, 4))[0]
    fresh, empty = m.read(given[0][0], MANAGER_SIZE), m.read(table, 64)
    seen, sequences = collections.Counter(), []
    for _ in range(int(runs)):
        m.write(given[0][0], fresh)
        history.clear()
        frames, buttons, stick = [], 0, [0.0, 0.0]
        place, facing = (r.uniform(-52, 52), 0.0, r.uniform(-33, 33)), r.uniform(0, 359.99)
        action, frame, touch, coming, heard, trick, others = 4, 0, 0, -1, 0, 12, r.random() < 0.3   # the last one: actions of a goalkeeper and a few that are no kick
        stretched = held and r.random() < 0.3
        since = r.randrange(1, 200) if stretched or r.random() < 0.5 else r.randrange(290, 340)
        if held: others, action = True, 56 if stretched else r.choice((2, 3))
        sprint, often = 0, r.choice((0.0, 0.1, 0.5))
        for _ in range(40):
            if held and action in (65, 66, 68) and frame > touch > 0: break   # the ball has left his hands
            if stretched and action == 56 and r.random() < 0.05: stretched, action = False, 3
            if r.random() < 0.25: buttons = r.choice((0, 0, *(1 << b for b in (12, 13, 13, 14, 15)))) | sum(1 << b for b in (8, 9, 10) if r.random() < 0.2)   # no sprint: it leads to the super cancel, protected code
            if r.random() < 0.2: stick = [r.uniform(0, 359.99), r.choice((0.0, r.random(), 1.0, 1.0))]
            if held and r.random() < often: sprint ^= 1 << 11
            history.append(struct.pack('<I4f', buttons | sprint, *stick, 0, 0))
            m.write(his + 1364, struct.pack('<f', facing)), m.write(his + 1372, struct.pack('<3f', *place))
            m.write(act + 1, bytes([action])), m.write(act + 26, struct.pack('<2H', frame, touch)), m.write(table, empty)
            m.write(act + 8, struct.pack('<I', flags & ~0x30 | (0x20 if action in (8, 9, 10, 65, 66, 68) and 0 < touch <= frame else 0)))     # 0x20: the ball is gone
            if held: m.write(act + 8, struct.pack('<I', flags & ~0x30 | (0x20 if action in (65, 66, 68) and 0 < touch <= frame else 0) | 0x10 * stretched)), m.write(clock, struct.pack('<i', touched + since))
            m.write(act + 54, struct.pack('<h', trick if action == 18 else 0))
            m.write(live + 5384, bytes([heard])), m.write(live + 20, struct.pack('<i', coming >= 0))
            put = history[-1] + struct.pack('<4f5i', place[0], place[2], facing, 1.0 if who < 11 else -1.0, action, frame, touch, (coming >= 0) | 2 * (trick != 12) | 4 * held | 8 * stretched, since)
            since += 1
            done = m.call(MANAGER, *given[0])
            if not done.ok: sys.exit('the original stopped: ' + done.stop)
            message = m.read(table + MESSAGE, 16)
            heard = kind = message[0] & 0x7F if message[0] < 0xF8 else 0
            if 0 < kind < 80 and kind != 9 and kind != 21: kind = 0      # to move
            seen['%x' % kind] += 1
            said = struct.unpack_from('<hBBB', message, 4) if kind >= 80 else (0, 0, 0, 0)
            frames.append((put, struct.pack('<5i', kind, *said)))
            # What he makes of it: he waits, kicks, and moves on.
            if kind >= 80 or kind == 21:
                last = kind
                if coming < 0 and (action in (2, 3, 4) or frame > touch): coming = r.choice((0, 0, r.randrange(1, 12)))
            if action != 4: frame += 1
            if coming == 0 and held: action, frame, touch, trick = OF_HANDS[last], 0, last != 0x5B and r.choice((0, r.randrange(4, 25))), 12
            elif coming == 0: action, frame, touch, trick = r.choice((65, 66, 66, 35, 68, 2)) if others else ACTIONS[last], 0, r.choice((0, r.randrange(4, 25))), r.choice((12, 12, 7))
            coming = max(coming - 1, -1)
            if frame > 28 and held and action in (65, 66, 68): break
            if frame > 28: action, frame, touch = 3 if held else 4, 0, 0
        sequences.append(frames)
    print('frames by command:', dict(sorted(seen.items())))
    return compare(library, 'kick_buttons', sequences, '<I4f4f5i', '<5i', store, [pitch, GAUGE])


def known_gestures() -> list[tuple[bool, list[tuple]]]:
    """The rows of feintCommand.o that are switched on: both sides, and per step way, high, low, source, strength, kind, seconds."""
    text = lambda at: GESTURES[(start := struct.unpack_from('<I', GESTURES, at)[0]):GESTURES.index(b'\0', start)].decode()
    rows, at = [], struct.unpack_from('<I', GESTURES, 28)[0]
    while struct.unpack_from('<I', GESTURES, at)[0]:
        _, steps, on, _, _, both = struct.unpack_from('<6I', GESTURES, at)
        steps = [(*struct.unpack_from('<3f', GESTURES, steps + 32 * k), text(steps + 32 * k + 12), struct.unpack_from('<f', GESTURES, steps + 32 * k + 20)[0], text(steps + 32 * k + 24),
                  struct.unpack_from('<f', GESTURES, steps + 32 * k + 28)[0]) for k in range(6)]
        if on: rows.append((both != 0, [s for s in steps if s[3][0] != '-']))
        at += 24
    return rows


def played_gesture(r: random.Random, rows: list) -> list[tuple[int, list[float]]]:
    """One of the game's gestures as somebody might make it: a little off, a little early or late, sometimes for the other side."""
    both, steps = r.choice(rows)
    side, frames = r.choice((1, 1, -1)), [(0, [0.0, 0.0, 0.0, 0.0])] * r.randrange(1, 12)
    now, sticks = 0, [0.0, 0.0, 0.0, 0.0]
    def hold(count: int) -> None: frames.extend([(now, list(sticks))] * count)
    for way, high, low, source, _, kind, seconds in steps:
        most = int(54 * seconds) or r.choice((2, 5, 12))
        off = r.uniform(low, high) if r.random() < 0.8 else r.uniform(low - 25, high + 25)
        if source in ('R1', 'R2', 'R3'):
            bit = 1 << {'R1': 11, 'R2': 9, 'R3': 21}[source]
            if 'NEUTRAL' in kind: now &= ~bit
            elif 'CLICK' in kind or 'PULL' in kind:
                now |= bit
                hold(r.randrange(1, max(2, most)))
                if r.random() < 0.7: now &= ~bit
            else: now |= bit
            hold(r.randrange(0, 4))
            continue
        k = 2 if source == 'STICK_R' else 0
        if 'NEUTRAL' in kind: sticks[k + 1] = 0.0
        elif 'DATA' in kind:
            turn = (way - sticks[k] / side) % 360 or 360
            if 'DATA_R' in kind: turn -= 360
            for n in range(count := r.randrange(3, 20)): sticks[k] += side * (turn + off * r.random()) / count; hold(r.choice((1, 1, 2)))
            if r.random() < 0.7: sticks[k + 1] = 0.0
        else:
            sticks[k], sticks[k + 1] = side * (way + off), r.choice((1.0, 1.0, 0.95, 0.75))
            hold(r.randrange(1, max(2, min(most, 20))))
            if 'PUSH_PULL' in kind: sticks[k + 1] = 0.0
        hold(r.randrange(0, 4))
    hold(r.randrange(1, 6))
    if r.random() < 0.5: now, sticks = 0, [0.0, 0.0, 0.0, 0.0]
    hold(r.randrange(1, 14))
    return frames[:90]


def made_gesture(r: random.Random) -> list[tuple[int, list[float]]]:
    """Some frames of buttons and sticks around the player's facing: moves of a stick to a place, circles, taps, all of any length."""
    out, first, second, buttons = [], [0.0, 0.0], [0.0, 0.0], 0
    for _ in range(r.randrange(2, 9)):
        what, long = r.random(), r.choice((1, 2, 3, 4, 6, 9, 14, 25))
        if what < 0.3: second = [45.0 * r.randrange(8) + r.choice((0, 0, r.uniform(-30, 30))), r.choice((1.0, 1.0, 0.9, r.random()))]
        elif what < 0.45: second = [second[0], 0.0]
        elif what < 0.6: first = [45.0 * r.randrange(8) + r.choice((0, r.uniform(-30, 30))), r.choice((1.0, 1.0, r.random(), 0.0))]
        elif what < 0.75: buttons ^= 1 << r.choice((9, 9, 9, 11, 21, 21))
        elif what < 0.78: buttons ^= 1 << 10
        else:   # round
            by, second[1] = r.choice((-1, 1)) * r.choice((5.0, 15.0, 22.5, 45.0, r.uniform(3, 60))), 1.0
            for _ in range(r.randrange(2, 30)):
                out.append((buttons, first + second))
                second = [second[0] + by + r.uniform(-2, 2), 1.0]
            if r.random() < 0.7: second = [second[0], 0.0]
        out += [(buttons, first + second)] * long
    return out


def gestures(library: str, exe: str, image: str, crt: str, player: str, runs: str, seed: str, store: str | None = None) -> int:
    m, who, given, unit = MatchFrames(exe, image, crt), int(player), [], []
    m.on(MANAGER, lambda e: given or given.append([m.reg(x) for x in ('rcx', 'rdx', 'r8', 'r9')]))
    m.on(SKILL_UNIT, lambda e: unit or unit.append((m.reg('rcx'), m.read(m.reg('rdx'), 96))))
    m.mu.ctl_flush_tb()
    into_a_frame(m, MANAGER)
    pesemu.STACK_SIZE //= 2                      # the calls start further down than the frame's own
    done = m.call(MANAGER, *given[0])
    if not done.ok or not unit: sys.exit('the skill unit was not asked: ' + str(done.stop))
    at, context = unit[0][0], m.synthetic('think context', 96)
    m.define(context, unit[0][1], 'think context', 'as the game had it in this frame')
    held = m.pointer(m.pointer(context + 8))
    registry, shared, user = m.pointer(REGISTRY), m.pointer(context), struct.unpack('<i', m.read(context + 32, 4))[0]
    setting = m.pointer(registry + 384) + 116 * user + 113
    his, act, live = (m.pointer(registry + part + 40 * who) for part in (40 * 0xBF, 6600, 8 * 5 * 0xF3))
    squads, ball = m.pointer(shared + 24), m.pointer(registry + 64)
    m.write(context + 0x44, struct.pack('<f', 180))   # a camera that turns no stick
    fresh, r, seen, sequences, rows = m.read(at, 128), random.Random(int(seed)), collections.Counter(), [], known_gestures()
    i32 = lambda va: struct.unpack('<i', m.read(va, 4))[0]
    print('user', user, 'setting', m.read(setting, 1)[0], 'his way for the ball', *struct.unpack('<f', m.read(squads + 149460 + 4 * who, 4)), 'he faces', *struct.unpack('<f', m.read(his + 1364, 4)), 'counters', i32(at + 68), i32(at + 72))
    now = i32(m.pointer(registry + 624) + 4504)
    for _ in range(int(runs)):
        m.write(at, fresh), m.write(at + 68, bytes(8)), m.write(held, bytes(2000)), m.write(held + 2000, struct.pack('<i', 0))
        one_stick, left, facing, frames = r.randrange(2), r.randrange(2), r.uniform(0, 359.99), []
        for n, (buttons, sticks) in enumerate(made_gesture(r) if r.random() < 0.2 else played_gesture(r, rows)):
            near, gait, action = r.choice((0, 1, 2, 3)), r.choice((0, 1, 3, 5)), r.choice((4, 4, 4, 4, 4, 4, 4, 2, 16, 18))
            sticks = [f32((x + (facing if k % 2 == 0 else 0)) % 360 if k % 2 == 0 else x) for k, x in enumerate(sticks)]
            newest = (n + 1) % 100
            m.write(held + 20 * newest, pad := struct.pack('<I4f', buttons, *sticks)), m.write(held + 2000, struct.pack('<i', newest))
            m.write(his + 1364, struct.pack('<f', facing)), m.write(squads + 149460 + 4 * who, struct.pack('<f', facing)), m.write(setting, bytes([one_stick]))
            m.write(live + 0x70 + 52, bytes([left])), m.write(act + 1, bytes([action])), m.write(act + 64, bytes([gait])), m.write(act + 341, b'\0'), m.write(live + 4, b'\1')
            m.write(his + 4, bytes([walks := (n + int(facing)) % 3]))
            way = math.radians(facing + 180 + (r.uniform(-28, 28) if near == 2 else r.uniform(32, 328)))
            m.write(squads + 155676, struct.pack('<i', who if near == 1 else (who + 3) % 22))
            m.write(ball + 0x2948, struct.pack('<3f', *(0.0,) * 3 if near == 3 else (0.2 * math.sin(way), 0.0, 0.2 * math.cos(way))))
            done = m.call(SKILL_UNIT, at, context)
            if not done.ok: sys.exit('the original stopped: ' + done.stop)
            kind = done.rax & 0xFFFFFFFF
            direction, number, side = struct.unpack('<f', m.read(at + 36, 4))[0], i32(at + 56), m.read(at + 60, 1)[0]
            seen[number if kind else 'none'] += 1
            touch = 0 if FEINT[1] else now
            frames.append((pad + struct.pack('<f6i', facing, left, near != 0, gait in (1, 5) or (gait == 0 and not walks), one_stick, action, touch), struct.pack('<6i', kind, *((int(direction), number, side) if kind else (0, 0, 0)), i32(at + 68), i32(at + 72))))
        sequences.append(frames)
    print('frames by number:', dict(sorted(seen.items(), key=str)))
    if 'GDUMP' in os.environ: __import__('pickle').dump(sequences, open(os.environ['GDUMP'], 'wb'))
    return compare(library, 'skill_gestures', sequences, '<I4ff6i', '<6i', store, [GESTURES, FEINT, DRIBBLE])


def skills(library: str, exe: str, image: str, crt: str, player: str, count: str, seed: str, store: str | None = None) -> int:
    """What becomes of a command for a skill move: the number that is asked for, the side and the aim."""
    m, who, r, given = MatchFrames(exe, image, crt), int(player), random.Random(int(seed)), []
    m.messages[0] = struct.pack('<4BI4B', 0x5C, 0, 0, 0, 90, 127, 24, who << 1, 0)
    m.on(SKILL_ORDER, lambda e: given or given.append([m.reg(x) for x in ('rcx', 'rdx', 'r8', 'r9')]))
    m.mu.ctl_flush_tb()
    into_a_frame(m, SKILL_ORDER)
    pesemu.STACK_SIZE //= 2
    think, request = given[0][1], given[0][2] + 2164
    registry, message = m.pointer(REGISTRY), m.pointer(think + 40)
    his, users, match = m.pointer(registry + 40 * 0xBF + 40 * who), m.pointer(registry + 384), m.pointer(registry + 624)
    user = m.call(USER_OF, users, who).rax & 0xFFFFFFFF
    goal = m.call(0x140A71260, m.pointer(m.pointer(think + 56) + 24), 1 if who < 11 else 255).rax + 4 * who
    side, before, frames = 1.0 if who < 11 else -1.0, m.read(request, 2140), []
    print('user', user, 'message', m.read(message, 12).hex())
    for _ in range(int(count)):
        number, other, way, power = r.randrange(44), r.randrange(2), r.randrange(361), r.choice((0, 127, 127, r.randrange(128)))
        facing, place, goes = f32(r.uniform(0, 359.99)), tuple(map(f32, (r.uniform(-52, 52), 0.0, r.uniform(-33, 33)))), r.randrange(4)
        end, one_stick, frame = tuple(map(f32, (r.uniform(-52, 52), 0.0, r.uniform(-33, 33)))), r.randrange(2), r.randrange(20000)
        m.write(request, before), m.write(message, struct.pack('<4BI4B', 0x5C, 0, 0, 0, way, power, number, who << 1 | other, 0))
        m.write(his + 1364, struct.pack('<f', facing)), m.write(his + 1372, struct.pack('<3f', *place))
        m.write(his + 4, bytes([goes])), m.write(his + 12 * (goes + 1), struct.pack('<3f', *end))
        m.write(users + 116 * user + 113, bytes([one_stick])), m.write(match + 4504, struct.pack('<i', frame))
        # What the match keeps from the frame before: the way from the goal to him.
        way_at = m.synthetic('way', 16) if not frames else way_at
        if not frames: m.define(way_at, bytes(16), 'way', 'from the goal to a made-up place')
        m.write(way_at, struct.pack('<3f', place[0] - side * LINE, 0, place[2])), m.call(DIRECTION, way_at, way_at + 12), m.write(goal, m.read(way_at + 12, 4))
        done = m.call(SKILL_ORDER, *given[0])
        if not done.ok: sys.exit(f'the original stopped at number {number}: {done.stop}')
        result = m.read(request + 2112, 16)     # as written: command, number, side and whether undirected, aim
        frames.append((struct.pack('<2i3f3f3fi3f2i', number, other, way, power / 127, facing, *place, side * LINE, 0, 0, goes > 0, *end, one_stick, frame),
                       struct.pack('<3if', struct.unpack_from('<i', result, 4)[0], result[8], result[9], struct.unpack_from('<f', result, 12)[0])))
    return compare(library, 'skill_orders', [frames], '<2i3f3f3fi3f2i', '<3if', store, [], near=3e-5)   # two units in the last place of the arc tangent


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
        next_place = tuple(map(f32, (place[0] + r.uniform(-8, 8), 0.1, place[2] + r.uniform(-8, 8))))
        m.write(m.pointer(m.pointer(think + 56) + 24) + 149548, struct.pack('<3f', *next_place))
        done = m.call(FILL, think, request, 0)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        frames.append((struct.pack('<i3fi3ffif3f', task, way, stick, power, flags, *place, facing, 1, side, *next_place), m.read(request + 1560, 24)))
    return compare(library, 'kick_orders', [frames], '<i3fi3ffif3f', '<6f', store, [ball, pitch, b''.join(path)], 4, 1e-4)


def borders(library: str, exe: str, image: str, crt: str, player: str, count: str, seed: str, store: str | None = None) -> int:
    m, who, r = MatchFrames(exe, image, crt), int(player), random.Random(int(seed))
    m.messages[0] = struct.pack('<4BI', 0x34, 0, 0, 0, 90 | 127 << 9)

    def cursor(e) -> None:
        first = m.pointer(m.pointer(REGISTRY) + 384)
        mine = next(first + 116 * i for i in range(24) if m.read(first + 116 * i + 13, 1)[0] == 0 and m.read(first + 116 * i + 32, 4)[0] <= 21)
        m.write(mine + 32, struct.pack('<I', who))
    m.on(0x1404294C0, cursor)
    into_a_frame(m, KEEPS_OUT, lambda: struct.unpack('<i', m.read(m.reg('r8') + 4, 4))[0] == who)
    maker, think, registry = m.reg('rcx'), m.reg('r8'), m.pointer(REGISTRY)
    pesemu.STACK_SIZE //= 2                      # the calls start further down than the frame's own
    print('phase of the match', m.read(m.pointer(registry + 624) + 4460, 1)[0], 'switches', m.read(think + 72, 1)[0], m.read(m.pointer(registry + 424) + 176, 1)[0])
    pitch, his = m.read(m.pointer(registry + 10920), 72), m.pointer(registry + 40 * 0xBF + 40 * who) + 1372
    at = m.synthetic('places', 32)
    m.define(at, bytes(32), 'places', 'made-up places')
    frames, seen = [], collections.Counter()
    for _ in range(int(count)):
        x, z = (r.uniform(-56, 56), r.uniform(-36, 36)) if r.random() < 0.3 else (r.choice((-1, 1)) * r.uniform(44, 56), r.uniform(-14, 14))
        way, far = r.uniform(0, 2 * math.pi), r.choice((5.0, 5.0, r.uniform(0.5, 12)))
        places = struct.pack('<6f', x, 0, z, x + far * math.sin(way), 0, z + far * math.cos(way))
        m.write(his, places[:12]), m.write(at + 16, places[12:])
        done = m.call(KEEPS_OUT, maker, at, think, at + 16, 0)
        if not done.ok: sys.exit('the original stopped: ' + done.stop)
        frames.append((places, m.read(at, 12)))
        seen['as asked' if frames[-1][1] == places[12:] else 'changed'] += 1
    print(dict(seen))
    return compare(library, 'borders', [frames], '<6f', '<3f', store, [pitch])


TAKES, FINDS_TRAP, HOW, WHO = 0x1409F8220, 0x1409F8640, 0x1409F8A50, 0x140A62EA0
TRAPS, TRAPPED = '<8i3f3ffif3ff6i', '<if5i'


def traps(library: str, exe: str, image: str, crt: str, player: str, count: str, seed: str, store: str | None = None) -> int:
    from trap_check import TRAP
    m, who, r = MatchFrames(exe, image, crt), int(player), random.Random(int(seed))
    whole = lambda at: struct.unpack('<i', m.read(at, 4))[0]
    into_a_frame(m, TAKES, lambda: whole(m.reg('rcx') + 4) == who)
    think, request = m.reg('rcx'), m.reg('rdx')
    pesemu.STACK_SIZE //= 2                      # the calls start further down than the frame's own
    registry = m.pointer(REGISTRY)
    his, act, live = (m.pointer(registry + at + 40 * who) for at in (40 * 0xBF, 6600, 8 * 5 * 0xF3))
    path, info, shared = m.pointer(registry + 64), m.pointer(registry + 624), m.pointer(think + 56)
    touch = m.call(0x140A3E190, m.pointer(shared + 224), 0).rax
    toucher = m.call(WHO, shared, m.pointer(touch + 4)).rax & 0xFFFFFFFF
    near = m.pointer(shared + 24)                # distances to the ball, ordered for each team, and the place of each player in that order
    mine = near + 149264 + 8 * (m.read(near + 149438 + who, 1)[0] + (11 if who > 10 else 0))
    ball = struct.unpack('<3f', m.read(m.call(BALL_NOW, path).rax, 12))
    message, order = m.synthetic('message', 16), m.synthetic('trap order', 64)
    for at, size, name in ((message, 16, 'message'), (order, 64, 'trap order')): m.define(at, bytes(size), name, 'made up')
    print('owner', m.call(0x140A627E0, shared, 0).rax & 0xFFFFFFFF, 'touched by', toucher, 'kind', whole(touch), 'steered', m.read(think + 0x48, 1)[0], 'asked by the computer', whole(live + 20), 'task', whole(request), 'action', whole(request + 4))
    task = whole(request)
    m.replace(FINDS_TRAP, lambda e: e.reg('rax', 1))             # whether there is a movement for it: trap_check.py
    frames, seen, now = [], collections.Counter(), whole(info + 4504)
    for _ in range(int(count)):
        kind = r.choice((0, 0, 9, 0x11, 0x12, 0x13, 0x32, 0x34, 0x34, 0x35, 0x37, 0x46, 0x47, 0x4A))
        degrees, strength = r.randrange(360), r.choice((r.randrange(13, 128), 127))
        action = {0: 2, 9: r.choice((2, 4)), 0x37: 3, 0x46: 4, 0x47: 4, 0x4A: 5, 0x11: 4, 0x12: 4, 0x13: 4}.get(kind, 2)
        speed = 0 if kind < 0x32 else 4 if kind in (0x35, 0x47) else r.choice((2, 3))
        way, far = r.uniform(0, 359.99), r.choice((r.uniform(0, 3), r.uniform(0, 12)))
        place = [f32(ball[0] + far * math.sin(way)), 0.0, f32(ball[2] + far * math.cos(way))]
        if r.random() < 0.2: place[2] = f32(r.choice((-1, 1)) * r.uniform(31, 34))      # at a line, where the ball is not looked at
        facing, target = f32(r.uniform(0, 359.99)), [f32(place[0] + 5 * math.sin(math.radians(degrees))), 0.0, f32(place[2] + 5 * math.cos(math.radians(degrees)))]
        pace, step = r.randrange(5), [0.0, 0.0, 0.0]
        doing = r.choice((2, 2, 3, 7, 7, 4, 9, 18))
        clip_frame, touch_frame = r.randrange(40), r.randrange(40)
        touched, ago = r.choice((1, 2, 3, 4, 5, 6, 7, 9, 13, 16)), r.choice((r.randrange(60), r.randrange(15)))
        v, ball_way = r.uniform(0, 30), r.choice((r.uniform(0, 359.99), degrees + r.uniform(-30, 30))) % 360
        speed_of_ball = [f32(v * math.sin(math.radians(ball_way))), 0.0, f32(v * math.cos(math.radians(ball_way)))]
        peak, squared = f32(r.uniform(0, 2)), f32(sum((a - b) ** 2 for a, b in zip(place, ball)) - (place[1] - ball[1]) ** 2)
        m.write(message, struct.pack('<4BI8x', kind, 0, 0, 0, degrees | strength << 9)), m.write(think + 0x28, struct.pack('<Q', message if kind else 0))
        for at in (request, request + 0x874):
            m.write(at + 4, struct.pack('<i', action)), m.write(at + 32, struct.pack('<3f', *(target if speed else place))), m.write(at + 92, struct.pack('<i', speed))
            m.write(at + 1492, struct.pack('<f', degrees if speed else -1.0)), m.write(at + 1475, b'\0'), m.write(at, struct.pack('<i', kind - 9 if 0x11 <= kind <= 0x13 else task))
        m.write(request + 0x19B9, b'\0')                # message 0x3A, remembered (0x140930968)
        m.write(his + 1364, struct.pack('<f', facing)), m.write(his + 1372, struct.pack('<3f', *place)), m.write(his + 1396, struct.pack('<3f', *step)), m.write(his + 1488, struct.pack('<i', doing))
        m.write(his + 1012, bytes([pace > 0])), m.write(his + 1020 + 16 * m.read(his + 264, 1)[0], struct.pack('<f', (0, 5, 11, 16, 28)[pace]))   # the way he is on
        m.write(act + 1, bytes([doing])), m.write(act + 26, struct.pack('<2H', clip_frame, touch_frame))
        m.write(touch, struct.pack('<i', touched)), m.write(touch + 16, struct.pack('<i', now - ago)), m.write(mine, struct.pack('<f', squared))
        m.write(path + 0x2944, struct.pack('<4f', ball_way, *speed_of_ball)), m.write(path + 24, struct.pack('<f', peak)), m.write(order, bytes(56) + b'\1' + bytes(7)), m.write(order + 36, struct.pack('<i', 20))
        abilities = m.read(m.call(0x14124DAD0, live).rax, 96)
        asked = m.read(request, 6600)
        may = m.call(TAKES, think, request)
        m.write(request, asked)
        how = m.call(HOW, think, request + 0x874, request, order)
        for done in (may, how):
            if not done.ok: sys.exit('the original stopped: ' + done.stop)
        may_take, o = may.rax & 0xFF, m.read(order, 64)
        seen['%x %s' % (kind, 'takes' if may_take else '')] += 1
        nearest = m.read(near + 149438 + who, 1)[0] == 0
        frames.append((struct.pack(TRAPS, kind, degrees, strength, action, speed, who, doing, touch_frame - clip_frame, *(target if speed else place), *place, facing, pace, ball_way, *speed_of_ball, peak,
                                   now, now - ago, touched, toucher, abilities[30], nearest),
                       struct.pack(TRAPPED, may_take != 0, *struct.unpack_from('<f', o, 32), whole(order), o[54], o[55], o[58], o[57])))
    print('commands:', dict(sorted(seen.items())))
    return compare(library, 'trap_orders', [frames], TRAPS, TRAPPED, store, [m.read(path, 10608), m.read(m.pointer(registry + 10920), 72), TRAP])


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
    sys.exit({'pads': pads, 'kicks': kicks, 'hands': hands, 'stops': stops, 'aims': aims, 'traps': traps, 'gestures': gestures, 'skills': skills, 'borders': borders, 'orders': orders}[sys.argv[1]](*sys.argv[2:]))
