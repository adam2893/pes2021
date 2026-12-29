#!/usr/bin/env python3
"""The port of the dribble by the table of movements (action 93) against the original's, with made-up situations inside a frame of a match. Research tool.

The image is played on to the frame in which the player is in that action; there the match stops at the action's own frame (0x1407F7030). From there every case
changes his movement, the row he plays, the ball's path, the order and what he is asked for, runs the original's function and the port, and compares what is
kept, the rows that were looked at and what is asked of the body.

usage: table_dribble_check.py <library> <exe> <image> <ucrtbase.img> <player> <first frame> <search|frame|touch|begin|leave> <cases> [seed] [cases to print, or -] [store=<file>]
"""
from __future__ import annotations

import collections
import ctypes
import math
import os
import struct
import sys

from unicorn.x86_const import UC_X86_REG_RAX, UC_X86_REG_XMM2

from dribble_check import CONSTANTS, DRIBBLE, KICK, OBJECT, ORDER, RESULT, TABLE_OWN as OWN, TABLE_KEPT as KEPT, TABLE_OWNED as OWNED, DribbleCase, Situations, load_port, ours
from move_check import GENERATOR, INFO, PATH, PLAYERS, REGISTRY, CBlock, get
from match_frames import MatchFrames
from port_check import EMPTY_RECORD, KICK_RECORD, write_calls

SEARCH_BODY = 0x140802B60
FRAME, SEARCH, BEGIN, ENTRY, RESULTS = 0x1407F7030, 0x1407FD110, 0x1407C44A0, 116, 512
ROWS_AT, ROW, TABLES = 0xBE20, 56, 0x1406ABBA0
DRIBBLE_BEGINS, RECORD, TOUCH_FRAME, LEAVE_FRAME, INFORMATION, MAY_BEGIN, MAY_LEAVE = 0x1407A38E0, 0x1407F51D0, 0x1406B03D0, 0x1406AF620, 0x1406B0ED0, 0x1406DEB80, 0x1407FD030
MORE = struct.Struct('<i3fif4ii4fii')     # his way in this frame and his feet, after RESULT
ORDERED = (('kind', 0, 'i'), ('work', 4, 'i'), ('looks', 80, 'i'), ('elsewhere', 84, 'B'), ('speed', 92, 'i'), ('asked way', 1492, 'f'), ('next way', 1500, 'f'), ('slides', 1505, 'B'), ('more ways', 1506, 'B'), ('next', 2116, 'i'))
TABLE_KICK = ((124, 'f', 'least start'), (128, 'f', 'most start'), (132, 'f', 'arrival'), (136, 'f', 'least rise'), (140, 'f', 'most rise'))
single = lambda v: get(struct.pack('<f', v), 0, 'f')


