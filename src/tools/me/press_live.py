#!/usr/bin/env python3
"""How a man whom nobody steers presses the one with the ball (press.h) against the original in a recorded match: each time a team thinks, all of its men are asked what they would do in that work.

usage: press_live.py <library> <exe> <image>[+<state>] <ucrtbase.img> <frames> [the options of delay_live.py]
Research tool (docs/me/slice-d.md).
"""
from __future__ import annotations

import struct
import sys

from delay_live import CLEARS, OBJECT, ORDERS, DelayCheck, main

METHODS, FRAME, PLACE, WAY, MANNER, LOOKS, STYLE = 0x142634948, 0x140961FB0, 0x140962440, 0x140962AF0, 0x1409636D0, 0x1409621D0, 0x140962250
KEPT = '<ifi3fi'      # TeamPressMemory: on, side, closes, target, runs along


class PressCheck(DelayCheck):
    WORK = 'team_press'
    ANSWER = (('kept', 0, 28, 'ififffi'), ('place', 28, 40, '3f'), ('corner', 40, 56, 'ifff'), ('pace', 56, 60, 'i'), ('action', 60, 64, 'i'), ('style', 64, 68, 'i'), ('look', 68, 80, '3f'))
    TALLIES = (('corners', 40), ('pace', 56), ('action', 60), ('style', 64), ('closes', 8), ('runs along', 24))

    def kept_of(self, name: str, whom: int) -> bytes:
        r = self.r
        if name == 'real' or r.random() < 0.3: return bytes(28)
        x, _, z = self.s.get(self.s.ball + 136, '3f')
        return struct.pack(KEPT, 1, r.choice((0, 1, -1)), r.random() < 0.6, x + r.gauss(0, 3), 0, z + r.gauss(0, 3), r.random() < 0.5)

    def original(self, me: int, memory: bytes) -> bytes:
        m, s, g, ask, at, values = self.m, self.s, self.s.get, self.s.ask, self.object, self.values
        put = lambda where, form, *v: m.write(where, struct.pack('<' + form, *v))
        on, side, closes, x, y, z, along = struct.unpack(KEPT, memory)
        m.write(at, struct.pack('<Q', METHODS) + bytes(OBJECT - 8)), m.write(self.orders, bytes(ORDERS)), m.write(values, bytes(256))
        put(at + 88, 'i', on), put(at + 120, 'f', side), put(at + 132, 'B', closes), put(at + 104, '3f', x, y, z), put(at + 94, 'B', along)
        put(at + 72, 'i', 255), put(at + 80, 'f', -1), put(at + 128, 'f', -1)
        self.asking = True
        ask(FRAME, at, me, self.orders, 0)
        self.asking = False
        put(at + 88, 'i', on)                                                     # the frame counts itself when it ends
        target, pace, action, look, way = values, values + 16, values + 20, values + 32, self.orders + 2268
        ask(CLEARS, way), ask(PLACE, at, target, me), put(pace, '2i', 3, 3)
        ask(WAY, at, me, self.orders, target), ask(MANNER, at, me, self.orders, target, pace, action), ask(LOOKS, at, me, target, look)
        style = ask(STYLE, at, me, target) & 0xFFFFFFFF
        corners = g(way + 1012, 'B')
        return (struct.pack(KEPT, 1, g(at + 120, 'f'), g(at + 132, 'B'), *g(at + 104, '3f'), g(at + 94, 'B')) + m.read(target, 12)
                + struct.pack('<i', corners) + (m.read(way + 288 + 36, 12) if corners > 1 else bytes(12)) + m.read(pace, 8) + struct.pack('<i', style) + m.read(look, 12))


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:], kind=PressCheck))
