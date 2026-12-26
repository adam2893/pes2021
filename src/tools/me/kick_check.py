#!/usr/bin/env python3
"""The port of the rules by which a player chooses the movement he kicks with, against the original's, with made-up situations inside a frame of a match.
Research tool.

The first controller steers the ball owner of the image for some frames and then asks for a kick. The match stops where the original starts to look at the
kick (0x140833CD0). From there every case changes his movement, the ball's path, the kick that is asked for, abilities and opponents, and runs the
original's function and the port.

usage: kick_check.py <library> <exe> <image> <ucrtbase.img> <player> <cases> [seed] [cases to print, comma separated] [store=<file>]
"""
from __future__ import annotations

import collections
import ctypes
import math
import struct
import sys

from move_check import CONSTANTS, GENERATOR, INFO, PATH, PLAYERS, REGISTRY, CBlock, Case, Makers, get
from dribble_check import Situations, load_port
from match_frames import MatchFrames
from port_check import LOFT_SECTION, PASS_SECTION, SHOT_SECTION, write_calls

LOOK, WAY_ROUND, KEEPER = 0x140833CD0, 0x1406D9A90, 0x140A62690
ENTRY, ENTRIES, OBJECT, ORDER, COMMAND, PITCH = 116, 24, 15360, 4096, 336, 72
KICK_CLIPS = (1863, 1870, 1874, 1898, 1910, 1956, 1975, 1983, 2000, 2138, 2147, 2153)
# what the original keeps of the situation: offset, type, name
SEEN = ((0, 'i', 'action'), (4, 'i', 'wish'), (8, 'f', 'look turn'), (12, 'f', 'power'), (16, 'B', 'may begin'), (17, 'B', 'cross'), (18, 'B', 'as aimed'), (19, 'B', 'chip'), (20, 'f', 'shot km/h'),
        (24, 'f', 'length'), (28, 'i', 'bend'), (32, 'i', 'receiver'), (36, 'f', 'asked speed'), (40, 'B', 'low cross'), (41, 'B', 'backspin'), (42, 'B', 'clears'), (44, 'i', 'style'), (48, 'f', 'km/h'),
        (52, 'f', 'step x'), (56, 'f', 'step y'), (60, 'f', 'step z'), (64, 'i', 'foot'), (68, 'B', 'right-footed'), (69, 'b', 'attacks'), (76, 'B', 'pushed'), (80, 'f', 'push side'), (84, 'B', 'weak foot'),
        (85, 'B', 'flicks'), (86, 'B', 'opponent close'), (87, 'B', 'ignores opponents'), (88, 'B', 'dives'), (89, 'B', 'exact frame'), (90, 'B', 'owner'), (91, 'B', 'head low'), (92, 'B', 'past'), (93, 'B', 'runs up'),
        (94, 'B', 'way free'), (96, 'f', 'run-up facing'), (100, 'f', 'aim x'), (104, 'f', 'aim y'), (108, 'f', 'aim z'), (112, 'f', 'distance'), (116, 'f', 'direction'), (120, 'f', 'turn'), (124, 'f', 'ball km/h'),
        (128, 'f', 'ball km/h level'), (132, 'f', 'ball km/h at touch'), (136, 'f', 'ball km/h against him'), (140, 'f', 'ball way'), (144, 'f', 'ball way side'), (148, 'B', 'ball moves'), (149, 'B', 'ball to own goal'),
        (152, 'f', 'ball x'), (156, 'f', 'ball y'), (160, 'f', 'ball z'), (164, 'f', 'ball side x'), (168, 'f', 'ball side y'), (172, 'f', 'ball side z'), (176, 'f', 'to ball'), (180, 'f', 'to ball side'),
        (184, 'B', 'ball passes'), (188, 'i', 'opponent'), (192, 'f', 'opponent x'), (196, 'f', 'opponent y'), (200, 'f', 'opponent z'), (204, 'f', 'opponent side x'), (208, 'f', 'opponent side y'),
        (212, 'f', 'opponent side z'), (216, 'f', 'opponent step x'), (220, 'f', 'opponent step y'), (224, 'f', 'opponent step z'), (228, 'f', 'opponent distance'), (232, 'f', 'opponent way'), (236, 'f', 'opponent turn'),
        (240, 'f', 'opponent then x'), (244, 'f', 'opponent then y'), (248, 'f', 'opponent then z'), (252, 'f', 'opponent to ball'), (256, 'f', 'opponent facing'), (260, 'i', 'others touch in'), (264, 'B', 'squeezed'),
        (268, 'i', 'first frame'))
