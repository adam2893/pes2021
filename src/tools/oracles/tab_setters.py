#!/usr/bin/env python3
"""Tabulate small record setters by emulation: for each setter (rec in rcx, value in edx), run it on a zeroed 0x400-byte record with
value 0xFFFFFFFF and with value 1, and report the bytes it changed: offset, the bit mask the all-ones value leaves (the field's bits),
the lowest bit set by 1 (the shift), and whether 1 lands where the mask predicts (a plain bitfield store) or not (a transform).
usage: tab_setters.py <exe> <va> [...]     (pure leaf functions only: any unmapped access stops that setter and is reported)"""
import struct, sys
from unicorn import Uc, UcError, UC_ARCH_X86, UC_MODE_64
from unicorn.x86_const import UC_X86_REG_RSP, UC_X86_REG_RCX, UC_X86_REG_RDX

exe = sys.argv[1]
X = open(exe, 'rb').read()
pe = struct.unpack_from('<I', X, 0x3C)[0]
ns, oh = struct.unpack_from('<H', X, pe + 6)[0], struct.unpack_from('<H', X, pe + 20)[0]
IB = struct.unpack_from('<Q', X, pe + 24 + 24)[0]
secs = [struct.unpack_from('<8sIIIIIIHHI', X, pe + 24 + oh + 40 * i) for i in range(ns)]
mu = Uc(UC_ARCH_X86, UC_MODE_64)
mu.mem_map(IB, 0x1000)
mu.mem_write(IB, X[:0x1000])
for s in secs[:3]:  # .trace, .rdata, .data
    va, size = IB + s[2], (max(s[1], s[3]) + 0xFFF) & ~0xFFF
    mu.mem_map(va, size)
    mu.mem_write(va, X[s[4]:s[4] + min(s[3], size)])
REC, STK, RET = 0x6F1000000000, 0x6F2000000000, 0x6F3000000000
for a in (REC, STK, RET):
    mu.mem_map(a, 0x10000)
mu.mem_write(RET, b'\xf4')


def run(fn, val):
    mu.mem_write(REC, b'\0' * 0x400)
    mu.mem_write(STK + 0x8000, struct.pack('<Q', RET))
    mu.reg_write(UC_X86_REG_RSP, STK + 0x8000)
    mu.reg_write(UC_X86_REG_RCX, REC)
    mu.reg_write(UC_X86_REG_RDX, val)
    mu.emu_start(fn, RET, count=10000)
    return bytes(mu.mem_read(REC, 0x400))


for a in ' '.join(sys.argv[2:]).split():  # accepts one space-separated argument too
    fn = int(a, 16)
    try:
        full, one = run(fn, 0xFFFFFFFF), run(fn, 1)
    except UcError as e:
        print('%#x error %s' % (fn, e))
        continue
    ch = [i for i in range(0x400) if full[i] or one[i]]
    if not ch:
        print('%#x no change' % fn)
        continue
    lo, hi = min(ch), max(ch)
    w = hi - lo + 1
    m = int.from_bytes(full[lo:hi + 1], 'little')
    o = int.from_bytes(one[lo:hi + 1], 'little')
    shift = (m & -m).bit_length() - 1 if m else -1
    plain = m != 0 and o == (1 << shift)
    print('%#x offset %#x bytes %d mask %#x shift %d width %d %s (value 1 -> %#x)' % (fn, lo, w, m, shift, bin(m).count('1'),
          'bitfield' if plain else 'transform', o))
