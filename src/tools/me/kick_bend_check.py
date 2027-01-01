#!/usr/bin/env python3
"""To which side a kick goes round the opponents (kick_bend.h), against the original's function (0x1406D9A90), with made-up pitches inside a frame of a match. Research tool.

usage: kick_bend_check.py <library> <exe> <image> <ucrtbase.img> <count> <seed>
"""
from __future__ import annotations

import collections
import math
import random
import struct
import sys
import types

from command_check import MatchFrames, into_a_frame
from dribble_check import load_port
from kick_check import call_port
from port_check import ACTION, ACTION_B, BEARINGS, FRAME_RATE, LINEUP, LIVE, PLAYER_DATA, PLAYERS, REGISTRY, SITUATION, direction_between, made_up_pitch, pitch_block, situation_of

BEND, KEEPER, ATTACKS, ROSTER = 0x1406D9A90, 0x140A62690, 0x1406E7A60, (0x140A3AF90, 0x141B59E20)
# the rules in their order; the last one entered has decided, or none of them
RULES = {0x1406DDBF0: 'backspin', 0x1406DA680: 'changes sides', 0x1406DA470: 'into the run', 0x1406DA790: 'from the wing', 0x1406DAB80: 'past a man', 0x1406DA580: 'behind the line',
         0x1406DA950: 'down the line', 0x1406DAFA0: 'low cross', 0x140A6CF70: 'the general rule'}
LAST, GENERAL = 0x1406DAFA0, 0x140A6CF70
WEIGHTED = 13
PASS, THROUGH, THROUGH_AIR, LOFTED, HIGH, LOW_CROSS, SHOT = 1, 3, 4, 5, 6, 7, 9


