#!/usr/bin/env python3
"""Query the PS4 enrichment reference without opening IDA (Stage I). Text by default, --json for machines.

usage: python3 src/tools/enrich/ref.py [--ref <ps4_ref.sqlite>] [--json] <command> [args]

  fn <rva|name> [--code]      function record: size, name, type, callers, callees, strings, project identity,
                              Windows candidates; --code prints the pseudocode (or its failure)
  search <fts query> [-n N]   full-text search over all pseudocode (FTS5 syntax: words, "phrases", AND/OR/NOT, prefix*)
  str <substring> [-n N]      functions referencing a string containing the text
  const <value> [-n N]        functions using the value as an immediate or reading it from read-only data
  disp <offset> [-n N]        functions accessing [reg + offset] (non-stack), e.g. a structure field
  graph <rva> [--depth D]     callers and callees around a function, D levels (default 1)
  win <win_va|name>           PS4 candidates for a Windows function (matcher output and project pairs)
  related <rva> [-n N]        functions sharing rare callees, strings or constants with it (named first)
  known [substring]           project PS4 identities (db/seeds/ps4) with their three confidences
  stats                       coverage and processing numbers
  class <name|win_vt|ps4_vt>  RTTI class map rows (Windows class name -> PS4 vtable, status, evidence families,
                              candidates; unresolved rows included), PS4 constructors / destructors, object
                              sizes from allocation sites, Windows base classes (RTTI) with mapped PS4 vtables
  layout <class|win_vt|ps4_vt> C-like layout of a mapped class: size, bases, fields f_<offset> with width,
                              readers / writers, embedded polymorphic sub-objects, checks (fn --code then writes
                              the owning class's a1 fields as this->f_<offset>)
  vtable <ps4_vt>             PS4 vtable slots with labels and the mapped class
  ns [prefix]                 namespace index: RTTI classes per namespace, how many mapped to PS4, samples
  finding [text]              curated static findings (id, claim, addresses, three confidences, static chain)
  ucall [site|text]           unresolved indirect calls (site, object source, slot, candidates, status)
  ida <rva>                   prints the ida_query command for a fresh, deeper IDA reading of one function

Addresses: PS4 RVAs at image base 0 (FINDINGS 'PS4 eboot identity'); Windows VAs at 0x140000000.
Every match row is unreviewed unless its class says otherwise (classes: docs/ps4-reference.md).
"""
import json
import re
import sqlite3
import sys
import zlib
from pathlib import Path

import os


def _root():
    """Checkout root that holds private-reference/ (the main checkout; a worktree has none): env PS4REF_ROOT, then
    this file's repository, then the main checkout of a worktree (.claude/worktrees/<name> -> three levels up)."""
    here = Path(__file__).resolve()
    cands = [os.environ.get("PS4REF_ROOT")] + [str(p) for p in here.parents]
    for c in cands:
        if c and (Path(c) / "private-reference" / "enrichment").is_dir():
            return Path(c)
    return here.parents[2]  # this checkout; the reference-not-found message then names the expected path


ROOT = _root()
DEFAULT_REF = os.environ.get("PS4REF", str(ROOT / "private-reference/enrichment/ps4_ref.sqlite"))
WIN_REF = str(ROOT / "private-reference/enrichment/win_ref.sqlite")
MAIN_DB = str(ROOT / "db/functions.sqlite")


def ro(path):
    return sqlite3.connect("file:%s?mode=ro" % path, uri=True) if Path(path).exists() else None


def s64(v):
    v &= 0xFFFFFFFFFFFFFFFF
    return v - (1 << 64) if v >= 1 << 63 else v


