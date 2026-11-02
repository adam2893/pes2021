#!/usr/bin/env python3
"""Guide section 12 open rows, static only. Read-only on the exe.

usage: <pesrecomp>/.venv/bin/python -I src/tools/check_sec12.py <PES2021.exe> <pesrecomp/tools>

a. wiki debug strings: is there a rip-relative reference to the literal near the wiki address?
b. relocated stubs: 5-byte jmp into .impdata; does the target decode like an ordinary function?
c. PE version resource strings (FileVersion / ProductVersion).
"""
import hashlib, re, sys

EXE, PESRECOMP_TOOLS = sys.argv[1], sys.argv[2]
sys.path.insert(0, PESRECOMP_TOOLS)
import x64recomp as XR                                  # noqa: E402  (pesrecomp PE model)
from capstone import Cs, CS_ARCH_X86, CS_MODE_64        # noqa: E402
from capstone.x86 import X86_OP_MEM, X86_REG_RIP        # noqa: E402

PINNED = "58964c5a56dd5c4be2aa54a91444ed4fae61e899a1983f088bf5110167945ad9"
data = open(EXE, "rb").read()
sha = hashlib.sha256(data).hexdigest()
print("exe sha256", sha, "PINNED" if sha == PINNED else "MISMATCH - stop")
if sha != PINNED:
    sys.exit(1)

pe = XR.PE(EXE)
md = Cs(CS_ARCH_X86, CS_MODE_64); md.detail = True
fns = XR.read_functions(pe)
starts = set(a for a, _ in fns)


def sec(va):
    r = va - pe.base
    for s in pe.sections:
        if s["vaddr"] <= r < s["vaddr"] + max(s["vsize"], s["rsize"]):
            return s["name"]
    return "?"


def file_to_va(off):
    for s in pe.sections:
        if s["paddr"] <= off < s["paddr"] + s["rsize"]:
            return pe.base + s["vaddr"] + off - s["paddr"]
    return None


def rip_target(ins):
    for op in ins.operands:
        if op.type == X86_OP_MEM and op.mem.base == X86_REG_RIP:
            return ins.address + ins.size + op.mem.disp
    return None


# a. Strings. Decode every start offset in a +-64 byte window: an exact window decode is
# order-independent and does not trust a guessed instruction boundary.
print("\n== a. wiki debug strings ==")
WIKI = ((0x14210DDD2, b"Kick Action Decided"), (0x1406F0BE4, b"SetLyaer"),
        (0x1406E6064, b"ragdoll_Ayashii"), (0x1408A93B0, b"Change ControlMode"))
for wiki, text in WIKI:
    lits = set()
    for m in re.finditer(re.escape(text), data):
        va = file_to_va(m.start())
        if va and sec(va) == ".rdata":
            lits.add(va)
    refs = set()
    for start in range(wiki - 64, wiki + 64):
        for ins in md.disasm(pe.read(start - pe.base, 15), start, count=1):
            t = rip_target(ins)
            if t in lits:
                refs.add((ins.address, ins.size, ins.mnemonic, ins.op_str))
    print("  %-22r wiki 0x%x  literals %s" % (text.decode(), wiki, [hex(v) for v in sorted(lits)]))
    for a, n, mn, ops in sorted(refs):
        rel = "ENDS AT WIKI" if a + n == wiki else ("STARTS AT WIKI" if a == wiki else "off %+d" % (a - wiki))
        print("     ref 0x%x %s %s  (%s)" % (a, mn, ops, rel))
    print("     verdict:", "PASS" if refs else "FAIL (no rip-relative ref within 64 bytes)")

# b. Stubs.
print("\n== b. relocated stubs ==")
for name, stub in (("ScoreToSeverity", 0x1405B6800), ("GetFoulThresholds", 0x1405B82E0)):
    ins = next(md.disasm(pe.read(stub - pe.base, 16), stub, count=1))
    tgt = int(ins.op_str, 16) if ins.mnemonic == "jmp" and ins.op_str.startswith("0x") else None
    print("  %s 0x%x: %s %s (len %d) in-pdata-start=%s" % (name, stub, ins.mnemonic, ins.op_str, ins.size, stub in starts))
    if tgt is None:
        print("     verdict: FAIL (not a direct jmp)"); continue
    print("     target 0x%x section %s pdata-start=%s" % (tgt, sec(tgt), tgt in starts))
    body, end = [], None
    for i in md.disasm(pe.read(tgt - pe.base, 0x800), tgt):
        body.append(i)
        if i.mnemonic in ("ret", "int3", "ud2") or (i.mnemonic == "jmp" and len(body) > 1):
            end = i; break
        if len(body) >= 400:
            break
    for i in body[:8]:
        print("       0x%x  %s %s" % (i.address, i.mnemonic, i.op_str))
    if end is not None:
        print("       ... 0x%x  %s %s  (%d insns)" % (end.address, end.mnemonic, end.op_str, len(body)))
    bad = [i for i in body if i.mnemonic in ("in", "out", "hlt", "(bad)") or i.mnemonic.startswith("int") and i.mnemonic != "int3"]
    ok = sec(tgt) == ".impdata" and ins.size == 5 and end is not None and end.mnemonic == "ret" and not bad
    print("     verdict:", "PASS" if ok else "CHECK BY HAND", "(terminator %s, odd insns %d)" % (end.mnemonic if end else None, len(bad)))

# c. Version resource: UTF-16 key, padding, UTF-16 value.
print("\n== c. version resource ==")
for key in ("FileVersion", "ProductVersion", "ProductName", "OriginalFilename"):
    for m in re.finditer(key.encode("utf-16-le") + rb"\x00\x00(?:\x00\x00)?((?:[\x20-\x7e]\x00){1,64})", data):
        print("  %s = %s  (file 0x%x)" % (key, m.group(1).decode("utf-16-le"), m.start()))
