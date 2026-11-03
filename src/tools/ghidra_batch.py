#!/usr/bin/env python3
"""Run pesrecomp's ghidra_query.query() for many VAs with one JVM and one open project.

usage: <pesrecomp>/.venv/bin/python src/tools/ghidra_batch.py <pesrecomp> <out_dir> <va> [<va> ...]

Output is decompiler material derived from the exe: write it under private-reference/ only.
Heap is 5g (the Mac has 16 GB); one batch at a time.
Uses the named copy private-reference/pc/ghidra-project (see ghidra_apply_names.py) when it
exists, else pesrecomp's unnamed project.
"""
import argparse, json, os, sys
from pathlib import Path

PESRECOMP, OUT = Path(sys.argv[1]), Path(sys.argv[2])
sys.path.insert(0, str(PESRECOMP / "tools"))
import ghidra_query as GQ                                           # noqa: E402

vas = [GQ.parse_va(v) for v in sys.argv[3:]]
OUT.mkdir(parents=True, exist_ok=True)
GQ.start_ghidra("5g")
import pyghidra                                                     # noqa: E402

ans = argparse.Namespace(max_insns=600, decompile_timeout=120, no_decompile=False, no_fallback_function=False)
named = Path(__file__).resolve().parents[2] / "private-reference/pc/ghidra-project"
proj_dir = named if named.exists() else PESRECOMP / "out" / "ghidra"
print("project:", proj_dir, flush=True)
project = pyghidra.open_project(proj_dir, "PES2021", create=False)
try:
    with pyghidra.program_context(project, GQ.find_program(project)) as prog:
        for va in vas:
            try:
                rep = GQ.query(prog, va, ans)
            except Exception as e:                                  # one bad VA must not lose the batch
                rep = {"query": hex(va), "error": repr(e)}
            (OUT / ("0x%x.json" % va)).write_text(json.dumps(rep, indent=1) + "\n", encoding="utf8")
            print("0x%x %s" % (va, "error: " + rep["error"] if "error" in rep else "ok"), flush=True)
finally:
    project.close()
