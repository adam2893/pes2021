#!/usr/bin/env python3
"""Match-loop architecture from listener registrations (requirement 1 of the fifth message). Reference preparation.

usage: ~/Applications/enrich-venv/bin/python src/tools/enrich/me_arch.py <ps4_work.sqlite> <out_dir>
       [--namer 0x2348350] [--registrar-slot 48]

Evidence chain recovered from the settled pseudocode of 0x2d65b0 (match setup): listener objects (0x58 bytes, base
constructor sub_3526B0) get a vtable (`*(_QWORD *)vX = off_NNN`), a name (`sub_2348350(vX, "...Listener")`), a
priority (`sub_352860(vX, prio)`), and are registered with a phase name through the scheduler's virtual method at
+48 (`(*(... **)(*(_QWORD *)s + 48))(s, vX, "phase", prio)`).
This script finds every caller of the naming function, extracts per registration: listener name, vtable, phases,
priority expression, registering function; then resolves each vtable's slots (iref pointer tables, reloc-backed)
to the callback functions with size, callee count, subsystem label, catalogue area and SIMD density.
Tables: me_listener(reg_func, listener, vtable, phases, priority, line), me_callback(vtable, slot, func, size,
callees, label, area, simd). Report: <out_dir>/me_architecture.md. Names are the game's own listener and phase
strings; callbacks keep sub_ names. Everything is static evidence; ordering semantics are inferred, not run.
"""
import json
import re
import sqlite3
import sys
import zlib
from collections import defaultdict
from pathlib import Path

VT = re.compile(r"\*\s*(?:\(\s*_QWORD\s*\*\s*\))?\s*(v\d+|a\d+)\s*=\s*&?off_([0-9A-F]+)\s*;")
NAMEASSIGN = re.compile(r'(v\d+)\s*=\s*"([A-Za-z_]+)"\s*;')
REG = re.compile(r"\+\s*(\d+)LL\)\)\(\s*\w+\s*,\s*(\w+)\s*,\s*(?:\(const char \*\*\))?&?(v\d+)\s*,\s*([^)]*)\)")


def main():
    a = sys.argv[1:]
    if len(a) < 2:
        raise SystemExit(__doc__)
    ref, out = a[0], Path(a[1])
    out.mkdir(parents=True, exist_ok=True)
    namer = int(a[a.index("--namer") + 1], 16) if "--namer" in a else 0x2348350
    slot = int(a[a.index("--registrar-slot") + 1]) if "--registrar-slot" in a else 48
    con = sqlite3.connect(ref, timeout=300)
    regfuncs = [s for (s,) in con.execute("select distinct src from call where dst=?", (namer,))]
    rows = []
    for rf in regfuncs:
        r = con.execute("select code from dec where ea=?", (rf,)).fetchone()
        if not r or not r[0]:
            continue
        lines = zlib.decompress(r[0]).decode().splitlines()
        cur_vt, cur_obj, cur_name, strvar = {}, None, None, {}
        listeners = {}  # obj var -> [name, vtable, phases, prio, line]
        for i, l in enumerate(lines):
            m = VT.search(l)
            if m:
                cur_vt[m.group(1)] = int(m.group(2), 16)
            m = NAMEASSIGN.search(l)
            if m:
                strvar[m.group(1)] = (m.group(2), i)
            if "sub_%X(" % namer in l:
                obj = re.search(r"sub_%X\(\s*(?:\(__int64\)\s*)?(\w+)" % namer, l)
                if obj:
                    o = obj.group(1)
                    nm = max((v for v in strvar.values() if v[1] < i), key=lambda x: x[1], default=(None, 0))[0]
                    listeners[o] = [nm, cur_vt.get(o), [], None, i]
            m = REG.search(l)
            if m and int(m.group(1)) == slot:
                o, sv, prio = m.group(2), m.group(3), m.group(4).strip()
                ph = strvar.get(sv, (None,))[0]
                if o in listeners:
                    listeners[o][2].append(ph)
                    listeners[o][3] = prio
                else:
                    listeners[o] = [None, cur_vt.get(o), [ph], prio, i]
        for o, (nm, vt, phs, prio, ln) in listeners.items():
            rows.append((rf, nm, vt, phs, prio, ln))
    # vtable slots -> callbacks
    slots = defaultdict(dict)
    for ch, t in con.execute("select chain, target from iref where kind='func' and depth=1 and reloc=1"):
        base, off = json.loads(ch)[1].split("+")
        slots[int(base, 16)][int(off) // 8] = t & 0xFFFFFFFFFFFFFFFF
    label = dict(con.execute("select ea, label from subsys where rank=1"))
    area = dict(con.execute("select ea, area from me_area"))
    size = dict(con.execute("select ea, size from func"))
    simd = {}
    con.executescript("drop table if exists me_listener; drop table if exists me_callback;"
                      "create table me_listener(reg_func integer, listener text, vtable integer, phases text, "
                      "priority text, line integer);"
                      "create table me_callback(vtable integer, slot integer, func integer, size integer, callees integer,"
                      " label text, area text, simd real);")
    md = ["# PS4 match-loop architecture from listener registrations (generated, static evidence)\n\n",
          "Registrations found in %d functions calling the listener naming function 0x%x; scheduler method at +%d.\n\n"
          % (len(regfuncs), namer, slot), "| registering function | listener | vtable | phases | priority |\n|---|---|---|---|---|\n"]
    seen_vt = set()
    for rf, nm, vt, phs, prio, ln in rows:
        con.execute("insert into me_listener values(?,?,?,?,?,?)", (rf, nm, vt, json.dumps(phs), prio, ln))
        md.append("| 0x%x | %s | %s | %s | %s |\n" % (rf, nm, hex(vt) if vt else "?", ",".join(p for p in phs if p) or "-",
                                                     prio))
        if vt and vt not in seen_vt:
            seen_vt.add(vt)
            for base in (vt, vt + 16):
                for s, f in sorted(slots.get(base, {}).items()):
                    if f not in simd:
                        r = con.execute("select code from dec where ea=?", (f,)).fetchone()
                        c = zlib.decompress(r[0]).decode() if r and r[0] else ""
                        simd[f] = c.count("_mm") / max(1, c.count("\n"))
                    nce = con.execute("select count(distinct dst) from call where src=?", (f,)).fetchone()[0]
                    con.execute("insert into me_callback values(?,?,?,?,?,?,?,?)",
                                (base, s, f, size.get(f), nce, label.get(f), area.get(f), round(simd[f], 3)))
    md.append("\n## Listener vtables and their slot functions (callbacks)\n\n| vtable | slot | function | size | "
              "callees | label | area | simd/line |\n|---|---|---|---|---|---|---|---|\n")
    for vt, s, f, sz, nce, lb, ar, sd in con.execute("select * from me_callback order by vtable, slot"):
        md.append("| 0x%x | %d | 0x%x | %s | %d | %s | %s | %.3f |\n" % (vt, s, f, sz, nce, lb, ar, sd))
    con.commit()
    (out / "me_architecture.md").write_text("".join(md))
    print("registering functions %d, listener registrations %d (named %d, with vtable %d), callbacks %d" % (
        len(regfuncs), len(rows), sum(1 for r in rows if r[1]), sum(1 for r in rows if r[2]),
        con.execute("select count(*) from me_callback").fetchone()[0]))


if __name__ == "__main__":
    main()