SITUATION = 280


class KickCase(Case):
    def __init__(self, m: MatchFrames, action: int) -> None:
        super().__init__(m)
        self.a, self.anim = action, m.pointer(action + 2568)

    def more_facts(self, i: int, order: 'Kick', touch_in: int) -> bytes:
        m, a = self.m, self.a
        abilities, contact = self.abilities(i), self.player_data(i) + 1552
        state = m.pointer(a + INFO + 0x3008)
        keeper = self.call(KEEPER, state, 1 if i < 11 else 0)[0] & 0xffffffff
        away = -1.0
        if keeper < 22:
            row = m.pointer(state + 24) + 142924 + 200 * i
            away = get(struct.pack('<f', math.sqrt(self.f(row + 8 * (self.b(row + 178 + keeper) + (11 if keeper > 10 else 0)) + 4))), 0, 'f')
        cursors = [m.read(m.pointer(self.registry + 384) + ENTRY * n, ENTRY) for n in range(ENTRIES)]
        cursor = next((x for x in cursors if get(x, 32, 'i') == i), None)
        out = struct.pack('<2i3f2i', order.action, order.aim_kind, *order.look_at, order.ignores, order.dives)
        out += struct.pack('<10i', *(self.b(abilities + n) for n in (26, 27, 28, 29, 33, 38, 40, 42, 52, 53))) + m.read(abilities + 64, 8)
        out += struct.pack('<iifi', cursor is not None and cursor[13] == 0, cursor[107] if cursor else 3, away, touch_in)
        pushed = self.b(contact + 81) != 0 and 0 <= self.i(contact) < 22 and self.f(contact + 44) > get(struct.pack('<f', 0.16), 0, 'f')
        out += struct.pack('<i', pushed) + self.vector(contact + 4)
        out += struct.pack('<ii', order.bend, self.b(a + 2808))
        glides = self.call(0x141EB3320, a + 1064)[0] & 0xff
        out += struct.pack('<i3f', glides, *((self.f(a + 1112), 0.0, self.f(a + 1116)) if self.f(a + 1136) > get(struct.pack('<f', 0.1), 0, 'f') else (0.0, 0.0, 0.0)))
        return out + struct.pack('<iffii', self.b(a + 9308) == 16, order.run_up_facing, order.power_before, order.first_frame, self.b(m.pointer(self.registry + 624) + 4927) != 0)


class Kick:
    """What the action asks for (the arguments of the original's function)."""
    action = aim_kind = ignores = dives = bend = first_frame = 0
    look_at = (0.0, 0.0, 0.0)
    run_up_facing = power_before = 0.0
    command = b''


