#!/usr/bin/env python3
"""Fresh native IDA 9.5 database of PES2021.exe, fail closed for protected space (idalib, headless).

usage:
  IDAUSR=<empty dir> IDADIR="/Applications/IDA Professional 9.5.app/Contents/MacOS" \
  ~/Applications/ida-mcp/venv/bin/python src/tools/ida_import_native.py <out.i64>

IDA's own PE loader and autoanalysis; nothing is imported from Ghidra or from another IDA database. Our
authoritative names are applied afterwards, separately, with ida_apply_names.py.

Protected space (CLAUDE.md): every PE section from .impdata (0x143D14000) up is protector territory, and the
entry point (0x15B95F020, .sbss) is protector code, so a default load would analyse protector code first. Here the
exe is loaded WITHOUT autoanalysis, then before any analysis runs:
  1. every segment starting at or above 0x143D14000 is deleted with its bytes, except IDA's import segment(s)
     (import pointers only, made non-executable);
  2. each eligible relocated body (db/functions.sqlite relocated_body, eligible = 1) gets its own code segment
     holding exactly its [lo, hi) bytes from the exe, and is queued as a function.
So autoanalysis can only reach ordinary code below 0x143D14000 and the eligible bodies; a jump into any other
protected address finds no bytes (fail closed). The report asserts this afterwards.

Analysis settings (docs/ida-ghidra-assessment.md section 19): ANALYSIS/ANALYSIS2 = IDA's metapc defaults, set
explicitly; FLIRT signatures and the Windows type library are planned explicitly, because IDA picks startup
signatures from the entry point, which is protected. Lumina is not used. Refuses to overwrite an existing database.
Output is derived from the exe: keep it under private-reference/.
"""
import json
import os
import sqlite3
import sys
import time
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
EXE = REPO / "eFootball-PES-2021" / "eFootball PES 2021" / "PES2021.exe"
PROTECTED = 0x143D14000
IMPDATA_FILE_OFF = 0x391AC00   # raw pointer of .impdata in the exe (section table)
AF, AF2 = 0xDFFFFFF7, 0xF      # metapc defaults in cfg/ida.cfg (AF_PURDAT and AF_DODATA off)
SIGS = ["vc64rtf", "vc64_14", "vc64_14.v1", "vc64ucrt", "vc64ucrt.v1", "vc64seh", "vc64seh.v1", "vc64extra"]
TILS = ["mssdk64_win10", "ntapi64_win10"]


def eligible_bodies():
    con = sqlite3.connect(f"file:{REPO / 'db' / 'functions.sqlite'}?mode=ro", uri=True)
    try:
        return con.execute("select body, lo, hi from relocated_body where eligible = 1 order by lo").fetchall()
    finally:
        con.close()