class Ref:
    def __init__(self, path):
        self.c = ro(path)
        if self.c is None:
            raise SystemExit("reference not found: %s" % path)
        self.tables = {r[0] for r in self.c.execute("select name from sqlite_master where type in ('table','view')")}
        self.w = ro(WIN_REF)
        self.m = ro(MAIN_DB)

    def has(self, t):
        return t in self.tables

    def resolve(self, s):
        try:
            v = int(s, 16)
        except ValueError:
            r = self.c.execute("select ea from func where name=?", (s,)).fetchone()
            if r is None and self.has("known"):
                r = self.c.execute("select ea from known where name=?", (s,)).fetchone()
            if r is None:
                raise SystemExit("no PS4 function named %s" % s)
            return r[0]
        r = self.c.execute("select ea from func where ea<=? and end_ea>? order by ea desc limit 1", (v, v)).fetchone()
        return r[0] if r else v

    def label(self, ea):
        r = self.c.execute("select name, size from func where ea=?", (ea,)).fetchone()
        k = self.c.execute("select name, identity_conf from known where ea=?", (ea,)).fetchone() if self.has("known") else None
        name = r[0] if r else "?"
        if k:
            name = "%s [%s %s]" % (name, k[0], k[1])
        return {"rva": hex(ea), "name": name, "size": r[1] if r else None}

    def winname(self, va):
        if self.m:
            r = self.m.execute("select name, confidence from functions where pc_addr=?", (va,)).fetchone()
            if r and r[0]:
                return "%s (%s)" % r
        return None

    def code(self, ea):
        r = self.c.execute("select status, err, code from dec where ea=?", (ea,)).fetchone()
        if r is None:
            return "not exported yet"
        if r[2] is None:
            return "decompilation %s: %s" % (r[0], r[1])
        return zlib.decompress(r[2]).decode()

    def fn(self, s, with_code=False):
        ea = self.resolve(s)
        f = self.c.execute("select * from func where ea=?", (ea,)).fetchone()
        if f is None:
            raise SystemExit("no function at %s" % hex(ea))
        cols = [d[0] for d in self.c.execute("select * from func limit 0").description]
        rec = dict(zip(cols, f))
        rec["ea"], rec["end_ea"] = hex(rec["ea"]), hex(rec["end_ea"])
        d = self.c.execute("select status, err, lines, sig, warnings from dec where ea=?", (ea,)).fetchone()
        rec["decompile"] = dict(zip(("status", "error", "lines", "signature", "warnings"), d)) if d else None
        rec["callers"] = [self.label(x)["name"] + "@" + hex(x) for (x,) in
                          self.c.execute("select distinct src from call where dst=? limit 50", (s64(ea),))]
        rec["callees"] = [self.label(x)["name"] + "@" + hex(x & 0xFFFFFFFFFFFFFFFF) for (x,) in
                          self.c.execute("select distinct dst from call where src=? limit 80", (ea,))]
        rec["indirect_calls"] = self.c.execute("select count(*) from icall where func=?", (ea,)).fetchone()[0]
        rec["strings"] = [t for (t,) in self.c.execute("select text from sref where func=? limit 40", (ea,))]
        if self.has("iref"):  # inferred, through pointer tables; reloc 1 = slot is an ELF relocation
            rec["indirect_strings"] = [{"text": t, "chain": json.loads(ch), "reloc": rl} for t, ch, rl in self.c.execute(
                "select text, chain, reloc from iref where func=? and kind='string' limit 30", (ea,))]
            rec["indirect_func_ptrs"] = self.c.execute("select count(*) from iref where func=? and kind='func'",
                                                       (ea,)).fetchone()[0]
        if self.has("known"):
            k = self.c.execute("select name, identity_conf, win_ea, win_name, equivalence_conf, behaviour_conf, evidence "
                               "from known where ea=?", (ea,)).fetchone()
            rec["project_identity"] = dict(zip(("name", "identity", "win", "win_name", "equivalence", "behaviour",
                                                "evidence"), k)) if k else None
            if k and k[2] is not None:
                rec["project_identity"]["win"] = hex(k[2])
        if self.has("xmatch"):
            rec["windows_candidates"] = [{"win": hex(w), "win_name": self.winname(w), "status": st, "signals": sg,
                                          "round": r, "score": sc} for w, st, sg, r, sc in self.c.execute(
                "select win_ea, status, signals, round, score from xmatch where ps4_ea=?", (ea,))]
            if self.has("xreview"):
                for c in rec["windows_candidates"]:
                    v = self.c.execute("select verdict, reviewer from xreview where ps4_ea=? and win_ea=?",
                                       (ea, int(c["win"], 16))).fetchone()
                    c["review"] = "%s (%s)" % v if v else "unreviewed"
        if self.has("suggest"):
            rec["suggested_unverified"] = [dict(zip(("name", "role", "subsystem", "evidence", "by"), r)) for r in self.c.execute(
                "select name, role, subsystem, evidence, source from suggest where ea=?", (ea,))]
        rec["vtable_slots"] = self.slot_classes(ea)
        if self.has("class_method"):
            rec["class_roles"] = ["%s %s" % r for r in self.c.execute(
                "select l.class, m.role from class_method m join class_layout l using(win_vtable) where m.ea=?", (ea,))]
        if with_code:
            rec["code"] = self.annotate(ea, self.code(ea))
        return rec

    def this_class(self, ea):
        """(win_vtable, class) when the function belongs to exactly one mapped class in a non-inherited role."""
        if not self.has("class_method"):
            return None
        rows = self.c.execute("select distinct m.win_vtable, l.class from class_method m join class_layout l "
                              "using(win_vtable) where m.ea=? and m.role != 'inherited'", (ea,)).fetchall()
        return rows[0] if len(rows) == 1 else None

    def annotate(self, ea, code):
        """Pseudocode with a1 field accesses of the owning class written as this->f_<offset> (class_field rows with the
        same width only; other accesses stay raw) and a header naming the class. Text only: the IDA database and the
        stored pseudocode are unchanged."""
        tc = self.this_class(ea)
        if not tc or code.startswith(("not exported", "decompilation ")):
            return code
        width = dict(self.c.execute("select offset, width from class_field where win_vtable=?", (tc[0],)))
        st = self.c.execute("select status from rtti_map where win_vtable=?", (tc[0],)).fetchone()
        return "// this (a1) = %s [rtti_map %s]; this->f_<hex> = class_field offset (ref.py layout)\n%s" % (
            tc[1], st[0] if st else "?", rewrite_fields(code, width))

    def layout(self, s):
        """C-like declaration of a mapped class from class_layout / class_field (names f_<offset>, never invented)."""
        if not self.has("class_layout"):
            raise SystemExit("this reference has no class_layout table")
        try:
            v = int(s, 16)
            r = self.c.execute("select * from class_layout where win_vtable=? or ps4_vtable=?", (v, v)).fetchone()
        except ValueError:
            r = self.c.execute("select * from class_layout where class=?", (s,)).fetchone() or \
                self.c.execute("select * from class_layout where class like ? order by class", ("%" + s + "%",)).fetchone()
        if r is None:
            raise SystemExit("no class layout for %s" % s)
        cols = [d[0] for d in self.c.execute("select * from class_layout limit 0").description]
        d = dict(zip(cols, r))
        st = self.c.execute("select status from rtti_map where win_vtable=?", (d["win_vtable"],)).fetchone()
        emb = {o: (k, lab) for o, k, lab in json.loads(d["embedded"])}
        bases = self.c.execute("select bases from class_info where win_vtable=?", (d["win_vtable"],)).fetchone()
        lines = ["// %s  PS4 vtable %s  Windows vtable %s  rtti_map %s" % (d["class"], hex(d["ps4_vtable"]),
                 hex(d["win_vtable"]), st[0] if st else "?"),
                 "// size %s (%s)  Windows bases %s" % (hex(d["size"]) if d["size"] else "unknown", d["size_kind"],
                                                       bases[0] if bases else "[]"),
                 "// checks %s" % d["checks"],
                 "struct %s {" % d["class"].replace("::", "__"),
                 "  /* 0x0 */ void *vptr;  // %s" % hex(d["ps4_vtable"])]
        if d["base_size"]:
            lines.append("  // 0x0 .. %s: largest mapped base with a known size (its fields are inherited)" %
                         hex(d["base_size"]))
        for off, wd, types, rd, wr, nf, conf, origin in self.c.execute(
                "select offset, width, types, readers, writers, nfuncs, conflict, origin from class_field "
                "where win_vtable=? and offset > 0 order by offset", (d["win_vtable"],)):
            note = "%d fn, r%d w%d%s%s" % (nf, len(json.loads(rd)), len(json.loads(wr)), ", width conflict" if conf else "",
                                          ", from base methods" if origin == "base" else "")
            if off in emb:
                note += ", sub-object %s %s" % emb.pop(off)
            lines.append("  /* %s */ %s f_%x;  // %s" % (hex(off), C_TYPE.get(wd, "_BYTE[%d]" % wd), off, note))
        for off, (k, lab) in sorted(emb.items()):
            lines.append("  /* %s */ // %s sub-object %s (no direct access)" % (hex(off), k, lab))
        lines.append("};")
        return "\n".join(lines)

    def search(self, q, n):
        if not self.has("code_fts"):
            raise SystemExit("index not built (build_index.py)")
        return [self.label(r) for (r,) in self.c.execute(
            "select rowid from code_fts where code_fts match ? order by rank limit ?", (q, n))]

    def strs(self, sub, n):
        q = "select func, text, 'direct' from sref where text like :t"
        if self.has("iref"):
            q += " union select func, text, 'indirect depth ' || depth from iref where kind='string' and text like :t"
        return [dict(self.label(f), string=t, via=v) for f, t, v in self.c.execute(q + " limit :n",
                                                                                 {"t": "%" + sub + "%", "n": n})]

    def const(self, v, n):
        v = s64(int(v, 0))
        rows = self.c.execute("select func, 'imm' from imm where value=? union select func, 'rodata' from dref "
                              "where value=? and kind='ro' limit ?", (v, v, n)).fetchall()
        return [dict(self.label(f), via=k) for f, k in rows]

    def disp(self, v, n):
        rows = self.c.execute("select func, base, width from disp where value=? limit ?", (int(v, 0), n)).fetchall()
        return [dict(self.label(f), base=b, width=wd) for f, b, wd in rows]

    def graph(self, s, depth):
        ea = self.resolve(s)
        out = {"root": self.label(ea), "callers": [], "callees": []}
        for rel, q in (("callers", "select distinct src from call where dst=?"),
                       ("callees", "select distinct dst from call where src=?")):
            frontier, seen = [ea], {ea}
            for lvl in range(1, depth + 1):
                nxt = []
                for x in frontier:
                    for (y,) in self.c.execute(q, (s64(x),)):
                        y &= 0xFFFFFFFFFFFFFFFF
                        if y not in seen:
                            seen.add(y)
                            nxt.append(y)
                            out[rel].append(dict(self.label(y), level=lvl, via=hex(x)))
                frontier = nxt[:200]
        return out

    def win(self, s):
        try:
            va = int(s, 16)
        except ValueError:
            r = self.m.execute("select pc_addr from functions where name=?", (s,)).fetchone() if self.m else None
            if not r:
                raise SystemExit("no Windows function named %s" % s)
            va = r[0]
        out = {"win": hex(va), "win_name": self.winname(va), "project_pairs": [], "matcher": [], "top5": []}
        if self.has("known"):
            out["project_pairs"] = [dict(self.label(e), equivalence=q) for e, q in self.c.execute(
                "select ea, equivalence_conf from known where win_ea=?", (va,))]
        if self.has("xmatch"):
            out["matcher"] = [dict(self.label(p), status=st, signals=sg, round=r, score=sc) for p, st, sg, r, sc in
                              self.c.execute("select ps4_ea, status, signals, round, score from xmatch where win_ea=?", (va,))]
        if self.has("class_method"):  # class identity of the PS4 twin (automatic; class status in brackets)
            for row in out["project_pairs"] + out["matcher"]:
                row["ps4_class_roles"] = ["%s %s [%s]" % r for r in self.c.execute(
                    "select l.class, m.role, coalesce(t.status, '?') from class_method m join class_layout l "
                    "using(win_vtable) left join rtti_map t using(win_vtable) where m.ea=? and m.role != 'inherited'",
                    (int(row["rva"], 16),))]
        if self.has("xcand"):
            out["top5"] = [dict(self.label(p), rank=k, score=sc) for k, p, sc in
                           self.c.execute("select rank, ps4_ea, score from xcand where win_ea=? order by rank", (va,))]
        out["external_refs"] = external_refs(va)
        return out

    def related(self, s, n):
        ea = self.resolve(s)
        q = """with mine(t) as (select 's'||text from sref where func=:e union select 'i'||value from imm where func=:e
                 union select 'c'||dst from call where src=:e)
               select f, count(*) k from (
                 select func f, 's'||text t from sref where text in (select text from sref where func=:e)
                 union all select func, 'i'||value from imm where value in (select value from imm where func=:e)
                 union all select src, 'c'||dst from call where dst in (select dst from call where src=:e)
                   and dst in (select dst from call group by dst having count(distinct src) < 30))
               where f != :e group by f order by k desc limit :n"""
        return [dict(self.label(f), shared=k) for f, k in self.c.execute(q, {"e": ea, "n": n})]

    def known(self, sub):
        if not self.has("known"):
            return []
        return [dict(zip(("rva", "name", "identity", "win", "win_name", "equivalence", "behaviour"),
                         (hex(e), nm, i, hex(w) if w else None, wn, q, b))) for e, nm, i, w, wn, q, b in self.c.execute(
            "select ea, name, identity_conf, win_ea, win_name, equivalence_conf, behaviour_conf from known "
            "where name like ? order by name", ("%" + (sub or "") + "%",))]

    def slot_classes(self, ea):
        """PS4 vtables holding the function, with slot index and mapped RTTI class (if any)."""
        if not self.has("vtable"):
            return []
        out = []
        for a, slots in self.c.execute("select addr, slots from vtable where slots like ?", ('%"' + hex(ea) + '"%',)):
            idx = [i for i, s in enumerate(json.loads(slots)) if int(s, 16) == ea]
            row = self.c.execute("select class, status from rtti_map where ps4_vtable=?", (a,)).fetchone() \
                if self.has("rtti_map") else None
            out.append({"vtable": hex(a), "slots": idx, "class": "%s (%s)" % row if row else None})
        return out

    def vtable(self, s):
        a = int(s, 16)
        r = self.c.execute("select nslots, slots from vtable where addr=?", (a,)).fetchone()
        if r is None:
            raise SystemExit("no PS4 vtable at %s" % hex(a))
        m = self.c.execute("select class, win_vtable, status, families from rtti_map where ps4_vtable=?",
                           (a,)).fetchall() if self.has("rtti_map") else []
        return {"vtable": hex(a), "nslots": r[0],
                "classes": ["%s win=%s %s [%s]" % (c, hex(w), st, f) for c, w, st, f in m],
                "slots": [dict(self.label(int(x, 16)), slot=i) for i, x in enumerate(json.loads(r[1]))]}

    def cls(self, s, n):
        """rtti_map rows by class substring, Windows vtable or PS4 vtable; unresolved rows keep their candidates."""
        if not self.has("rtti_map"):
            raise SystemExit("this reference has no rtti_map table")
        try:
            v = int(s, 16)
            q, p = "select * from rtti_map where win_vtable=? or ps4_vtable=?", (v, v)
        except ValueError:
            q, p = "select * from rtti_map where class like ? order by class limit ?", ("%" + s + "%", n)
        cur = self.c.execute(q, p)
        cols = [d[0] for d in cur.description]
        out = []
        for row in cur:
            d = dict(zip(cols, row))
            for k in ("win_vtable", "ps4_vtable"):
                d[k] = hex(d[k]) if d[k] is not None else None
            d["candidates"] = json.loads(d["candidates"] or "[]")
            d.pop("evidence")
            wv = int(d["win_vtable"], 16)
            if self.has("class_info"):
                ci = self.c.execute("select ctors, dtors, sizes, bases, dtor_pair from class_info where win_vtable=?",
                                    (wv,)).fetchone()
                if ci:
                    d["ps4_ctors"], d["ps4_dtors"], d["sizes"] = (json.loads(x) for x in ci[:3])
                    d["bases"] = json.loads(ci[3])  # [Windows base class, mdisp, mapped PS4 vtable]
                    d["dtor_pair_D1_D0"] = json.loads(ci[4]) if ci[4] else None
            if "bases" not in d and self.has("rtti_hier"):
                h = self.c.execute("select bases from rtti_hier where win_vtable=?", (wv,)).fetchone()
                if h:
                    d["bases"] = json.loads(h[0])
            out.append(d)
        return out

    def table_rows(self, table, where, params):
        if not self.has(table):
            raise SystemExit("this reference has no %s table" % table)
        cur = self.c.execute("select * from %s %s" % (table, where), params)
        cols = [d[0] for d in cur.description]
        return [dict(zip(cols, r)) for r in cur]

    def ns(self, s, n):
        """Namespace index (table ns_index): classes per namespace and how many are mapped to PS4."""
        rows = self.table_rows("ns_index", "where namespace like ? order by classes desc limit ?",
                               ((s or "") + "%", n))
        for r in rows:
            r["sample"] = json.loads(r["sample"])
        return rows

    def finding(self, s):
        """Curated static findings (table finding) whose id, topic, claim or addresses contain the text."""
        q = "%" + (s or "") + "%"
        return self.table_rows("finding", "where id like ? or topic like ? or claim like ? or addresses like ?",
                               (q, q, q, q))

    def ucall(self, s):
        """Unresolved indirect calls (table ucall), optionally filtered by site or text."""
        q = "%" + (s or "") + "%"
        return self.table_rows("ucall", "where site like ? or object_source like ? or candidates like ?", (q, q, q))

    def stats(self):
        st = {"functions": self.c.execute("select count(*) from func").fetchone()[0],
              "decompile": dict(self.c.execute("select status, count(*) from dec where ea in (select ea from func) group by status").fetchall()),
              "calls": self.c.execute("select count(*) from call").fetchone()[0],
              "data_refs": self.c.execute("select count(*) from dref").fetchone()[0],
              "string_refs": self.c.execute("select count(*) from sref").fetchone()[0],
              "named_nonauto": self.c.execute("select count(*) from func where name_kind!='auto'").fetchone()[0],
              "meta": {k: json.loads(v) for k, v in self.c.execute("select k, v from meta")}}
        if self.has("known"):
            st["project_identities"] = self.c.execute("select count(*) from known").fetchone()[0]
        if self.has("xmatch"):
            st["matches"] = dict(self.c.execute("select status, count(*) from xmatch group by status").fetchall())
        if self.has("suggest"):
            st["suggested"] = self.c.execute("select count(*) from suggest").fetchone()[0]
        if self.has("rtti_map"):
            st["rtti_map"] = dict(self.c.execute("select status, count(*) from rtti_map group by status").fetchall())
        return st


