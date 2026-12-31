#!/usr/bin/env python3
"""A steered player followed in portable code (B-9 of docs/me/slice-b.md): the port starts from a frame of the real game, gets the same commands and
moves the player by itself, and the ball, if it is his. Research tool; the other players are where they were recorded.

usage: player_follow.py record <exe> <image> <ucrtbase.img> <player> <output.gz> <case>
       player_follow.py live <recording prefix> <player|cursor> <output.gz>
       player_follow.py compare <match_port library> <recording.gz> [from=<frame>,...|steps] [frames=<n>] [lines=<every n-th>] [more] [commands] [orders] [alone]
A case is as in request_trace.py: <type, hex>:<degrees>:<strength>*<frames>,... Parts P<buttons>:<degrees>:<strength>*<frames> steer with a controller instead: the
game's own units (0x1408B35A0) make the commands from made-up buttons and sticks. Buttons are letters, or - for none: s short pass, l long pass, t through
pass, x shoot, r sprint, m modifier, y steady, a manual, c close. :<degrees>:<strength> once more is the second stick. S<number>:<degrees>:<strength> is the
command for a skill move, S<number>m for its other side.
A recording has the memory of the player and the ball before every frame (SIZES), taken when his command arrives. compare starts at the frames given, or
at every frame in which the original has begun a new step (steps, the default), and goes on for so many frames (default 270).
commands: a recording with a controller is followed by the commands that the original made of it, not by the buttons.
orders: every command to kick, of the original and of the port.
alone: the port moves a ball that comes to him, too, instead of taking it from the recording.
more: with the lines the ball's place, speed, spin and aim, the pace of his run, the direction of his trunk and the seconds his clip has played.
live: the same recording made from a match of the running game (me_record.ps1 -Follow, docs/me/vm-lab.md). It is cut where another player gets the cursor, where
a frame is missing or was read while it changed: <output>_<frame>.gz for every stretch of two seconds or more in open play. The buttons are not in it, only the commands.
Reads $PES_PRIVATE/gameplay/constant for the tuning values and $PES_DATA for the animation data.
"""
from __future__ import annotations

import collections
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
SIZES = {'command': 40, 'facts': 16, 'object': 15360, 'own': 1024, 'animation': 1024, 'ball': 704, 'path': 10608, 'abilities': 96, 'pitch': 72, 'players': 22 * 56, 'look': 76}
RECORD, EARLIER = sum(SIZES.values()), 8   # the first recordings had 8 bytes of the command: kind, and direction with strength
# 'look': what his memory keeps of the last request (60 bytes: kind at 0, what his steps keep in view at 28, what he looks at at 40); the number of the kind of the latter
# (0 in recordings of the running game, which do not show it); whether the rest is known, how far his waist has turned to see it, in degrees, and how much of that shows.
# Older recordings (PAD1 and none) end before it: the port then takes the ball.
ASKED, LOOK_KIND, NOTHING, LOOK_LAYER = 1688, 50968, 11, 192   # of the player object; the kind for nobody and nothing; of the engine's layers
MARK, OLD_MARK = b'PAD3', b'PAD1'     # in front of all others, where it is the message (16), buttons and two sticks (20) and how much the game helps him (4)
HISTORY, TO_PITCH, SKILL_UNIT, BUTTONS = 0x140A64790, 0x1408ABB70, 0x1408B5400, {'s': 14, 'l': 13, 't': 12, 'x': 15, 'r': 11, 'm': 10, 'y': 9, 'a': 8, 'c': 21}
REGISTRY, ENTRY, ENTRIES = 0x1436F3DC8, 116, 24
OUT = struct.Struct('<3f4i2i3ff3f3f3f3fi2fifi3f3fi6i2I')   # per frame, as match_port's follow writes it
KICKED = 660       # of the ball object
DRIBBLES = 4       # number of the action
TASKS = {0x50: 18, 0x52: 22, 0x53: 24, 0x55: 25, 0x57: 19, 0x58: 21}   # of the commands to kick
GESTURES = open(os.path.join(os.environ.get('PES_PRIVATE', ''), 'gameplay/constant/constant_match.raw'), 'rb').read()[3600:13040]   # feintCommand.o
FEINT = open(os.path.join(os.environ.get('PES_PRIVATE', ''), 'gameplay/constant/constant_player.raw'), 'rb').read()[77296:77312]   # feint.o
GAUGE = open(os.path.join(os.environ.get('PES_PRIVATE', ''), 'gameplay/constant/constant_match.raw'), 'rb').read()[15136:15264]   # pes15Test.o


