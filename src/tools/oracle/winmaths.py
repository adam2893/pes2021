"""The Windows C runtime's maths functions for the emulation oracle: runs the bytes of a saved ucrtbase.dll image (10.0.19041.3636, the
SSE2 versions, which the game selects for a match) instead of this machine's library. Research tool; the image is never in the repository.
"""
from __future__ import annotations

import struct

from unicorn import UC_ARCH_X86, UC_MODE_64, Uc
from unicorn.x86_const import UC_X86_REG_MXCSR, UC_X86_REG_RSP, UC_X86_REG_XMM0, UC_X86_REG_XMM1

FUNCTIONS = {'sinf': 0x2fb30, 'cosf': 0x2a0d0, 'tanf': 0x30e10, 'asinf': 0x31c20, 'acosf': 0x31750, 'atanf': 0x32b20, 'expf': 0x2a9e0, 'logf': 0x2bfd0,
             'sqrtf': 0x34ce0, 'floorf': 0x337c0, 'ceilf': 0x32e10, 'atan2f': 0x32720, 'powf': 0x2da80, 'fmodf': 0x381c0}
STAMP = 0x81cf5d89  # of the library version the offsets belong to
ERROR_REPORT, RETURN_THIRD = 0x33e60, bytes.fromhex('66410f6ec0c3')  # the error reporter returns its third argument: movd xmm0, r8d; ret
BASE, STACK, STOP = 0x180000000, 0x10000000, 0x20000000


class Code:
    """Functions with up to two float arguments, called in an emulator of their own. Arguments and results are 32-bit patterns."""

    def __init__(self, image: bytes) -> None:
        self.mu = mu = Uc(UC_ARCH_X86, UC_MODE_64)
        mu.mem_map(BASE, (len(image) + 0xfff) & ~0xfff)
        mu.mem_write(BASE, bytes(image))
        mu.mem_map(STACK, 0x10000)
        mu.mem_map(STOP, 0x1000)

    def call(self, offset: int, a: int, b: int = 0, mxcsr: int = 0x1f80) -> int:
        mu, rsp = self.mu, STACK + 0x8000 - 8
        mu.reg_write(UC_X86_REG_XMM0, a)
        mu.reg_write(UC_X86_REG_XMM1, b)
        mu.reg_write(UC_X86_REG_MXCSR, mxcsr)
        mu.reg_write(UC_X86_REG_RSP, rsp)
        mu.mem_write(rsp, struct.pack('<Q', STOP))
        mu.emu_start(BASE + offset, STOP, count=100000)
        return mu.reg_read(UC_X86_REG_XMM0) & 0xffffffff


class WindowsMaths(Code):
    def __init__(self, path: str) -> None:
        image = bytearray(open(path, 'rb').read())
        pe = struct.unpack_from('<I', image, 0x3c)[0]
        if struct.unpack_from('<I', image, pe + 8)[0] != STAMP: raise ValueError(path + ': not the library version these offsets belong to')
        image[ERROR_REPORT:ERROR_REPORT + len(RETURN_THIRD)] = RETURN_THIRD
        super().__init__(image)

    def install(self, emu) -> None:
        """Answers these imports of a pesemu.Emu from the library, with the caller's floating-point mode."""
        def handler(offset):
            def h(e):
                x, y = e.mu.reg_read(UC_X86_REG_XMM0), e.mu.reg_read(UC_X86_REG_XMM1)
                v = self.call(offset, x & 0xffffffff, y & 0xffffffff, e.mu.reg_read(UC_X86_REG_MXCSR))
                e.mu.reg_write(UC_X86_REG_XMM0, x >> 32 << 32 | v)
            return h
        for name, offset in FUNCTIONS.items(): emu.import_handlers[name] = handler(offset)
