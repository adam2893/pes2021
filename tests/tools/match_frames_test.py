"""Whole frames of a captured match offline (src/tools/oracle/match_frames.py) and the report on them (src/tools/me/match_report.py):
the next recorded frames of the real game are reproduced, a rewound image gives the same again, each of ten deliberate faults is found
in the right frame and object, and a pass from the controller starts only for the player it names. The checksum of the report adds up as the
game's own function does. Skips (77) without the executable and the capture of VM session 1."""
import os
import random
import struct
import sys

root = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
sys.path[:0] = [os.path.join(root, 'src/tools/oracle'), os.path.join(root, 'src/tools/me')]
private = os.environ.get('PES_PRIVATE', os.path.join(root, 'private-reference'))
exe = os.path.join(os.environ.get('PES_DATA', os.path.join(root, 'eFootball-PES-2021/eFootball PES 2021/Data')), '..', 'PES2021.exe')
dump, library = os.path.join(private, 'me/session1/out/me_s5.dmp'), os.path.join(private, 'me/crt/ucrtbase.img')
prefix, captured = os.path.join(private, 'me/session1/out/me_s5_142302_m3'), 6359
if not all(map(os.path.exists, (exe, dump, library, prefix + '_001.bin.gz'))): sys.exit(77)
import match_report  # noqa: E402
import recording  # noqa: E402
from match_frames import SHORT_PASS, MatchFrames, kick  # noqa: E402
from replay_frames import Watched  # noqa: E402

real = [f for f in recording.frames(prefix) if captured <= f.number <= captured + 4]
m = MatchFrames(exe, dump, library)
found = m.objects()
assert len(found) == 29 and found['player21'] == m.pointer(0x1436F3FC0 + 8 * 21) and found['ballcontrol'] and found['linesman2'], found
watched = Watched(m, prefix)


def run(count: int, fault=None, before: int = 0) -> list[recording.Frame]:
    """The captured frame and `count` more. The fault goes into the memory right before frame number `before`."""
    m.rewind()
    out = [watched.frame(captured)]
    for number in range(captured + 1, captured + 1 + count):
        if number == before: fault()
        assert (stop := m.frame()) == 'returned', stop
        out.append(watched.frame(number))
    return out


def report(frames: list[recording.Frame], against=None) -> match_report.Report: return match_report.compare(iter(against or real), iter(frames))


good = run(3)
assert len(m.done) == 65 and [j.kind for j in m.done[:2]] == ['begin', 'command'] and m.done[-1].kind == 'end', m.done
first = report(good)
assert first.frames >= 3 and first.windows == len(watched.at) and first.moved > 1000 and first.first is None, first
assert report(run(3), good).first is None, 'rewinding does not give the captured frame back'


def add(area: str, offset: int, amount: float):     # to a 32-bit float
    def fault() -> None:
        at = watched.at[area] + offset
        m.write(at, struct.pack('<f', struct.unpack('<f', m.read(at, 4))[0] + amount))
    return fault


def flip(area: str, offset: int):                   # the lowest bit
    return lambda: m.write(watched.at[area] + offset, bytes([m.read(watched.at[area] + offset, 1)[0] ^ 1]))


# A moved person: the next frame takes the place from the animation again, so the move shows in the last position and the velocity.
FAULTS = [('player3.body', 2, add('player3.body', 12, 0.01), 'last position x'), ('player20.body', 3, add('player20.body', 20, -0.01), 'last position z'),
          ('player8.random', 1, flip('player8.random', 8), 'channels 0'), ('player14.random', 2, flip('player14.random', 16), 'channels 2'),
          ('team0.random', 2, flip('team0.random', 8), 'channels 0'), ('team1.random2', 3, flip('team1.random2', 12), 'channels 1'),
          ('sub.random', 1, flip('sub.random', 8), 'channels 0'), ('ball.random', 3, flip('ball.random', 12), 'channels 1'),
          ('official0', 2, add('official0', 12, 0.01), 'last position x'), ('ball.object', 3, add('ball.object', 368, 0.01), 'end of path: position x')]
for area, step, fault, name in FAULTS:
    r = report(run(3, fault, captured + step), good)
    assert r.first and r.first[0] == captured + step and area in r.first[1], (area, step, r.first)
    assert {match_report.owner(n) for n in r.first[1]} == {match_report.owner(area)} and any(': %s (' % name in line for line in r.lines), (area, name, r.lines)

for player, kind in ((10, 4), (5, 9)):              # the user's player 5 has the ball
    m.rewind()
    m.messages[0] = kick(SHORT_PASS, player, 245, 0.31)
    assert m.frame() == 'returned'
    r = report([watched.frame(captured + 1)])
    assert m.action(5).kind == kind and 'pad' in r.first_of and (kind == 9) == ('player5.body' in r.first_of), (player, m.action(5), r.lines)

m.rewind()
places, whole = [random.Random(1).uniform(-60, 60) for _ in range(50)], 123456789
table, sums = m.alloc(208), m.alloc(16)
m.write(table, struct.pack('<50fIf', *places[:48], 0, 0, whole, 0))
m.call(0x142172D80, table, sums)
total = sum(struct.unpack('<4I', m.read(sums, 16))) & 0xffffffff
areas = {**{'player%d.body' % i: struct.pack('<12xf4xf', *places[2 * i:2 * i + 2]) for i in range(22)}, **{'player%d.random' % i: bytes(24) for i in range(22)},
         **{'official%d' % i: struct.pack('<12xf4xf', *(places[44 + 2 * i:46 + 2 * i] if i < 2 else (0, 0))) for i in range(3)},
         'ball.object': bytes(108) + struct.pack('<I', whole) + bytes(592)}
layout, data = {}, b''
for n, d in areas.items():
    layout[n] = recording.Window(len(data), len(d))
    data += d
assert match_report.checksum(recording.Frame(54, True, 0, data, layout)) == (total ^ total >> 16) & 0xffff, 'checksum'
print('match_frames ok: %d frames, %d areas, %d words moved; %d of %d faults found in the right frame and object' % (first.frames, first.windows, first.moved, len(FAULTS), len(FAULTS)))
