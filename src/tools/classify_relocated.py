#!/usr/bin/env python3
"""Classify .impdata bodies reached by .trace jmp stubs (functions.impl_addr). Static, read-only on the exe.

usage: <pesrecomp>/.venv/bin/python -I src/tools/classify_relocated.py <PES2021.exe> <pesrecomp/tools> <db/functions.sqlite> [allowlist.tsv]
Run after seed_db.py (it rebuilds the db). Writes tables `relocated` and `relocated_body`, replacing them, and the
allowlist db/relocated_ordinary.tsv (or the path given) that src/tools/oracle/pesemu.py reads.

Pass 1, table `relocated` (unchanged, kept for compatibility): a linear decode from each stub target until the first
`ret`, an undecodable byte, or CAP bytes. It never follows branches. Classes:
  ordinary   reaches ret, no privileged/odd instruction, first instruction is a usual prologue
  ret_odd    reaches ret but the prologue is unusual or an odd instruction appears
  no_ret     hit CAP or a non-decodable byte before any ret

Pass 2, table `relocated_body`: function boundaries, only for pass-1 `ordinary` bodies (ret_odd and no_ret are not
decoded any further: nothing is followed that is not first identified as an ordinary relocated body, guide rule 1).
Bounded recursive descent from the stub target: conditional and unconditional direct jumps are followed while they stay
inside WINDOW bytes either side of the entry and the body has at most MAX_INSNS instructions; calls are recorded, not
followed; a jump to a .trace address or to another stub target is a tail call. Decoding stops at the first odd
instruction. A body is eligible only when all of these hold (the first failure is the reason):
  - every reached byte decodes, no ODD/privileged instruction (int3 and ud2 included), no indirect jmp
    (jump tables are not modelled), no instruction overlaps another and the instructions tile [lo, hi) with no gap;
  - every direct call / tail jump goes to a .trace function start (functions table), to a .trace import thunk of a pure
    CRT routine (CRT_PURE, user decisions 2026-12-03 and 2026-12-24), or to the entry of another eligible
    body; a .trace start that is itself a stub counts as its body (fixpoint: a call into a non-eligible body makes the
    caller non-eligible);
  - [lo, hi) overlaps no other descended body and no linear extent of a ret_odd / no_ret body;
  - the stub is exactly `jmp rel32` (E9) to the body.
Indirect calls (through the import table, vtables) are allowed and counted: they cannot be bounded statically, and the
oracle checks every block it executes in .impdata at run time.
sha256 is over the instruction bytes in address order (= the bytes of [lo, hi), since they tile it).
Allowlist line: body stub lo hi n_insns sha256 lens, where lens is one hex digit per instruction (x86 length 1..15) in
address order from lo, so the instruction starts are lo + running sum. The header carries the exe's SHA-256.
"""
import hashlib, os, sqlite3, sys
sys.path.insert(0, sys.argv[2])
import x64recomp as XR                                              # noqa: E402
from capstone import Cs, CS_ARCH_X86, CS_MODE_64, x86_const as X86  # noqa: E402

CAP = 0x1000
ODD = {"in", "out", "hlt", "cli", "sti", "int", "into", "iretq", "sysenter", "syscall", "rdtsc", "cpuid", "pushfq", "popfq"}
PRIV = {"int1", "int3", "ud0", "ud1", "ud2", "iret", "iretd", "sysret", "sysexit", "swapgs", "rdmsr", "wrmsr", "rdpmc", "rdtscp",
        "lgdt", "lidt", "lldt", "ltr", "sgdt", "sidt", "sldt", "str", "lmsw", "smsw", "clts", "invd", "wbinvd", "invlpg", "invpcid",
        "xsetbv", "xgetbv", "rdrand", "rdseed", "pushf", "popf", "insb", "insw", "insd", "outsb", "outsw", "outsd", "ljmp", "lcall",
        "retf", "retfq", "enter", "vmcall", "vmlaunch", "vmresume", "vmxoff", "rsm", "monitor", "mwait", "getsec", "xabort", "xbegin",
        "xend", "rdpid", "rdfsbase", "rdgsbase", "wrfsbase", "wrgsbase", "lsl", "lar", "verr", "verw", "arpl", "pause"}