def number(data: bytes, at: int, kind: str = 'i'): return struct.unpack_from('<' + kind, data, at)[0]


def look_block(asked: bytes, kind: int, layer: bytes | None) -> bytes:
    if layer is None: return asked + struct.pack('<2i2f', kind, 0, 0, 0)
    state, whole, gone, turn = number(layer, 148), number(layer, 52, 'f'), number(layer, 56, 'f'), number(layer, 228, 'f')
    share = {0: 0.0, 2: 1.0}.get(state, min(gone / whole, 1.0) if whole > 0 else 1.0)   # 1 coming, 3 going
    return asked + struct.pack('<2i2f', kind, 1, math.degrees(turn), 1 - share if state == 3 else share)


def record(exe: str, image: str, crt: str, player: str, output: str, case: str) -> None:
    from unicorn.x86_const import UC_X86_REG_RCX
    from match_frames import NODE, PLAYERS, MatchFrames
    m, p = MatchFrames(exe, image, crt), int(player)
    a = m.pointer(m.pointer(PLAYERS + 8 * p) + 2008)
    known: dict = {'done': True}
    pads: list[bytes] = []
    out = gzip.open(output, 'wb', 4)
    out.write(MARK)
    record_at = m.synthetic('controller', 4096)
    m.define(record_at, bytes(4096), 'controller', 'made-up buttons and sticks')

    def past(e) -> None:
        age = m.reg('rdx') & 0xFFFFFFFF
        at = record_at + 32 * (age % 128)   # the caller compares two of them
        m.write(at, pads[-1 - age] if age < len(pads) else bytes(20))
        m.reg('rax', at)

    def other(registry: int, i: int) -> bytes:   # facing, place and step of a player as all others see him (at 0, 8, 32), kind and clip of his action
        his, act = m.pointer(registry + 40 * 0xBF + 40 * i), m.pointer(registry + 6600 + 40 * i)
        return m.read(his + 1364, 48) + struct.pack('<2i', m.read(act + 1, 1)[0], *struct.unpack('<H', m.read(act + 24, 2)))

    def look() -> bytes:
        return look_block(m.read(m.pointer(PLAYERS + 8 * p) + ASKED, 60), m.read(m.pointer(PLAYERS + 8 * p) + LOOK_KIND, 1)[0], m.read(m.pointer(m.pointer(m.pointer(a + 2568) + 280) + LOOK_LAYER), 232))

    def command_comes(e) -> None:
        registry = m.pointer(REGISTRY)
        first = m.pointer(registry + 384)
        mine = next(first + ENTRY * i for i in range(ENTRIES) if m.read(first + ENTRY * i + 13, 1)[0] == 0 and number(m.read(first + ENTRY * i + 32, 4), 0, 'I') <= 21)
        if number(m.read(mine + 32, 4), 0, 'I') != p: m.write(mine + 32, struct.pack('<I', p))
        if known['done']: return
        known['done'] = True
        shared = m.pointer(a + 2744 + 0x3008)
        info, touch = m.pointer(registry + 624), m.pointer(shared + 224) + 1574552
        first = m.pointer(m.pointer(e.mu.reg_read(UC_X86_REG_RCX) + NODE) + 16) + 4
        given = m.messages.get(0) or m.read(first, 16)
        data = {'command': given[:16].ljust(16, b'\0') + pads[-1] + struct.pack('<i', m.read(mine + 107, 1)[0]), 'facts': m.read(info + 4504, 4) + m.read(touch + 16, 4) + m.read(m.pointer(shared + 24) + 155676, 4) + struct.pack('<i', p), 'object': m.read(a, SIZES['object']),
                'own': m.read(known['own'], SIZES['own']), 'animation': m.read(m.pointer(a + 2568), 1020) + m.read(m.pointer(m.pointer(a + 2568) + 240) + 192, 4), 'ball': m.read(known['ball'], SIZES['ball']), 'path': m.read(m.pointer(registry + 64), SIZES['path']),
                'players': b''.join(other(registry, i) for i in range(22)), 'abilities': m.read(m.pointer(registry + 8 * 5 * 0xF3 + 40 * p) + 0x70, SIZES['abilities']), 'pitch': m.read(m.pointer(registry + 10920), SIZES['pitch']),
                'look': look()}
        out.write(b''.join(data[k] for k in SIZES))

    m.on(0x1404294C0, command_comes)
    m.on(0x140871DA0, lambda e: known.update(ball=m.reg('rcx')))
    m.mu.ctl_flush_tb()
    m.frame()   # to learn where the ball is
    if 'P' in case:
        m.replace(HISTORY, past)
        m.on(TO_PITCH, lambda e: m.write(m.reg('rsp') + 0x28, bytes(4)))   # a camera that turns no stick: directions are those on the pitch
        m.on(SKILL_UNIT, lambda e: m.write(m.reg('rdx') + 0x44, struct.pack('<f', 180)))   # the same for the skill moves
    m.mu.ctl_flush_tb()
    known['own'] = m.call(0x1406D9010, a + 3136, DRIBBLES).rax
    m.rewind()
    for now in (part.split('*')[0] for part in case.split(',') for _ in range(int(part.split('*')[1]))):
        kind, degrees, strength, *second = now.split(':')
        if kind[0] == 'P':
            pads.append(struct.pack('<I4f', sum(1 << BUTTONS[x] for x in kind[1:].strip('-')), float(degrees), float(strength), *(float(x) for x in second or (0, 0))))
        else:
            pads.append(bytes(20))
            if kind[0] == 'S':   # a skill move: S<number>, with an m for the other side
                m.messages[0] = struct.pack('<4BI4B4x', 0x5C, 0, 0, 0, round(float(degrees)), int(strength), int(kind[1:].strip('m')), p << 1 | (kind[-1] == 'm'), 0)
            elif kind != 'none': m.messages[0] = struct.pack('<4BI8x', int(kind, 16), 0, 0, 0, round(float(degrees)) | int(strength) << 9)
        known['done'] = False
        if (end := m.frame()) != 'returned': sys.exit('the original stopped: ' + end)
    out.close()


