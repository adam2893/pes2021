#!/usr/bin/env python3
"""IDA (idalib + Hex-Rays) backend that writes pesrecomp ghidra_query's JSON shape, one file per VA.

usage:
  IDADIR="/Applications/IDA Professional 9.5.app/Contents/MacOS" \
  ~/Applications/ida-mcp/venv/bin/python src/tools/ida_query.py --platform win|ps4 <i64> <out_dir> <va> [<va> ...]

--platform is required and must match the database's input binary (SHA-256 in PLATFORMS); a mismatch is refused,
so Windows and PS4 addresses never share a namespace. Output goes to <out_dir>/<platform>/0x<va>.json, so caches of
the two binaries stay apart. Every record carries the platform, binary SHA-256, image base, absolute VA and RVA.

Same top-level keys as ghidra_query (query, program, function, signature, decompiled, disassembly, callers,
callees, xrefs_to, xrefs_from, data_types, strings, warnings), so existing consumers read it unchanged, plus:
  switches  jump tables found in the function (IDA switch_info): site, cases, targets;
  identity  backend, platform, IDA version, input SHA-256, image base, database path, analysis note (cache key);
  address   {platform, va, rva}: the query address, absolute and relative to the database's image base.
Differences that stay visible: disassembly text is IDA syntax (mnemonic upper-cased like Ghidra's); "end" is
the last byte (inclusive, like Ghidra); exception funclets are part of their parent function in IDA.

Open the database WITHOUT re-analysis and never save it; pass a working copy, not a canonical file. Fail closed
(CLAUDE.md), win only: an address in the .impdata segment or at/above 0x143D14000 is answered only when it lies in
a body that db/functions.sqlite's relocated_body marks eligible; anything else gets an error record, no output.
The PS4 ELF has no protector. db/ names are Windows addresses and are never applied to the PS4 database.
Output is decompiler material derived from the exe: write it under private-reference/ only.
"""
import json
import sqlite3
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
PROTECTED = 0x143D14000  # start of the PE .impdata section; everything above it (protector sections too) is protected
PLATFORMS = {  # input binary identity per platform
    "win": {"sha256": "58964c5a56dd5c4be2aa54a91444ed4fae61e899a1983f088bf5110167945ad9", "protected": True},
    "ps4": {"sha256": "d71d00c17b0dc63bae7df18f949c03052e4c5da847e3fc955eb5d1d4488dc0ed", "protected": False},
}
XTYPE = {}  # filled after the ida modules load


def eligible_bodies():
    db = REPO / "db" / "functions.sqlite"
    con = sqlite3.connect(f"file:{db}?mode=ro", uri=True)
    try:
        return [(lo, hi) for lo, hi in con.execute("select lo, hi from relocated_body where eligible = 1")]
    finally:
        con.close()


def allowed(va, bodies, impdata):
    """Protected = at/above PROTECTED (from the exe's section table, not from the database's segment layout, which
    differs between databases), or inside the database's .impdata segment if one starts lower."""
    inside = va >= PROTECTED or (impdata is not None and impdata[0] <= va < impdata[1])
    return not inside or any(lo <= va < hi for lo, hi in bodies)