PROLOGUE = ("push", "sub", "mov", "lea", "xor", "test", "cmp", "movzx", "movsxd", "jmp")
WINDOW, MAX_INSNS = 0x4000, 4000

EXE = sys.argv[1]
pe = XR.PE(EXE); md = Cs(CS_ARCH_X86, CS_MODE_64)
db = sqlite3.connect(sys.argv[3])
OUT = sys.argv[4] if len(sys.argv) > 4 else os.path.join(os.path.dirname(os.path.abspath(sys.argv[3])), "relocated_ordinary.tsv")
starts = set(r[0] for r in db.execute("select pc_addr from functions"))

# ---- pass 1: linear, unchanged ----
rows = []
for stub, tgt in db.execute("select pc_addr, impl_addr from functions where impl_addr is not null"):
    n, end, odd, first = 0, None, 0, None
    for i in md.disasm(pe.read(tgt - pe.base, CAP), tgt):
        n += 1
        first = first or i.mnemonic
        if i.mnemonic in ODD:
            odd += 1
        if i.mnemonic == "ret":
            end = i.address + i.size
            break
    cls = "no_ret" if end is None else ("ordinary" if odd == 0 and first.startswith(PROLOGUE) else "ret_odd")
    rows.append((stub, tgt, int(tgt in starts), cls, n, (end - tgt) if end else None, first, odd))
db.execute("drop table if exists relocated")
db.execute("create table relocated (stub integer, body integer primary key, catalogued integer, class text, "
           "insns integer, first_ret_len integer, first_mnemonic text, odd integer)")
db.executemany("insert into relocated values (?,?,?,?,?,?,?,?)", rows)
db.commit()
print("class      catalogued  uncatalogued")
for cls, a, b in db.execute("select class, sum(catalogued), sum(1-catalogued) from relocated group by class order by class"):
    print("  %-10s %6d %12d" % (cls, a, b))
print("first mnemonics (uncatalogued, top 8):",
      db.execute("select group_concat(m||'='||c, ' ') from (select first_mnemonic m, count(*) c from relocated "
                 "where catalogued=0 group by m order by c desc limit 8)").fetchone()[0])

# ---- pass 2: bounded recursive descent over pass-1 ordinary bodies ----
imp = next(s for s in pe.sections if s["name"] == ".impdata")
trc = next(s for s in pe.sections if s["name"] == ".trace")
IMP_LO, IMP_HI = pe.base + imp["vaddr"], pe.base + imp["vaddr"] + imp["vsize"]
TRC_LO, TRC_HI = pe.base + trc["vaddr"], pe.base + trc["vaddr"] + trc["vsize"]
stub_of = {r[1]: r[0] for r in rows}            # body -> stub
body_of_stub = {r[0]: r[1] for r in rows}       # stub -> body
md2 = Cs(CS_ARCH_X86, CS_MODE_64); md2.detail = True
JMP = {"jmp"}
JCC = {"jo", "jno", "jb", "jae", "je", "jne", "jbe", "ja", "js", "jns", "jp", "jnp", "jl", "jge", "jle", "jg", "jrcxz", "jecxz",
       "loop", "loope", "loopne"}


def imm_target(i):
    op = i.operands[0] if i.operands else None
    return op.imm if op is not None and op.type == X86.X86_OP_IMM else None


OBJ = {}    # address -> decoded instruction (pass 2)
WRITE = 2   # capstone CS_AC_WRITE
RSP, RBP, R11, RAX = X86.X86_REG_RSP, X86.X86_REG_RBP, X86.X86_REG_R11, X86.X86_REG_RAX
WIDE = {}
for r64, subs in (("rax", "eax ax al ah"), ("rbx", "ebx bx bl bh"), ("rcx", "ecx cx cl ch"), ("rdx", "edx dx dl dh"),
                  ("rsi", "esi si sil"), ("rdi", "edi di dil"), ("rbp", "ebp bp bpl"), ("rsp", "esp sp spl")):
    for x in subs.split() + [r64]: WIDE[x] = r64