def live(prefix: str, player: str, output: str) -> None:
    """The state before frame n + 1 is what the recorder read after frame n; the command of frame n + 1 still stands in memory after that frame."""
    import recording
    stretch: list[bytes] = []
    begun = before = None
    written = collections.Counter()

    def finish() -> None:
        if len(stretch) >= 120:
            with gzip.open('%s_%d.gz' % (output, begun[0]), 'wb', 4) as out: out.write(MARK + b''.join(stretch))
            print('from frame', begun[0], 'player', begun[1], len(stretch), 'frames')
        written['frames'] += len(stretch)
        stretch.clear()

    for f in recording.frames(prefix):
        if 'follow.cursors' not in f.layout or 'follow.doing21' not in f.layout: before = None; continue
        cursors = f['follow.cursors']
        mine = next((cursors[ENTRY * i:ENTRY * (i + 1)] for i in range(ENTRIES) if cursors[ENTRY * i + 13] == 0 and number(cursors, ENTRY * i + 32, 'I') <= 21), None)
        who = number(mine, 32) if mine else None
        if player != 'cursor' and who != int(player): who = None
        good = f.stable and who is not None and 'follow%d.object' % who in f.layout and number(f['info.state'], 20) == 1      # 1: open play
        if before and good and (before.number + 1, begun and begun[1]) == (f.number, who):
            g, name = before, 'follow%d.' % who
            shown = b''.join(g['follow.shown%d' % i] + struct.pack('<2i', g['follow.doing%d' % i][1], *struct.unpack_from('<H', g['follow.doing%d' % i], 24)) for i in range(22))
            data = {'command': f['pad'][4:20] + bytes(20) + struct.pack('<i', mine[107]), 'facts': g['info.state'][64:68] + g[name + 'touch'] + g[name + 'owner'] + struct.pack('<i', who), 'object': g[name + 'object'], 'own': g[name + 'own'],
                    'animation': g[name + 'animation'] + g[name + 'size'], 'ball': g['ball.object'], 'path': g['follow.path'], 'players': shown, 'abilities': g[name + 'abilities'], 'pitch': g['follow.pitch'],
                    'look': look_block(g['player%d.body' % who][ASKED - recording.BODY:][:60], 0, g[name + 'look'] if name + 'look' in g.layout else None)}
            assert all(len(data[k]) == n for k, n in SIZES.items()), {k: len(v) for k, v in data.items()}
            stretch.append(b''.join(data[k] for k in SIZES))
        else:
            finish()
            begun = f.number, who
        before = f if good else None
    finish()


