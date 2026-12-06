#!/usr/bin/env python3
"""Write db/functions.sqlite names into the local Ghidra project copy so decompiles show them.

usage: <pesrecomp>/.venv/bin/python src/tools/ghidra_apply_names.py <pesrecomp> [project_dir]

project_dir defaults to private-reference/pc/ghidra-project, the canonical project: since 2026-12-06 the
corrected import (ghidra_import_corrected.py, docs/ida-ghidra-assessment.md section 13); the original APFS clone of
pesrecomp's out/ghidra is kept as pc/ghidra-project-v1-original. pesrecomp's own project stays frozen and is refused. Offline, one JVM, 5g heap.
- Named functions: Ghidra function (or label) renamed; plate comment "[confidence] evidence".
  A stub's .impdata body gets "<name>_body".
- Ordinary relocated bodies (relocated_body.eligible, classify_relocated.py) become Ghidra functions with their decoded extent
  [lo, hi) (created, or an existing function's body reset), named or not, so callgraphs and decompiles include them.
- data rows: global/const/table/string become primary labels with a pre comment; sites get an
  EOL comment "name [confidence]" (no label, so function bodies are not split).
Idempotent: rerun after every seed_db.py rebuild.
shortcut: names removed from the db stay in the project; recreate the clone to drop them.
shortcut: struct fields (fields table) are not applied as Ghidra types; do it when a struct is needed in decompiles.
"""
import json, os, sqlite3, sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
PESRECOMP = Path(sys.argv[1]).resolve()
PROJ = Path(sys.argv[2] if len(sys.argv) > 2 else REPO / "private-reference/pc/ghidra-project").resolve()
assert PROJ != (PESRECOMP / "out" / "ghidra").resolve(), "refusing to write pesrecomp's frozen project"
sys.path.insert(0, str(PESRECOMP / "tools"))
import ghidra_query as GQ                                           # noqa: E402

db = sqlite3.connect(REPO / "db/functions.sqlite")
funcs = db.execute("select pc_addr, impl_addr, name, confidence, evidence from functions where name is not null").fetchall()
data = db.execute("select addr, kind, name, confidence, evidence from data").fetchall()
bodies = db.execute("select body, lo, hi from relocated_body where eligible = 1 order by body").fetchall()

GQ.start_ghidra("5g")
import pyghidra                                                     # noqa: E402
from ghidra.program.model.symbol import SourceType                 # noqa: E402
from ghidra.program.model.listing import CodeUnit                  # noqa: E402
from ghidra.util.exception import DuplicateNameException           # noqa: E402
from ghidra.program.model.address import AddressSet                # noqa: E402
from ghidra.app.cmd.disassemble import DisassembleCommand          # noqa: E402

USER = SourceType.USER_DEFINED
counts = {"functions": 0, "bodies": 0, "labels": 0, "sites": 0, "renamed_dup": 0, "body_fn_created": 0, "body_fn_resized": 0,
          "body_fn_failed": 0}


def note(conf, ev):
    try:
        ev = json.loads(ev).get("note") or ev
    except (TypeError, ValueError):
        pass
    return "[%s] %s" % (conf, ev or "")


def name_at(prog, va, name, comment):
    addr = GQ.to_addr(prog, va)
    f = prog.getFunctionManager().getFunctionAt(addr)
    try:
        if f is not None:
            f.setName(name, USER)
        else:
            prog.getSymbolTable().createLabel(addr, name, USER).setPrimary()
    except DuplicateNameException:
        name = "%s_%x" % (name, va)
        counts["renamed_dup"] += 1
        return name_at(prog, va, name, comment)
    prog.getListing().setComment(addr, CodeUnit.PLATE_COMMENT, comment)


project = pyghidra.open_project(PROJ, "PES2021", create=False)
try:
    path = GQ.find_program(project)
    prog, consumer = pyghidra.consume_program(project, path)
    try:
        with pyghidra.transaction(prog, "apply pes2021 names"):
            fm = prog.getFunctionManager()
            for body, lo, hi in bodies:
                entry, ext = GQ.to_addr(prog, body), AddressSet(GQ.to_addr(prog, lo), GQ.to_addr(prog, hi - 1))
                try:
                    f = fm.getFunctionAt(entry)
                    others = [g for g in fm.getFunctionsOverlapping(ext) if g.getEntryPoint() != entry]
                    if any(g.getSymbol().getSource() != SourceType.DEFAULT for g in others):
                        raise RuntimeError("overlaps a named function: " + ", ".join(g.getName() for g in others))
                    for g in others: fm.removeFunction(g.getEntryPoint())  # import-time FUN_ guesses inside the body
                    if f is None or not f.getBody().equals(ext):
                        prog.getListing().clearCodeUnits(ext.getMinAddress(), ext.getMaxAddress(), False)
                        DisassembleCommand(entry, ext, True).applyTo(prog)
                    if f is None:
                        fm.createFunction(None, entry, ext, SourceType.ANALYSIS)
                        counts["body_fn_created"] += 1
                    elif not f.getBody().equals(ext):
                        f.setBody(ext)
                        counts["body_fn_resized"] += 1
                except Exception as ex:                             # leave the listing as it is
                    counts["body_fn_failed"] += 1
                    print("body %#x: %s" % (body, ex))
            for va, impl, name, conf, ev in funcs:
                name_at(prog, va, name, note(conf, ev))
                counts["functions"] += 1
                if impl:
                    name_at(prog, impl, name + "_body", note(conf, ev))
                    counts["bodies"] += 1
            for va, kind, name, conf, ev in data:
                addr = GQ.to_addr(prog, va)
                if kind == "site":
                    prog.getListing().setComment(addr, CodeUnit.EOL_COMMENT, "%s [%s]" % (name, conf))
                    counts["sites"] += 1
                else:
                    prog.getSymbolTable().createLabel(addr, name, USER).setPrimary()
                    prog.getListing().setComment(addr, CodeUnit.PRE_COMMENT, "%s %s" % (kind, note(conf, ev)))
                    counts["labels"] += 1
        prog.save("apply pes2021 names", pyghidra.task_monitor())
    finally:
        prog.release(consumer)
finally:
    project.close()
print(json.dumps(counts))