def main():
    out = Path(sys.argv[1]).resolve()
    if out.exists() or any(out.parent.glob(out.stem + ".id*")):
        raise SystemExit("refusing: %s exists (never overwrite a database)" % out)
    if not os.environ.get("IDAUSR"):
        raise SystemExit("set IDAUSR to an empty directory so no user plugin touches the analysis")
    out.parent.mkdir(parents=True, exist_ok=True)
    bodies = eligible_bodies()
    exe_bytes = EXE.read_bytes()
    rep = {"exe": str(EXE), "out": str(out), "af": hex(AF), "af2": hex(AF2), "sigs": SIGS, "tils": TILS}
    t0 = time.time()

    import idapro  # must precede the other ida modules
    if idapro.open_database(str(EXE), False, args="-o" + str(out)) != 0:
        raise SystemExit("open_database failed")
    import ida_auto, ida_bytes, ida_funcs, ida_ida, ida_loader, ida_nalt, ida_segment, ida_typeinf, idautils
    try:
        rep["load_s"] = round(time.time() - t0, 1)
        rep["ida_version"] = ida_ida.inf_get_version()
        rep["file_type"] = ida_loader.get_file_type_name()
        sha = ida_nalt.retrieve_input_file_sha256()
        rep["input_sha256"] = sha.hex() if sha else None
        rep["segments_loaded"] = [[ida_segment.get_segm_name(ida_segment.getseg(s)), hex(s),
                                   hex(ida_segment.getseg(s).end_ea)] for s in idautils.Segments()]

        imports = []
        for i in range(ida_nalt.get_import_module_qty()):
            ida_nalt.enum_import_names(i, lambda ea, _n, _o: imports.append(ea) or True)
        rep["imports"] = len(imports)

        # 1. drop protected segments (bytes included); keep import-pointer segments, non-executable
        kept, dropped = [], []
        for s in list(idautils.Segments()):
            seg = ida_segment.getseg(s)
            if seg.start_ea < PROTECTED:
                continue
            name = ida_segment.get_segm_name(seg)
            if any(seg.start_ea <= ea < seg.end_ea for ea in imports):
                seg.perm = ida_segment.SEGPERM_READ
                seg.update()
                kept.append([name, hex(seg.start_ea), hex(seg.end_ea)])
            else:
                dropped.append([name, hex(seg.start_ea), hex(seg.end_ea)])
                if not ida_segment.del_segm(seg.start_ea, ida_segment.SEGMOD_KILL):
                    raise SystemExit("could not delete protected segment %s" % name)
        rep["protected_segments_kept_imports"], rep["protected_segments_dropped"] = kept, dropped

        # 2. eligible relocated bodies only, exact bytes, one segment per run of touching bodies
        runs = []
        for _b, lo, hi in bodies:
            if runs and runs[-1][1] == lo:
                runs[-1][1] = hi
            else:
                runs.append([lo, hi])
        for lo, hi in runs:
            seg = ida_segment.segment_t()
            seg.start_ea, seg.end_ea, seg.bitness = lo, hi, 2
            seg.perm = ida_segment.SEGPERM_READ | ida_segment.SEGPERM_EXEC
            seg.type = ida_segment.SEG_CODE
            if not ida_segment.add_segm_ex(seg, ".impdata", "CODE", ida_segment.ADDSEG_NOSREG | ida_segment.ADDSEG_QUIET):
                raise SystemExit("add_segm failed at %x" % lo)
            off = IMPDATA_FILE_OFF + lo - PROTECTED
            ida_loader.mem2base(exe_bytes[off:off + hi - lo], lo, off)
        for body, _lo, _hi in bodies:
            ida_auto.auto_make_proc(body)
        rep["eligible_bodies"], rep["body_segments"] = len(bodies), len(runs)

        # 3. settings, then autoanalysis
        ida_ida.inf_set_af(AF)
        ida_ida.inf_set_af2(AF2)
        rep["til_added"] = {t: ida_typeinf.add_til(t, ida_typeinf.ADDTIL_DEFAULT) for t in TILS}
        rep["sig_planned"] = {s: ida_funcs.plan_to_apply_idasgn(s) for s in SIGS}
        t1 = time.time()
        ida_auto.auto_wait()
        rep["analysis_s"] = round(time.time() - t1, 1)
        rep["auto_is_ok"] = ida_auto.auto_is_ok()
        rep["compiler_id"] = ida_ida.inf_get_cc_id()
        rep["sig_results"] = []
        for i in range(ida_funcs.get_idasgn_qty()):
            name, _opt, matches = ida_funcs.get_idasgn_desc_with_matches(i)
            rep["sig_results"].append([name, matches])
        rep["function_count"] = ida_funcs.get_func_qty()
        rep["lib_functions"] = sum(1 for ea in idautils.Functions() if ida_funcs.get_func(ea).flags & ida_funcs.FUNC_LIB)

        # fail-closed check: nothing executable at or above PROTECTED except the eligible bodies
        spans = [(lo, hi) for _b, lo, hi in bodies]
        bad = []
        for s in idautils.Segments():
            seg = ida_segment.getseg(s)
            if seg.start_ea < PROTECTED:
                continue
            for ea in idautils.Heads(seg.start_ea, seg.end_ea):
                if ida_bytes.is_code(ida_bytes.get_flags(ea)) and not any(lo <= ea < hi for lo, hi in spans):
                    bad.append(hex(ea))
                    if len(bad) > 20:
                        break
        rep["protected_code_outside_bodies"] = bad
        if bad:
            raise SystemExit("fail-closed check failed: %s" % bad[:5])
    finally:
        rep["total_s"] = round(time.time() - t0, 1)
        (out.parent / "import_report.json").write_text(json.dumps(rep, indent=1) + "\n", encoding="utf8")
    idapro.close_database(True)
    print(json.dumps({k: rep.get(k) for k in ("load_s", "analysis_s", "auto_is_ok", "function_count",
                                               "lib_functions", "body_segments", "total_s")}))


if __name__ == "__main__":
    main()