class TableCase(DribbleCase):
    def __init__(self, m: MatchFrames, own: int, action: int) -> None:
        super().__init__(m, own, action)
        self.stances: list[tuple] = []      # that the search asked for (0x1407FA2C0), and
        self.keys: list[tuple] = []         # the rows it looked for (0x140806F00)
        at: list[int] = []
        word = lambda n: get(m.read(m.reg('rsp') + 8 + 8 * n, 4), 0, 'i')
        m.on(0x1407FA2C0, lambda e: at.__setitem__(slice(None), [m.reg('r9'), *struct.unpack('<2Q', m.read(m.reg('rsp') + 40, 16))]))
        code = m.read(SEARCH_BODY, 0x5000)
        for n in range(len(code) - 5):
            if code[n] == 0xE8 and SEARCH_BODY + n + 5 + get(code, n + 1, 'i') == 0x1407FA2C0: m.on(SEARCH_BODY + n + 5, lambda e: self.stances.append((self.i(at[0]), self.i(at[1]), self.b(at[2]))))
        m.on(0x140806F00, lambda e: self.keys.append((m.reg('r9') & 0xffffffff, *(word(n) for n in range(4, 7)), round(get(m.read(m.reg('rsp') + 64, 4), 0, 'f'), 2), *(word(n) for n in range(8, 13)))))
        self.groups: list = []              # the groups of rows (0x140808790): key, and the scores of its rows (0x1407F7370)
        def group(e) -> None: self.groups.append((struct.unpack('<5i2B2x2i', m.read(m.reg('r9'), 32)), []))
        m.on(0x140808790, group)
        code = m.read(0x140808790, 0x400)
        for n in range(len(code) - 5):
            if code[n] == 0xE8 and 0x140808790 + n + 5 + get(code, n + 1, 'i') == 0x1407F7370:
                m.on(0x140808790 + n + 5, lambda e: self.groups[-1][1].extend('%d/%.2f' % struct.unpack('<if', m.read(self.own + 568 + 8 * k, 8)) for k in range(min(get(m.read(self.own + 1368, 2), 0, 'h'), 14))))
        def hands_over(e) -> None:          # the dribble of single steps begins: another action, compared by dribble_check.py
            self.asked['leaves'] = 4
            self.put(action + 2760, 'BBBB', 4, 4, 93, self.b(action + 2761))
        m.replace(DRIBBLE_BEGINS, hands_over)
        asked, him = self.asked, lambda note: lambda e: note() if m.reg('rcx') == action else None
        m.on(0x14058F0F0, lambda e: asked.pop('kicks', None) if m.reg('rcx') == action + 9672 else None)    # a clip that begins empties the kick
        m.on(0x141EB26F0, lambda e: asked.update(leads=self.f(m.reg('rdx'))) if m.reg('rcx') == action + 1064 else None)
        for address in (0x141EB39A0, 0x141EB33E0, 0x141EB36E0): m.on(address, lambda e: asked.pop('leads', None) if m.reg('rcx') == action + 1064 else None)
        m.on(0x1406FA7C0, him(lambda: (asked.pop('starts', None), asked.pop('meets', None), asked.pop('takes_spot', None), asked.update(lets_go=True))))
        m.on(0x1406FB8A0, him(lambda: asked.update(starts=(m.reg('rdx') & 0xff, m.reg('r8') & 0xffffffff))))
        m.on(0x1406FB580, him(lambda: asked.update(meets=(*struct.unpack('<3f', m.read(m.reg('rdx'), 12)), self.f(m.reg('r8')), m.reg('r9') & 0xff))))
        m.on(0x1406FB170, him(lambda: asked.update(takes_spot=True)))
        def goes_into(e) -> None:           # from here on the frames of the new clip count
            if m.reg('rcx') == action and 'elapsed' in getattr(self, 'made', {}): self.made['elapsed'] = int(get(struct.pack('<I', m.mu.reg_read(UC_X86_REG_XMM2) & 0xffffffff), 0, 'f') * self.rate + 0.5)
        m.on(0x1406F0F70, goes_into)
        self.tries: list[bytes] = []        # what it asked of the reach of a clip (0x1406ECBB0)
        m.on(0x1406ECBB0, lambda e: self.tries.append(m.read(m.reg('rdx'), 176)))
        m.mu.ctl_flush_tb()


