#!/usr/bin/env python3
"""Reads the recordings of src/tools/vm/me_record.ps1, and writes runs of our own in the same format (compared by match_report.py).

usage: recording.py summary <prefix>             frames, gaps, unstable reads, match phases, generator seeds
       recording.py selftest <directory>         checks the files written by me_record.ps1 -SelfTest
<prefix> is the file name up to the part number, for example me_s1_201530_m1 (m1 = first match). Offsets: docs/me/findings.md.
"""
from __future__ import annotations

import collections
import glob
import gzip
import struct
import sys
from typing import Iterable, Iterator, NamedTuple

BODY, STATE = 1560, 4440  # offsets of the "playerN.body" and "info.state" windows in their objects
PHASE, POSITION = 4460 - STATE, 1572 - BODY


class Window(NamedTuple):
    at: int
    size: int


class Frame(NamedTuple):
    number: int
    stable: bool
    ticks: int
    data: bytes
    layout: dict[str, Window]

    def __getitem__(self, name: str) -> bytes:
        w = self.layout[name]
        return self.data[w.at:w.at + w.size]


def parts(prefix: str) -> list[str]:
    paths = sorted(p for end in ('.bin.gz', '.bin') for p in glob.glob(glob.escape(prefix) + '_[0-9][0-9][0-9]' + end))
    return paths or sys.exit('no recording ' + prefix)


def opened(path: str): return gzip.open(path) if path.endswith('.gz') else open(path, 'rb')


def frames(prefix: str) -> Iterator[Frame]:
    for path in parts(prefix):
        layout: dict[str, Window] = {}
        size, last = 0, 0
        with opened(path) as f:
            try:
                while kind := f.read(1):
                    if kind == b'H':
                        text = f.read(struct.unpack('<I', f.read(4))[0]).decode('ascii')
                        layout, size, last = {}, 0, 0
                        for name, n, _ in (line.split() for line in text.splitlines()):
                            layout[name] = Window(size, int(n))
                            size += int(n)
                    elif kind == b'F' and layout:
                        number, _, stable, ticks = struct.unpack('<IBBq', f.read(14))
                        delta = f.read(size)
                        if len(delta) < size: raise EOFError
                        last ^= int.from_bytes(delta, 'little')  # each frame is stored as its difference from the one before
                        yield Frame(number, bool(stable & 1), ticks, last.to_bytes(size, 'little'), layout)
                    else: sys.exit('%s: bad record %r' % (path, kind))
            except EOFError: print('%s: ends inside a record (recorder stopped)' % path, file=sys.stderr)


def addresses(prefix: str) -> dict[str, int]:
    """Window name -> address in the game's memory. Every file starts with a header; a window that appears later is in a later one."""
    found: dict[str, int] = {}
    for path in parts(prefix):
        with opened(path) as f:
            if f.read(1) != b'H': sys.exit(path + ': no header')
            text = f.read(struct.unpack('<I', f.read(4))[0]).decode('ascii')
        for name, _, at in (line.split() for line in text.splitlines()): found.setdefault(name, int(at, 16))
    return found


def write(prefix: str, areas: dict[str, tuple[int, int]], rows: Iterable[tuple[int, bytes]]) -> None:
    """areas: name -> address and size. rows: frame number and the bytes of all areas in that order."""
    header = ''.join('%s %d %x\n' % (n, size, at) for n, (at, size) in areas.items()).encode('ascii')
    total, last = sum(size for _, size in areas.values()), 0
    with gzip.open(prefix + '_000.bin.gz', 'wb', compresslevel=1) as f:
        f.write(b'H' + struct.pack('<I', len(header)) + header)
        for number, data in rows:
            assert len(data) == total, (number, len(data), total)
            now = int.from_bytes(data, 'little')
            f.write(b'F' + struct.pack('<IBBq', number, 0, 1, 0) + (now ^ last).to_bytes(total, 'little'))
            last = now


def seeds(f: Frame) -> dict[str, tuple[int, ...]]:
    """The three channels of each generator object: table +0, channels +8, +12, +16. A channel that is seeded but not drawn from keeps the
    seed. In the recordings of VM session 1 the team windows start 8 bytes before the object and end before its last channel."""
    out = {}
    for n in f.layout:
        if not n.endswith(('random', 'random2')): continue
        at = 8 if 0x140000000 <= struct.unpack_from('<Q', f[n])[0] < 0x150000000 else 16
        out[n] = struct.unpack_from('<%dI' % min(3, (len(f[n]) - at) // 4), f[n], at)
    return out


def summary(prefix: str) -> None:
    n = unstable = gaps = 0
    phases: collections.Counter[int] = collections.Counter()
    before = first = None
    for f in frames(prefix):
        n += 1
        unstable += not f.stable
        phases[struct.unpack_from('<I', f['info.state'], PHASE)[0]] += 1
        if before is not None and f.number > before + 1: gaps += f.number - before - 1
        before = f.number
        first = first or f
    print('frames %d (%d to %d), missed %d, unstable %d, phases %s' % (n, first.number, before, gaps, unstable, dict(phases)))
    for name, s in seeds(first).items(): print('  %-16s %s' % (name, ' '.join(map(str, s))))


def selftest(directory: str) -> None:
    got = list(frames(directory + '/me_t_m1'))
    assert [f.number for f in got] == list(range(1, 2002)), len(got)
    assert all(f.stable and struct.unpack_from('<q', f['player0.body'], POSITION)[0] == 7 * min(f.number, 2000) for f in got)
    assert [struct.unpack('<i', got[0]['player%d.clip' % i])[0] for i in range(22)] == list(range(1000, 1022))
    assert [(f.number, f.stable) for f in frames(directory + '/me_t_m2')] == [(2002, False)]
    assert [f.number for f in frames(directory + '/me_t_m3')] == [5, 6]  # 6 with an area whose second half cannot be read
    print('recording selftest ok: %d frames' % len(got))


if __name__ == '__main__':
    commands = {'summary': (summary, 1), 'selftest': (selftest, 1)}
    if len(sys.argv) < 2 or sys.argv[1] not in commands or len(sys.argv) != 2 + commands[sys.argv[1]][1]: sys.exit(__doc__)
    commands[sys.argv[1]][0](*sys.argv[2:])