C_TYPE = {1: "_BYTE", 2: "_WORD", 4: "_DWORD", 8: "_QWORD", 16: "_OWORD"}
_W = {"_BYTE": 1, "char": 1, "unsigned __int8": 1, "__int8": 1, "bool": 1, "_WORD": 2, "__int16": 2,
      "unsigned __int16": 2, "_DWORD": 4, "int": 4, "unsigned int": 4, "float": 4, "_QWORD": 8, "__int64": 8,
      "unsigned __int64": 8, "double": 8, "_OWORD": 16, "__m128": 16, "__m128i": 16, "void *": 8}
_N = r"(0x[0-9A-Fa-f]+|\d+)(?:uLL|LL|i64|u)?"
# same access forms as structs.py: *(T *)(a1 + N) and *((T *)a1 + k)
_ACC = [(re.compile(r"\*\(\s*(?:unsigned\s+)?([\w ]+?)\s*\*\s*\)\s*\(\s*a1\s*\+\s*" + _N + r"\s*\)"), False),
        (re.compile(r"\*\(\s*\(\s*(?:unsigned\s+)?([\w ]+?)\s*\*\s*\)\s*a1\s*\+\s*" + _N + r"\s*\)"), True)]


def rewrite_fields(code, width):
    """Replace a1 field accesses whose (offset, width) is a known field by this->f_<hex offset>."""
    for rx, scaled in _ACC:
        def sub(m):
            w = _W.get(m.group(1).strip())
            off = int(m.group(2), 0) * (w if scaled else 1) if w else None
            return "this->f_%x" % off if off is not None and width.get(off) == w else m.group(0)
        code = rx.sub(sub, code)
    return code