class Frame:
    def __init__(self, data: bytes) -> None:
        self.data, at = {}, 0
        for name, size in SIZES.items():
            if name == 'command' and len(data) < RECORD - SIZES['look']: size = EARLIER
            self.data[name], at = data[at:at + size], at + size
        self.now = self.data['command']
        a, ball = self.data['object'], self.data['ball']
        self.place, self.facing = struct.unpack_from('<3f', a, 8), number(a, 32, 'f')
        self.action, self.step, self.clip, self.mirrored = a[2761], number(a, 9308, 'b'), number(a, 2784, 'h'), a[9330]
        self.ball, self.speed = struct.unpack_from('<3f', ball, 100), math.hypot(*struct.unpack_from('<3f', ball, 112))
        self.touch = bool(ball[KICKED] & 16)
        self.velocity, self.spin, self.pace = struct.unpack_from('<3f', ball, 112), struct.unpack_from('<3f', ball, 124), number(self.data['animation'], 436, 'f')
        self.aim = struct.unpack_from('<3f', ball, 36)
        self.trunk = number(a, 40, 'f')
        self.seconds = next((number(a, 860 + 20 * row, 'f') for row in range(min(number(a, 1056), 10)) if number(a, 852 + 20 * row) == self.clip), 0.0)

    def message(self) -> tuple[int, int, int, int]:   # degrees, strength, power, flags
        word, = struct.unpack_from('<I', self.now, 4)
        if self.now[0] & 0x7F == 0x5C: return word & 0xFFFF, self.now[8], self.now[9], self.now[10] & 1   # skill move: its number and side
        if self.now[0] & 0x7F >= 0x50: return word & 0xFFFF, word >> 16 & 0xFF, word >> 24, self.now[8]
        return word & 0x1FF, word >> 9 & 0x7F, 0, word >> 25 & 1   # the second stick has just been pushed


class Block(ctypes.Structure): _fields_ = [('data', ctypes.c_void_p), ('size', ctypes.c_size_t)]


def command_block(f: Frame, steered: bool) -> bytes:
    if len(f.now) == EARLIER:
        kind, word = struct.unpack('<2I', f.now)
        return struct.pack('<6iI4fi', 0, kind, word & 0x1FF, word >> 9 & 0x7F, 0, 0, 0, 0, 0, 0, 0, 3)
    kind, degrees, strength, power, flags = f.now[0] & 0x7F, *f.message()
    return struct.pack('<6i', steered, kind, degrees, strength, power, flags) + f.now[16:]


def gaze_block(f: Frame) -> bytes:   # what he looks at and what his steps keep in view in the frame that ended with f: 0 the ball, 1 this place, 2 nothing
    look = f.data['look']
    return struct.pack('<i12si12s', 2 if number(look, 60) == NOTHING else 1, look[40:52], number(look, 0) != 0, look[28:40]) if look else bytes(32)