def main(library: str, exe: str, image: str, crt: str, count: str, seed: str) -> int:
    m, r, port = MatchFrames(exe, image, crt), random.Random(int(seed)), load_port(library)
    into_a_frame(m)
    world, u, pick = types.SimpleNamespace(m=m), r.uniform, r.choice
    put = lambda at, form, *v: m.write(at, struct.pack('<' + form, *v))
    get = lambda at, form: struct.unpack('<' + form, m.read(at, struct.calcsize('<' + form)))
    registry = m.pointer(REGISTRY)
    path, measures, info = m.pointer(registry + 64), m.pointer(registry + 10920), m.pointer(registry + 624)
    half, = get(measures + 4, 'f')
    aim = m.synthetic('aim', 64)
    m.define(aim, bytes(64), 'aim', 'made up here')
    moved = lambda at, way, far: (at[0] + far * math.sin(math.radians(way)), 0.0, at[2] + far * math.cos(math.radians(way)))
    entered: list[int] = []
    for at in RULES: m.on(at, lambda e, at=at: entered.append(at))
    m.mu.ctl_flush_tb()
    m.checkpoint()
    seen, wrong, left = collections.Counter(), [], collections.Counter()
    for n in range(int(count)):
        m.rewind()
        p, side = r.randrange(22), pick((-1, 1))
        own = p // 11
        ball = side * u(-45, 40), 0.11, pick((u(-33, 33), pick((-1, 1)) * u(25, 33.5)))
        a, lists = m.pointer(m.pointer(PLAYERS + 8 * p) + ACTION), situation_of(m, p)
        passes = made_up_pitch(world, r, p, side, ball)
        data = [m.pointer(registry + PLAYER_DATA + 40 * q) for q in range(22)]
        places = [get(d + 1372, '3f') for d in data]
        # The aim: near a receiver, or as far as most of the rules want it, at an angle they ask for, and in the run of a receiver.
        q, to = pick(passes)
        attack = 90.0 if side > 0 else 270.0
        if r.random() < 0.8:
            far, off = pick((u(21, 48), u(21, 36))), pick((-1, 1)) * pick((u(0, 20), u(18, 72), u(53, 92)))
            to = moved(ball, attack + off, far)
            to = max(-54, min(54, to[0])), 0.0, max(-35, min(35, to[2]))
            places[q] = moved(to, attack + r.gauss(0, pick((6, 25))), -pick((u(0.5, 4), u(1, 20))))
            for x in r.sample([x for x in range(22) if x // 11 != own], pick((0, 1, 2))):      # somebody beside the way, or close to the receiver
                places[x] = pick((moved(ball, direction_between(ball, to) + r.gauss(0, 12), u(0.25, 0.9) * math.dist(ball, to)), moved(places[q], u(0, 360), u(0.5, 8))))
            put(data[q] + 1396, '3f', *moved((0, 0, 0), pick((attack, direction_between(places[q], to))) + r.gauss(0, 30), u(0, 0.13)))
        if r.random() < 0.6: put(info + 5960, '22B', *[1] * 22)
        along, aside = direction_between(ball, to), 0 if to[2] > ball[2] else 180
        body = pick((get(data[p] + 1364, 'f')[0], attack + r.gauss(0, 35), attack + r.gauss(0, 35), along + r.gauss(0, 40), aside + r.gauss(0, 35))) % 360
        put(data[p] + 1364, 'f', body), put(a + 8, '3f', *places[p]), put(a + 32, 'f', pick((body, body, body, u(0, 360))))
        put(a + 20, '3f', *(x - v for x, v in zip(places[p], get(data[p] + 1396, '3f'))))
        for x in range(22):
            put(data[x] + 1372, '3f', *places[x])
            order = [sorted((y for y in range(11 * t, 11 * t + 11) if y != x), key=lambda y: math.dist(places[x], places[y])) for t in (0, 1)]
            row = b''.join(b''.join(struct.pack('<if', y, sum((v - w) ** 2 for v, w in zip(places[x], places[y]))) for y in ys) + struct.pack('<if', 255, 0) * (11 - len(ys)) for ys in order)
            m.write(lists + SITUATION + 200 * x, row), m.write(lists + SITUATION + 200 * x + 178, bytes(order[y // 11].index(y) if y != x else 10 for y in range(22)))
            put(lists + BEARINGS + 88 * x, '22f', *(direction_between(places[x], places[y]) if y != x else 0.0 for y in range(22)))
        put(path + 136, '3f', *ball), put(path + 176, '3f', *(x + pick((0, r.gauss(0, 0.2))) for x in ball))
        ranked = [sorted(range(11 * t, 11 * t + 11), key=lambda x: math.dist(places[x], (ball[0], 0, ball[2]))) for t in (0, 1)]
        for t in (0, 1):
            for rank, x in enumerate(ranked[t]):
                put(lists + 149260 + 88 * t + 8 * rank, 'if', x, (places[x][0] - ball[0]) ** 2 + (places[x][2] - ball[2]) ** 2), put(lists + 149438 + x, 'B', rank)
            line, = get(lists + 56 + 20 * t + 8, 'f')
            put(lists + 56 + 20 * t + 12, 'f', line + (side if t == own else -side) * -u(0, 0.6))
        for at, goal in ((141948, -1), (142436, 1)): put(lists + at, '22f', *(direction_between((goal * 52.5, 0, 0), x) for x in places))
        weighted = r.random() < 0.5
        live = m.pointer(registry + ACTION_B + 40 * p) + LIVE + 64
        put(live, 'I', get(live, 'I')[0] & ~(1 << WEIGHTED) | weighted << WEIGHTED)
        base = m.call(ROSTER[1], m.call(ROSTER[0], m.pointer(registry + LINEUP + 40 * own), p).rax).rax + 72
        put(base, 'I', get(base, 'I')[0] & ~(1 << WEIGHTED) | weighted << WEIGHTED)
        wish = pick((PASS, 2, THROUGH, THROUGH, THROUGH, THROUGH_AIR, THROUGH_AIR, LOFTED, HIGH, LOW_CROSS, SHOT))
        cross = pick((0, 0, 1, 2)) if wish in (LOFTED, HIGH, LOW_CROSS) else 0
        receiver = pick((q, q, q, q, q, q, 255))
        put(aim, '3f', *to)
        keeper = m.call(KEEPER, m.pointer(a + 2744 + 0x3008), 1 - own).rax & 0xffffffff
        m.call(ATTACKS, a)
        attacks = struct.unpack('<f', struct.pack('<I', m.mu.reg_read(XMM0) & 0xffffffff))[0]
        m.call(m.pointer(m.pointer(a + 2752) + 32), a + 2752, 1)
        kmh = m.mu.reg_read(XMM0) & 0xffffffff
        packed = [pitch_block(m, lists).data, m.read(FRAME_RATE, 4), m.read(path + 136, 12),
                  struct.pack('<4i', p, receiver, cross, wish) + m.read(a + 8, 12) + m.read(a + 32, 4) + struct.pack('<Ifii', kmh, attacks, weighted, keeper) + m.read(path + 176, 12) +
                  m.read(lists + 68, 4) + m.read(lists + 88, 4) + b''.join(m.read(lists + 149260 + 88 * (x // 11) + 8 * ranked[x // 11].index(x) + 4, 4) for x in range(22)) +
                  m.read(lists + (142436 if attacks > 0 else 141948), 88), m.read(aim, 12), bytes(4), m.read(measures, 72)]
        entered.clear()
        run = m.call(BEND, a, aim, wish, cross != 0, receiver, cross == 2)
        if not run.ok:
            left[run.stop[:80]] += 1
            continue
        last = max(entered.index(at) for at in list(RULES)[:-1] if at in entered)
        rule, theirs = RULES[GENERAL if entered[last] == LAST and not (cross == 2 and wish == LOFTED) else entered[last]], run.rax & 0xffffffff
        error, done = call_port(port, b'kick_bend', packed)
        if error: raise RuntimeError(error)
        mine, = struct.unpack('<i', done[5])
        seen[rule, theirs] += 1
        if mine != theirs: wrong.append((n, rule, wish, theirs, mine))
    for (rule, answer), times in sorted(seen.items(), key=lambda e: (list(RULES.values()).index(e[0][0]), e[0][1])): print('  %-17s %d: %d' % (rule, answer, times))
    for x in wrong[:12]: print('  case %d, %s, wish %d: original %d, port %d' % x)
    for why, times in left.most_common(4): print('  not compared', times, why)
    print('kick_bend: %d cases, %d different' % (sum(seen.values()), len(wrong)))
    return bool(wrong or not seen)


from unicorn.x86_const import UC_X86_REG_XMM0 as XMM0  # noqa: E402

if __name__ == '__main__':
    if len(sys.argv) != 7: sys.exit(__doc__)
    sys.exit(main(*sys.argv[1:]))
