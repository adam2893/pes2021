#!/usr/bin/env python3
"""Byte signatures for named functions and sites, so names can be found again in another build.

usage:
  <pesrecomp>/.venv/bin/python -I src/tools/sigs.py make <PES2021.exe> <pesrecomp> <db/functions.sqlite>
      write sig columns into the db and db/sigs.tsv (pinned exe only)
  <pesrecomp>/.venv/bin/python -I src/tools/sigs.py find <any.exe> <pesrecomp> [db/sigs.tsv]
      report each signature's match count and address in that exe

A signature is the instruction bytes from the entry (stubs: the .impdata body; sites: the site),
with relative branch targets, RIP-relative displacements and 64-bit immediates that look like
image addresses replaced by ??. It grows by whole instructions until it matches exactly once in
.trace + .impdata (guide 9.2 rule 2), up to 96 bytes. No unique prefix means no signature.
"""
import os, re, sqlite3, sys

MODE, EXE, PESRECOMP = sys.argv[1:4]
REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(PESRECOMP, "tools"))
import x64recomp as XR                                              # noqa: E402
from capstone import CS_ARCH_X86, CS_MODE_64, Cs, x86_const as X86  # noqa: E402

MIN_LEN, MAX_LEN = 12, 96
# shortcut: functions with a duplicate body get no signature; anchor them through a unique caller when one is needed.
pe = XR.PE(EXE)
regions = []                                                         # (base va, bytes) for code sections
for s in pe.sections:
    if s["name"] in (".trace", ".impdata"):
        regions.append((pe.base + s["vaddr"], pe.read(s["vaddr"], s["vsize"])))


def to_regex(sig):
    return re.compile(b"".join(b"." if t == "??" else re.escape(bytes.fromhex(t)) for t in sig.split()), re.S)


def matches(sig, limit=3):
    out, rx = [], to_regex(sig)
    for base, buf in regions:
        for m in rx.finditer(buf):
            out.append(base + m.start())
            if len(out) >= limit:
                return out
    return out


def read(va, n):
    for base, buf in regions:
        if base <= va < base + len(buf):
            return buf[va - base:va - base + n]
    return b""


def tokens_for(va, limit):
    """Masked byte tokens for the instructions at va, one list per instruction."""
    md = Cs(CS_ARCH_X86, CS_MODE_64)
    md.detail = True
    out, used = [], 0
    for ins in md.disasm(read(va, limit + 16), va):
        if used >= limit:
            break
        raw, mask = bytes(ins.bytes), [False] * ins.size
        if ins.disp_size and any(op.type == X86.X86_OP_MEM and op.mem.base == X86.X86_REG_RIP for op in ins.operands):
            mask[ins.disp_offset:ins.disp_offset + ins.disp_size] = [True] * ins.disp_size
        if ins.imm_size and (ins.group(X86.X86_GRP_JUMP) or ins.group(X86.X86_GRP_CALL) or ins.group(X86.X86_GRP_BRANCH_RELATIVE)
                             or (ins.imm_size == 8 and any(op.type == X86.X86_OP_IMM and 0x140000000 <= op.imm < 0x160000000 for op in ins.operands))):
            mask[ins.imm_offset:ins.imm_offset + ins.imm_size] = [True] * ins.imm_size
        out.append(["??" if m else "%02X" % b for b, m in zip(raw, mask)])
        used += ins.size
        if ins.mnemonic in ("ret", "int3"):
            break
    return out


def known_sigs(path):
    """{(kind, address): (signature address, sig or None)} of an earlier run. The exe is pinned, so a signature found once stays valid; only new names are searched
    (a full search takes a quarter of an hour). Delete db/sigs.tsv to search everything again."""
    out = {}
    if os.path.exists(path):
        for line in open(path, encoding="utf-8"):
            c = line.rstrip("\n").split("\t")
            if c[0] == "#none": out[c[1], int(c[2], 16)] = (int(c[3], 16), None)
            elif len(c) == 5 and not line.startswith("#"): out[c[0], int(c[2], 16)] = (int(c[3], 16), c[4])
    return out


def make_sig(va, limit):
    toks = []
    for ins in tokens_for(va, min(limit, MAX_LEN)):
        toks += ins
        if len(toks) >= MIN_LEN and sum(t != "??" for t in toks) >= 6:
            sig = " ".join(toks)
            if matches(sig, 2) == [va]:
                return sig
    return None


if MODE == "make":
    DB = sys.argv[4]
    db = sqlite3.connect(DB)
    for table, col in (("functions", "sig"), ("functions", "sig_addr"), ("data", "sig")):
        if col not in [r[1] for r in db.execute("pragma table_info(%s)" % table)]:
            db.execute("alter table %s add column %s %s" % (table, col, "integer" if col == "sig_addr" else "text"))
    rows, missing = [], []
    known = known_sigs(os.path.join(REPO, "db/sigs.tsv"))
    def sig_for(kind, addr, at, limit):
        k = known.get((kind, addr))
        return k[1] if k and k[0] == at else make_sig(at, limit)
    for pc, impl, size, name in db.execute("select pc_addr, impl_addr, size, name from functions where name is not null order by pc_addr").fetchall():
        at, limit = (impl, MAX_LEN) if impl else (pc, size or MAX_LEN)
        sig = sig_for("function", pc, at, limit)
        db.execute("update functions set sig=?, sig_addr=? where pc_addr=?", (sig, at if sig else None, pc))
        (rows if sig else missing).append(("function", name, pc, at, sig))
    for addr, name in db.execute("select addr, name from data where kind='site' order by addr").fetchall():
        sig = sig_for("site", addr, addr, MAX_LEN)
        db.execute("update data set sig=? where addr=?", (sig, addr))
        (rows if sig else missing).append(("site", name, addr, addr, sig))
    db.commit()
    with open(os.path.join(REPO, "db/sigs.tsv"), "w", encoding="utf-8") as f:
        f.write("# kind\tname\taddr\tsig_addr\tsig   (sigs.py make; PES2021.exe 58964c5a...; sig matches once at sig_addr)\n")
        for kind, name, a, at, sig in rows:
            f.write("%s\t%s\t0x%x\t0x%x\t%s\n" % (kind, name, a, at, sig))
        for kind, name, a, at, _ in missing:
            f.write("#none\t%s\t0x%x\t0x%x\t%s\n" % (kind, a, at, name))
    print("signatures: %d unique, %d without a unique prefix" % (len(rows), len(missing)))
    for kind, name, a, at, _ in missing:
        print("  no sig: %s %s 0x%x" % (kind, name, at))
elif MODE == "find":
    path = sys.argv[4] if len(sys.argv) > 4 else os.path.join(REPO, "db/sigs.tsv")
    once = 0
    for line in open(path, encoding="utf-8"):
        if line.startswith("#") or not line.strip():
            continue
        kind, name, a, at, sig = line.rstrip("\n").split("\t")
        hits = matches(sig, 3)
        once += len(hits) == 1
        state = "once" if len(hits) == 1 else ("missing" if not hits else "ambiguous")
        moved = "" if len(hits) != 1 or hits[0] == int(at, 16) else " (moved from %s)" % at
        print("%-9s %-55s %s%s" % (state, name, " ".join("0x%x" % h for h in hits), moved))
    print("found exactly once: %d" % once)
else:
    sys.exit("mode must be make or find")
