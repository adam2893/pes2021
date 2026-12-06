#!/usr/bin/env python3
"""Corrected Ghidra import of PES2021.exe into a SEPARATE project, with verified analysis options.

usage:
  <pesrecomp>/.venv/bin/python src/tools/ghidra_import_corrected.py import <project_dir> [--heap 6g] [--timeout 10800]
  <pesrecomp>/.venv/bin/python src/tools/ghidra_import_corrected.py options <project_dir>   # report only, any project

Why: pesrecomp's tools/ghidra_import.py (the 2026-11 import) set analysis options before the analyzers had
registered them, so six of nine writes failed with NoTransactionException (import_report.json), and it disabled
Decompiler Parameter ID on purpose (docs/ida-ghidra-assessment.md). Here the AutoAnalysisManager registers the
options first, every write happens inside one transaction, and each value is read back with the OPPOSITE default,
so an unregistered option cannot pass as set. Any mismatch aborts before analysis (fail closed).

The original project is never opened for writing by this script. Output is derived from the exe: keep it under
private-reference/ (the corrected project is excluded from the Gitea LFS backup until accepted).
"""
import argparse, hashlib, json, sys, time
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
EXE = REPO / "eFootball-PES-2021" / "eFootball PES 2021" / "PES2021.exe"
GHIDRA_DIR = Path("/Applications/Ghidra")

# Analysis choices (True = enabled). Reasons in docs/ida-ghidra-assessment.md section 13.
WANT = {
    "Decompiler Switch Analysis": True,     # jump tables (0x140F930C0 body truncated without it)
    "Function ID": True,                    # MSVC runtime (stack cookie etc.)
    "Create Address Tables": False,         # ran an 8 GB heap out of memory in removeNonSearchableMemory on this
                                            # image (2026-12-06); jump tables come from Switch Analysis
    "Apply Data Archives": True,            # Windows types for imports
    "ASCII Strings": False,                 # main pass: scanning the 398 MB .impdata blob ran a 6 GB heap out of
                                            # memory (2026-12-06); run afterwards on .rdata/.data only (strings_pass)
    "Decompiler Parameter ID": False,       # decompiles every function (hours); measured on spans instead
    "Aggressive Instruction Finder": False,  # would disassemble protector data
    "PDB Universal": False,                 # no PDB
    "PDB MSDIA": False,
}


def start(heap):
    import pyghidra
    from pyghidra.launcher import HeadlessPyGhidraLauncher
    if not pyghidra.started():
        la = HeadlessPyGhidraLauncher(install_dir=GHIDRA_DIR)
        la.add_vmargs("-Xmx" + heap)
        la.start()


def options_state(prog):
    from ghidra.program.model.listing import Program
    opts = prog.getOptions(Program.ANALYSIS_PROPERTIES)
    out = {}
    for name in WANT:
        reg = bool(opts.isRegistered(name))
        a, b = opts.getBoolean(name, True), opts.getBoolean(name, False)
        out[name] = {"registered": reg, "value": bool(a) if a == b else None}  # None = no stored value
    return out


def harden_memory(prog):
    """Same as the 2026-11 import: protector-copied data blocks non-executable (fail closed for .impdata)."""
    changed = []
    tx = prog.startTransaction("harden-memory")
    try:
        for block in prog.getMemory().getBlocks():
            if block.getName() in (".pdata", ".rdata", ".impdata", ".data", ".reloc") and block.isExecute():
                block.setPermissions(True, True, False)
                changed.append(block.getName())
    finally:
        prog.endTransaction(tx, True)
    return changed


def configure(prog):
    from ghidra.app.plugin.core.analysis import AutoAnalysisManager
    from ghidra.program.model.listing import Program
    mgr = AutoAnalysisManager.getAnalysisManager(prog)
    tx = prog.startTransaction("analysis-options")
    try:
        mgr.initializeOptions()                       # registers every analyzer's option first
        opts = prog.getOptions(Program.ANALYSIS_PROPERTIES)
        for name, val in WANT.items():
            opts.setBoolean(name, val)
    finally:
        prog.endTransaction(tx, True)
    state = options_state(prog)
    bad = {n: s for n, s in state.items() if not s["registered"] or s["value"] != WANT[n]}
    if bad:
        raise SystemExit("analysis options not applied: %s" % json.dumps(bad))
    return mgr, state