class TableSituations(Situations):
    def __init__(self, c: TableCase, seed: int) -> None:
        super().__init__(c, seed, [0])
        self.touches = 0.4        # how often the clip is right before its touch, of the cases near a change
        tables = c.call(TABLES)[0]
        base = c.m.pointer(tables + 0x20) + ROWS_AT
        self.rows = []
        while True:
            data = c.m.read(base + ROW * len(self.rows), ROW)
            if not 0 < get(data, 4, 'i') < 5000 or not 0 <= get(data, 48, 'i') <= 12 or not 0 <= get(data, 52, 'i') <= 12: break
            self.rows.append(data)

    def row(self, i: int, begins: bool) -> None:
        """The clip he is in, and the plan of the row that he plays or played last."""
        c, r, a, own = self.c, self.r, self.a, self.c.own
        self.step()         # as for a dribble: the clip and the times; replaced below where he plays a row
        index = r.randrange(len(self.rows))
        row = self.rows[index]
        clip, mirrored, touch = get(row, 4, 'i'), row[8] ^ r.randrange(2), row[9]
        now = self.some(4, 4, 4, 7, 5, 3, 18) if begins else 93
        self.put(a + 2760, 'BB', now, now if begins else 4)         # the action and what the others see of it
        c.m.write(own + 8, b'\xff' + bytes(OWN - 9))
        frames = r.randrange(1, 25)
        self.put(own + 1412, '176s', bytes(176))
        self.put(own + 1440, 'f', r.uniform(-60, 60)), self.put(own + 1446, 'h', frames), self.put(own + 1500, 'hBB', clip, touch, mirrored), self.put(own + 1508, 'f', self.some(1.0, r.uniform(0.95, 1.15)))
        self.put(own + 1584, 'f', self.angle(self.facing, 30))
        self.put(own + 1589, 'BBB', r.randrange(2), 0, r.random() < 0.2)
        self.put(own + 1592, 'ffi', self.angle(self.facing, 90), self.angle(self.facing, 90), self.some(0, 1, 2, 2, 3, 4))
        self.put(own + 1604, '6B', *(r.random() < 0.25 for _ in range(4)), r.random() < 0.05, 0)
        self.put(own + 1612, 'i', self.some(0, 0, 0, 1, 2))
        self.put(own + 1616, '3f', self.place[0] + r.uniform(-1, 1), 0.1085, self.place[2] + r.uniform(-1, 1)), self.put(own + 1628, '3f', self.place[0] + r.uniform(-1, 1), 0.0, self.place[2] + r.uniform(-1, 1))
        self.put(own + 1640, 'h', index), self.put(own + 1644, 'f', get(row, 28, 'f')), self.put(own + 1648, 'i', self.some(0, r.randrange(0, 12)))
        self.put(own + 1652, 'hB', frames, touch)
        self.put(own + 1655, '6B', *(r.random() < 0.4 for _ in range(3)), r.random() < 0.3, row[38], r.random() < 0.2)
        turned = {4: 9, 5: 10, 6: 11, 7: 12, 9: 4, 10: 5, 11: 6, 12: 7}
        ends = get(row, 48, 'i'), get(row, 52, 'i')
        if r.random() < 0.5 and max(ends): ends = tuple(turned.get(v, v) for v in ends)
        self.put(own + 1664, '4i', *ends, *ends)
        self.put(own + 1680, 'i', get(row, 40, 'i'))
        way = self.angle(self.facing, self.some(5, 30, 90, 180))
        self.put(own + 1684, 'f', self.some(-1.0, way, self.angle(way, 20)))
        self.put(own + 1688, 'ff', self.angle(self.facing, 60), self.angle(self.facing, 60))
        self.put(own + 1700, 'f', self.angle(self.facing, 180))
        feints = r.random() < 0.05
        self.put(own + 1704, '13B', feints, r.random() < 0.08, feints and r.random() < 0.7, 0, r.random() < 0.1, r.random() < 0.2, r.random() < 0.2, r.random() < 0.2, r.random() < 0.3, r.random() < 0.3, 0, r.random() < 0.3, r.random() < 0.3)
        self.put(own + 1728, 'f', r.uniform(0, 20)), self.put(own + 1736, 'i', 20 if feints else 151)
        self.put(a + 15000, 'f', way)
        self.put(a + 9340, 'f', self.angle(way, 90))
        self.put(a + 15188, 'f', c.seconds - self.some(0.0, r.randrange(0, 20) / c.rate, r.uniform(0, 1)))
        for at in (112, 148, 196): self.put(c.action(i) + at, '3f', self.place[0] + r.uniform(-0.3, 0.3), 0.0, self.place[2] + r.uniform(-0.3, 0.3))
        self.put(c.action(i) + 64, 'i', self.some(1, 2, 3, 4, 5)), self.put(c.action(i) + 52, 'i', self.some(4, 4, 4, 4, 4, 63))
        asked, skilled = c.command(i), r.random() < 0.08
        self.put(asked + 20, 'if', 18 if skilled else 0, self.angle(self.facing, 180)), self.put(asked + 32, 'ii', 27 if skilled or r.random() < 0.05 else 0, self.some(14, 15, 16, 20, 40))
        self.put(c.abilities(i) + 68, 'I', c.i(c.abilities(i) + 68) & 0xffffffbf | r.randrange(2) << 6)
        w24 = c.m.pointer(c.m.pointer(a + INFO + 0x3008) + 24)
        c.turns = self.some(1.0, 1.0, 1.0, 0.5, 0.0)
        if begins: return
        # He plays the row, or goes along with the ball.
        step = self.some(1, 1, 1, 1, 2)
        if self.r.random() < 0.6 or self.touches > 0.5: self.near_a_change(clip, touch if step == 1 else 0)
        follows = [2836, 2838, 2839, 3146, 3150, 3196, 3769, 3770, 3772, 531, 597]
        clip = clip if step == 1 else self.some(*follows)
        self.put(a + 9308, 'BB', step, self.some(0, 1, 2))
        self.put(a + 2784, 'h', clip), self.put(a + 852, 'h', clip), self.put(a + 9330, 'B', mirrored if step == 1 else r.randrange(2))
        self.put(a + 9329, 'B', self.some(touch, touch, touch + 1) if step == 1 else 0)

    def near_a_change(self, clip: int, touch: int) -> None:
        """The clip a little before or after its touch or the frame in which it may be left."""
        c, r = self.c, self.r
        info, speed = c.call(INFORMATION)[0], c.f(self.a + 9320)
        at = c.call(TOUCH_FRAME, info, clip, 0, touch, 0, floats=(None, None, 1.0))[0] if r.random() < max(0.6, self.touches) else c.call(LEAVE_FRAME, info, clip, floats=(None, None, 1.0))[0]
        frames = (at & 0xffff) + (r.uniform(-1, 1) if r.random() < self.touches else r.randrange(-8, 9))
        c.seconds = single(max(0, frames) / c.rate)
        self.put(self.a + 860, 'f', c.seconds)
        self.put(self.a + 15188, 'f', c.seconds - self.some(0.0, r.randrange(0, 20) / c.rate))

    def asked_of_him(self, order: bytes) -> bytes:
        """What only this action reads of the request."""
        r, out = self.r, bytearray(order)
        speed, way = self.some(0, 0, 0, 1, 2, 3, 3, 4, 4), self.angle(self.facing, self.some(5, 40, 120, 180))
        if not speed: way = self.some(-1.0, -1.0, -1.0, way)
        struct.pack_into('<i', out, 92, speed), struct.pack_into('<B', out, 84, r.random() < 0.15)
        struct.pack_into('<f', out, 1492, way), struct.pack_into('<f', out, 1500, self.some(way, way, way, -1.0)), struct.pack_into('<BB', out, 1505, r.random() < 0.15, r.random() < 0.1)
        if r.random() < 0.1: struct.pack_into('<i', out, 4, self.some(3, 5, 6))
        if r.random() < 0.05: struct.pack_into('<i', out, 0, 27), struct.pack_into('<i', out, 2116, self.some(14, 15, 16))
        return bytes(out)

    def wish(self, begins: bool) -> bytes:
        r = self.r
        way = self.angle(self.facing, self.some(5, 30, 90, 180))
        kind = self.some(0, 0, 1, 2, 3, 3, 4)
        return struct.pack('<ffi6B2xi', way, self.some(way, self.angle(way, 30), self.angle(self.facing, 90), r.uniform(0, 360)), kind, *(r.random() < p for p in (0.3, 0.25, 0.2, 0.08, 0.05, 0.03)), self.some(0, 0, 0, 1, 2))


