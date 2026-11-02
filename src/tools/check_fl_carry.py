#!/usr/bin/env python3
"""Do FootballLife (FL_2026.exe) addresses hold unchanged in my PES2021.exe? Static, read-only.

usage: <pesrecomp>/.venv/bin/python -I src/tools/check_fl_carry.py <PES2021.exe> <pesrecomp/tools> <db/functions.sqlite>

1. Instruction claims quoted in RE-INVENTORY.md: decode my exe at the exact address and
   compare. A shifted .trace would put these mid-instruction or on other code.
2. Base rate: share of fl2026 seed addresses that are catalogued function starts in my exe,
   against the share for the same addresses shifted by +0x40 (a control with the same
   distribution but no claim behind it).
"""
import sqlite3, sys
sys.path.insert(0, sys.argv[2])
import x64recomp as XR                                              # noqa: E402
from capstone import Cs, CS_ARCH_X86, CS_MODE_64                    # noqa: E402

pe = XR.PE(sys.argv[1]); md = Cs(CS_ARCH_X86, CS_MODE_64)
db = sqlite3.connect(sys.argv[3])

# (FL address, expected substring of "mnemonic op_str" at exactly that address, RE-INVENTORY source)
CLAIMS = [
    (0x1414B6F72, "mov edx, 0x1877068", "1.1 edit-block alloc site"),
    (0x141264659, "cmp eax, 0xe80", "fl26reg64 original bytes 3d800e0000"),
    (0x141264B51, "mov r12d, 0x26000001", "fl26reg64 original bytes 41bc01000026"),
    (0x1414C9CC0, "and dword ptr [rcx + 0x304], 0x3fffffff", "2.x bitfield writer"),
    (0x14134E910, "cmp eax, 0x7d0", "1.2 fixture bound site, after call 0x1414c9890"),
]
print("== 1. instruction claims at FL addresses ==")
hit = 0
for a, want, src in CLAIMS:
    got = next(md.disasm(pe.read(a - pe.base, 16), a, count=1), None)
    text = "%s %s" % (got.mnemonic, got.op_str) if got else "(no decode)"
    ok = want in text
    hit += ok
    print("  0x%x  want %-42r got %-48r %s  [%s]" % (a, want, text, "MATCH" if ok else "differs", src))
print("  %d/%d match" % (hit, len(CLAIMS)))

print("== 2. fl2026 seeds landing on my catalogued starts ==")
starts = set(r[0] for r in db.execute("select pc_addr from functions"))
fl = sorted(set(r[0] for r in db.execute("select addr from seeds where build='fl2026'")))
inside = [a for a in fl if 0x140001000 <= a < 0x14252E800]
s = sum(a in starts for a in inside)
c = sum(a + 0x40 in starts for a in inside)
print("  %d distinct fl2026 addresses in .trace; %d are my catalogued starts; control (+0x40): %d" % (len(inside), s, c))