class Kicks(Situations):
    def __init__(self, c: KickCase, seed: int, command: bytes) -> None:
        Makers.__init__(self, c, seed)
        self.a, self.given = c.a, command

    def state(self) -> None:
        """What he is doing: seldom a kick already, then with a time in it."""
        c, r, a = self.c, self.r, self.a
        self.kicking = r.random() < 0.25
        now = self.some(8, 9, 10) if self.kicking else self.some(4, 4, 4, 2, 2, 3, 5, 7, 72)
        self.put(a + 2761, 'B', now)
        self.put(a + 2808, 'B', r.randrange(0, 12))
        self.put(a + 9308, 'B', self.some(16, 0, 18, 19) if self.kicking else self.some(0, 3, 4))
        self.put(a + 2784, 'h', self.some(*KICK_CLIPS) if self.kicking else self.some(3077, 3011, 930))
        speed = self.some(1.0, r.uniform(0.9, 1.2))
        c.seconds = get(struct.pack('<f', r.randrange(0, 40) / c.rate * speed), 0, 'f')
        self.put(a + 852, 'h', c.i(a + 2784) & 0x7fff)
        self.put(a + 860, 'f', c.seconds)
        self.put(a + 9320, 'f', speed)
        self.put(a + 1072, 'i', self.some(0, 0, 2))
        self.put(a + 1112, 'ff', r.uniform(-0.03, 0.03), r.uniform(-0.03, 0.03))
        self.put(a + 1136, 'f', r.uniform(0.0, 0.75))
        self.put(a + GENERATOR, 'I', r.randrange(2**31))

    def flight(self) -> None:
        """The ball: rolling like in the dribbling cases, or flying towards him, past him or away."""
        c, r = self.c, self.r
        if r.random() < 0.4: return self.ball()
        frames, kmh = r.randrange(5, 45), self.some(r.uniform(5, 30), r.uniform(20, 70), r.uniform(50, 110))
        way = math.radians(r.uniform(0, 360))
        step, rise = kmh / 3.6 / c.rate, self.some(0.0, r.uniform(-6, 9)) / c.rate
        meets = [self.place[0] + r.gauss(0, 0.6), self.some(0.11, 0.11, r.uniform(0.2, 2.6)), self.place[2] + r.gauss(0, 0.6)]
        at = [meets[0] - frames * step * math.sin(way), max(0.1085, meets[1] - frames * rise + 4.9 * (frames / c.rate) ** 2), meets[2] - frames * step * math.cos(way)]
        flies = meets[1] > 0.12 or rise != 0.0
        if not flies: at[1], rise = 0.1085, 0.0
        self.put(c.path + 10564, 'f', math.degrees(way) % 360.0)
        self.put(c.path + 10568, '3f', step * math.sin(way) * c.rate, rise * c.rate, step * math.cos(way) * c.rate)
        data = bytearray(c.m.read(c.path + 136, 40 * 250))
        for i in range(250):
            struct.pack_into('<3f', data, 40 * i, *at)
            at = [at[0] + step * math.sin(way), at[1] + rise, at[2] + step * math.cos(way)]
            if flies: rise -= 9.8 / c.rate / c.rate
            if at[1] < 0.1085: at[1], rise = 0.1085, abs(rise) * 0.6
        c.m.write(c.path + 136, bytes(data))

    def near_goal(self) -> None:
        """Every third player stands in one of the penalty areas."""
        c, r = self.c, self.r
        if r.random() > 0.35: return
        x, z = self.some(-1, 1) * r.uniform(36, 51), r.uniform(-22, 22)
        moved = x - self.place[0], z - self.place[2]
        for at in (8, 20): self.put(self.a + at, 'f', c.f(self.a + at) + moved[0]), self.put(self.a + at + 8, 'f', c.f(self.a + at + 8) + moved[1])
        self.place = x, 0.0, z

    def places(self, i: int) -> None:
        """The opponents where the list of the match says they are, some of them close; somebody may push him."""
        c, r = self.c, self.r
        w24 = c.m.pointer(c.m.pointer(self.a + INFO + 0x3008) + 24)
        lists, ways = w24 + 142924 + 200 * i + (0 if i > 10 else 88), w24 + 141524 + 5800 + 88 * i
        for n in range(11):
            other, square = struct.unpack('<if', c.m.read(lists + 8 * n, 8))
            way, far = math.radians(c.f(ways + 4 * other)), math.sqrt(square)
            data = c.player_data(other)
            self.put(data + 1372, '3f', self.place[0] + far * math.sin(way), 0.0, self.place[2] + far * math.cos(way))
            self.put(data + 1364, 'f', r.uniform(0, 360))
            pace, heads = self.some(0.0, r.uniform(0, 8)) / c.rate, r.uniform(0, 2 * math.pi)
            self.put(data + 1396, '3f', pace * math.sin(heads), 0.0, pace * math.cos(heads))
            c.moves[other] = c.moving(other)
        self.put(w24 + 149460 + 4 * i, 'f', c.f(c.call(0x140474C40, c.path + 136, c.scratch + 4096, self.a + 8)[0]))      # the match's own table: from the ball to him
        self.put(c.m.pointer(c.registry + 624) + 4927, 'B', r.random() < 0.1)
        contact = c.player_data(i) + 1552
        self.put(contact, 'i', self.some(255, r.randrange(22)))
        self.put(contact + 4, '3f', self.place[0] + r.uniform(-1, 1), 0.0, self.place[2] + r.uniform(-1, 1))
        self.put(contact + 44, 'f', r.uniform(0, 0.5))
        self.put(contact + 81, 'B', r.randrange(2))
        abilities = c.abilities(i)
        for at in (26, 27, 28, 29, 33, 40, 42): self.put(abilities + at, 'B', r.randrange(40, 100))
        self.put(abilities + 64, 'Q', r.getrandbits(47))
        cursor = c.m.pointer(c.registry + 384)
        self.put(cursor + 107, 'B', r.randrange(4))
        for t in (0, 1): self.put(c.m.pointer(c.registry + 40 * 0xA1 + 40 * t) + 596, 'b', 1 if (t == 0) == (r.random() < 0.5) else -1) if t == 0 else self.put(
            c.m.pointer(c.registry + 40 * 0xA1 + 40) + 596, 'b', -get(c.m.read(c.m.pointer(c.registry + 40 * 0xA1) + 596, 1), 0, 'b'))

    def kick(self) -> Kick:
        c, r, k = self.c, self.r, Kick()
        k.action = self.some(8, 9, 9, 10, 10)
        k.aim_kind = self.some(*{8: (0, 0, 19, 21, 97), 9: (0, 0, 24, 27), 10: (0, 0, 93)}[k.action])
        way = math.radians(self.angle(self.facing, self.some(10, 60, 180)))
        far = self.some(r.uniform(3, 15), r.uniform(8, 35), r.uniform(25, 60))
        command = bytearray(self.given)
        put = lambda at, kind, *v: struct.pack_into('<' + kind, command, at, *v)
        put(0, 'f', self.some(r.uniform(0, 360), math.degrees(way) % 360.0, r.uniform(-20, 0)))
        put(4, 'ff', r.uniform(-1, 1), self.some(r.uniform(0, 1), r.randrange(128) / 127))
        put(20, 'i', self.some(255, r.randrange(22)))
        put(28, 'i', self.some(0, 5, 0, 1, 2, 3))
        put(40, 'f', self.some(0.0, r.uniform(5, 30)))
        put(44, '3f', self.place[0] + far * math.sin(way), self.some(0.0, 0.0, -1.0, r.uniform(0, 2.4)), self.place[2] + far * math.cos(way))
        put(92, 'BB', r.random() < 0.2, r.random() < 0.2)
        put(180, 'f', r.uniform(5, 35))
        put(204, 'B', r.randrange(2))
        put(329, 'BB', self.some(0, 1, 3), self.some(0, 0, 1, 2))
        put(332, 'B', self.some(0, 0, 0, 1, 0x20, 0x10, 0x10, 0x11, r.randrange(64)))
        k.command = bytes(command)
        look = math.radians(self.angle(self.facing, 180))
        k.look_at = tuple(get(struct.pack('<f', x), 0, 'f') for x in (self.place[0] + 9 * math.sin(look), 0.0, self.place[2] + 9 * math.cos(look)))
        k.ignores, k.dives = r.random() < 0.2, r.random() < 0.2
        k.first_frame = c.i(c.info + 4504) - r.randrange(20)
        k.run_up_facing = get(struct.pack('<f', r.uniform(0, 360)), 0, 'f')
        k.power_before = get(command, 8, 'f') if r.random() < 0.5 else 0.0
        return k


