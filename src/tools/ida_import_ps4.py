#!/usr/bin/env python3
"""Native IDA 9.5 database of the PS4 eboot ELF through SocraticBliss/ps4_module_loader, with independent checks.

usage:
  PS4_LOADER_BASE=original IDAUSR=<dir with loaders/ps4_module.py, loaders/aerolib.csv, til/pc/ps4_errno_700.til>
  IDADIR="/Applications/IDA Professional 9.5.app/Contents/MacOS" \
  ~/Applications/ida-mcp/venv/bin/python src/tools/ida_import_ps4.py <eboot.elf> <out.i64>

The loader is third-party (GPL-3.0), installed only in that IDAUSR, pinned commit and local patch recorded in
docs/ida-ghidra-assessment.md. It is not part of this repo. The ELF is opened read-only; the database goes to
<out.i64>; refuses to overwrite. Material is derived from the game: keep everything under private-reference/.

Steps: load with the loader, no autoanalysis; reset ANALYSIS/ANALYSIS2 to the metapc defaults (the loader sets
its own); queue every .eh_frame FDE start as a function (the loader's own .eh_frame code is disabled); plan the
only plausible FLIRT signatures and measure their matches; autoanalyse. Then check against evidence parsed here
from the ELF itself, not from IDA: segment addresses and sizes (program headers), file-backed bytes per segment,
and FDE starts and ends vs IDA functions. Import names and relocations are checked afterwards against pesrecomp's
independent NID table. Writes <out dir>/import_report.json.
"""
import hashlib
import json
import os
import struct
import sys
import time
from pathlib import Path

AF, AF2 = 0xDFFFFFF7, 0xF  # same metapc defaults as the Windows native import
SIGS = ["elf64", "glibc_amd64"]
PT_LOAD, PT_GNU_EH_FRAME, PT_SCE_RELRO, PT_SCE_DYNLIBDATA, PT_DYNAMIC = 1, 0x6474E550, 0x61000010, 0x61000000, 2


def phdrs(b):
    phoff, = struct.unpack_from("<Q", b, 32)
    n, = struct.unpack_from("<H", b, 56)
    return [struct.unpack_from("<IIQQQQQQ", b, phoff + 56 * i) for i in range(n)]


def va2off(ph, va):
    for t, _f, off, pva, _pa, fsz, _m, _a in ph:
        if t in (PT_LOAD, PT_SCE_RELRO) and pva <= va < pva + fsz:
            return off + va - pva
    return None


def fdes(b, ph):
    """(start, end) per FDE from .eh_frame_hdr's sorted table; FDE pc_begin/pc_range read with pcrel sdata4,
    cross-checked against the table's initial location (mismatches are counted, not guessed)."""
    hdr = [p for p in ph if p[0] == PT_GNU_EH_FRAME][0]
    o, hva = hdr[2], hdr[3]
    ver, ptr_enc, cnt_enc, tab_enc = b[o:o + 4]
    assert (ver, cnt_enc, tab_enc) == (1, 0x03, 0x3B), (ver, ptr_enc, cnt_enc, tab_enc)  # udata4, datarel sdata4
    count, = struct.unpack_from("<I", b, o + 8)
    out, bad = [], 0
    for i in range(count):
        loc, fde = struct.unpack_from("<ii", b, o + 12 + 8 * i)
        start, fde_va = hva + loc, hva + fde
        fo = va2off(ph, fde_va)
        pc_rel, rng = struct.unpack_from("<iI", b, fo + 8)
        if fde_va + 8 + pc_rel != start:
            bad += 1
            continue
        out.append((start, start + rng))
    return out, bad