for n in range(8, 16):
    for x in ("r%d" % n, "r%dd" % n, "r%dw" % n, "r%db" % n): WIDE[x] = "r%d" % n
ARITH = {"mov", "movabs", "lea", "xor", "or", "and", "add", "sub", "not", "neg", "shl", "shr", "sar", "rol", "ror", "inc", "dec", "imul"}


def mutation(addrs):
    """The first sign of protector mutation in a body's instructions (address order), or None. Fail closed: patterns that MSVC
    x64 output does not produce in ordinary functions (FINDINGS 2026-11-25: 0x144B22560 is mutated, xchg [rsp] returns)."""
    seq = [OBJ[a] for a in addrs]
    for k, i in enumerate(seq):
        m, ops = i.mnemonic, i.operands
        if m.split()[-1] == "ret" and ops: return "mut:ret_imm"
        if m in ("stc", "cmc", "clc"): return "mut:carry_flag_op"
        if m == "xchg" and any(o.type == X86.X86_OP_MEM and o.mem.base == RSP for o in ops): return "mut:xchg_stack"
        if m == "push" and ops and ops[0].type == X86.X86_OP_IMM: return "mut:push_imm"
        if m in ("call", "jmp") and ops and ops[0].type == X86.X86_OP_MEM and ops[0].mem.base == RSP: return "mut:stack_target"
        for o in ops:
            if o.type == X86.X86_OP_REG and o.reg == RSP and o.access & WRITE:
                src = ops[1] if len(ops) > 1 else None
                ok = (m in ("add", "sub") and src is not None and (src.type == X86.X86_OP_IMM or (m == "sub" and src.type == X86.X86_OP_REG and src.reg == RAX))) \
                    or (m == "mov" and src is not None and src.type == X86.X86_OP_REG and src.reg in (RBP, R11)) \
                    or (m == "lea" and src is not None and src.type == X86.X86_OP_MEM and src.mem.base in (RBP, R11) and src.mem.index == 0)
                if not ok: return "mut:rsp_arith"
            if o.type == X86.X86_OP_MEM and o.mem.base not in (0, X86.X86_REG_RIP) and not -0x1000000 < o.mem.disp < 0x20000000:
                return "mut:opaque_disp"   # [reg - 0x6E1DFC2B] after sub reg, -0x6E1DFC2B; image RVAs stay below 0x20000000
            if o.type == X86.X86_OP_MEM and o.mem.base == RSP and o.mem.disp == 0 and o.mem.index == 0 and o.access & WRITE:
                return "mut:write_rsp0"
        if m in ("mov", "movabs") and len(ops) == 2 and ops[0].type == X86.X86_OP_REG and ops[1].type == X86.X86_OP_IMM and k + 1 < len(seq):
            j = seq[k + 1]
            if j.mnemonic in ("xor", "or", "and", "add", "sub", "not", "neg") and j.operands and j.operands[0].type == X86.X86_OP_REG \
                    and WIDE.get(j.reg_name(j.operands[0].reg)) == WIDE.get(i.reg_name(ops[0].reg)) \
                    and (j.mnemonic in ("not", "neg") or j.operands[1].type == X86.X86_OP_IMM):
                return "mut:const_chain"
        if m == "call" and ops and ops[0].type == X86.X86_OP_REG:
            r = WIDE.get(i.reg_name(ops[0].reg))
            for w in reversed(seq[max(0, k - 8):k]):
                if r in {WIDE.get(w.reg_name(x)) for x in w.regs_access()[1]}:
                    if w.mnemonic in ARITH and not any(o.type == X86.X86_OP_MEM for o in w.operands if w.mnemonic != "lea") \
                            and not (w.mnemonic == "mov" and w.operands[1].type == X86.X86_OP_REG):
                        return "mut:opaque_target"
                    break
    return None