def stop_in_action(m: MatchFrames, player: int, first: int) -> tuple[int, int, bytes]:
    """Plays on, the player told to stop, until the action's own frame runs: his data, his action object, the request."""
    both = player, 21
    objects = [m.pointer(m.pointer(PLAYERS + 8 * p) + 2008) for p in both]
    found: list = []

    def begins(e) -> None:
        f = m.pointer(m.pointer(REGISTRY) + 384)
        if m.read(f + ENTRY, 1)[0]: m.write(f + ENTRY, b'\0\1\1' + m.read(f + 3, 13) + b'\1' + m.read(f + 17, 15) + struct.pack('<I', 21) + m.read(f + 36, ENTRY - 36))
        for at, p in zip((f, f + ENTRY), both):
            if m.read(at + 32, 4) != struct.pack('<I', p): m.write(at + 32, struct.pack('<I', p))

    def runs(e) -> None:
        if found or m.reg('rdx') != objects[0]: return
        found.extend((m.reg('rcx'), objects[0], m.read(m.pointer(m.reg('r8')), 2304)))
        m.mu.emu_stop()

    m.on(0x1404294C0, begins)
    m.on(FRAME, runs)
    m.mu.ctl_flush_tb()
    where = lambda k: struct.unpack('<3f', m.read(objects[k] + 8, 12))
    for _ in range(20):
        for user, kind in enumerate((0x47, 0x35)):
            h, t = where(user), where(1 - user)
            m.messages[user] = struct.pack('<4BI8x', kind, 0, 0, 0, round(math.degrees(math.atan2(t[0] - h[0], t[2] - h[2])) % 360) % 360 | 127 << 9)
        m.frame()
        if found: return found[0], found[1], found[2]
    raise RuntimeError('the player did not come into the action')


