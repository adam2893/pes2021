#!/usr/bin/env python3
# usage: pe_dis.py <va hex> [count=200] [--stop-ret]
# Replaces src/tools/analysis/dis.py (2026-11-30), which read any section and shadowed the standard module dis.
# Disassembles `count` instructions of PES2021.exe from <va> ("140fd0550  mov rax, rsp" lines, the format of the agents' .asm notes).
# Env: PES_EXE (default: the main tree's exe), PESRECOMP (x64recomp's PE reader). Run with the pesrecomp venv python.
# Only the ordinary code section (.trace) is read. Anything else, .impdata included, is refused (fail closed, CLAUDE.md hard rules).
# shortcut: relocated ordinary bodies (db/relocated_ordinary.tsv) are refused too; allow them through that list when one needs reading.
import os, sys

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
EXE = os.environ.get("PES_EXE", os.path.join(REPO, "eFootball-PES-2021/eFootball PES 2021/PES2021.exe"))
PESRECOMP = os.environ.get("PESRECOMP", "/Users/Adam/Documents/deepseek-harness/default-workspace/pesrecomp")
sys.path.insert(0, os.path.join(PESRECOMP, "tools"))
import x64recomp as XR  # noqa: E402
from capstone import CS_ARCH_X86, CS_MODE_64, Cs  # noqa: E402

args = [a for a in sys.argv[1:] if not a.startswith("--")]
stop_ret = "--stop-ret" in sys.argv
va = int(args[0], 16)
if "--callers" in sys.argv:  # pe_dis.py <va> --callers: every E8/E9 rel32 in .trace that targets <va> (direct calls and jumps only)
    pe = XR.PE(EXE)
    for s in pe.sections:
        if s["name"] != ".trace":
            continue
        base, buf = pe.base + s["vaddr"], pe.read(s["vaddr"], s["vsize"])
        i = buf.find(b"\xe8")
        while i >= 0:
            if i + 5 <= len(buf) and base + i + 5 + int.from_bytes(buf[i + 1:i + 5], "little", signed=True) == va:
                print("%x  call" % (base + i))
            i = buf.find(b"\xe8", i + 1)
        i = buf.find(b"\xe9")
        while i >= 0:
            if i + 5 <= len(buf) and base + i + 5 + int.from_bytes(buf[i + 1:i + 5], "little", signed=True) == va:
                print("%x  jmp" % (base + i))
            i = buf.find(b"\xe9", i + 1)
    sys.exit(0)
count = int(args[1]) if len(args) > 1 else 200
pe = XR.PE(EXE)
sec = next((s for s in pe.sections if pe.base + s["vaddr"] <= va < pe.base + s["vaddr"] + s["vsize"]), None)
if sec is not None and sec["name"] == ".impdata":
    # A relocated ordinary body is read only when the classifier's allowlist holds it, and only the instructions it recorded
    # (starts from the lens column, bytes checked against its sha256). Anything else in .impdata stays refused (fail closed).
    import hashlib
    row = next((l.split("\t") for l in open(os.path.join(REPO, "db/relocated_ordinary.tsv"))
                if not l.startswith("#") and int(l.split("\t")[0], 16) == va), None)
    if row is None:
        sys.exit("pe_dis.py: %x is in .impdata and not an allowlisted ordinary body: refused" % va)
    lo, hi, lens = int(row[2], 16), int(row[3], 16), row[6].strip()
    body = pe.read(lo - pe.base, hi - lo)
    if hashlib.sha256(body).hexdigest() != row[5]:
        sys.exit("pe_dis.py: %x body bytes do not match the allowlist hash: refused" % va)
    md, a = Cs(CS_ARCH_X86, CS_MODE_64), lo
    for c in lens:
        ins = next(md.disasm(body[a - lo:a - lo + int(c, 16)], a))
        print("%x  %s %s" % (ins.address, ins.mnemonic, ins.op_str))
        a += int(c, 16)
    sys.exit(0)
if sec is None or sec["name"] != ".trace":
    sys.exit("pe_dis.py: %x is in %s, not .trace: refused" % (va, sec["name"] if sec else "no section"))
end = pe.base + sec["vaddr"] + sec["vsize"]
code = pe.read(va - pe.base, min(count * 15, end - va))
md = Cs(CS_ARCH_X86, CS_MODE_64)
for n, ins in enumerate(md.disasm(code, va)):
    if n >= count:
        break
    print("%x  %s %s" % (ins.address, ins.mnemonic, ins.op_str))
    if stop_ret and ins.mnemonic in ("ret", "int3"):
        break