def show(obj, as_json):
    if as_json:
        print(json.dumps(obj, indent=1, default=str))
        return
    if isinstance(obj, list):
        for r in obj:
            print("  ".join("%s=%s" % (k, v) for k, v in r.items()))
        print("(%d rows)" % len(obj))
        return
    code = obj.pop("code", None) if isinstance(obj, dict) else None
    for k, v in obj.items():
        if isinstance(v, list) and v and isinstance(v[0], dict):
            print("%s:" % k)
            for r in v:
                print("    " + "  ".join("%s=%s" % (a, b) for a, b in r.items()))
        else:
            print("%s: %s" % (k, v))
    if code:
        print("-" * 60)
        print(code)


def selftest():
    """Builds a three-function reference in a temporary file and checks the main commands (no real data needed)."""
    import tempfile
    d = tempfile.mkdtemp()
    p = os.path.join(d, "t.sqlite")
    c = sqlite3.connect(p)
    c.executescript("""
      create table meta(k text primary key, v text);
      create table func(ea integer primary key, end_ea integer, size integer, name text, name_kind text, flags integer,
        nchunks integer, nbb integer, nedges integer, ninsn integer, ncall integer, nicall integer, mnem_hash text,
        tinfo text, seg text);
      create table call(src integer, dst integer, site integer); create table icall(func integer, site integer,
        kind text, disp integer, target integer);
      create table dref(func integer, target integer, kind text, value integer, tname text);
      create table sref(func integer, target integer, text text); create table imm(func integer, value integer);
      create table disp(func integer, base text, value integer, width integer);
      create table dec(ea integer primary key, status text, err text, warnings text, sig text, lines integer, ms integer,
        code blob, attempts integer, ts text);
      create table known(ea integer, name text, identity_conf text, win_ea integer, win_name text,
        equivalence_conf text, behaviour_conf text, evidence text, source text);
      insert into func values(16,48,32,'sub_10','auto',0,1,1,0,5,1,0,'',null,'CODE'),
                             (64,80,16,'sub_40','auto',0,1,1,0,3,0,0,'',null,'CODE'),
                             (96,112,16,'sub_60','auto',0,1,1,0,3,0,0,'',null,'CODE');
      insert into call values(16,64,20); insert into sref values(16,4096,'hello table');
      insert into imm values(64,1234); insert into disp values(64,'rdi',368,4);
      insert into known values(64,'Test_Known_Fn','probable',5368713216,null,'guess','none','test','t');
      create table vtable(addr integer primary key, nslots integer, slots text);
      insert into vtable values(4096, 2, '["0x10", "0x40"]');
      create table rtti_map(win_vtable integer primary key, class text, col_offset integer, win_slots integer,
        ps4_vtable integer, ps4_slots integer, status text, votes integer, runner_up integer, slot_agree integer,
        families text, evidence text, candidates text);
      insert into rtti_map values(5368713216,'match::TestListener',0,1,4096,2,'candidate',1,0,1,'slot-votes','{}','[]');
      create table class_info(win_vtable integer primary key, class text, ps4_vtable integer, status text,
        ctors text, dtors text, also_stores text, sizes text, size_sites text, sfamily integer, bases text,
        dtor_pair text);
      insert into class_info values(5368713216,'match::TestListener',4096,'candidate','["0x10"]','[]','[]','[128]',
        '[]',null,'[["match::ObjectListener", 0, null]]',null);
      create table class_method(ea integer, win_vtable integer, role text);
      insert into class_method values(16, 5368713216, 'ctor');
      create table class_field(win_vtable integer, offset integer, width integer, types text, readers text,
        writers text, nfuncs integer, conflict integer, origin text);
      insert into class_field values(5368713216, 124, 4, '["_DWORD"]', '[]', '["0x10"]', 1, 0, 'own');
      create table class_layout(win_vtable integer primary key, class text, ps4_vtable integer, size integer,
        size_kind text, base_size integer, extent integer, own_fields integer, base_fields integer,
        conflicts integer, embedded text, checks text);
      insert into class_layout values(5368713216,'match::TestListener',4096,128,'one',null,128,1,0,0,
        '[[8, "base", "match::ObjectListener"]]','{}');
      create table ns_index(namespace text primary key, classes integer, mapped integer, auto_strong integer,
        reviewed integer, sample text);
      insert into ns_index values('match',10,4,1,0,'["match::TestListener"]');
      create table finding(id, topic, platform, claim, addresses, ps4_identity, win_equivalence, behaviour,
        static_chain, source);
      insert into finding values('T1','scheduler','ps4','test claim','0x40','confirmed','n/a','n/a','complete','t');
      create table ucall(site, object_source, slot, candidates, status, source);
      insert into ucall values('0x10','obj +8','0x18','none','open','t');
    """)
    c.execute("insert into dec values(16,'ok',null,null,'int f()',3,1,?,1,'t')", (zlib.compress(
        b"int f() { *(_DWORD *)(a1 + 124) = 1; *(_QWORD *)(a1 + 124) = 2; return 1; }"),))
    c.commit()
    c.close()
    r = Ref(p)
    f = r.fn("0x10", True)
    assert f["callees"] == ["sub_40 [Test_Known_Fn probable]@0x40"], f["callees"]
    assert f["strings"] == ["hello table"] and "return 1" in f["code"]
    assert r.fn("Test_Known_Fn")["ea"] == "0x40"
    assert [x["rva"] for x in r.const("1234", 5)] == ["0x40"]
    assert [x["rva"] for x in r.disp("0x170", 5)] == ["0x40"]
    assert [x["rva"] for x in r.strs("table", 5)] == ["0x10"]
    assert [x["rva"] for x in r.graph("0x40", 1)["callers"]] == ["0x10"]
    assert r.stats()["functions"] == 3
    assert r.fn("0x40")["vtable_slots"] == [{"vtable": "0x1000", "slots": [1],
                                             "class": "match::TestListener (candidate)"}]
    assert r.cls("TestListener", 5)[0]["ps4_vtable"] == "0x1000"
    assert r.cls("0x1000", 5)[0]["class"] == "match::TestListener"
    assert r.cls("TestListener", 5)[0]["sizes"] == [128] and r.cls("0x1000", 5)[0]["ps4_ctors"] == ["0x10"]
    assert r.vtable("0x1000")["slots"][1]["slot"] == 1
    assert r.ns("ma", 5)[0]["sample"] == ["match::TestListener"]
    assert r.finding("scheduler")[0]["id"] == "T1" and r.ucall("0x10")[0]["status"] == "open"
    code = r.fn("0x10", True)["code"]
    assert "this->f_7c = 1" in code and "*(_QWORD *)(a1 + 124) = 2" in code and "match::TestListener" in code, code
    assert r.fn("0x10")["class_roles"] == ["match::TestListener ctor"]
    assert r.win("0x140001000")["project_pairs"][0]["ps4_class_roles"] == []  # 0x40 holds no class role
    lay = r.layout("TestListener")
    assert "/* 0x7c */ _DWORD f_7c;" in lay and "base sub-object match::ObjectListener" in lay, lay
    assert rewrite_fields("*((_DWORD *)a1 + 31)", {124: 4}) == "this->f_7c"
    print("selftest ok")


