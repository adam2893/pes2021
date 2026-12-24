#!/usr/bin/env python3
"""Continues a captured match offline (src/tools/oracle/match_frames.py), stores every frame as a run and compares it with the recording of
the real game (match_report.py).

usage: replay_frames.py <exe> <image.dmp> <ucrtbase.img> <recording> <captured frame> <frames> <run to write> [<experiment.txt> | <fill>]
With an experiment file (kick_experiment.py) its first case is played, so the run leaves the recording at the kick. With <fill> (0 to 255) the
unused stack is filled and the clock changed: two such runs show the bytes that are no state of the match (match_report.py leftovers).
"""
from __future__ import annotations

import collections
import os
import struct
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'oracle'))
import kick_experiment  # noqa: E402
import match_report  # noqa: E402
import recording  # noqa: E402

INTERRUPT_TIME = 0x7FFE0008  # the system clock that Windows maps into every process


class Watched:
    """The recorded areas of a match running offline, and what the first of two steps leaves in the values that are written twice."""

    def __init__(self, m, prefix: str, first: int = 0) -> None:
        self.m, self.at = m, recording.addresses(prefix)
        self.layout = next(f for f in recording.frames(prefix) if f.number >= first).layout        # some areas appear only after the kick-off is set up
        self.steps = {n.partition('.')[0] + '.step': (self.at[n] + twice.start, twice.stop - twice.start)
                      for n in self.at if (twice := match_report.TWICE.get(match_report.kind(n)))}
        self.early: dict[str, bytes] = {n: m.read(*a) for n, a in self.steps.items()}
        m.after_job = self._after_job

    def _after_job(self, job) -> None:
        if job.kind == 'exec': self.early = {n: self.m.read(*a) for n, a in self.steps.items()}

    @property
    def areas(self) -> dict[str, tuple[int, int]]: return {**{n: (self.at[n], w.size) for n, w in self.layout.items()}, **self.steps}

    def frame(self, number: int) -> recording.Frame:
        """The state now, as a frame of a recording."""
        data, layout = b'', {}
        for n, (at, size) in self.areas.items():
            layout[n] = recording.Window(len(data), size)
            data += self.early[n] if n in self.steps else self.m.read(at, size)
        return recording.Frame(number, True, 0, data, layout)


def main() -> None:
    if len(sys.argv) not in (8, 9): sys.exit(__doc__)
    exe, image, library, prefix, captured, count, out = sys.argv[1:8]
    change, first = sys.argv[8] if len(sys.argv) == 9 else '', int(captured)
    from match_frames import MatchFrames
    m = MatchFrames(exe, image, library)
    watched = Watched(m, prefix, first)
    fill = int(change) if change.isdigit() else None
    if fill is not None:
        m.leftover = fill
        m.read(INTERRUPT_TIME, 4)
    elif change:
        with open(change) as f: kick_experiment.prepare(m, kick_experiment.parse(f.read())[0])

    def rows():
        yield first, watched.frame(first).data
        began = time.monotonic()
        for number in range(first + 1, first + int(count) + 1):
            if fill is not None: m.write(INTERRUPT_TIME, struct.pack('<I', (0x1234567 * (fill + 1) + number * 166667) & 0xffffffff))
            if (stop := m.frame()) != 'returned': sys.exit('frame %d: %s' % (number, stop))
            yield number, watched.frame(number).data
            if number % 100 == 0: print('... %d, %.1f s per frame' % (number, (time.monotonic() - began) / (number - first)), flush=True)

    recording.write(out, watched.areas, rows())
    print('left out: %s' % collections.Counter('%#x' % t for t in m.skipped.values()))
    if fill is None: sys.exit(0 if match_report.show(os.path.basename(out), os.path.basename(prefix), match_report.compare(recording.frames(prefix), recording.frames(out))) else 1)


if __name__ == '__main__': main()