def descend(entry):
    """-> (insns {addr: bytes}, calls set, tails set, n_indirect_calls, leaders set, reason or None)."""
    lo_w, hi_w = max(entry - WINDOW, IMP_LO), min(entry + WINDOW, IMP_HI)
    buf = pe.read(lo_w - pe.base, hi_w - lo_w)
    insns, calls, tails, leaders, icalls = {}, set(), set(), {entry}, 0
    work = [entry]
    while work:
        a = work.pop()
        while a not in insns:
            if not lo_w <= a < hi_w:
                return insns, calls, tails, icalls, leaders, "jump_out_of_window"
            if len(insns) >= MAX_INSNS:
                return insns, calls, tails, icalls, leaders, "insn_cap"
            i = next(md2.disasm(buf[a - lo_w:a - lo_w + 15], a, 1), None)
            if i is None:
                return insns, calls, tails, icalls, leaders, "undecodable"
            insns[a] = bytes(i.bytes)
            OBJ[a] = i
            m = i.mnemonic
            if m in ODD or m in PRIV or m.startswith(("rep in", "rep out", "rep ins", "rep outs")):
                return insns, calls, tails, icalls, leaders, "odd:" + m
            if m.split()[-1] == "ret":
                break
            if m == "call":
                t = imm_target(i)
                if t is None: icalls += 1
                else: calls.add(t)
                a += i.size
                continue
            if m in JMP or m in JCC:
                t = imm_target(i)
                if t is None:
                    return insns, calls, tails, icalls, leaders, "indirect_jmp"
                if (t != entry and t in stub_of) or not IMP_LO <= t < IMP_HI:
                    tails.add(t)
                else:
                    leaders.add(t)
                    work.append(t)
                if m in JMP: break
                a += i.size
                leaders.add(a)
                continue
            a += i.size
    return insns, calls, tails, icalls, leaders, None


info = {}   # body -> dict
for stub, body, cat, cls, *_ in rows:
    d = {"stub": stub, "lo": body, "hi": body, "insns": {}, "calls": set(), "tails": set(), "icalls": 0, "blocks": 0, "reason": None}
    info[body] = d
    if cls != "ordinary":
        d["reason"] = "linear_" + cls
        continue
    insns, calls, tails, icalls, leaders, why = descend(body)
    d.update(insns=insns, calls=calls, tails=tails, icalls=icalls, blocks=len(leaders))
    if insns:
        d["lo"], d["hi"] = min(insns), max(a + len(b) for a, b in insns.items())
    if why is None:
        s = sorted(insns)
        why = mutation(s)
    if why is None:
        for x, y in zip(s, s[1:]):
            if x + len(insns[x]) > y: why = "overlapping_insns"; break
            if x + len(insns[x]) < y: why = "gap"; break
    if why is None and pe.read(stub - pe.base, 5) != b"\xe9" + ((body - stub - 5) & 0xFFFFFFFF).to_bytes(4, "little"):
        why = "stub_not_jmp_rel32"
    d["reason"] = why

# overlap: descended extents of ordinary bodies, linear extents of the others
ext = []
for stub, body, cat, cls, n, frl, *_ in rows:
    d = info[body]
    if cls == "ordinary": ext.append((d["lo"], d["hi"], body))
    else: ext.append((body, body + (frl or CAP), body))
ext.sort()
hi_so_far, hi_body = 0, None
for lo, hi, b in ext:
    if lo < hi_so_far:
        for x in (b, hi_body):
            if info[x]["reason"] is None: info[x]["reason"] = "overlap"
    if hi > hi_so_far: hi_so_far, hi_body = hi, b


