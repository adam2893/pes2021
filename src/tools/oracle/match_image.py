#!/usr/bin/env python3
"""A memory image of the running game as a reusable laboratory: original functions run on the captured state, inputs can be changed, and
rewind() puts every byte back, so one capture serves any number of experiments without the game or a person. Research tool.

What it adds to pesemu: the game's own data sections and one thread's block from the image, the Windows library's mathematics, rewinding,
the thread float modes (criterion F1-5) and the directory of match objects (same addresses as src/tools/vm/me_record.ps1).
Fail closed as in pesemu: memory the image lacks, code outside the allowlist and imports without a handler stop the run.

usage: match_image.py <exe> <image.dmp> [<ucrtbase.img>]      reports threads, float modes and match objects
"""
from __future__ import annotations

import collections
import mmap
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pesemu  # noqa: E402
from minidump import Minidump, MissingMemory  # noqa: E402
from winmaths import WindowsMaths  # noqa: E402

SECTIONS = ((0x14339B000, 0x72A000, '.data (image)'), (0x143C98000, 0x9000, '.bss (image)'), (0x143CA1000, 0x73000, '.data1 (image)'))
REGISTRY, PLAYERS = 0x1436F3DC8, 0x1436F3FC0
REGISTRY_ENTRIES = {'info': 624, 'env': 704, 'ball': 64}
TABLES = {0x14259BC00: 'random', 0x142599D18: 'command', 0x1425988B0: 'ballcontrol', 0x142597580: 'sub', 0x1425984C0: 'control'}
MXCSR_AT = 0x34  # in the x64 thread context


class MatchImage(pesemu.Emu):
    def __init__(self, exe: str, dump: str, library: str | None = None) -> None:
        self._pristine: dict[int, bytes] = {}
        super().__init__(exe, footprint=False)
        self.attach_minidump(Minidump(dump))
        for va, n, name in SECTIONS: self.load_from_minidump(va, n, name)
        for lo, hi, name in list(self.unknown.items):  # section tails that only the image holds
            if self.minidump.covers(lo, hi - lo): self.load_from_minidump(lo, hi - lo, name.replace('uninitialised, not captured', 'image'))
        for va, n, _ in SECTIONS: self._pristine[va] = self.read(va, n)
        if library: WindowsMaths(library).install(self)
        self.replace_allocator()
        self._unknown = list(self.unknown.items)

    def _page_from_minidump(self, pg: int) -> bool:
        before = len(self.unknown.items)
        if not super()._page_from_minidump(pg): return False
        self._pristine[pg] = bytes(self.mu.mem_read(pg, pesemu.PAGE))
        if hasattr(self, '_unknown') and len(self.unknown.items) != before:
            self._unknown += [u for u in self.unknown.items if pg <= u[0] < pg + pesemu.PAGE]
        return True

    def rewind(self) -> int:
        """Puts back every captured byte that changed since the capture and empties the emulator's own heap and stack. Returns the
        number of blocks (pages or sections) that had changed."""
        changed = 0
        for va, data in self._pristine.items():
            if self.mu.mem_read(va, len(data)) != data:
                self.mu.mem_write(va, data)
                changed += 1
        self.mu.mem_write(pesemu.HEAP, bytes(self.heap_top - pesemu.HEAP))
        self.mu.mem_write(pesemu.STACK, bytes(pesemu.STACK_SIZE))
        self.heap_top, self._sizes, self._free = pesemu.HEAP, {}, {}
        self.unknown.items = sorted(self._unknown)
        self.unknown.lo = [u[0] for u in self.unknown.items]
        return changed

    def pointer(self, va: int) -> int: return struct.unpack('<Q', self.read(va, 8))[0]

    def float_modes(self) -> collections.Counter:
        """MXCSR of every thread, without the sticky exception flags."""
        return collections.Counter(struct.unpack_from('<I', self.minidump.thread_context(t.tid), MXCSR_AT)[0] & ~0x3f for t in self.minidump.threads)

    def objects(self) -> dict[str, int]:
        """Name -> address of the match objects; empty outside a match. An object found twice is refused, not chosen."""
        registry = self.pointer(REGISTRY)
        if not registry: return {}
        try: found = {n: self.pointer(registry + at) for n, at in REGISTRY_ENTRIES.items()}
        except (MissingMemory, RuntimeError): return {}
        found |= {'player%d' % i: self.pointer(PLAYERS + 8 * i) for i in range(22)}
        want = re.compile(b'|'.join(re.escape(struct.pack('<Q', t)) for t in TABLES))
        with open(self.minidump.path, 'rb') as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as m:
            for va, size, at in self.minidump._ranges:
                if pesemu.IMAGE_BASE <= va < pesemu.IMAGE_BASE + 0x10000000: continue  # the executable refers to its own tables
                for hit in want.finditer(m, at, at + size):
                    if (va + hit.start() - at) % 8: continue
                    name = TABLES[struct.unpack('<Q', hit.group())[0]]
                    if name in found: raise ValueError('two %s objects: %#x and %#x' % (name, found[name], va + hit.start() - at))
                    found[name] = va + hit.start() - at
        return {n: a for n, a in found.items() if a}


def main() -> None:
    e = MatchImage(*sys.argv[1:4])
    print('threads %d; float modes %s' % (len(e.minidump.threads), ', '.join('%#06x: %d' % x for x in e.float_modes().most_common())))
    found = e.objects()
    print('match objects: %s' % (' '.join('%s=%#x' % x for x in found.items()) or 'none (no match is running in this image)'))


if __name__ == '__main__': main()
