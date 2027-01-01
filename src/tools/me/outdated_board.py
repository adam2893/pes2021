"""What the match keeps of the distances while a check runs, filled by the original's own functions a little beside where the ball and the players are now: a rule that reads the wrong one then shows.
The port's side of it is outdated_board.h, with the same places."""
from __future__ import annotations

import struct

REGISTRY, PLAYERS = 0x1436F3DC8, 0x1436F3FC0
GOALS, BALL = 0x14045B420, 0x14045B090
BALL_THEN, PLAYERS_THEN = (0.625, -0.4375), (-0.375, 0.3125)   # along x and z, exact in a float



def back(way: float) -> float:
    """The other way round, with the rounding of a float in each step."""
    f32 = lambda x: struct.unpack('<f', struct.pack('<f', x))[0]
    way = f32(way + 180)
    return f32(way - 360) if way >= 360 else way



def kept_values(m, lists: int) -> list[float]:
    """What the match keeps now, in the order of KeptDistances."""
    def listed(at: int) -> list[float]:
        near = dict(struct.iter_unpack('<if', m.read(lists + at, 176)))
        return [near.get(p, 1e6) for p in range(22)]
    def floats(at: int, n: int = 22) -> list[float]: return list(struct.unpack(f'<{n}f', m.read(lists + at, 4 * n)))
    goals = [listed(at) + listed(at + 200) + floats(at + 400) + floats(141532 + 8 * n, 2) for n, at in enumerate((141548, 142036))]
    return listed(149260) + floats(149460) + goals[0] + goals[1]


class OutdatedBoard:
    """Call it while a frame runs."""

    def __init__(self, m) -> None:
        registry, shared = m.pointer(REGISTRY), m.pointer(m.pointer(PLAYERS) + 2016)
        self.m, self.about, args = m, m.synthetic('the board', 1296), m.synthetic('what the board is given', 240)
        self.lists, self.ball = m.pointer(shared + 24), m.pointer(registry + 64) + 136
        self.places = [m.pointer(registry + 40 * 0xBF + 40 * p) + 1372 for p in range(22)]
        m.define(self.about, bytes(1296), 'made up', 'made up'), m.define(args, bytes(240), 'made up', 'made up')
        m.write(self.about + 8, struct.pack('<Q', args)), m.write(self.about + 1288, struct.pack('<Q', self.lists))
        for at, pointer in ((0, m.pointer(registry + 624)), (16, m.pointer(registry + 10920)), (32, self.ball - 136), *((64 + 8 * p, at - 1372) for p, at in enumerate(self.places))): m.write(args + at, struct.pack('<Q', pointer))

    def _beside(self, at: int, by: tuple[float, float]) -> bytes:
        now = self.m.read(at, 12)
        x, y, z = struct.unpack('<3f', now)
        self.m.write(at, struct.pack('<3f', x + by[0], y, z + by[1]))
        return now

    def fill(self) -> None:
        """Everybody's place and the ball's path are there already."""
        now = self._beside(self.ball, BALL_THEN)
        self._call(BALL)
        self.m.write(self.ball, now)
        there = [self._beside(at, PLAYERS_THEN) for at in self.places]
        self._call(GOALS, 3)
        for at, place in zip(self.places, there): self.m.write(at, place)

    def squared(self, p: int) -> float:
        """Of his distance from the ball."""
        rank = self.m.read(self.lists + 149438 + p, 1)[0]
        return struct.unpack('<f', self.m.read(self.lists + 149264 + 8 * (rank + 11 * (p > 10)), 4))[0]

    def from_ball(self, p: int) -> float: return struct.unpack('<f', self.m.read(self.lists + 149460 + 4 * p, 4))[0]

    def from_goal(self, p: int, side: int) -> float:
        """side: 1 or -1, the goal's."""
        return struct.unpack('<f', self.m.read(self.lists + (142436 if side > 0 else 141948) + 4 * p, 4))[0]

    def ball_to_goal(self, side: int) -> tuple[float, float]:
        """The squared distance and the direction."""
        return struct.unpack('<2f', self.m.read(self.lists + (141540 if side > 0 else 141532), 8))

    def _call(self, function: int, *args: int) -> None:
        if not (done := self.m.call(function, self.about, *args)).ok: raise RuntimeError(f'{function:#x}: {done}')