def port_blocks(c: TableCase, i: int, order: bytes, what: bytes) -> list[bytes]:
    m, a = c.m, c.a
    given = m.read(a, OBJECT)
    m.call(EMPTY_RECORD, c.scratch + 4608)
    return [given, order, c.facts(i, c.neighbours()), m.read(c.path, PATH), given[GENERATOR:GENERATOR + 4], bytes(RESULTS), CONSTANTS, m.read(c.own, OWN), DRIBBLE, c.more_facts(i),
            m.read(c.scratch + 4608, KICK_RECORD), c.table_facts(i), what]


def call_port(port, blocks: list[bytes]) -> tuple[str, list[bytes]]:
    buffers = [ctypes.create_string_buffer(b, len(b)) for b in blocks]
    error = port(b'table_dribble', (CBlock * len(blocks))(*(CBlock(ctypes.cast(b, ctypes.c_char_p), len(b)) for b in buffers)), ctypes.c_size_t(len(blocks)))
    return (error or b'').decode(), [b.raw for b in buffers]


def differences(table, theirs: bytes, mine: bytes) -> dict[str, tuple]:
    return {name: (x, y) for at, kind, name in table if (x := get(theirs, at, kind)) != (y := get(mine, at, kind)) and not (x != x and y != y)}


def nearly(differs: dict[str, tuple]) -> bool:
    """Whether these are only the last digits of a place or of the pace of the clip's own steps, a difference of two places."""
    same = lambda x, y: x == y or (None not in (x, y) and abs(x - y) <= 1e-5 * max(0.1, abs(x)))
    return bool(differs) and all(name.startswith(('kick: ', 'ball: +', 'place ')) and same(*pair) or name == 'glide' and None not in pair and all(map(same, *pair)) for name, pair in differs.items())


def rows_of(own: bytes) -> list[tuple]:
    return [(list(struct.unpack_from('<%di' % min(count, 20), own, at)), count) for at, count in ((68, get(own, 468, 'i')), (484, get(own, 564, 'i')))]


def search_case(port, m: MatchFrames, c: TableCase, make: TableSituations, i: int, order: bytes, begins: bool):
    r = make.r
    wish, goes_on, left = make.wish(begins), not begins and r.random() < 0.3, -1 if begins or r.random() < 0.7 else r.randrange(1, 20)
    blocks = port_blocks(c, i, order, struct.pack('<i24s3i', 0, wish, begins, goes_on, left))
    error, after = call_port(port, blocks)
    at = c.scratch + 5120
    m.write(at, wish + bytes(200))
    ran = m.call(SEARCH, c.own, c.a, at, int(begins), at + 64, int(goes_on), left & 0xffffffff, max_insns=20_000_000)
    note = 'begins' if begins else 'goes on' if goes_on else 'left' if left >= 0 else 'in action'
    if error or not ran.ok: return 'left', (error or 'original: ' + ran.stop[:70]), {}, blocks, after, wish
    own, his = m.read(c.own, OWN), m.read(c.a, OBJECT)
    out = m.read(at + 64, 92)
    found, mine = bool(ran.rax & 0xff), struct.unpack_from('<3i', after[5])
    differs = {}
    if found != bool(mine[0]): differs['found'] = found, bool(mine[0])
    said = get(out, 88, 'i') != 0        # it does not say why when it does not look at all
    if said and get(out, 0, 'i') != mine[1]: differs['reason'] = get(out, 0, 'i'), mine[1]
    if said and get(out, 88, 'i') != mine[2]: differs['number'] = get(out, 88, 'i'), mine[2]
    if c.stances and c.stances[0] != (stances := struct.unpack_from('<3i', after[5], 12)): differs['stances'] = c.stances[0], stances
    for n, name in enumerate(('first', 'second')):
        rows, count = rows_of(own)[n]
        v = struct.unpack_from('<22i', after[5], 24 + 88 * n)
        if (count, rows) != (v[0], [x for x in v[2:] if x >= 0]): differs[name + ' list'] = (count, rows[:8]), (v[0], [x for x in v[2:] if x >= 0][:8])
    differs.update(differences(OWNED, own, after[7])), differs.update(differences(KEPT, his, after[0]))
    note += ', found' if found else ', rows' if rows_of(own)[0][1] else ', none'
    return ('different' if differs else 'equal'), note, differs, blocks, after, wish


