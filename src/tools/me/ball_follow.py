#!/usr/bin/env python3
"""The ball of a recorded match in portable code (A-9 of docs/me/slice-a.md): the port gets the kick records of the players, frame by frame, and carries the ball from one to
the next by itself: flight, bounces, goals, net, boards, contested touches. After every frame its ball is compared with the recorded one, byte by byte.

The search for obstacles is behavioural, so a contact with goal or boards may be off in the last digits: these are counted apart, and the port goes on from the recorded ball.
A recording does not hold the contacts with bodies and corner flags. After such a contact, and after any other difference, the port takes the recorded ball and goes on.
Where a scene, a restart or a player's hands put the ball is input, too.

usage: ball_follow.py <match_port library> [<recording prefix>...]
Reads $PES_PRIVATE/me: follow/squads.bin (one recorded call of port_check.py frames: tuning values, pitch, and the players of the squads that all lab matches use), the collision
files, and without a prefix one match with goals. Exit code 77 when they are not there.
Exit code 1 when a frame differs for another reason than these, or when more than one contact in twenty with goal or boards is missing on one side.
"""
from __future__ import annotations

import collections
import ctypes
import itertools
import math
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import recording  # noqa: E402

BALL, PATH, PLAYERS, PLAYER = 3, 4, 11, 32
FIELDS = {'place and speed': (100, 124), 'spin': (124, 224), 'rotation': (224, 240), 'end of the path': (368, 492), 'rotation at its end': (492, 508), 'last frame': (4, 28), 'phase': (28, 32), 'rate of spin': (32, 36), 'aim': (36, 60),
          'goal side': (60, 64), 'shield': (64, 68), 'last player': (68, 72), 'holder': (72, 76), 'recent contact': (80, 84), 'goal contact': (84, 96), 'line': (636, 648), 'kicker': (648, 652),
          'body': (652, 657), 'hit': (657, 658), 'body touched': (658, 659), 'resting': (659, 660), 'events': (660, 661), 'cause and keeper': (664, 672), 'special': (672, 673), 'deviation': (676, 692)}
SCENE, HANDS = 2, 4
STANDS = 12     # kind of obstacle
NO_KICKS = struct.pack('<2iB3x', 0, 4, 255).ljust(288, b'\0') * 22


class CBlock(ctypes.Structure): _fields_ = [('data', ctypes.c_char_p), ('size', ctypes.c_size_t)]


def number(data: bytes, at: int) -> int: return struct.unpack_from('<i', data, at)[0]


def first_call(path: str) -> list[bytearray]:
    """The memory before the first recorded call."""
    data = open(path, 'rb').read()
    if data[:8] != b'MEPORT02': sys.exit(path + ': not a file of recorded calls')
    at = 8
    def word() -> int:
        nonlocal at
        at += 4
        return number(data, at - 4)
    def memory(size: int) -> bytes:
        nonlocal at
        if first := word(): return data[first:first + size]
        at += size
        return data[at - size:at]
    length = word()
    at += length
    blocks = []
    for _ in range(word()):
        size = word()
        blocks.append(bytearray(memory(size)))
        memory(size)
    return blocks


class Port:
    def __init__(self, library: str) -> None:
        self.call = ctypes.CDLL(os.path.abspath(library)).match_port_call
        self.call.restype = ctypes.c_char_p

    def __call__(self, name: str, blocks: list[bytearray]) -> None:
        buffers = [ctypes.create_string_buffer(bytes(b), len(b)) for b in blocks]
        error = self.call(name.encode(), (CBlock * len(blocks))(*(CBlock(ctypes.cast(b, ctypes.c_char_p), len(b)) for b in buffers)), ctypes.c_size_t(len(blocks)))
        if error: raise RuntimeError(error.decode())
        for b, new in zip(blocks, buffers): b[:] = new.raw


def set_inputs(b: list[bytearray], f: recording.Frame, info: bytes, held: bool) -> None:
    """What the players and the state of play give to the ball in this frame. `info`: the state of play as the last frame left it; the game changes it after the ball has moved.
    `held`: the ball was in a player's hands at the end of the last frame."""
    ball = f['ball.object']
    keeper = number(ball, 668)
    b[1][:], b[2][:] = f['rate'], f['env'][26:28]
    b[6][:], b[7][:] = b'', bytes(len(b[7]))
    b[8][:] = struct.pack('<8i', 0, number(ball, 72) if keeper == HANDS else 255, 0, info[4528 - recording.STATE], keeper == SCENE, keeper not in (0, SCENE), held, 0)
    b[10][:] = b''.join(f['touch%d' % p][4:292] for p in range(22))  # behind a word that says whether it is set
    for p in range(22):
        place = struct.unpack_from('<3f', f['player%d.body' % p], recording.POSITION)
        b[PLAYERS][PLAYER * p] = f['info.play'][20 + p]
        struct.pack_into('<2f', b[PLAYERS], PLAYER * p + 16, place[0], place[2])
    b[12][:4], b[12][12:] = struct.pack('<I', f.number), struct.pack('<4i', 0, 2, 255, 0)
    b[14][:], b[16][:] = info[16:24], ball[220:224]
    b[17][:] = struct.pack('<I', keeper == HANDS) + ball[100:112] + ball[224:240]
    b[18][:] = struct.pack('<I', keeper == SCENE) + ball[100:112]