def stop_at_kick(m: MatchFrames, player: int) -> tuple[int, bytes]:
    """Dribbles some frames, asks for a pass and stops where the original looks at it first: the action object, the command."""
    action, found = m.pointer(m.pointer(PLAYERS + 8 * player) + 2008), []
    take = lambda at, kind: struct.unpack('<' + kind, m.read(at, struct.calcsize('<' + kind)))

    def cursor(e) -> None:
        first = m.pointer(m.pointer(REGISTRY) + 384)
        mine = next(i for i in range(ENTRIES) if take(first + ENTRY * i + 13, 'B')[0] == 0 and take(first + ENTRY * i + 32, 'I')[0] <= 21)
        if take(first + ENTRY * mine + 32, 'I')[0] != player: m.write(first + ENTRY * mine + 32, struct.pack('<I', player))

    def look(e) -> None:
        if found or m.reg('rdx') != action: return
        found.append(m.read(m.pointer(m.reg('r8') + 8), COMMAND))
        m.mu.emu_stop()

    m.on(0x1404294C0, cursor)
    m.on(LOOK, look)
    m.mu.ctl_flush_tb()
    for n in range(24):
        m.messages[0] = struct.pack('<4BI', 0x46, 0, 0, 0, 90 | 90 << 9) if n < 8 else struct.pack('<4BHBBIBB', 0x52, 0, 0, 0, 90, 0, 60, 0, 255, player)
        m.frame()
        if found: return action, found[0]
    raise RuntimeError('the player did not kick')