def frame_case(port, m: MatchFrames, c: TableCase, make: TableSituations, i: int, order: bytes, order_at: int, begins: bool):
    """One frame of the action, or how another one goes over into it."""
    what, base = struct.pack('<i', 1), 4 if begins else 0      # the port says first whether it began
    if begins:
        r, at = make.r, c.scratch + 5120
        stops, first, slow = r.random() < 0.4, r.random() < 0.4, r.random() < 0.4
        look, way = [make.place[k] + r.uniform(-9, 9) * (k != 1) for k in range(3)], make.angle(make.facing, make.some(5, 60, 180))
        what = struct.pack('<3i3ffi', 2, stops, first, *look, way, slow)
        m.write(at, bytes(4) + struct.pack('<f', way) + bytes(32) + struct.pack('<3f', *look) + bytes(1) + bytes([stops]) + bytes(5) + bytes([first]) + bytes(68))
    blocks = port_blocks(c, i, order, what)
    given, empty = blocks[0], blocks[10]
    error, after = call_port(port, blocks)
    step = given[9308]
    c.asked.clear()
    ran = m.call(BEGIN, c.own, c.a, order_at, at, 0, int(slow), max_insns=30_000_000) if begins else m.call(FRAME, c.own, c.a, order_at + ORDER, max_insns=30_000_000)
    asked = dict(c.asked)
    if error or not ran.ok: return 'left', (error or 'original: ' + ran.stop[:70]), {}, blocks, after, (asked, {})
    mine = ours(after[5][base:], get(given, 32, 'f'))
    v = MORE.unpack_from(after[5], base + RESULT.size)
    for name in ('judged', 'touches', 'meets', 'other'): asked.pop(name, None) if name != 'meets' or asked.get('meets') is True else None
    mine.pop('touches'), mine.pop('meets')
    if mine.pop('missing'): return 'left', '%d: not ported' % step, {}, blocks, after, (asked, mine)
    if v[4]: mine['leads'] = v[5]
    if v[6]: mine['lets_go'] = True
    if v[7] and (v[6] or not get(given, 9312, 'I') & 0x20000): mine['starts'] = v[8], v[9]
    if v[10]: mine['meets'] = v[11:16]
    if v[16]: mine['takes_spot'] = True
    his, own = m.read(c.a, OBJECT), m.read(c.own, OWN)
    if begins:      # that the action before is over lets go of the foot, too: the caller's part
        asked.pop('leaves', None)
        if not mine['lets_go' if 'lets_go' in mine else 'kicks']: asked.pop('lets_go', None)
    if asked.get('leaves') == mine.get('leaves') is not None: return 'equal', '%d: leaves for %d' % (step, asked['leaves']), {}, blocks, after, (asked, mine)
    theirs = {'kicks': False, 'facing': get(his, 32, 'f'), **{k: v for k, v in asked.items() if k not in ('facing', 'straight')}}
    if 'straight' in asked: theirs['step'] = asked['straight'][:4]
    if v[0]: mine['step'] = (*(single(p + q) for p, q in zip(struct.unpack_from('<3f', given, 8), v[1:4])), 1)
    for name, at, begun in (('spin', 1240, mine.pop('turns') or 'spin' in mine), ('glide', 1072, bool({'glide', 'step', 'leads'} & mine.keys()))):
        ended = mine.pop('ends_' + name)
        if begins and 'clip' not in mine: continue      # what the action before had under way ends with it: the caller's part
        theirs['works: ' + name], mine['works: ' + name] = get(his, at, 'i') != 0, begun or (not ended and get(given, at, 'i') != 0)
    differs = {k: (theirs.get(k), mine.get(k)) for k in theirs.keys() | mine.keys() if theirs.get(k) != mine.get(k)}
    differs.update(differences(OWNED, own, after[7])), differs.update(differences(KEPT, his, after[0]))
    if begins and bool(ran.rax & 0xff) != (get(after[5], 0, 'i') != 0): differs['found'] = bool(ran.rax & 0xff), get(after[5], 0, 'i') != 0
    r = RESULT.unpack_from(after[5], base)
    if his[9329] != (touch := r[38] if r[37] else given[9329]): differs['next touch'] = his[9329], touch
    if theirs['kicks'] and mine['kicks']:
        for at, kind, name in KICK + TABLE_KICK:
            if name in ('has roll', 'roll') and get(his, 9672 + 88, 'i') == 0: continue      # the original adds the roll when the ball takes the kick: compared below
            if (x := get(his, 9672 + at, kind)) != (y := get(after[0], 9672 + at, kind)): differs['kick: ' + name] = x, y
        m.write(c.scratch + 4608, empty)
        m.call(RECORD, c.own, c.a, c.scratch + 4608, c.path)
        taken = m.read(c.scratch + 4608, KICK_RECORD)
        for at in range(0, KICK_RECORD, 4):
            if taken[at:at + 4] != after[10][at:at + 4]: differs['ball: +%d' % at] = get(taken, at, 'f'), get(after[10], at, 'f')
    if (x := get(his, GENERATOR, 'I')) != (y := get(after[4], 0, 'I')): differs['random numbers'] = x, y
    note = '%d: %s%s%s' % (step, 'leaves for %s' % asked['leaves'] if 'leaves' in asked else his[9308], ', new clip' if 'clip' in asked else '', ', kicks' if theirs['kicks'] else '')
    if begins: note = 'out of %d: %s%s' % (given[2760], 'begins' if ran.rax & 0xff else 'not', ', new clip' if 'clip' in asked else '')
    if nearly(differs): return 'nearly', note, {}, blocks, after, (theirs, mine)
    return ('different' if differs else 'equal'), note, differs, blocks, after, (theirs, mine)


