#!/usr/bin/env python3
"""Spec: Finance_Player_Value (0x141569090) of every player record of a captured EditData, run in the emulator. The values are written to a file that
tests/game/sale_value_test.cpp compares with ml::record_value (T7 W2).

powf is an import the capture does not contain. Declared stand-in: the double-precision power rounded to float. Its last bit is not established by any
evidence, so every value that uses it is computed again one unit in the last place down and up; "last bit matters" counts the players where that changes it.

usage: spec_player_value.py <exe> <edit dump> <out>      (from the repository root that holds private-reference/)
"""
from __future__ import annotations

import collections
import os
import struct
import sys

from unicorn.x86_const import UC_X86_REG_XMM0, UC_X86_REG_XMM1

sys.path.insert(0, os.path.dirname(__file__))
from pesemu import Emu  # noqa: E402
from state import PROBE61_BS, map_editdata  # noqa: E402

PLAYER_VALUE, PLAYER_SIZE, PLAYER_COUNT = 0x141569090, 0x17C, 0xD0BCE8


def main() -> int:
    exe, dump, out = sys.argv[1:4]
    edit = open(dump, 'rb').read()
    ulp, used = 0, False

    def powf(e: Emu) -> None:
        nonlocal used
        x, y = (struct.unpack('<f', struct.pack('<I', e.mu.reg_read(r) & 0xFFFFFFFF))[0] for r in (UC_X86_REG_XMM0, UC_X86_REG_XMM1))
        e.mu.reg_write(UC_X86_REG_XMM0, struct.unpack('<I', struct.pack('<f', x ** y))[0] + ulp)
        used = True

    e = Emu(exe, footprint=False)
    e.import_handlers['powf'] = powf
    map_editdata(e, PROBE61_BS, edit)  # the function holds no pointer from the capture, so any base serves

    def value(ref: int) -> int:
        r = e.call(PLAYER_VALUE, ref, 0)
        if not r.ok: raise RuntimeError('Finance_Player_Value(%#x): %s' % (ref, r.stop))
        return e.reg('rax') & 0xFFFFFFFF

    values, c = [], collections.Counter()
    for i in range(struct.unpack_from('<I', edit, PLAYER_COUNT)[0]):
        ref = struct.unpack_from('<Q', edit, i * PLAYER_SIZE + 0x2C)[0]
        ulp, used = 0, False
        v = value(ref)
        if used:
            near = set()
            for ulp in (-1, 1): near.add(value(ref))
            c['last bit matters'] += near != {v}
        values.append(v)
        c['players'] += 1
    open(out, 'w').write('\n'.join(map(str, values)) + '\n')
    print(os.path.basename(dump), dict(c))
    return 0


if __name__ == '__main__':
    sys.exit(main())