def call_port(port, name: bytes, blocks: list[bytes]) -> tuple[str, list[bytes]]:
    buffers = [ctypes.create_string_buffer(b, len(b)) for b in blocks]
    error = port(name, (CBlock * len(blocks))(*(CBlock(ctypes.cast(b, ctypes.c_char_p), len(b)) for b in buffers)), ctypes.c_size_t(len(blocks)))
    return (error or b'').decode(), [b.raw for b in buffers]


class Bench:
    """The image at the moment of a kick, and one made-up situation after the other for the original's function."""

    def __init__(self, exe: str, image: str, crt: str, player: int, seed: int) -> None:
        self.m, self.i = MatchFrames(exe, image, crt), player
        self.action, command = stop_at_kick(self.m, player)
        self.c = KickCase(self.m, self.action)
        self.m.define(self.c.scratch, bytes(8192), 'movement', 'results of the readers')
        self.asked = self.m.synthetic('kick', 2048)
        self.m.define(self.asked, bytes(2048), 'kick', 'made up here')
        self.seen, self.make = self.asked + 512, Kicks(self.c, seed, command)
        self.pitch = self.m.read(self.m.pointer(self.c.registry + 10920), PITCH)

    def begin(self) -> None:
        self.m.checkpoint()
        self.moves = list(self.c.moves)

    def situation(self, more=lambda: None) -> tuple[Kick, bytes, bytes, object]:
        """What is asked for, the action object before, the facts, and how the original's function ended."""
        m, c, make, i = self.m, self.c, self.make, self.i
        m.rewind()
        make.before.clear()
        c.moves = list(self.moves)
        make.movement(), make.near_goal(), make.state(), make.flight(), make.surroundings(i), make.others(i), make.places(i)
        more()
        c.made['elapsed'] = int(c.rate * c.seconds + 0.5)
        m.write(self.action + 14200, struct.pack('<i', -1))
        m.call(0x1406F99F0, self.action)
        k = make.kick()
        m.write(self.asked + 64, k.command)
        m.write(self.asked, struct.pack('<iiQ3fi', k.action, 0, self.asked + 64, *k.look_at, k.aim_kind))
        m.write(self.asked + 1000, struct.pack('<f', k.run_up_facing))
        given, facts = m.read(self.action, OBJECT), c.facts(i, c.neighbours())
        power = struct.unpack('<I', struct.pack('<f', k.power_before))[0]
        return k, given, facts, m.call(LOOK, self.seen, self.action, self.asked, k.ignores, k.dives, k.first_frame, power, self.asked + 1000, max_insns=5_000_000)

    def blocks(self, k: Kick, given: bytes, facts: bytes, theirs: bytes) -> list[bytes]:
        k.bend = get(theirs, 28, 'i')                                   # this and the next kick of the others are taken from outside (kick_situation.h)
        more = self.c.more_facts(self.i, k, get(theirs, 260, 'i'))
        return [given, bytes(ORDER), facts, self.m.read(self.c.path, PATH), given[GENERATOR:GENERATOR + 4], bytes(SITUATION), CONSTANTS, k.command, PASS_SECTION, LOFT_SECTION, SHOT_SECTION, more, self.pitch]