def external_refs(va):
    """Rows of the external reference catalogue (private-reference/extref/catalogue.tsv, session 139) naming this Windows address.
    Leads only: external claims are never game evidence. Empty when the catalogue is absent (e.g. a worktree without private-reference)."""
    import csv, subprocess
    here = Path(__file__).resolve().parents[3]
    roots = [here]
    try:
        roots.append(Path(subprocess.run(["git", "-C", str(here), "rev-parse", "--path-format=absolute", "--git-common-dir"],
                                         capture_output=True, text=True, timeout=10).stdout.strip()).parent)
    except (OSError, subprocess.SubprocessError):
        pass
    for root in roots:
        f = root / "private-reference" / "extref" / "catalogue.tsv"
        if f.exists():
            out = []
            for r in csv.DictReader(open(f), delimiter="\t"):
                tok = r["item"].split(" ", 1)[0]
                if tok.startswith("0x") and int(tok, 16) in (va, va + 0x140000000):
                    out.append({k: r[k] for k in ("id", "repo", "kind", "item", "value", "coverage", "confidence", "verification",
                                                   "milestone", "followup")})
            return out
    return []


def main():
    a = sys.argv[1:]
    if a[:1] == ["--selftest"]:
        return selftest()
    ref = DEFAULT_REF
    if "--ref" in a:
        i = a.index("--ref")
        ref = a[i + 1]
        del a[i:i + 2]
    as_json = "--json" in a
    a = [x for x in a if x != "--json"]
    n = 30
    if "-n" in a:
        i = a.index("-n")
        n = int(a[i + 1])
        del a[i:i + 2]
    if not a:
        raise SystemExit(__doc__)
    cmd, args = a[0], a[1:]
    if cmd == "ida":
        print('IDADIR="/Applications/IDA Professional 9.5.app/Contents/MacOS" ~/Applications/ida-mcp/venv/bin/python '
              'src/tools/ida_query.py --platform ps4 private-reference/enrichment/db/eboot_work.i64 '
              'private-reference/enrichment/ida_query %s   # one IDA process at a time' % args[0])
        return
    r = Ref(ref)
    if cmd == "fn":
        show(r.fn(args[0], "--code" in args), as_json)
    elif cmd == "search":
        show(r.search(" ".join(args), n), as_json)
    elif cmd == "str":
        show(r.strs(args[0], n), as_json)
    elif cmd == "const":
        show(r.const(args[0], n), as_json)
    elif cmd == "disp":
        show(r.disp(args[0], n), as_json)
    elif cmd == "graph":
        d = int(args[args.index("--depth") + 1]) if "--depth" in args else 1
        show(r.graph(args[0], d), as_json)
    elif cmd == "win":
        show(r.win(args[0]), as_json)
    elif cmd == "related":
        show(r.related(args[0], n), as_json)
    elif cmd == "known":
        show(r.known(args[0] if args else ""), as_json)
    elif cmd == "stats":
        show(r.stats(), as_json)
    elif cmd == "class":
        show(r.cls(args[0], n), as_json)
    elif cmd == "layout":
        print(r.layout(args[0]))
    elif cmd == "vtable":
        show(r.vtable(args[0]), as_json)
    elif cmd == "ns":
        show(r.ns(args[0] if args else "", n), as_json)
    elif cmd == "finding":
        show(r.finding(args[0] if args else ""), as_json)
    elif cmd == "ucall":
        show(r.ucall(args[0] if args else ""), as_json)
    else:
        raise SystemExit(__doc__)


if __name__ == "__main__":
    main()