def strings_pass(prog, monitor):
    """ASCII Strings on .rdata and .data only (never .impdata), as a one-time analysis."""
    from ghidra.app.plugin.core.analysis import AutoAnalysisManager
    from ghidra.program.model.address import AddressSet
    mgr = AutoAnalysisManager.getAnalysisManager(prog)
    span = AddressSet()
    for b in prog.getMemory().getBlocks():
        if b.getName() in (".rdata", ".data") and b.isInitialized():
            span.add(b.getStart(), b.getEnd())
    count = lambda: sum(1 for _ in prog.getListing().getDefinedData(True) if _.hasStringValue())
    before = count()
    analyzer = mgr.getAnalyzer("ASCII Strings")
    if analyzer is None:
        raise SystemExit("ASCII Strings analyzer not found")
    tx = prog.startTransaction("strings")
    try:
        mgr.scheduleOneTimeAnalysis(analyzer, span)
        mgr.startAnalysis(monitor)
    finally:
        prog.endTransaction(tx, True)
    return {"strings_before": before, "strings_after": count(), "blocks": [".rdata", ".data"]}


def export_functions(prog, path):
    n = 0
    with open(path, "w", encoding="utf8") as fh:
        for fn in prog.getFunctionManager().getFunctions(True):
            body = fn.getBody()
            fh.write(json.dumps({
                "entry": hex(fn.getEntryPoint().getOffset()), "name": fn.getName(),
                "start": hex(body.getMinAddress().getOffset()), "end": hex(body.getMaxAddress().getOffset()),
                "size": body.getNumAddresses(), "thunk": bool(fn.isThunk()),
                "calling_convention": fn.getCallingConventionName(), "param_count": fn.getParameterCount(),
            }) + "\n")
            n += 1
    return n


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("mode", choices=["import", "options"])
    ap.add_argument("project_dir")
    ap.add_argument("--heap", default="8g")
    ap.add_argument("--timeout", type=int, default=10800)
    a = ap.parse_args()
    proj_dir = Path(a.project_dir).resolve()
    start(a.heap)
    import pyghidra

    if a.mode == "options":
        project = pyghidra.open_project(proj_dir, "PES2021", create=False)
        try:
            found = []
            pyghidra.walk_programs(project, lambda df, _p: found.append(df.getPathname()))
            with pyghidra.program_context(project, found[0]) as prog:
                print(json.dumps(options_state(prog), indent=1))
        finally:
            project.close()
        return

    if proj_dir.exists() and any(proj_dir.iterdir()):
        raise SystemExit("refusing: %s is not empty (never overwrite a project)" % proj_dir)
    proj_dir.mkdir(parents=True, exist_ok=True)
    report = {"exe": str(EXE), "exe_sha256": hashlib.sha256(EXE.read_bytes()).hexdigest(), "want": WANT}
    t0 = time.time()
    project = pyghidra.open_project(proj_dir, "PES2021", create=True)
    try:
        res = (pyghidra.program_loader().source(str(EXE)).project(project).projectFolderPath("/")
               .name("PES2021.exe").monitor(pyghidra.task_monitor(timeout=a.timeout)).load())
        res.save(pyghidra.task_monitor(timeout=a.timeout))
        prog = res.getPrimaryDomainObject(pyghidra.task_monitor(timeout=a.timeout))
        report["import_s"] = round(time.time() - t0, 1)
        report["ghidra_version"] = str(prog.getMetadata().get("Created With Ghidra Version"))
        report["memory_permissions_changed"] = harden_memory(prog)
        _mgr, report["options_applied"] = configure(prog)
        print(json.dumps({"options_ok": True, "import_s": report["import_s"]}), flush=True)
        t1 = time.time()
        # pyghidra.analyze commits analyzer by analyzer; one transaction around the whole analysis kept its
        # change set in memory and ran out of a 6 GB heap at commit (first attempt, 2026-12-06).
        report["analysis_log_tail"] = str(pyghidra.analyze(prog, monitor=pyghidra.task_monitor(timeout=a.timeout)))[-4000:]
        report["analysis_s"] = round(time.time() - t1, 1)
        t2 = time.time()
        report["strings"] = strings_pass(prog, pyghidra.task_monitor(timeout=a.timeout))
        report["strings"]["s"] = round(time.time() - t2, 1)
        report["options_after"] = options_state(prog)
        report["function_count"] = prog.getFunctionManager().getFunctionCount()
        report["functions_exported"] = export_functions(prog, proj_dir / "functions.jsonl")
        prog.getDomainFile().save(pyghidra.task_monitor(timeout=a.timeout))
        project.save()
    finally:
        report["total_s"] = round(time.time() - t0, 1)
        (proj_dir / "import_report.json").write_text(json.dumps(report, indent=1) + "\n", encoding="utf8")
        project.close()
    print(json.dumps({k: report.get(k) for k in ("import_s", "analysis_s", "function_count", "total_s")}), flush=True)


if __name__ == "__main__":
    main()
