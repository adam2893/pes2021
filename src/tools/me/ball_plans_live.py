#!/usr/bin/env python3
"""What all 22 players have in mind of the ball, in a running match of the original and as the port works it out from the frame before: where the ball is played next, who is expected to have
it, which side it counts for, when each player can have it and where he means to meet it. Every frame starts anew from the original's. Research tool (docs/me/slice-c.md).

The first men of both sides (0x1404F0E50) are the original's; how often the port names the same is told.

usage: ball_plans_live.py record <exe> <image>[+<state>] <ucrtbase.img> <output.gz> <frames> [<x>:<y>:<z>:<speed x>:<y>:<z>]
       ball_plans_live.py compare <match_port library> <recording.gz> [lines=<n>] [player=<n>]
With a place and a speed (m, m/s) the ball is sent off there in the second frame. Reads $PES_PRIVATE/gameplay/constant for the tuning values and $PES_DATA for the animation data.
"""
from __future__ import annotations

import collections
import ctypes
import gzip
import math
import os
import pickle
import random
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..', 'oracle')]

UNITS, BOARD, OWN, TOUCHES, RATE = 0x1436F3FC0, 0x140457070, 0x1406D9010, 0x140425010, 0x141E532E0
PLAN = '9f3f'      # as the port keeps it: at, newest, at_run (each x, y, z), then the numbers
RESULT = struct.Struct('<3f10i' + 22 * '9f3if4i3f' + '22i')
CROSS, NOBODY = 19, 255


