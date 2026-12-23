"""Whole frames of a captured match offline (src/tools/oracle/match_frames.py): the next recorded frame of the real game is reproduced, a
rewound image gives the same again, a player moved by 1 cm does show, and a pass from the controller starts only for the
player it names. Skips (77) without the executable and the capture of VM session 1."""
import os
import struct
import sys

root = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
sys.path[:0] = [os.path.join(root, 'src/tools/oracle'), os.path.join(root, 'src/tools/me')]
private = os.environ.get('PES_PRIVATE', os.path.join(root, 'private-reference'))
exe = os.path.join(os.environ.get('PES_DATA', os.path.join(root, 'eFootball-PES-2021/eFootball PES 2021/Data')), '..', 'PES2021.exe')
dump, library = os.path.join(private, 'me/session1/out/me_s5.dmp'), os.path.join(private, 'me/crt/ucrtbase.img')
prefix, captured = os.path.join(private, 'me/session1/out/me_s5_142302_m3'), 6359
if not all(map(os.path.exists, (exe, dump, library, prefix + '_001.bin.gz'))): sys.exit(77)
import recording  # noqa: E402
from match_frames import SHORT_PASS, MatchFrames, kick  # noqa: E402
from replay_frames import differences  # noqa: E402

at = recording.addresses(prefix)
want = next(f for f in recording.frames(prefix) if f.number == captured + 1)
m = MatchFrames(exe, dump, library)
found = m.objects()
assert len(found) == 29 and found['player21'] == m.pointer(0x1436F3FC0 + 8 * 21) and found['ballcontrol'] and found['linesman2'], found


def run() -> dict[str, bytes]:
    assert (stop := m.frame()) == 'returned', stop
    return {n: m.read(a, len(want[n])) for n, a in at.items()}


def wrong(a, b) -> list[str]: return [n for n in at if differences(n, a[n], b[n])]


first = run()
assert wrong(first, want) == [], wrong(first, want)
assert len(m.done) == 65 and [j.kind for j in m.done[:2]] == ['begin', 'command'] and m.done[-1].kind == 'end', m.done
m.rewind()
assert wrong(run(), want) == [], 'rewinding does not give the captured frame back'
m.rewind()
x = at['player3.body'] + 12
m.write(x, struct.pack('<f', struct.unpack('<f', m.read(x, 4))[0] + 0.01))
moved = wrong(run(), want)
assert moved == ['player3.body'], moved
assert m.action(5).kind == 4, m.action(5)
for player, kind in ((10, 4), (5, 9)):              # the user's player 5 has the ball
    m.rewind()
    m.messages[0] = kick(SHORT_PASS, player, 245, 0.31)
    changed = wrong(run(), want)
    assert m.action(5).kind == kind and 'pad' in changed and (kind == 9) == ('player5.body' in changed), (player, m.action(5), changed)
print('match_frames ok: 1 frame, %d windows; with player 3 moved by 1 cm %s differs' % (len(at), moved[0]))
