#!/usr/bin/env python3
"""pesemu: allowlisted ordinary relocated bodies run; everything else in .impdata is refused (fail closed).

usage: <pesrecomp>/.venv/bin/python -I tests/tools/pesemu_relocated_test.py [PES2021.exe]   (exit 0 ok, 1 fail, 77 no exe)
Bodies used (read from the exe's disassembly, 2026-11-28):
  0x144ACACE0 (stub 0x141509C00): sub rsp,28; movzx ecx,word [rcx]; call 0x1414CB2E0; cmp eax,7B; mov ecx,7; cmovl ecx,eax; ...; ret
  0x15B7FE350 (stub 0x1422B0C60): stores a pointer to a .data global, calls stub 0x1422B7E80 (body 0x15B804E70, which stores another),
                                  returns lea rax,[rip-0x181FFB1E]
  0x143D1BDB0 (stub 0x1400DBE20): pass-1 class ret_odd, not allowlisted
"""
import os, struct, sys

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
EXE = sys.argv[1] if len(sys.argv) > 1 else os.path.join(REPO, "eFootball-PES-2021/eFootball PES 2021/PES2021.exe")
if not os.path.exists(EXE) or not os.path.exists(os.path.join(REPO, "db/relocated_ordinary.tsv")):
    print("pesemu_relocated: skipped (exe or db/relocated_ordinary.tsv missing)")
    sys.exit(77)
sys.path.insert(0, os.path.join(REPO, "src/tools/oracle"))
import pesemu  # noqa: E402

fails = []


def check(what, cond, detail=""):
    print("%s %s %s" % ("ok  " if cond else "FAIL", what, detail))
    if not cond: fails.append(what)


CLAMP, CLAMP_STUB, KEY_FN = 0x144ACACE0, 0x141509C00, 0x1414CB2E0
OUTER_STUB, OUTER, INNER = 0x1422B0C60, 0x15B7FE350, 0x15B804E70
ODD_BODY, ODD_STUB = 0x143D1BDB0, 0x1400DBE20

# protector-mutated bodies stay out of the allowlist (0x144B22560: FINDINGS 2026-11-25; 0x14418DEF0: [r12 - 0x6E1DFC2B] stack games)
allowed = {int(l.split("\t")[0], 16) for l in open(os.path.join(REPO, "db/relocated_ordinary.tsv")) if not l.startswith("#")}
for b in (0x144B22560, 0x14418DEF0):
    check("mutated body %#x not allowlisted" % b, b not in allowed)

e = pesemu.Emu(EXE, footprint=False)
check("allowlist opened", "allowlisted relocated bodies executable" in e.relocated_note, e.relocated_note)
reg = e.alloc(16)
e.write(reg, struct.pack("<H", 0x21))
key = {}
e.replace(KEY_FN, lambda em: em.reg("rax", key["v"]))

# (a) an ordinary body runs and returns its value: key < 0x7B -> key, else 7
for v, want in ((5, 5), (0x7A, 0x7A), (0x7B, 7), (200, 7)):
    key["v"] = v
    r = e.call(CLAMP, reg, max_insns=1000, timeout_us=10_000_000)
    check("clamp(%#x)" % v, r.ok and r.rax & 0xFFFFFFFF == want and r.footprint.relocated == {CLAMP}, "%s rax=%#x" % (r.stop, r.rax))
key["v"] = 9
r = e.call(CLAMP_STUB, reg, max_insns=1000)
check("clamp through its stub", r.ok and r.rax & 0xFFFFFFFF == 9, r.stop)

# (b) nested: body -> .trace stub -> another allowlisted body, executed through
r = e.call(OUTER_STUB, max_insns=1000)
g1, g2 = 0x15B7FE362 - 0x17FFFAC2, 0x15B804E7E - 0x17F6A296      # rip-relative store targets (.data)
check("nested returns", r.ok and r.rax == 0x15B7FE36E - 0x181FFB1E and r.footprint.relocated == {OUTER, INNER},
      "%s rax=%#x bodies=%s" % (r.stop, r.rax, sorted(map(hex, r.footprint.relocated))))
check("nested stores", struct.unpack("<QQ", e.read(g1, 8) + e.read(g2, 8)) == (0x15B7FE35B - 0x18BBEA1B, 0x15B804E77 - 0x18BC47A7))

# (c) refusals: a ret_odd body (direct and through its stub), a non-instruction-start of an allowlisted body
for at in (ODD_BODY, ODD_STUB):
    r = e.call(at, max_insns=1000)
    check("ret_odd body refused via %#x" % at, not r.ok and "refused" in r.stop and not r.footprint.relocated, r.stop)
r = e.call(CLAMP + 1, reg, max_insns=1000)
check("mid-instruction entry refused", not r.ok and "not an instruction start" in r.stop, r.stop)

# (d) identity: a corrupted body byte stops the run; restoring it runs again
orig = e.read(CLAMP + 0xE, 1)                                     # the 0x7B of cmp eax, 0x7B
e.write(CLAMP + 0xE, b"\x7c")
r = e.call(CLAMP, reg, max_insns=1000)
check("corrupted body refused", not r.ok and "differ from the allowlist sha256" in r.stop, r.stop)
e.write(CLAMP + 0xE, orig)
key["v"] = 3
r = e.call(CLAMP, reg, max_insns=1000)
check("restored body runs", r.ok and r.rax & 0xFFFFFFFF == 3, r.stop)

# (e) sqrtf (allowed since 2026-12-24): a negative number, for which the library does more than return a value, stops the run whatever answers the import
e.import_handlers["sqrtf"] = lambda em: None
stub = next(at for at, name in e.stub_name.items() if name == "sqrtf")
for bits, fine in ((0x40800000, True), (0, True), (0x80000000, True), (0x7F800000, True), (0x7FC00000, True), (0xFFC00000, True),
                   (0x80000001, False), (0xC0800000, False), (0xFF800000, False)):
    e.mu.reg_write(pesemu.UC_X86_REG_XMM0, bits)
    r = e.call(stub, max_insns=10)
    check("sqrtf(%#010x) %s" % (bits, "runs" if fine else "refused"), r.ok == fine and (fine or r.stop == "import sqrtf: negative argument"), r.stop)
del e

# identity: an exe whose SHA-256 is not the pinned one opens nothing (simulated by changing the pin)
pesemu.PINNED_SHA256, pin = "0" * 64, pesemu.PINNED_SHA256
e = pesemu.Emu(EXE, footprint=True)
pesemu.PINNED_SHA256 = pin
check("pin mismatch opens nothing", "not executable" in e.relocated_note, e.relocated_note)
r = e.call(CLAMP, e.alloc(16), max_insns=1000)
check("pin mismatch refuses", not r.ok and "not executable" in r.stop, r.stop)
del e

print("pesemu_relocated: %d failed" % len(fails))
sys.exit(1 if fails else 0)
