#!/usr/bin/env python3
"""Provenance report and function export for an IDA database (idalib, read-only, never saves).

usage:
  IDADIR="/Applications/IDA Professional 9.5.app/Contents/MacOS" \
  ~/Applications/ida-mcp/venv/bin/python src/tools/ida_db_info.py <i64_copy> <out_dir>

Writes <out_dir>/provenance.json (loader, input hash, IDA versions, segments, analysis flags, name-prefix and
function-flag counts, named netnodes) and <out_dir>/functions.jsonl in the schema of the Ghidra exports
(entry, name, start, end, size), so src/tools/ghidra_project_compare.py can compare IDA and Ghidra function sets.
"end" is the last byte of the highest chunk and "size" counts the bytes of all chunks, as Ghidra's body does.
Pass a COPY of the database. Output is derived from the exe: write it under private-reference/ only.
"""
import json
import re
import sys
import time
from collections import Counter
from pathlib import Path

import idapro  # noqa: F401  (must be imported first)
import ida_auto, ida_funcs, ida_ida, ida_idaapi, ida_loader, ida_nalt, ida_netnode, ida_segment, idautils

PREFIX = re.compile(r"^(FUN_|LAB_|DAT_|PTR_|thunk_FUN_|switchD_|caseD_|s_|u_|sub_|loc_|unk_|off_|byte_|word_|dword_|qword_|"
                    r"j_|nullsub_|def_|jpt_|stru_|asc_|xmmword_|flt_|dbl_|__|\?\?_R[0-4]|\?\?_7|\?)")


def opt(mod, name, *a):
    f = getattr(mod, name, None)
    try:
        return f(*a) if f else None
    except Exception as e:  # report, do not guess
        return "error: %s" % e


def main():
    i64, out = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve()
    out.mkdir(parents=True, exist_ok=True)
    t0 = time.time()
    if idapro.open_database(str(i64), False) != 0:
        raise SystemExit("open failed")
    try:
        sha = ida_nalt.retrieve_input_file_sha256()
        rep = {
            "database": str(i64), "open_s": round(time.time() - t0, 1),
            "file_type": ida_loader.get_file_type_name(),
            "input_path": ida_nalt.get_input_file_path(),
            "input_sha256": sha.hex() if sha else None,
            "imagebase": hex(ida_nalt.get_imagebase()),
            "ida_kernel": opt(ida_ida, "inf_get_version"),
            "initial_ida_version": opt(ida_nalt, "get_initial_ida_version"),
            "initial_idb_version": opt(ida_nalt, "get_initial_idb_version"),
            "idb_ctime": opt(ida_nalt, "get_idb_ctime"),
            "idb_nopens": opt(ida_nalt, "get_idb_nopens"),
            "elapsed_secs": opt(ida_nalt, "get_elapsed_secs"),
            "auto_is_ok": ida_auto.auto_is_ok(),
            "af": hex(ida_ida.inf_get_af()), "af2": hex(ida_ida.inf_get_af2()),
            "compiler_id": ida_ida.inf_get_cc_id(),
            "segments": [],
        }
        for s in idautils.Segments():
            seg = ida_segment.getseg(s)
            rep["segments"].append([ida_segment.get_segm_name(seg), hex(seg.start_ea), hex(seg.end_ea),
                                    ida_segment.get_segm_class(seg), seg.perm, seg.type])
        names, other = Counter(), []
        for ea, n in idautils.Names():
            m = PREFIX.match(n)
            names[m.group(1) if m else "(other)"] += 1
            if not m:
                other.append((ea, n))
        rep["name_prefixes"] = dict(names.most_common())
        rep["other_name_shapes"] = dict(Counter(re.sub(r"[0-9A-Fa-f]{6,}", "#", re.sub(r"^(\w{1,3}).*", r"\1", n))
                                                for _e, n in other).most_common(25))
        rep["other_name_sample"] = ["%x %s" % o for o in other[:: max(1, len(other) // 40)]]
        flags, n = Counter(), 0
        with open(out / "functions.jsonl", "w", encoding="utf8") as fh:
            for ea in idautils.Functions():
                f = ida_funcs.get_func(ea)
                chunks = list(idautils.Chunks(ea))  # (start, end) tuples
                for bit, label in ((ida_funcs.FUNC_LIB, "lib"), (ida_funcs.FUNC_THUNK, "thunk"),
                                   (ida_funcs.FUNC_NORET, "noret"), (ida_funcs.FUNC_TAIL, "tail"),
                                   (getattr(ida_funcs, "FUNC_LUMINA", 0), "lumina"),
                                   (ida_funcs.FUNC_USERFAR, "userfar")):
                    if bit and f.flags & bit:
                        flags[label] += 1
                flags["chunked"] += len(chunks) > 1
                fh.write(json.dumps({"entry": hex(ea), "name": ida_funcs.get_func_name(ea),
                                     "start": hex(min(c[0] for c in chunks)), "end": hex(max(c[1] for c in chunks) - 1),
                                     "size": sum(c[1] - c[0] for c in chunks), "flags": f.flags}) + "\n")
                n += 1
        rep["function_count"], rep["function_flags"] = n, dict(flags)
        refs = [sum(1 for _ in idautils.CodeRefsTo(ea, 0)) for ea in idautils.Functions()]
        rep["code_refs_to_entries"], rep["entries_without_code_refs"] = sum(refs), refs.count(0)
        import ida_problems
        probs = {}
        for name in dir(ida_problems):
            if name.startswith("PR_") and name != "PR_END" and isinstance(getattr(ida_problems, name), int):
                k, ea, c = getattr(ida_problems, name), 0, 0
                while (ea := ida_problems.get_problem(k, ea)) != ida_idaapi.BADADDR:
                    c, ea = c + 1, ea + 1
                if c:
                    probs[name] = c
        rep["problems"] = probs
        nets, node = [], ida_netnode.netnode()
        if node.start():
            while True:
                nm = node.get_name()
                if nm and not re.match(r"(def|jpt)_|\$ vmm", nm) and len(nets) < 400:
                    nets.append(nm)
                if not node.next():
                    break
        rep["named_netnodes"] = nets
        rep["total_s"] = round(time.time() - t0, 1)
        (out / "provenance.json").write_text(json.dumps(rep, indent=1) + "\n", encoding="utf8")
        print(json.dumps({k: rep[k] for k in ("file_type", "input_sha256", "initial_ida_version", "function_count",
                                              "function_flags", "total_s")}))
    finally:
        idapro.close_database(False)


if __name__ == "__main__":
    main()
