#!/usr/bin/env python3
"""Ghidra side of docs/ida-ghidra-assessment.md: decompile VAs, time each, optionally re-analyse first.

usage: <pesrecomp>/.venv/bin/python src/tools/ghidra_bench.py <pesrecomp> <project_dir> <out_dir> [--reanalyse] [--proto VA=SIG]... <va> [<va> ...]

<project_dir> must hold the PES2021 project. With --reanalyse, pass an isolated COPY: the script turns on
"Decompiler Switch Analysis" and "Function ID" (missing from the original import, FINDINGS line 32) and
re-runs the enabled analyzers on the spans of the given functions only, in memory; it never saves.
Output is decompiler material derived from the exe: write it under private-reference/ only. Heap 5g.
"""
import argparse, json, sys, time
from pathlib import Path

PESRECOMP, PROJ, OUT = Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3])
rest = sys.argv[4:]
reanalyse = rest[:1] == ["--reanalyse"]
if reanalyse:
    rest = rest[1:]
protos = []                                                         # --proto VA=C-prototype, COPY only, in memory
while rest[:1] == ["--proto"]:
    va_s, sig = rest[1].split("=", 1)
    protos.append((va_s, sig))
    rest = rest[2:]
sys.path.insert(0, str(PESRECOMP / "tools"))
import ghidra_query as GQ                                           # noqa: E402

vas = [GQ.parse_va(v) for v in rest]
OUT.mkdir(parents=True, exist_ok=True)
GQ.start_ghidra("5g")
import pyghidra                                                     # noqa: E402

ans = argparse.Namespace(max_insns=600, decompile_timeout=120, no_decompile=False, no_fallback_function=False)
summary = {"project": str(PROJ), "reanalyse": reanalyse, "items": []}
project = pyghidra.open_project(PROJ, "PES2021", create=False)
try:
    with pyghidra.program_context(project, GQ.find_program(project)) as prog:
        if reanalyse:
            from ghidra.app.plugin.core.analysis import AutoAnalysisManager
            from ghidra.program.model.address import AddressSet
            from ghidra.program.model.listing import Program
            from ghidra.util.task import TaskMonitor
            opts = prog.getOptions(Program.ANALYSIS_PROPERTIES)
            summary["options_before"] = {k: str(opts.getBoolean(k, False)) for k in ("Decompiler Switch Analysis", "Function ID")}
            fm, span = prog.getFunctionManager(), AddressSet()
            for va in vas:
                fn = fm.getFunctionAt(GQ.to_addr(prog, va))
                if fn is not None:
                    span.add(fn.getBody().getMinAddress(), fn.getBody().getMaxAddress())
            tx = prog.startTransaction("bench reanalyse")
            try:
                opts.setBoolean("Decompiler Switch Analysis", True)
                opts.setBoolean("Function ID", True)
                mgr = AutoAnalysisManager.getAnalysisManager(prog)
                mgr.initializeOptions()
                t = time.time()
                mgr.reAnalyzeAll(span)
                mgr.startAnalysis(TaskMonitor.DUMMY)
                summary["reanalyse_s"] = round(time.time() - t, 1)
            finally:
                prog.endTransaction(tx, True)                       # in memory only; the project is never saved
        if protos:
            from ghidra.app.cmd.function import ApplyFunctionSignatureCmd
            from ghidra.app.util.cparser.C import CParserUtils
            from ghidra.program.model.symbol import SourceType
            from ghidra.util.task import TaskMonitor
            tx = prog.startTransaction("bench protos")
            try:
                for va_s, sig in protos:
                    import jpype
                    from ghidra.app.services import DataTypeManagerService
                    fsig = CParserUtils.parseSignature(jpype.JObject(None, DataTypeManagerService), prog, sig)
                    ok = ApplyFunctionSignatureCmd(GQ.to_addr(prog, GQ.parse_va(va_s)), fsig, SourceType.USER_DEFINED).applyTo(prog, TaskMonitor.DUMMY)
                    summary.setdefault("protos", []).append([va_s, sig, bool(ok)])
            finally:
                prog.endTransaction(tx, True)                       # in memory only; the project is never saved
        for va in vas:
            t = time.time()
            try:
                rep = GQ.query(prog, va, ans)
            except Exception as e:                                  # one bad VA must not lose the batch
                rep = {"query": hex(va), "error": repr(e)}
            item = {"va": hex(va), "query_s": round(time.time() - t, 2)}
            fn = rep.get("function") or {}
            item.update({k: fn.get(k) for k in ("name", "start", "end", "size") if k in fn})
            dec = rep.get("decompiled") or {}
            if "error" in rep:
                item["error"] = rep["error"]
            if dec.get("error"):
                item["decompile_error"] = dec["error"]
            if dec.get("c"):
                (OUT / ("0x%x.c" % va)).write_text(dec["c"] + "\n", encoding="utf8")
            (OUT / ("0x%x.json" % va)).write_text(json.dumps(rep, indent=1) + "\n", encoding="utf8")
            summary["items"].append(item)
            print(json.dumps(item), flush=True)
finally:
    project.close()
(OUT / "summary.json").write_text(json.dumps(summary, indent=1) + "\n", encoding="utf8")