def main() -> None:
    library, exe, image, crt, player, cases = sys.argv[1:7]
    seed = int(sys.argv[7]) if len(sys.argv) > 7 else 1
    shown = {int(x) for x in sys.argv[8].split(',')} if len(sys.argv) > 8 and '=' not in sys.argv[8] and sys.argv[8] != '-' else set()
    store = next((x[6:] for x in sys.argv if x.startswith('store=')), '')
    port, bench = load_port(library), Bench(exe, image, crt, int(player), seed)
    m, c = bench.m, bench.c
    bench.begin()
    good, wrong, left, examples, stored = 0, collections.Counter(), collections.Counter(), {}, []
    for n in range(int(cases)):
        k, given, facts, r = bench.situation()
        if not r.ok:
            left[r.stop[:80]] += 1
            continue
        theirs, random_after = m.read(bench.seen, SITUATION), m.read(bench.action + GENERATOR, 4)
        blocks = bench.blocks(k, given, facts, theirs)
        error, after = call_port(port, b'kick_situation', blocks)
        if error:
            left[error] += 1
            continue
        differs = {name: (x, y) for at, kind, name in SEEN if (x := get(theirs, at, kind)) != (y := get(after[5], at, kind))}
        if random_after != after[4]: differs['random numbers'] = random_after.hex(), after[4].hex()
        if differs:
            for name in differs: wrong[name] += 1
            wrong['cases'] += 1
            examples.setdefault(' '.join(sorted(differs))[:80], (n, differs))
        else:
            good += 1
            if store: stored.append(list(zip(blocks, after)))
        if n in shown:
            print('case', n, {name: get(theirs, at, kind) for at, kind, name in SEEN})
            print('asked', {at: get(k.command, at, kind) for at, kind in ((0, 'f'), (8, 'f'), (20, 'i'), (28, 'i'), (48, 'f'), (329, 'B'), (330, 'B'), (332, 'B'))}, 'aim', k.aim_kind, 'does', given[2761], given[9308], get(given, 2784, 'h'), c.seconds)
            for name, pair in differs.items(): print('   ', name, *pair)
    print('%d cases: %d equal, %d different, %d not compared' % (int(cases), good, wrong.pop('cases', 0), sum(left.values())), dict(wrong.most_common(30)))
    for why, count in left.most_common(5): print('   not compared', count, why)
    for n, differs in sorted(examples.values(), key=lambda e: e[0])[:12]: print('   case', n, {k: v for k, v in list(differs.items())[:4]})
    if store and stored: write_calls(store, {'kick_situation': stored})


if __name__ == '__main__':
    if len(sys.argv) < 7: sys.exit(__doc__)
    main()