def turn_of_hands(want: bytes, before: bytes) -> bytes:
    """The rotation that takes the ball from `before` to `want`. The game multiplies; a recording holds only the result, so this is right but for the last digit."""
    (ax, ay, az, aw), (x, y, z, bw) = struct.unpack('<4f', want), struct.unpack('<4f', before)
    size = x * x + y * y + z * z + bw * bw          # nearly 1
    bx, by, bz, bw = -x / size, -y / size, -z / size, bw / size
    return struct.pack('<4f', aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx, aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz)


def close(a: bytes, b: bytes, most: float) -> bool:
    """Both rotations of the ball, now and at the end of its path."""
    return all(abs(x - y) < most for at in (224, 492) for x, y in zip(struct.unpack_from('<4f', a, at), struct.unpack_from('<4f', b, at)))


def follow(port: Port, blocks: list[bytearray], prefix: str) -> tuple[int, int]:
    """Frames that are equal and frames that differ without a reason."""
    count, wrong, kicks, shown = collections.Counter(), collections.Counter(), 0, 0
    longest = run = 0
    synced, rough, late, held, last, info = False, False, False, False, None, b''
    for f, after in itertools.pairwise(f for f in recording.frames(prefix) if 'ball.object' in f.layout):
        want = f['ball.object']
        if not f.stable or last is not None and f.number != last + 1:
            count['read badly or missing'] += 1
            synced, run = False, 0
        last = f.number
        info = info or f['info.state']
        set_inputs(blocks, f, info, held)
        held = want[659] != 0 and info[4528 - recording.STATE] != 1
        info = f['info.state']
        events, keeper = want[660], number(want, 668)
        if synced:
            blocks[9][:] = blocks[PATH][:len(blocks[9])]
            if keeper == HANDS:
                blocks[17][16:32] = struct.pack('<4f', 0, 0, 0, 1)
                trial = [bytearray(b) for b in blocks]
                port('ball_frame_alone', trial)
                blocks[17][16:32] = turn_of_hands(want[492:508], trial[BALL][492:508])   # the path of a held ball ends where it is, before the rounding
                rough = True
            touching = sum(blocks[10][288 * p + 269] & 1 for p in range(22))
            other = [bytearray(b) for b in blocks] if touching > 1 else []
            port('ball_frame_alone', blocks)
            differ = [n for n, (a, z) in FIELDS.items() if blocks[BALL][a:z] != want[a:z]]
            if touching > 1: count['  of them two or more players at the ball'] += 1
            if 'aim' in differ and other:                   # which team is asked first (its flag +597) is not recorded
                struct.pack_into('<i', other[12], 4, 1 - number(other[12], 4))
                port('ball_frame_alone', other)
                if other[BALL][36:60] == want[36:60]:
                    for b, new in zip(blocks, other): b[:] = new
                    differ = [n for n, (a, z) in FIELDS.items() if blocks[BALL][a:z] != want[a:z]]
            if keeper == HANDS and differ and want[224:240] == want[492:508]: blocks[BALL][224:240] = blocks[BALL][492:508]     # read before it was rounded
            if any(n.startswith('rotation') for n in differ) and close(blocks[BALL], want, 1e-5 if rough else 2e-6):
                count['  of them last digit of the rotation, ' + ('taken from a recorded one' if rough else 'read before it was rounded')] += 1
                differ = [n for n in differ if not n.startswith('rotation')]
            met = want[652:657] != blocks[BALL][652:657] or struct.unpack_from('<f', want, 88)[0] > -100 and not want[657]   # a body, often the kicker's own foot
            if met and set(differ) <= {'body', 'goal contact'}:
                blocks[BALL][84:96], blocks[BALL][652:657] = want[84:96], want[652:657]
                differ, noted = [], True
            else: noted = False
            if differ and events == 0:
                ahead = [bytearray(b) for b in blocks]      # did the recorder read while the next frame was computed? Then each part belongs to this frame or to the next
                ahead[9][:], ahead[10][:] = ahead[PATH][:len(ahead[9])], NO_KICKS
                port('ball_frame_alone', ahead)
                if all(want[a:z] in (ahead[BALL][a:z], blocks[BALL][a:z]) for n, (a, z) in FIELDS.items() if not n.startswith('rotation')) and (
                        close(ahead[BALL], want, 1e-5) or close(blocks[BALL], want, 1e-5)):
                    count['read while the next frame was computed'] += 1
                    late = True
                    continue
            if not differ:
                count['  of them a body only noted'] += noted
                kind = 'kick or touch' if events & 16 else 'goal, net or boards' if want[657] else 'placed by a scene' if keeper == SCENE else 'in hands' if keeper == HANDS else 'free'
                count['equal, ' + kind] += 1
                run += 1
                longest = max(longest, run)
                late = False
                continue
            run = 0
            if after.number == f.number + 1 and after['ball.object'][4:28] == want[4:28] != blocks[BALL][4:28]: count['read after the next frame had begun'] += 1
            elif late or after.number != f.number + 1: count['read badly or missing'] += 1      # the recorder was behind: a contact of the frame it left out shows without its events
            elif differ == ['cause and keeper'] and not keeper and number(after['ball.object'], 668) == SCENE:
                count['read between the contacts, which clear the keeper, and the scene'] += 1
            elif met or want[658] or want[657] == 3: count['contact with a body or flag'] += 1
            elif want[657] and all(abs(a - b) < 0.001 for a, b in zip(struct.unpack_from('<9f', want, 100), struct.unpack_from('<9f', blocks[BALL], 100))):
                count['goal, net or boards, within 1 mm (/s)'] += 1
            elif blocks[BALL][657] != want[657] and 5 <= max(blocks[BALL][657], want[657]):
                count[('stands' if STANDS in (blocks[BALL][657], want[657]) else 'goal, net or boards') + ', touched only in the ' + ('game' if want[657] else 'port')] += 1
            elif want[657]:
                count['goal, net or boards, farther off'] += 1
                print('  frame %d: hit %d, place off by %.3f m' % (f.number, want[657], math.dist(struct.unpack_from('<3f', want, 100), struct.unpack_from('<3f', blocks[BALL], 100))))
            else:
                count['DIFFERENT'] += 1
                wrong[', '.join(differ)[:150]] += 1
                if shown < 12:
                    shown += 1
                    print('  frame %d: keeper %d, hit %d, events %#x: %s' % (f.number, keeper, want[657], events, ', '.join(differ)[:170]))
            late = False
        blocks[BALL][:], blocks[19][:] = want, want[100:112]
        synced = f.stable and (bool(events & 14) or keeper in (SCENE, HANDS))  # a new path begins with a kick, a contact or a placing
        if synced:
            blocks[BALL][660] |= 1                  # the flag that asks for the path is cleared again within the frame
            blocks[BALL][368:508] = bytes(140)      # must come out equal
            if keeper == HANDS: blocks[BALL][224:240] = want[492:508]
            port('rebuild_path', rebuilt := [*blocks[:5], blocks[13][:8], blocks[14], blocks[15]])
            blocks[BALL][224:240] = want[224:240]
            synced = rebuilt[BALL][368:492] == want[368:492] and close(rebuilt[BALL], want, 2e-6)
            rough = rebuilt[BALL][492:508] != want[492:508]     # the recorded rotation was rounded after the path had been made
            count['taken over from the recording' if synced else 'taken over, path not known'] += 1
        else: count['waiting for a new path'] += 1
    print('%s: longest stretch without help %d frames' % (os.path.basename(prefix), longest))
    for kind, n in sorted(count.items()): print('  %-68s %6d' % (kind, n))
    for kind, n in wrong.most_common(8): print('  differs %4d times in: %s' % (n, kind))
    met = sum(n for kind, n in count.items() if 'goal, net or boards' in kind)
    lost = sum(n for kind, n in count.items() if kind.startswith('goal, net or boards, touched only'))
    if lost > 1 and lost * 20 > met: print('  too many contacts with obstacles that only one side has')
    return sum(n for kind, n in count.items() if kind.startswith('equal')), count['DIFFERENT'] + (lost > 1 and lost * 20 > met)


def main() -> None:
    if len(sys.argv) < 2: sys.exit(__doc__)
    root = os.environ.get('PES_PRIVATE', 'private-reference')  # whole names below: src/tools/same_inputs.py hashes the folders they name
    squads, collision = os.path.join(root, 'me/follow/squads.bin'), os.path.join(root, 'me/collision')
    prefixes = sys.argv[2:] or [os.path.join(root, 'me/lab/sk3_01/me_sk3_01_201827_m1')]
    if not os.path.exists(squads) or not os.path.exists(prefixes[0] + '_000.bin.gz'):
        print('SKIP: no recordings in', root)
        sys.exit(77)
    port = Port(sys.argv[1])
    results = [follow(port, first_call(squads)[:19] + [bytearray(12), bytearray(collision.encode())], prefix) for prefix in prefixes]
    sys.exit(any(bad for _, bad in results) or not any(equal for equal, _ in results))


if __name__ == '__main__': main()