# Calls through a .trace import thunk (exactly `jmp qword ptr [rip + disp32]`, FF 25) to one of these C runtime routines count as
# library calls (user decision 2026-12-03). The slot is in the original import table in .rdata, which the file holds as hint/name
# RVAs (the loader fills it at run time; the oracle names slots the same way, emu_autoselect.py). Only the static name is read.
# sqrtf (user decision 2026-12-24) is pure except for a negative number, where the library also sets errno and the floating-point
# control word: pesemu.py stops there.
# shortcut: pure routines only; extend the set when a body needs another.
CRT_PURE = {"memset", "memcpy", "memmove", "memcmp", "strlen", "wcslen", "strcmp", "strncmp", "sqrtf"}


def crt_thunk(t):
    """The routine's name when t is an import thunk to a CRT_PURE routine, else None."""
    b = pe.read(t - pe.base, 6)
    if b[:2] != b"\xff\x25": return None
    slot = t + 6 + int.from_bytes(b[2:6], "little", signed=True)
    v = int.from_bytes(pe.read(slot - pe.base, 8), "little")
    if v == 0 or v >> 31: return None                   # not a hint/name RVA
    name = pe.read(v + 2, 64).split(b"\0")[0].decode("ascii", "replace")
    return name if name in CRT_PURE else None


def target_ok(t, elig):
    """None when the call/tail target is acceptable given the current eligible set, else a reason."""
    if TRC_LO <= t < TRC_HI:
        if t not in starts: return None if crt_thunk(t) else "target_not_function_start"
        if t in body_of_stub and body_of_stub[t] not in elig: return "calls_ineligible_body"
        return None
    if IMP_LO <= t < IMP_HI:
        return None if t in elig else "calls_non_body_impdata"
    return "target_outside_code"


elig = {b for b, d in info.items() if d["reason"] is None}
n_mut = sum(1 for d in info.values() if (d["reason"] or "").startswith("mut:"))
changed = True
while changed:
    changed = False
    for b in sorted(elig):
        d = info[b]
        for t in sorted(d["calls"] | d["tails"]):
            r = target_ok(t, elig)
            if r:
                d["reason"] = "%s:%#x" % (r, t)
                elig.discard(b)
                changed = True
                break

db.execute("drop table if exists relocated_body")
db.execute("create table relocated_body (body integer primary key, stub integer, lo integer, hi integer, insns integer, "
           "blocks integer, sha256 text, eligible integer, reason text, indirect_calls integer, calls text, tails text)")
out = []
for b, d in sorted(info.items()):
    s = sorted(d["insns"])
    sha = hashlib.sha256(b"".join(d["insns"][a] for a in s)).hexdigest() if s else None
    db.execute("insert into relocated_body values (?,?,?,?,?,?,?,?,?,?,?,?)",
               (b, d["stub"], d["lo"], d["hi"], len(s), d["blocks"], sha, int(b in elig), d["reason"], d["icalls"],
                " ".join("%x" % t for t in sorted(d["calls"])), " ".join("%x" % t for t in sorted(d["tails"]))))
    if b in elig:
        out.append("%x\t%x\t%x\t%x\t%d\t%s\t%s\n" % (b, d["stub"], d["lo"], d["hi"], len(s), sha,
                                                    "".join("%x" % len(d["insns"][a]) for a in s)))
db.commit()
exe_sha = hashlib.sha256(open(EXE, "rb").read()).hexdigest()
with open(OUT, "w", encoding="utf-8") as f:
    f.write("# relocated ordinary bodies the oracle may execute (classify_relocated.py; exe sha256 %s)\n" % exe_sha)
    f.write("# body\tstub\tlo\thi\tn_insns\tsha256\tlens (one hex digit per instruction from lo)\n")
    f.writelines(out)
print("relocated_body: %d eligible of %d (mutation checks excluded %d)" % (len(elig), len(info), n_mut))
for r, c in db.execute("select case when instr(reason, ':') and reason not like 'odd:%' and reason not like 'mut:%' then substr(reason, 1, instr(reason, ':') - 1) "
                       "else coalesce(reason, 'eligible') end r, count(*) from relocated_body group by r order by count(*) desc"):
    print("  %-28s %5d" % (r, c))