def stands_to_ball(player: bytes) -> list[int]:
    """The parts of his body the ball flies through (12), and those he plays it with (2), a bit for each."""
    kinds = struct.unpack_from('<19i', player, 9988)
    return [sum(1 << p for p, k in enumerate(kinds) if k == kind) for kind in (12, 2)]


def compare(library: str, path: str, *options: str) -> None:
    choice = dict(x.split('=', 1) for x in options if '=' in x)
    data = gzip.open(path, 'rb').read()
    marked = data[:4] in (MARK, OLD_MARK)
    size = RECORD if data[:4] == MARK else RECORD - SIZES['look'] - (0 if marked else SIZES['command'] - EARLIER)
    frames = [Frame(data[at:at + size]) for at in range(len(MARK) * marked, len(data) - size + 1, size)]
    steered = marked and 'commands' not in options and any(f.now[16:20] != bytes(4) or f.now[24:28] != bytes(4) for f in frames)
    lib = ctypes.CDLL(os.path.abspath(library))
    lib.match_port_call.restype = ctypes.c_char_p
    from ball_follow import first_call
    from dribble_check import CONSTANTS, DRIBBLE
    from trap_check import TRAP
    from port_check import CROSS_SECTION, LOFT_SECTION, PASS_SECTION, PENALTY_SECTION, SHOT_SECTION, THROUGH_SECTION, THROW_SECTION
    KICK_SECTIONS = PASS_SECTION, LOFT_SECTION, CROSS_SECTION, THROUGH_SECTION, SHOT_SECTION, PENALTY_SECTION, THROW_SECTION
    ball_section = bytes(first_call(os.path.join(os.environ['PES_PRIVATE'], 'me/follow/squads.bin'))[0])
    starts = [int(x) for x in choice['from'].split(',')] if 'from' in choice else [k for k in range(12, len(frames) - 27) if (frames[k].step, frames[k].clip) != (frames[k + 1].step, frames[k + 1].clip)]
    length, every, results = int(choice.get('frames', 270)), int(choice.get('lines', 0)), []
    memory = [0, 0]
    for start in starts:
        first, run = frames[start], frames[start:start + length + 1]
        steps = b''.join(struct.pack('<3f', *(x - y for x, y in zip(frames[start - i].place, frames[start - i - 1].place))) if start > i else bytes(12) for i in range(20))
        d = first.data
        _, _, owner, player = struct.unpack('<4i', d['facts'])
        ball = {k: d[k] if owner == player or 'alone' in options else b''.join(f.data[k] for f in run[:-1]) for k in ('ball', 'path')}
        parts = [d['object'], d['own'], d['animation'], ball['ball'], ball['path'], d['abilities'], b''.join(command_block(f, steered) + gaze_block(after) for f, after in zip(run, run[1:])), d['facts'] + steps + (d['look'][64:] or bytes(12)), d['pitch'], ball_section, CONSTANTS, DRIBBLE,
                 bytes(OUT.size * (len(run) - 1)), b''.join(f.data['players'] for f in run[:-1]), b''.join(struct.pack('<I', len(x)) + x for x in KICK_SECTIONS), GAUGE, TRAP, FEINT, GESTURES]
        parts = [ctypes.create_string_buffer(x, len(x)) for x in parts]
        wrong = lib.match_port_call(b'follow', (Block * len(parts))(*(Block(ctypes.addressof(p), len(p)) for p in parts)), len(parts))
        if wrong: sys.exit(wrong.decode())
        apart = same = 0
        reached = missing = None
        most, touches = 0.0, [[], []]
        off: list[float] = []
        parts_alike, parts_off = 0, []
        for n, f in enumerate(run[1:]):
            x, z, facing, action, step, clip, mirrored, touch, left_out, *at, speed, vx, vy, vz, sx, sy, sz, ax, ay, az, pace, trunk, seconds, aimed, power, way, phase, gauge, receiver, a1, a2, a3, b1, b2, b3, kicks, foot, since, stagger, duel, tackle, ball_action, through, takes = OUT.unpack_from(parts[12].raw, OUT.size * n)
            off.append(math.dist((x, z), (f.place[0], f.place[2])))
            theirs = stands_to_ball(f.data['object'])
            if (action, clip, mirrored) == (f.action, f.clip, f.mirrored): parts_alike += theirs == [through, takes]; parts_off += [] if theirs == [through, takes] else [(n, action, *theirs, through, takes)]
            ball_off = math.dist(at, f.ball)
            same += clip == f.clip and mirrored == f.mirrored
            if reached is None and (clip, mirrored) != (f.clip, f.mirrored): reached = n
            if left_out and missing is None: missing = n
            if reached is None and missing is None: memory[0] += 1; memory[1] += [foot, since, stagger, duel, tackle, ball_action] != [f.data['object'][at] for at in (9307, 10266, 10260, 10262, 10263, 10265)]
            for who, touched in enumerate((touch, f.touch)):
                if touched: touches[who].append(n)
            if every and (n % every == every - 1 or touch != f.touch):
                print(f'  {n:4d} {run[n].now[0]:3x} off {off[-1] * 100:6.1f} cm {abs((facing - f.facing + 180) % 360 - 180):6.2f} deg, ball {ball_off * 100:6.1f} cm | original {f.action}/{f.step:2d} {f.clip:4d}{"m" * f.mirrored:1s} {f.speed * 3.6:5.1f} '
                      f'{"touch" if f.touch else "":5s} | port {action}/{step:2d} {clip:4d}{"m" * mirrored:1s} {speed * 3.6:5.1f} {"touch" if touch else "":5s}{" NOT PORTED" if left_out else ""}')
            if (n == 0 or (run[n].now[0] & 0x7F) in TASKS or aimed) and 'orders' in options:
                degrees, _, asked, flags = run[n].message()
                print(f'       {n:4d} original {TASKS.get(run[n].now[0] & 0x7F, 0)} {asked / 127:.3f} {degrees} flags {flags:#x} | port {aimed} {power:.3f} {way:.0f} phase {phase} gauge {gauge:.3f}')
                taken = f.data['object'][11208:]   # the command the kick has taken
                print('            taken  %.3f %.0f receiver %d aim %.2f %.2f %.2f second %.2f %.2f %.2f type %d' % (*(number(taken, at, 'f') for at in (8, 0)), number(taken, 20), *struct.unpack_from('<6f', taken, 44), number(f.data['object'], 10066, 'h')), '| port receiver %d aim %.2f %.2f %.2f second %.2f %.2f %.2f type %d' % (receiver, a1, a2, a3, b1, b2, b3, kicks))
            if every and (n % every == every - 1 or touch != f.touch):
                if 'more' in options:
                    print('       original', *('%.4f' % v for v in (*f.ball, *f.velocity, *f.spin, *f.aim, f.pace, f.trunk, f.seconds)), '\n       port    ', *('%.4f' % v for v in (*at, vx, vy, vz, sx, sy, sz, ax, ay, az, pace, trunk, seconds)))
        print(f'from {start:3d} ({first.action}/{first.step} clip {first.clip}): {len(run) - 1} frames, same clip in {same}, the first {len(run) - 1 if reached is None else reached}; not ported from {missing}; off after 27, 54, 135 and at the end: '
              + ', '.join(f'{off[n] * 100:.1f}' if n < len(off) else '-' for n in (26, 53, 134, len(off) - 1)) + f' cm; touches original {touches[1][:9]} port {touches[0][:9]}')
        print(f'     parts to the ball, while the clips are the same: alike in {parts_alike}, not in {len(parts_off)};', *('%d: action %d original %x/%x port %x/%x' % x for x in parts_off[:6]))
        results.append((len(run) - 1 if reached is None else reached, off))
    if len(results) > 1: print('median of the frames with the same clips from the start:', statistics.median(r[0] for r in results))
    print(f'next foot after his last action, and frames since that, a stagger, a duel, a tackle and an action with the ball: {memory[0]} frames compared, {memory[1]} differ')


if __name__ == '__main__':
    if len(sys.argv) < 4: sys.exit(__doc__)
    {'record': record, 'live': live, 'compare': compare}[sys.argv[1]](*sys.argv[2:])