def main():
    args = sys.argv[1:]
    if len(args) < 5 or args[0] != "--platform" or args[1] not in PLATFORMS:
        raise SystemExit(__doc__)
    platform, spec = args[1], PLATFORMS[args[1]]
    i64, out = Path(args[2]).resolve(), Path(args[3]).resolve() / args[1]
    vas = [int(a, 16) for a in args[4:]]
    bodies = eligible_bodies() if spec["protected"] else None

    import idapro  # must precede the other ida modules
    if idapro.open_database(str(i64), False) != 0:
        raise SystemExit("open_database failed")
    import ida_bytes, ida_funcs, ida_hexrays, ida_ida, ida_kernwin, ida_lines, ida_nalt, ida_name
    import ida_segment, ida_typeinf, ida_ua, ida_xref, idautils, idc
    seg = ida_segment.get_segm_by_name(".impdata")
    impdata = (seg.start_ea, seg.end_ea) if seg else None

    XTYPE.update({ida_xref.fl_CN: "UNCONDITIONAL_CALL", ida_xref.fl_CF: "UNCONDITIONAL_CALL",
                  ida_xref.fl_JN: "UNCONDITIONAL_JUMP", ida_xref.fl_JF: "UNCONDITIONAL_JUMP",
                  ida_xref.dr_R: "READ", ida_xref.dr_W: "WRITE", ida_xref.dr_O: "DATA", ida_xref.dr_I: "DATA"})
    hexrays = ida_hexrays.init_hexrays_plugin()
    sha = ida_nalt.retrieve_input_file_sha256()
    if not sha or sha.hex() != spec["sha256"]:
        idapro.close_database(False)
        raise SystemExit("refusing: database input %s is not the %s binary" % (sha.hex() if sha else None, platform))
    out.mkdir(parents=True, exist_ok=True)
    base = ida_nalt.get_imagebase()
    identity = {"backend": "ida", "platform": platform, "image_base": hex(base),
                "ida_version": ida_kernwin.get_kernel_version(),
                "hexrays": bool(hexrays), "input_sha256": sha.hex() if sha else None, "database": str(i64),
                "analysis": "existing database, no re-analysis",
                "impdata": [hex(impdata[0]), hex(impdata[1])] if impdata else None}
    program = {"name": ida_nalt.get_root_filename(), "path": ida_nalt.get_input_file_path(),
               "image_base": hex(ida_nalt.get_imagebase()), "language": "x86:LE:64:default",
               "analyzed": True}

    def fname(ea):
        return ida_name.get_name(ea) or ("sub_%X" % ea)

    def xtype(ea_from, t):
        name = XTYPE.get(t, "OTHER_%d" % t)
        if name == "UNCONDITIONAL_JUMP":
            m = (idc.print_insn_mnem(ea_from) or "").lower()
            if m.startswith("j") and m != "jmp":
                return "CONDITIONAL_JUMP"
        return name

    def query(va):
        rep = {"query": hex(va), "address": {"platform": platform, "va": hex(va), "rva": hex(va - base)},
               "program": program, "identity": identity, "warnings": []}
        if bodies is not None and not allowed(va, bodies, impdata):
            rep["error"] = "fail closed: %s is in protected space and not an eligible relocated body" % hex(va)
            return rep
        f = ida_funcs.get_func(va)
        if f is None:
            rep["error"] = "no function contains %s" % hex(va)
            return rep
        start = f.start_ea
        flags = f.flags
        rep["function"] = {"source": "ida", "name": fname(start), "start": hex(start), "end": hex(f.end_ea - 1),
                           "size": f.size(), "entry": hex(start), "thunk": bool(flags & ida_funcs.FUNC_THUNK),
                           "external": False, "no_return": bool(flags & ida_funcs.FUNC_NORET)}
        if va != start:
            rep["warnings"].append("query address is inside %s" % hex(start))


        had_type = ida_nalt.get_tinfo(ida_typeinf.tinfo_t(), start)  # before decompiling, which stores one
        dec = {"ok": False, "error": None, "signature": None, "c": None}
        cf = None
        if not hexrays:
            dec["error"] = "Hex-Rays not available"
        else:
            try:
                fail = ida_hexrays.hexrays_failure_t()
                cf = ida_hexrays.decompile(start, fail)
                if cf is None:
                    dec["error"] = "%s at %s" % (fail.desc(), hex(fail.errea))
                else:
                    dec["c"] = str(cf)
                    dec["ok"] = True
                    dec["signature"] = ida_lines.tag_remove(cf.print_dcl()) + ";"
                    for w in cf.get_warnings():
                        rep["warnings"].append("hexrays %s: %s" % (hex(w.ea), w.text))
            except ida_hexrays.DecompilationFailure as e:
                dec["error"] = str(e)
        rep["decompiled"] = dec
        tif = ida_typeinf.tinfo_t()
        src = None
        if had_type and ida_nalt.get_tinfo(tif, start):
            src = "database"                # set before this query (user, FLIRT, type library or an earlier decompile)
        elif cf is not None and cf.type is not None:
            tif, src = cf.type, "hexrays"   # derived by this decompile
        sig = {"calling_convention": "unknown", "return_type": "unknown", "params": [], "prototype": None,
               "varargs": False, "source": src}
        fd = ida_typeinf.func_type_data_t()
        if src is not None and tif.get_func_details(fd):
            sig["return_type"] = str(fd.rettype)
            sig["params"] = [{"name": a.name, "type": str(a.type)} for a in fd]
            sig["varargs"] = fd.is_vararg_cc()
            sig["prototype"] = ida_typeinf.print_tinfo("", 0, 0, ida_typeinf.PRTYPE_1LINE, tif, fname(start), "")
            cc = fd.get_cc() & ida_typeinf.CM_CC_MASK
            sig["calling_convention"] = {ida_typeinf.CM_CC_FASTCALL: "__fastcall", ida_typeinf.CM_CC_CDECL: "__cdecl",
                                         ida_typeinf.CM_CC_STDCALL: "__stdcall", ida_typeinf.CM_CC_THISCALL: "__thiscall"}.get(cc, hex(cc))
        rep["signature"] = sig

        dis, xfrom, callees, data_eas = [], [], {}, set()
        for ea in idautils.FuncItems(start):
            size = ida_bytes.get_item_size(ea)
            m = (idc.print_insn_mnem(ea) or "").upper()
            dis.append({"address": hex(ea), "bytes": ida_bytes.get_bytes(ea, size).hex(),
                        "text": ida_lines.tag_remove(ida_lines.generate_disasm_line(ea, 0) or ""), "mnemonic": m})
            for x in idautils.XrefsFrom(ea, 0):
                if x.type == ida_xref.fl_F:
                    continue
                t = xtype(ea, x.type)
                xfrom.append({"from": hex(ea), "to": hex(x.to), "type": t})
                if t == "UNCONDITIONAL_CALL":
                    g = ida_funcs.get_func(x.to)
                    if g is not None:
                        callees[g.start_ea] = fname(g.start_ea)
                elif not x.iscode:
                    data_eas.add(x.to)
        rep["disassembly"], rep["xrefs_from"] = dis, xfrom
        rep["callees"] = [{"name": n, "entry": hex(a)} for a, n in sorted(callees.items())]

        xto, callers = [], {}
        for x in idautils.XrefsTo(start, 0):
            if x.type == ida_xref.fl_F:
                continue
            xto.append({"from": hex(x.frm), "to": hex(start), "type": xtype(x.frm, x.type)})
            g = ida_funcs.get_func(x.frm)
            if x.iscode and g is not None:
                callers[g.start_ea] = fname(g.start_ea)
        rep["xrefs_to"] = xto
        rep["callers"] = [{"name": n, "entry": hex(a)} for a, n in sorted(callers.items())]

        dtypes, strings = [], []
        for ea in sorted(data_eas):
            st = ida_nalt.get_str_type(ea)
            fl = ida_bytes.get_flags(ea)
            if ida_bytes.is_strlit(fl):
                s = ida_bytes.get_strlit_contents(ea, -1, st)
                strings.append({"address": hex(ea), "value": s.decode("utf8", "replace") if s else None})
                continue
            t = ida_typeinf.tinfo_t()
            tname = str(t) if ida_nalt.get_tinfo(t, ea) else None
            dtypes.append({"address": hex(ea), "name": ida_name.get_name(ea) or None, "type": tname,
                           "length": ida_bytes.get_item_size(ea), "kind": "type" if tname else "flags"})
        rep["data_types"], rep["strings"] = dtypes, strings

        sw = []
        for ea in idautils.FuncItems(start):
            si = ida_nalt.get_switch_info(ea)
            if si is not None:
                res = ida_xref.calc_switch_cases(ea, si)
                targets = sorted({hex(t) for t in res.targets}) if res else []
                sw.append({"site": hex(ea), "jumptable": hex(si.jumps), "ncases": si.get_jtable_size(),
                           "targets": targets})
        rep["switches"] = sw
        return rep

    try:
        for va in vas:
            try:
                rep = query(va)
            except Exception as e:  # one bad VA must not lose the batch
                rep = {"query": hex(va), "error": repr(e)}
            (out / ("0x%x.json" % va)).write_text(json.dumps(rep, indent=1) + "\n", encoding="utf8")
            print("0x%x %s" % (va, "error: " + rep["error"] if "error" in rep else "ok"), flush=True)
    finally:
        idapro.close_database(False)


if __name__ == "__main__":
    main()