def record(exe: str, image: str, crt: str, output: str, count: str, ball: str | None = None) -> None:
    from command_check import MatchFrames, into_a_frame
    from way_plan_check import Walks
    m = MatchFrames(exe, image, crt)
    into_a_frame(m)
    k = Walks(m, random.Random(1))   # only to learn where everything is
    registry, data, acts = k.bodies.registry, [k.data(p) for p in range(22)], [k.table(6600, p) for p in range(22)]
    lists, info, squad, minds, stats, path, pitch = k.lists, k.info, k.squad, k.minds, k.stats, k.ball, m.read(m.pointer(registry + 10920), 72)
    touches, second = m.pointer(k.bodies.shared + 224), []
    for n in range(8): second.append(m.call(0x140A3E190, touches, n).rax)
    m = MatchFrames(exe, image, crt)
    whole = lambda at, kind: struct.unpack('<' + kind, m.read(at, struct.calcsize('<' + kind)))
    units = [m.pointer(UNITS + 8 * p) for p in range(22)]
    bodies = [m.pointer(u + 2008) for u in units]
    waits, shot, frames = [0], [], []
    def shoots(_) -> None:   # as in contact_follow.py
        if not shot: return
        at = m.pointer(m.reg('rcx') + 32)
        m.write(at + 100, shot.pop()), m.write(at + 660, bytes([m.read(at + 660, 1)[0] | 1]))
    m.on(TOUCHES, shoots), m.on(BOARD, lambda _: waits.__setitem__(0, m.reg('rcx') + 16))
    m.mu.ctl_flush_tb()
    m.frame()   # to learn where the board's counter is
    own = [m.call(OWN, a + 3136, 4).rax for a in bodies]
    rate = float(m.call(RATE).rax & 0xffffffff)
    m.rewind()
    number = lambda team, his: 11 * team + his if team in (0, 1) and 0 <= his < 11 else NOBODY
    for n in range(int(count)):
        if n == 1 and ball: shot.append(struct.pack('<6f', *map(float, ball.split(':'))))
        if (end := m.frame()) != 'returned': sys.exit('the original stopped: ' + end)
        run = touches + 6408 + 800 * whole(touches + 12812, 'i')[0]
        log = [m.call(0x140A3E190, touches, i).rax for i in range(8)]
        side = [whole(q + 597, 'B')[0] for q in squad]
        times = {p: f for t in (0, 1) for i in range(11) for p, f in [whole(lists + 149568 + 88 * t + 8 * i, 'if')]}
        frame = dict(rate=rate, frame=whole(info + 4504, 'i')[0], phase=whole(info + 4460, 'i')[0], owner=whole(lists + 155676, 'i')[0], holder=whole(lists + 155664, 'i')[0], awaited=whole(lists + 155668, '2i'), run=(whole(run, 'i')[0], *whole(run + 20, '3i')), side=side,
                     touches=[(number(*whole(at + 4, '2i')), whole(at + 16, 'i')[0], whole(at, 'i')[0]) for at in log], receiver=number(*whole(log[0] + 56, '2i')), pass_kind=whole(log[0] + 64, 'i')[0],
                     next=whole(lists + 149548, '3f2i'), loft=m.read(log[0] + 69, 2), before=whole(path + 10592, '3f'), placed=whole(path + 10524, 'i')[0] == 3, same=[whole(d + 1720, 'i')[0] for d in data],
                     level=[0 if m.read(q + 41628, 1)[0] else whole(q + 41620, 'i')[0] for q in squad], jumped=m.read(lists + 149968, 1)[0], waited=m.read(waits[0], 1)[0], first=[whole(q + 120, 'i')[0] for q in squad], reaction=[whole(q + 1700, '11i') for q in squad],
                     hands=m.read(lists + 152056, 8), path=m.read(path, 10608), pitch=pitch, players=[])
        for p in range(22):
            animated, a, mind = m.pointer(bodies[p] + 2568), m.read(bodies[p], 15360), minds[p]
            points = whole(data[p] + 4, 'B')[0]
            target = whole(data[p] + 24 + 12 * (points - 1), '3f') if points else whole(data[p] + 8, '3f')
            kmh = whole(data[p] + 1020 + 16 * whole(data[p] + 264, 'B')[0], 'f')[0] if whole(data[p] + 1012, 'B')[0] else 0.0
            frame['players'].append(dict(
                body=a + m.read(own[p], 1024) + m.read(animated, 1020) + m.read(m.pointer(animated + 240) + 192, 4) + m.read(stats[p], 96) + a[44:284] + bytes(4),
                work=whole(data[p] + 1488, 'i')[0], pace=sum(kmh > v for v in (0.05, 8, 13.5, 22)), target=target, place=whole(data[p] + 1372, '3f'), action=a[2761],
                at=whole(mind + 5140, '3f'), newest=whole(mind + 5128, '3f'), at_run=whole(mind + 5152, '3f'), frames=whole(mind + 5164, '2i')[0], run_frames=whole(mind + 5172, 'i')[0], soon=whole(mind + 5176, 'i')[0],
                how=whole(mind + 5192, 'i')[0], with_opponent=m.read(mind + 5124, 1)[0], fooled=whole(units[p] + 44232, 'i')[0], listed=times.get(p, 249.0), stops=whole(mind + 4796, '3f'),
                plan=whole(mind + 32, 'i')[0], goes_on=whole(mind + 300, 'f')[0], marks=whole(squad[p // 11] + 1368 + 4 * (p % 11), 'i')[0], sent=whole(squad[p // 11] + 41632 + 4 * (p % 11), 'i')[0],
                closes=p in whole(squad[p // 11] + 42312, '4i'), let=m.read(mind + 5204, 4), short=0))
        frames.append(frame)
        print(n, end=' ', flush=True)
    with gzip.open(output, 'wb', 4) as out: pickle.dump(frames, out)
    print('\nframes', len(frames))


def given(now: dict, before: dict) -> list[bytes]:
    facts = struct.pack('<f3i', now['rate'], now['frame'], 0, 11)
    owner = now['owner'] if now['owner'] < 22 else NOBODY
    facts += struct.pack('<4i', owner, *now['touches'][0]) + struct.pack('<2i', now['touches'][1][0], now['run'][1])
    facts += struct.pack('<i', 0 if now['side'][0] else 1 if now['side'][1] else 2) + struct.pack('<2i', now['receiver'], CROSS if now['pass_kind'] in (3, 4) else 0)
    facts += struct.pack('<22i', *now['reaction'][0], *now['reaction'][1]) + struct.pack('<3i', now['hands'][4] != 0, now['hands'][5] != 0, now['touches'][0][2] == 3 and now['pass_kind'] in (3, 4))
    facts += struct.pack('<3f9i', *before['next'], before['jumped'], before['waited'], 255, 255, 255, *now['first'])
    men = b''
    for he, then in zip(now['players'], before['players']):
        men += he['body'] + struct.pack('<2i3f3f', he['work'], he['pace'], *he['target'], *he['stops']) + struct.pack('<6f3if3f', *he['at'], *he['at_run'], he['soon'], he['how'], he['fooled'], then['listed'], *he['newest'])
    log = now['touches']
    kind = log[0][2]
    loft = 0 if kind == 2 and now['loft'][0] else 1 if kind == 3 and now['loft'][1] else 2
    facts += struct.pack('<18i', *(v for t in log[2:] for v in t)) + struct.pack('<2i', log[1][1], log[1][2]) + struct.pack('<i3fi2i', loft, *now['before'], now['placed'], *now['level']) + struct.pack('<22i', *now['same'])
    return [facts, now['path'], now['pitch'], men]


def compare(library: str, recording: str, *choices: str) -> int:
    from contact_follow import TACKLE
    from move_check import CONSTANTS
    choice = dict(c.split('=') for c in choices)
    frames = pickle.load(gzip.open(recording, 'rb'))
    class Block(ctypes.Structure): _fields_ = [('data', ctypes.c_void_p), ('size', ctypes.c_size_t)]
    lib = ctypes.CDLL(os.path.abspath(library))
    lib.match_port_call.restype = ctypes.c_char_p
    lines, only = int(choice.get('lines', 20)), int(choice.get('player', -1))
    tally, off, late = collections.Counter(), [], []
    for before, now, after in zip(frames, frames[1:], frames[2:]):
        if now['phase'] != 1: continue
        memory = [ctypes.create_string_buffer(x, len(x)) for x in (*given(now, before), CONSTANTS, TACKLE, bytes(RESULT.size))]
        if wrong := lib.match_port_call(b'look_ahead', (Block * len(memory))(*(Block(ctypes.addressof(p), len(p)) for p in memory)), len(memory)): sys.exit(wrong.decode())
        x, y, z, player, expected, jumped, waited, holder, awaited_0, awaited_1, first_0, first_1, side, *rest = RESULT.unpack(memory[-1])
        there = math.hypot(x - now['next'][0], z - now['next'][2])
        tally['frames'] += 1
        for name, same in (('next place', there < 0.01), ('next player', player == now['next'][3]), ('expected', expected == now['next'][4]), ('jumped', bool(jumped) == bool(now['jumped'])), ('counter', waited == now['waited']), ('holder', holder == now['holder']), *([('awaited', now['awaited'] == (awaited_0, awaited_1))] if 'awaited' in now else []), ('first men', [first_0, first_1] == after['first']),
                           ('side', side == (0 if after['side'][0] else 1 if after['side'][1] else 2))):
            tally[name] += same
            if not same and lines > 0 and only < 0:
                lines -= 1; print(now['frame'], name, 'original', now['next'], now['jumped'], now['waited'], after['side'], after['first'], 'port', (first_0, first_1), (round(x, 2), round(z, 2), player, expected, jumped, waited, side))
        slow, was_slow = (sum(x['reaction'], ()) for x in (after, now))
        tally['reaction'] += sum(a == b for a, b in zip(rest[-22:], slow)); tally['reactions set'] += sum(a > b for a, b in zip(slow, was_slow))
        if rest[-22:] != list(slow) and lines > 0 and only < 0:
            lines -= 1; print(now['frame'], 'reaction', now['touches'][:2], 'owner', now['owner'], {p: (was_slow[p], b, a) for p, (a, b) in enumerate(zip(rest[-22:], slow)) if a != b})
        for p in range(22):
            at, newest, at_run = (rest[20 * p + 3 * i:20 * p + 3 * i + 3] for i in range(3))
            frames_, run_frames, soon, listed, how, with_opponent, fooled, known = rest[20 * p + 9:20 * p + 17]
            he, was = after['players'][p], now['players'][p]
            looked = he['newest'] != was['newest'] or he['frames'] != was['frames'] or he['soon'] != was['soon']
            ours = tuple(newest) != was['newest'] or soon != was['soon']
            tally['listed'] += abs(listed - now['players'][p]['listed']) < 0.01
            tally['looks'] += looked; tally['both look or not'] += looked == ours
            if not looked and not ours: continue
            metres = math.hypot(at[0] - he['at'][0], at[2] - he['at'][2]); off.append(metres), late.append(abs(soon - he['soon']))
            tally['place'] += metres < 0.01; tally['soon'] += soon == he['soon']; tally['run'] += math.hypot(at_run[0] - he['at_run'][0], at_run[2] - he['at_run'][2]) < 0.01; tally['how'] += how == he['how']
            tally['seen'] += 1
            if (metres >= 0.01 or soon != he['soon'] or how != he['how']) and lines > 0 and only in (-1, p):
                lines -= 1
                print(now['frame'], 'player', p, 'action', was['action'], 'work', was['work'], 'plan', was['plan'], 'goes on', round(was['goes_on'], 1), 'original', [round(v, 2) for v in he['at']], he['frames'], he['soon'], he['how'],
                      'port', [round(v, 2) for v in at], frames_, soon, how, 'was', was['soon'])
    off.sort(), late.sort()
    print(dict(tally))
    if off: print('place off: median %.2f m, 90 %% %.2f m; time off: median %d, 90 %% %d frames' % (off[len(off) // 2], off[int(len(off) * 0.9)], late[len(late) // 2], late[int(len(late) * 0.9)]))
    return 0


if __name__ == '__main__':
    sys.exit({'record': record, 'compare': compare}[sys.argv[1]](*sys.argv[2:]))
