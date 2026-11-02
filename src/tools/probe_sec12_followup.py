import re, struct, sys
sys.path.insert(0, sys.argv[2])
import x64recomp as XR
from capstone import Cs, CS_ARCH_X86, CS_MODE_64
pe = XR.PE(sys.argv[1]); md = Cs(CS_ARCH_X86, CS_MODE_64)
tr = [s for s in pe.sections if s["name"] == ".trace"][0]
code = pe.read(tr["vaddr"], tr["vsize"]); base = pe.base + tr["vaddr"]
lits = {0x14260ccba, 0x14260ccfa, 0x14260cd4a, 0x14260cdaa}
print("== lea refs to 'Change ControlMode' literals in .trace ==")
for m in re.finditer(rb"[\x48\x4c]\x8d[\x05\x0d\x15\x1d\x25\x2d\x35\x3d]", code):
    o = m.start(); t = base + o + 7 + struct.unpack_from("<i", code, o + 3)[0]
    if t in lits:
        print("  0x%x -> 0x%x  (wiki 0x1408a93b0 off %+d)" % (base + o, t, base + o - 0x1408a93b0))
print("== literals ==")
for l in sorted(lits):
    print("  0x%x %r" % (l, pe.read(l - pe.base, 48).split(b"\0")[0]))
print("== wiki 0x1408a93b0 context ==")
for i in md.disasm(pe.read(0x1408a93a0 - pe.base, 48), 0x1408a93a0):
    print("  0x%x %s %s" % (i.address, i.mnemonic, i.op_str))
print("== GetFoulThresholds body 0x143fa8760, linear to first ret ==")
fns = dict(XR.read_functions(pe)); print("  pdata extent ends 0x%x" % fns[0x143fa8760])
n = 0
for i in md.disasm(pe.read(0x143fa8760 - pe.base, fns[0x143fa8760] - 0x143fa8760), 0x143fa8760):
    n += 1
    if i.mnemonic.startswith("j") or i.mnemonic in ("call", "ret") or i.address >= 0x143fa8800:
        print("  0x%x %s %s" % (i.address, i.mnemonic, i.op_str))
print("  %d insns decoded inside pdata extent" % n)
