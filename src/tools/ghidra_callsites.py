#!/usr/bin/env python3
"""For each given function entry, list the functions its body calls or tail-jumps to (Ghidra, read-only).

usage: <pesrecomp>/.venv/bin/python src/tools/ghidra_callsites.py <pesrecomp> <project_dir> <entries.txt> <out.tsv>

entries.txt: one hex entry per line. Output rows: caller_entry, site, target_entry, kind (call / tailjump).
Used to compare the original and the corrected Ghidra import: a target that gains a caller in the corrected
project may weaken an "only caller" or "no other callers" claim made from the original (docs/ida-ghidra-assessment.md).
Never saves the project.
"""
import sys
from pathlib import Path

PESRECOMP, PROJ, ENTRIES, OUT = Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3]), Path(sys.argv[4])
sys.path.insert(0, str(PESRECOMP / "tools"))
import ghidra_query as GQ                                           # noqa: E402

GQ.start_ghidra("5g")
import pyghidra                                                     # noqa: E402

entries = [int(l.strip(), 16) for l in ENTRIES.read_text().split() if l.strip()]
project = pyghidra.open_project(PROJ, "PES2021", create=False)
rows = 0
try:
    with pyghidra.program_context(project, GQ.find_program(project)) as prog, open(OUT, "w") as out:
        fm, listing = prog.getFunctionManager(), prog.getListing()
        out.write("caller\tsite\ttarget\tkind\n")
        for ea in entries:
            fn = fm.getFunctionAt(GQ.to_addr(prog, ea))
            if fn is None:
                continue
            for ins in listing.getInstructions(fn.getBody(), True):
                ft = ins.getFlowType()
                if not (ft.isCall() or ft.isJump()):
                    continue
                for ref in ins.getReferencesFrom():
                    tgt = fm.getFunctionAt(ref.getToAddress())
                    if tgt is None or tgt.getEntryPoint().equals(fn.getEntryPoint()):
                        continue
                    out.write("%x\t%x\t%x\t%s\n" % (ea, ins.getAddress().getOffset(),
                                                   tgt.getEntryPoint().getOffset(), "call" if ft.isCall() else "tailjump"))
                    rows += 1
finally:
    project.close()
print(rows)