def main():
    elf, out = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve()
    if out.exists() or any(out.parent.glob(out.stem + ".id*")):
        raise SystemExit("refusing: %s exists" % out)
    if not os.environ.get("IDAUSR") or os.environ.get("PS4_LOADER_BASE") != "original":
        raise SystemExit("set IDAUSR (isolated, with the loader) and PS4_LOADER_BASE=original")
    out.parent.mkdir(parents=True, exist_ok=True)
    b = elf.read_bytes()
    ph = phdrs(b)
    fde_list, fde_bad = fdes(b, ph)
    rep = {"elf": str(elf), "elf_sha256": hashlib.sha256(b).hexdigest(), "out": str(out), "af": hex(AF),
           "af2": hex(AF2), "sigs": SIGS, "fde_count": len(fde_list), "fde_unparsed": fde_bad}
    t0 = time.time()
    import idapro
    if idapro.open_database(str(elf), False, args="-TPS4 -o" + str(out)) != 0:
        raise SystemExit("open_database failed")
    import ida_auto, ida_bytes, ida_funcs, ida_ida, ida_loader, ida_nalt, ida_name, ida_segment, idautils
    try:
        rep["load_s"] = round(time.time() - t0, 1)
        rep["file_type"] = ida_loader.get_file_type_name()
        rep["imagebase"] = hex(ida_nalt.get_imagebase())
        rep["loader_af"] = hex(ida_ida.inf_get_af())
        rep["funcs_after_loader"] = ida_funcs.get_func_qty()
        ida_ida.inf_set_af(AF)
        ida_ida.inf_set_af2(AF2)
        for s, _e in fde_list:
            ida_auto.auto_make_proc(s)
        rep["sig_planned"] = {s: ida_funcs.plan_to_apply_idasgn(s) for s in SIGS}
        t1 = time.time()
        ida_auto.auto_wait()
        rep["analysis_s"] = round(time.time() - t1, 1)
        rep["sig_results"] = [list(ida_funcs.get_idasgn_desc_with_matches(i))[::2]
                              for i in range(ida_funcs.get_idasgn_qty())]
        funcs = {ea: ida_funcs.get_func(ea) for ea in idautils.Functions()}
        rep["function_count"] = len(funcs)
        rep["lib_functions"] = sum(1 for f in funcs.values() if f.flags & ida_funcs.FUNC_LIB)

        # independent checks
        segs = []
        for s in idautils.Segments():
            g = ida_segment.getseg(s)
            segs.append([ida_segment.get_segm_name(g), hex(g.start_ea), hex(g.end_ea), g.perm])
        rep["segments"] = segs
        seg_check = []
        for t, _f, off, va, _pa, fsz, msz, _a in ph:
            if t not in (PT_LOAD, PT_SCE_RELRO) or not fsz:
                continue
            g = ida_segment.getseg(va)
            got = ida_bytes.get_bytes(va, fsz) or b""
            seg_check.append({"type": hex(t), "va": hex(va), "memsz": hex(msz),
                              "ida_seg": [hex(g.start_ea), hex(g.end_ea)] if g else None,
                              "size_ok": bool(g and g.start_ea == va and g.end_ea - g.start_ea >= msz),
                              "bytes_equal": got == b[off:off + fsz],
                              "bytes_differ": sum(1 for x, y in zip(got, b[off:off + fsz]) if x != y)})
        rep["segment_check"] = seg_check
        if not all(x["size_ok"] and x["bytes_equal"] for x in seg_check):
            raise SystemExit("segment check failed (a loader segment truncates or overlays a PT_LOAD range): %s"
                             % [x for x in seg_check if not (x["size_ok"] and x["bytes_equal"])])
        starts = {s for s, _e in fde_list}
        ends = {s: e for s, e in fde_list}
        exact = missing = other_end = 0
        for s, e in fde_list:
            f = funcs.get(s)
            if f is None:
                missing += 1
            elif f.end_ea == e or any(c[1] == e for c in idautils.Chunks(s)):
                exact += 1
            else:
                other_end += 1
        rep["fde_vs_functions"] = {"fde_start_is_function": len(starts) - missing, "fde_start_missing": missing,
                                   "end_matches_fde": exact, "end_differs": other_end,
                                   "functions_without_fde": sum(1 for ea in funcs if ea not in ends)}
        rep["names_sample"] = [ida_name.get_name(ea) for ea in list(funcs)[:: max(1, len(funcs) // 15)]]
        rep["sce_names"] = sum(1 for _ea, n in idautils.Names() if n.startswith(("sce", "_sce")))
    finally:
        rep["total_s"] = round(time.time() - t0, 1)
        (out.parent / "import_report.json").write_text(json.dumps(rep, indent=1) + "\n", encoding="utf8")
    idapro.close_database(True)
    print(json.dumps({k: rep.get(k) for k in ("load_s", "analysis_s", "imagebase", "function_count", "fde_count",
                                               "fde_vs_functions", "lib_functions", "sce_names", "total_s")}))


if __name__ == "__main__":
    main()
