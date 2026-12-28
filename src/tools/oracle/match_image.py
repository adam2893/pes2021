#!/usr/bin/env python3
"""A memory image of the running game as a reusable laboratory: original functions run on the captured state, inputs can be changed, and
rewind() puts every byte back, so one capture serves any number of experiments without the game or a person. Research tool.

What it adds to pesemu: the game's own data sections from the image, the Windows library's mathematics, rewinding and the thread float modes
(criterion F1-5). Whole frames of a running match and its objects: match_frames.py.
Fail closed as in pesemu: memory the image lacks, code outside the allowlist and imports without a handler stop the run.

usage: match_image.py <exe> <image.dmp> [<ucrtbase.img>]      reports threads and float modes
"""
from __future__ import annotations

import collections
import gzip
import marshal
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pesemu  # noqa: E402
from minidump import Minidump  # noqa: E402
from winmaths import WindowsMaths  # noqa: E402

SECTIONS = ((0x14339B000, 0x72A000, '.data (image)'), (0x143C98000, 0x9000, '.bss (image)'), (0x143CA1000, 0x73000, '.data1 (image)'))
MXCSR_AT = 0x34  # in the x64 thread context


class MatchImage(pesemu.Emu):
    def __init__(self, exe: str, dump: str, library: str | None = None) -> None:
        self._pristine: dict[int, bytes] = {}
        self._changed: dict[int, bytes] = {}      # since the capture, as far as a loaded state says
        self._heap: tuple[bytes, dict[int, int], dict[int, list[int]]] = b'', {}, {}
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
        """Puts back every byte that changed since the capture, or since the last checkpoint, and the emulator's own heap; empties the
        stack. Returns the number of blocks (pages or sections) that had changed."""
        changed = 0
        for va, data in self._pristine.items():
            if self.mu.mem_read(va, len(data)) != data:
                self.mu.mem_write(va, data)
                changed += 1
        used, sizes, free = self._heap
        self.mu.mem_write(pesemu.HEAP, used.ljust(self.heap_top - pesemu.HEAP, b'\0'))
        self.mu.mem_write(pesemu.STACK, bytes(pesemu.STACK_SIZE))
        self.heap_top, self._sizes, self._free = pesemu.HEAP + len(used), dict(sizes), {n: list(at) for n, at in free.items()}
        self.unknown.items = sorted(self._unknown)
        self.unknown.lo = [u[0] for u in self.unknown.items]
        return changed

    def checkpoint(self) -> None:
        """Makes the present state the one that rewind() goes back to. Call it between two runs, not inside one."""
        self.checkpoint_blocks()
        used = bytes(self.mu.mem_read(pesemu.HEAP, self.heap_top - pesemu.HEAP))
        self._heap = used, dict(self._sizes), {n: list(at) for n, at in self._free.items()}
        self._unknown = list(self.unknown.items)

    def save_state(self, path: str, more: tuple = ()) -> None:
        """Writes the present state to a file: every block that differs from the captured image. Call it between two runs."""
        now = {va: bytes(self.mu.mem_read(va, len(data))) for va, data in self._pristine.items()}
        self._changed.update({va: data for va, data in now.items() if data != self._pristine[va]})
        heap = bytes(self.mu.mem_read(pesemu.HEAP, self.heap_top - pesemu.HEAP))
        with gzip.open(path, 'wb', 4) as out: marshal.dump((self._changed, heap, self._sizes, self._free, self.unknown.items, more), out)

    def load_state(self, path: str) -> tuple:
        """Takes on a state written by save_state() for the same image, and makes it the one that rewind() goes back to."""
        with gzip.open(path, 'rb') as file: self._changed, heap, sizes, free, unknown, more = marshal.load(file)
        for va, data in self._changed.items():
            self._ensure(va, len(data))
            self.mu.mem_write(va, data)
        self.heap_top = pesemu.HEAP + len(heap)
        self._heap, self._unknown = (heap, sizes, free), [tuple(u) for u in unknown]
        self.checkpoint_blocks()
        self.rewind()
        return more

    def checkpoint_blocks(self) -> None:
        """The memory part of checkpoint()."""
        for va, data in self._pristine.items(): self._pristine[va] = bytes(self.mu.mem_read(va, len(data)))

    def pointer(self, va: int) -> int: return struct.unpack('<Q', self.read(va, 8))[0]

    def float_modes(self) -> collections.Counter:
        """MXCSR of every thread, without the sticky exception flags."""
        return collections.Counter(struct.unpack_from('<I', self.minidump.thread_context(t.tid), MXCSR_AT)[0] & ~0x3f for t in self.minidump.threads)


def main() -> None:
    e = MatchImage(*sys.argv[1:4])
    print('threads %d; float modes %s' % (len(e.minidump.threads), ', '.join('%#06x: %d' % x for x in e.float_modes().most_common())))


if __name__ == '__main__': main()
