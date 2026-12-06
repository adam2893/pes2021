#!/usr/bin/env python3
"""List MSVC x64 RTTI classes and their vftables from an IDA database (read-only; candidates, not names).

usage:
  IDADIR="/Applications/IDA Professional 9.5.app/Contents/MacOS" \
  ~/Applications/ida-mcp/venv/bin/python src/tools/ida_rtti_scan.py <i64_copy> <out.tsv>

Why: IDA 9.5's autoanalysis creates the RTTI records (??_R4 Complete Object Locators, ??_R0 type descriptors)
but leaves the vftables unnamed, and PyClassInformer did not finish within 30 minutes on this database.
x64 layout used: COL = {u32 signature (1), u32 offset, u32 cdOffset, i32 rva(TypeDescriptor), i32 rva(CHD),
i32 rva(self)}; the vftable starts 8 bytes after the qword that points at the COL; the type descriptor's
mangled name (".?AV...@@") is at +0x10. Output rows: vftable, class (demangled), COL offset (0 = primary
vftable), slot count (qwords that point into code), current IDA name at the vftable.
Rows are candidates (RTTI is compiler-generated and reliable, but a vftable shared by identical-code folding
can carry another class's COL); they enter db/seeds only through the normal review. Never saves the database.
"""
import json
import sys

def main():
    i64, out = sys.argv[1], sys.argv[2]
    import idapro
    if idapro.open_database(i64, False) != 0:
        raise SystemExit("open_database failed")
    import ida_bytes, ida_name, ida_nalt, ida_segment, idautils

    base = ida_nalt.get_imagebase()
    text_like = lambda ea: (s := ida_segment.getseg(ea)) is not None and bool(s.perm & ida_segment.SEGPERM_EXEC)
    rows, seen, bad = [], set(), 0
    for ea, name in idautils.Names():
        if not name.startswith("??_R4"):
            continue
        if ida_bytes.get_dword(ea) != 1:  # x64 signature
            bad += 1
            continue
        offset = ida_bytes.get_dword(ea + 4)
        td = base + ida_bytes.get_dword(ea + 12)
        raw = ida_bytes.get_strlit_contents(td + 0x10, -1, ida_nalt.STRTYPE_C) or b""
        mangled = raw.decode("latin1")
        cls = ida_name.demangle_name("??_7" + mangled[4:] + "6B@", 0) if mangled.startswith(".?A") else None
        cls = (cls or mangled).replace("::`vftable'", "").replace("const ", "")
        for x in idautils.DataRefsTo(ea):
            vt = x + 8
            if vt in seen:
                continue
            seen.add(vt)
            slots = 0
            while slots < 4096 and text_like(ida_bytes.get_qword(vt + 8 * slots)):
                slots += 1
                if any(True for _ in idautils.DataRefsTo(vt + 8 * slots)):  # next object (COL ref or vftable) starts
                    break
            rows.append((vt, cls, offset, slots, ida_name.get_name(vt) or ""))
    rows.sort()
    with open(out, "w", encoding="utf8") as f:
        f.write("vftable\tclass\tcol_offset\tslots\tida_name\n")
        for vt, cls, off, slots, nm in rows:
            f.write("%x\t%s\t%d\t%d\t%s\n" % (vt, cls, off, slots, nm))
    classes = {r[1] for r in rows}
    print(json.dumps({"vftables": len(rows), "classes": len(classes), "bad_col_signature": bad,
                      "primary": sum(1 for r in rows if r[2] == 0)}))
    idapro.close_database(False)


if __name__ == "__main__":
    main()