def leave_case(port, m: MatchFrames, c: TableCase, make: TableSituations, i: int, order: bytes):
    """Whether another action may take over from it now."""
    action = make.some(18, 18, 18, 1, 2, 4, 5, 6)
    blocks = port_blocks(c, i, order, struct.pack('<2i', 4, action))
    error, after = call_port(port, blocks)
    ran = m.call(MAY_LEAVE, c.own, c.a, action, max_insns=5_000_000)
    if error or not ran.ok: return 'left', (error or 'original: ' + ran.stop[:70]), {}, blocks, after, ({}, {})
    theirs, mine = ran.rax & 0xff != 0, get(after[5], 0, 'i') != 0
    return 'equal' if theirs == mine else 'different', '%s: %s' % ('skill' if action == 18 else 'other', theirs), {} if theirs == mine else {'may leave': (theirs, mine)}, blocks, after, ({}, {})


def main() -> None:
    library, exe, image, crt, player, first, mode, cases = sys.argv[1:9]
    seed = int(sys.argv[9]) if len(sys.argv) > 9 else 1
    shown = {int(x) for x in sys.argv[10].split(',')} if len(sys.argv) > 10 and '=' not in sys.argv[10] and sys.argv[10] != '-' else set()
    store = next((x[6:] for x in sys.argv if x.startswith('store=')), '')
    port = load_port(library)
    m, i = MatchFrames(exe, image, crt), int(player)
    own, action, request = stop_in_action(m, i, int(first))
    c = TableCase(m, own, action)
    m.define(c.scratch, bytes(8192), 'movement', 'results of the readers')
    order_at = m.synthetic('request', ORDER + 64)
    m.define(order_at, bytes(ORDER + 64), 'request', 'made up here')
    make = TableSituations(c, seed)
    if mode == 'begin': m.replace(MAY_BEGIN, lambda e: m.mu.reg_write(UC_X86_REG_RAX, 1))      # whether he may at all: a rule of the callers
    if mode == 'touch': mode, make.touches = 'frame', 0.95
    print(len(make.rows), 'rows')
    m.checkpoint()
    nearly_equal = 0        # counted as equal, too
    good, bad, left, names, examples, stored = collections.Counter(), collections.Counter(), collections.Counter(), collections.Counter(), {}, []
    for n in range(int(cases)):
        m.rewind()
        c.asked.clear(), make.before.clear(), c.stances.clear(), c.keys.clear(), c.tries.clear(), c.groups.clear()
        begins = mode == 'begin' or (mode == 'search' and make.r.random() < 0.3)
        make.movement(), make.row(i, begins), make.ball(), make.surroundings(i), make.others(i), make.ball_and_him(i)
        w24 = m.pointer(m.pointer(action + INFO + 0x3008) + 24)
        m.write(c.info + 4460, struct.pack('<i', 1))
        if make.r.random() < 0.9: m.write(w24 + 155676, struct.pack('<i', i))
        if mode != 'search' and make.r.random() < 0.9: m.write(m.pointer(c.registry + 40 * 0xA1 + 40 * (1 if 10 < i < 22 else 0)) + 597, b'\1')
        c.made['elapsed'] = int(c.rate * c.seconds + 0.5)
        m.write(action + 14200, struct.pack('<i', -1))
        m.call(0x1406F99F0, action)
        order = bytearray(make.request(request))
        struct.pack_into('<Q', order, 2160, c.path)
        order = make.asked_of_him(order) if mode != 'search' else bytes(order)
        m.write(order_at, order), m.write(order_at + ORDER, struct.pack('<Q', order_at))
        if n < int(os.environ.get('FROM', 0)): continue      # made up all the same, so that the later ones stay what they are
        verdict, note, differs, blocks, after, wish = search_case(port, m, c, make, i, order, begins) if mode == 'search' else leave_case(port, m, c, make, i, order) if mode == 'leave' else frame_case(port, m, c, make, i, order, order_at, begins)
        nearly_equal += verdict == 'nearly'
        (good if verdict in ('equal', 'nearly') else bad if verdict == 'different' else left)[note] += 1
        if verdict == 'equal' and store: stored.append(list(zip(blocks, after)))
        for name in differs: names[name] += 1
        if differs: examples.setdefault(' '.join(sorted(differs))[:90], (n, differs))
        if n in shown:
            if mode != 'search':
                print('case', n, verdict, note, 'facing %.2f kmh %.2f' % (make.facing, make.kmh), {k: get(order, at, kind) for k, at, kind in ORDERED})
                print('    original', wish[0], '\n    port    ', wish[1])
            else: print('case', n, verdict, note, 'wish way %.2f facing %.2f kind %d' % struct.unpack_from('<ffi', wish), 'faces slides more skill place feints', *wish[12:18], 'looks', get(wish, 20, 'i'), 'facing %.2f kmh %.2f' % (make.facing, make.kmh))
            print('   before', {name: get(blocks[7], at, kind) for at, kind, name in OWNED[:4] + OWNED[16:22]}, 'clip', get(blocks[0], 2784, 'h'), 'action', blocks[0][2760], 'step', blocks[0][9308], 'played', c.made['elapsed'])
            print('    looked for', c.stances, c.keys)
            for key, scores in c.groups: print('G', *key, *scores)
            for t in c.tries[::2]:
                v = struct.unpack_from('<11f', t, 40)
                print('O %d t%d m%d n%d turn %.3f f %.3f b %.3f s %.3f l %.3f r %.3f ss %.3f along %d slack %.3f %.3f %.3f sp %.4f ball %.3f %.3f' % (get(t, 88, 'h'), t[90], t[91], get(t, 34, 'h'), get(t, 28, 'f'), *v[:6], get(t, 36, 'i'), *struct.unpack_from('<3f', t, 76), get(t, 96, 'f'), get(t, 4, 'f'), get(t, 12, 'f')))
            for name, pair in differs.items(): print('   ', name, *pair)
    print('%d cases: %d equal (%d but for last digits), %d different, %d not compared' % (int(cases), sum(good.values()), nearly_equal, sum(bad.values()), sum(left.values())))
    print('equal', dict(good), '\ndifferent', dict(bad), '\nnot compared', dict(left.most_common(6)), '\nwhat differs', dict(names.most_common(24)))
    for key, (n, differs) in sorted(examples.items(), key=lambda e: e[1][0])[:12]: print('   case', n, {k: v for k, v in list(differs.items())[:4]})
    if store and stored: write_calls(store, {'table_dribble': stored})


if __name__ == '__main__':
    if len(sys.argv) < 9: sys.exit(__doc__)
    main()
