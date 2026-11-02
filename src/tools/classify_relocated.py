#!/usr/bin/env python3
"""Classify .impdata bodies reached by .trace jmp stubs (functions.impl_addr). Static, read-only on the exe.

usage: <pesrecomp>/.venv/bin/python -I src/tools/classify_relocated.py <PES2021.exe> <pesrecomp/tools> <db/functions.sqlite>
Run after seed_db.py (it rebuilds the db). Writes table `relocated`, replacing it.

Bounded: decodes only from each stub target, linearly, until the first `ret`, an undecodable
byte, or CAP bytes. It never follows branches, so it does not walk protector code (guide rule 1).
Classes:
  ordinary   reaches ret, no privileged/odd instruction, first instruction is a usual prologue
  ret_odd    reaches ret but the prologue is unusual or an odd instruction appears
  no_ret     hit CAP or a non-decodable byte before any ret
"""
import sqlite3, sys
sys.path.insert(0, sys.argv[2])
import x64recomp as XR                                              # noqa: E402
from capstone import Cs, CS_ARCH_X86, CS_MODE_64                    # noqa: E402

CAP = 0x1000
ODD = {"in", "out", "hlt", "cli", "sti", "int", "into", "iretq", "sysenter", "syscall", "rdtsc", "cpuid", "pushfq", "popfq"}
PROLOGUE = ("push", "sub", "mov", "lea", "xor", "test", "cmp", "movzx", "movsxd", "jmp")

pe = XR.PE(sys.argv[1]); md = Cs(CS_ARCH_X86, CS_MODE_64)
db = sqlite3.connect(sys.argv[3])
starts = set(r[0] for r in db.execute("select pc_addr from functions"))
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
