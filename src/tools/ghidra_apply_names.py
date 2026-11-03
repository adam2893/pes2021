#!/usr/bin/env python3
"""Write db/functions.sqlite names into the local Ghidra project copy so decompiles show them.

usage: <pesrecomp>/.venv/bin/python src/tools/ghidra_apply_names.py <pesrecomp> [project_dir]

project_dir defaults to private-reference/pc/ghidra-project (an APFS clone of pesrecomp's
out/ghidra; pesrecomp's own project stays frozen and is refused). Offline, one JVM, 5g heap.
- Named functions: Ghidra function (or label) renamed; plate comment "[confidence] evidence".
  A stub's .impdata body gets "<name>_body".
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

GQ.start_ghidra("5g")
import pyghidra                                                     # noqa: E402
from ghidra.program.model.symbol import SourceType                 # noqa: E402
from ghidra.program.model.listing import CodeUnit                  # noqa: E402
from ghidra.util.exception import DuplicateNameException           # noqa: E402

USER = SourceType.USER_DEFINED
counts = {"functions": 0, "bodies": 0, "labels": 0, "sites": 0, "renamed_dup": 0}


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
