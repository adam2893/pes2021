"""Public-safe export of the PS4 enrichment reference for the project dashboard -> docs/ps4-eboot.json.

usage: python3 -I src/tools/enrich/dashboard_export.py <ps4_ref.sqlite> <win_ref.sqlite> <db/functions.sqlite> \
           <docs/enrichment/dashboard_history.json> <out.json>
       python3 -I src/tools/enrich/dashboard_export.py selftest

Source of truth: the published reference (tables and meta rows written by the enrichment tools, including
meta('bench_eval') from bench_eval.py and meta('class_layout') from class_layout.py), the project names database
(Windows names and subsystems that the dashboard already publishes), and the curated history file (stage narrative and
historical measurements that cannot be regenerated). Nothing here is hand-counted.

Published: counts, statuses, confidences, evidence-family labels, PS4 / Windows addresses, Windows RTTI class names,
project names of Windows functions, field offsets and widths, curated finding summaries. Never published: pseudocode,
disassembly, bytes, string or table contents beyond finding summaries, suggestion names, file paths, database rows of
candidate matches (counted only). check_public() enforces the path and code markers before the file is written.
"""
import collections, json, os, re, sqlite3, subprocess, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from naming_metrics import collect as naming  # noqa: E402
from win_ctor_leads import leads as ctor_leads  # noqa: E402

ACCEPTED = ("project-pair", "reviewed-anchor", "string-anchor", "auto-strong", "vslot-strong")
FORBIDDEN = [re.compile(p) for p in (r"/Users/", r"private-reference", r"\.sqlite\b", r"\.i64\b", r"notes\.md\b",
                                     r"\.tsv\b", r"\*\(_[A-Z]+ \*\)",
                                     r"\ba1 \+ \d", r"__fastcall", r"LODWORD\(", r"\bsub_[0-9A-F]{5,}\(")]


def check_public(text):
    """Raise when the serialised export contains a path or a pseudocode marker."""
    for rx in FORBIDDEN:
        m = rx.search(text)
        if m:
            raise SystemExit("export refused: forbidden marker %r near %r" % (rx.pattern, text[max(0, m.start() - 60):m.end() + 60]))


def namespace(cls):
    if cls.startswith(("?$", ".?A")):
        return "(template)"
    parts = cls.split("::")[:-1]
    return "::".join(parts[:2]) if parts else "(global)"


def families(signals):
    return [s for s in (signals or "").split("+") if s]


def meta(c, k):
    r = c.execute("select v from meta where k=?", (k,)).fetchone()
    return json.loads(r[0]) if r else None


def rows(c, q, *a):
    return c.execute(q, a).fetchall()


def build(c, wr, m, hist, commit):
    out = {"schema": 1, "source_commit": commit, "status": hist["status"]}
    pub = meta(c, "published") or {}
    out["reference_snapshot"] = pub.get("ts")
    total = c.execute("select count(*) from func").fetchone()[0]
    dec = dict(rows(c, "select status, count(*) from dec where ea in (select ea from func) group by status"))
    rmap = dict(rows(c, "select status, count(*) from rtti_map group by status"))
    xm = dict(rows(c, "select status, count(*) from xmatch group by status"))
    names = naming(c, m)
    cl = meta(c, "class_layout") or {}
    info = rows(c, "select ctors, dtor_pair, sizes from class_info")
    out["overview"] = {
        "functions": total, "decompile": dec, "decompiled_text": dec.get("ok", 0) + dec.get("partial", 0),
        "vtables": c.execute("select count(*) from vtable").fetchone()[0],
        "inheritance_candidates": c.execute("select count(*) from vinherit").fetchone()[0],
        "rtti_vtables": sum(rmap.values()), "rtti_status": rmap,
        "rtti_mapped": sum(rmap.get(k, 0) for k in ("auto-strong", "candidate", "reviewed")),
        "matches": xm, "accepted_pairs": sum(v for k, v in xm.items() if k in ACCEPTED),
        "identities": names,
        "classes": {"mapped": len(info), "with_ctor": sum(1 for i in info if i[0] != "[]"),
                    "with_dtor_pair": sum(1 for i in info if i[1]), "with_size": sum(1 for i in info if i[2] != "[]"),
                    "with_one_size": sum(1 for i in info if len(json.loads(i[2])) == 1)},
        "layout": {k: cl.get(k) for k in ("fields", "own_fields", "base_fields", "width_conflicts", "classes_with_fields",
                                           "embedded_members", "embedded_members_named", "methods")},
        "annotation": cl.get("annotation"),
    }
    out["matching"] = matching(c, wr, m)
    out["matching"]["identity_categories"] = identity_categories(c, xm)
    ind = meta(c, "indirect") or {}
    out["overview"]["indirect"] = {"pointer_tables": ind.get("tables"),
                                   "indirect_strings": c.execute("select count(*) from iref where kind='string'").fetchone()[0],
                                   "function_pointers": c.execute("select count(*) from iref where kind='func'").fetchone()[0],
                                   "unresolved_calls_recorded": c.execute("select count(*) from ucall").fetchone()[0]}
    out["practice"] = {"examples": hist["examples"], "limitations": hist["limitations"], "query_tool": hist["query_tool"]}
    out["classes"] = classes(c)
    out["architecture"] = architecture(c)
    out["architecture"]["diagram"] = hist["architecture_diagram"]
    be = meta(c, "bench_eval")
    out["benchmarks"] = {"evaluation": be, "history": hist["benchmark_history"],
                         "b4_heldout_series": hist["b4_heldout_series"], "leakage_warning": hist["leakage_warning"],
                         "structure_validation": {"checks": cl.get("checks"),
                                                  "cross_platform_fields": cl.get("cross_platform_fields")}}
    out["history"] = {"stages": hist["stages"], "integrations": hist["integrations"]}
    out["exclusions"] = hist["exclusions"]
    return out


def port_addresses():
    """Windows addresses with a port row (db/seeds/ports): functions reimplemented in the reconstruction."""
    root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
    out = set()
    for dirpath, _, files in os.walk(os.path.join(root, "db", "seeds", "ports")):
        for f in files:
            if f.endswith(".tsv"):
                for line in open(os.path.join(dirpath, f)):
                    if line.strip() and line[0] != "#":
                        out.add(int(line.split("\t")[0], 16))
    return out


def identity_categories(c, xm):
    """Four separate categories, never added together: automatic candidates, automatic accepted pairs, reviewed
    identities, and the project's recorded PS4 identities with their Windows-equivalence and behaviour confidences;
    plus how many paired Windows functions have been reimplemented."""
    ports = port_addresses()
    known = rows(c, "select win_ea, identity_conf, equivalence_conf, behaviour_conf from known")
    acc = rows(c, "select win_ea from xmatch where status in (%s)" % ",".join("'%s'" % s for s in ACCEPTED))
    return {"automatic_candidates": xm.get("candidate", 0) + xm.get("vslot-candidate", 0),
            "automatic_accepted": sum(xm.get(k, 0) for k in ("string-anchor", "auto-strong", "vslot-strong")),
            "reviewed_pairs": xm.get("project-pair", 0) + xm.get("reviewed-anchor", 0),
            "project_identities": len(known),
            "project_identity_conf": dict(collections.Counter(k[1] for k in known)),
            "project_equivalence_conf": dict(collections.Counter(k[2] for k in known)),
            "project_behaviour_conf": dict(collections.Counter(k[3] for k in known)),
            "pairs_with_reimplemented_windows_function": sum(1 for (w,) in acc if w in ports),
            "reimplemented_windows_functions": len(ports)}


def matching(c, wr, m):
    named = dict(rows(m, "select pc_addr, name from functions where name is not null and name != ''"))
    subsystem = dict(rows(m, "select pc_addr, subsystem from functions where name is not null and subsystem is not null"))
    role = collections.defaultdict(list)
    for ea, cls, ro, st in rows(c, "select m.ea, l.class, m.role, t.status from class_method m join class_layout l "
                                   "using(win_vtable) join rtti_map t using(win_vtable) where m.role != 'inherited'"):
        role[ea].append([cls, ro, st])
    reviewed = {(w, p): v for w, p, v in rows(c, "select win_ea, ps4_ea, verdict from anchor_reviewed")}
    reviewed.update({(w, p): v for w, p, v in rows(c, "select win_ea, ps4_ea, verdict from xreview")})
    fam = collections.Counter()
    pairs, twin_of = [], {}
    for w, p, st, sg in rows(c, "select win_ea, ps4_ea, status, signals from xmatch"):
        if st not in ACCEPTED:
            continue
        twin_of[w] = p
        fam.update(families(sg) or [st])
        r = role.get(p, [])
        pairs.append([hex(w), hex(p), st, "+".join(families(sg)), named.get(w, ""), subsystem.get(w, ""),
                      r[0] if len(r) == 1 else None, reviewed.get((w, p), "")])
    sub = collections.defaultdict(lambda: [0, 0])
    for a, s in subsystem.items():
        sub[s][0] += 1
        sub[s][1] += a in twin_of
    ns = [list(r) for r in rows(c, "select namespace, classes, mapped, auto_strong, reviewed from ns_index order by classes desc")]
    verdicts = collections.Counter()
    for (w, p), v in reviewed.items():
        verdicts[v] += 1
    lead_rows = ctor_leads(c, wr, m)
    return {"status_counts": dict(rows(c, "select status, count(*) from xmatch group by status")),
            "signal_families": dict(fam.most_common()),
            "review_verdicts": dict(verdicts),
            "subsystems": sorted([[s, n, k] for s, (n, k) in sub.items()], key=lambda r: -r[1]),
            "namespaces": ns,
            "pairs_columns": ["win", "ps4", "status", "signals", "win_name", "win_subsystem", "ps4_class_role", "review"],
            "pairs": sorted(pairs),
            "ctor_leads_columns": ["win", "ps4", "class", "class_status", "pair_status", "windows_check"],
            "ctor_leads": [[hex(a), hex(b), cls, cs, ps, k] for a, b, cls, cs, ps, k in lead_rows]}


def classes(c):
    hier = dict(rows(c, "select win_vtable, bases from rtti_hier"))
    fields = collections.defaultdict(list)
    for wv, off, wd, ty, nf, conf, origin in rows(c, "select win_vtable, offset, width, types, nfuncs, conflict, origin "
                                                    "from class_field order by offset"):
        fields[wv].append([off, wd, (json.loads(ty) or ["?"])[0], nf, conf, origin])
    nslots = dict(rows(c, "select addr, nslots from vtable"))
    out = []
    for (wv, cls, pv, st, fam, ws, ctors, dpair, sizes, size, kind, bsz, ext, own, base, conf, emb, ck) in rows(
            c, "select t.win_vtable, t.class, t.ps4_vtable, t.status, t.families, t.win_slots, i.ctors, i.dtor_pair, "
               "i.sizes, l.size, l.size_kind, l.base_size, l.extent, l.own_fields, l.base_fields, l.conflicts, l.embedded, "
               "l.checks from rtti_map t join class_info i using(win_vtable) join class_layout l using(win_vtable)"):
        out.append({"class": cls, "ns": namespace(cls), "win_vtable": hex(wv), "ps4_vtable": hex(pv), "status": st,
                    "families": fam, "win_slots": ws, "ps4_slots": nslots.get(pv), "ctors": len(json.loads(ctors)),
                    "dtor_pair": bool(dpair), "sizes": json.loads(sizes), "size": size, "size_kind": kind,
                    "base_size": bsz, "extent": ext, "own_fields": own, "base_fields": base, "conflicts": conf,
                    "embedded": json.loads(emb), "checks": json.loads(ck), "bases": json.loads(hier.get(wv) or "[]"),
                    "fields": fields.get(wv, [])})
    return {"field_columns": ["offset", "width", "type", "functions", "width_conflict", "origin"],
            "records": sorted(out, key=lambda r: r["class"])}


def architecture(c):
    cols = ["id", "topic", "platform", "claim", "addresses", "ps4_identity", "win_equivalence", "behaviour",
            "static_chain"]  # the source column names private note files: not published
    find = [dict(zip(cols, r)) for r in rows(c, "select %s from finding" % ",".join(cols))]
    ucall = [dict(zip(("site", "object_source", "slot", "candidates", "status"), r))
             for r in rows(c, "select site, object_source, slot, candidates, status from ucall")]
    rev = [dict(zip(("ps4_vtable", "win_vtable", "class", "confidence", "evidence"), r))
           for r in rows(c, "select ps4_vtable, win_vtable, class, confidence, evidence from rtti_reviewed")] if c.execute(
        "select 1 from sqlite_master where name='rtti_reviewed'").fetchone() else []
    named = sorted({n for (n,) in rows(c, "select listener from me_listener where listener != ''")})
    areas = [[a, n, s] for a, n, s in rows(c, "select area, count(*), sum(depth = 0) from me_area group by area")]
    return {"findings": find, "unresolved_calls": ucall, "reviewed_classes": rev,
            "listeners": {"registrations": c.execute("select count(*) from me_listener").fetchone()[0],
                          "callbacks": c.execute("select count(*) from me_callback").fetchone()[0],
                          "listener_names": named},  # phases: finding S5-F9 (me_listener.phases is mostly unrecorded)
            "entity_family": c.execute("select count(*) from me_entity").fetchone()[0],
            "areas_columns": ["area", "members", "seeds"], "areas": areas}


def run(ref, win_ref, main_db, hist_path, out_path):
    ro = lambda p: sqlite3.connect(f"file:{p}?mode=ro", uri=True)
    commit = subprocess.run(["git", "rev-parse", "--short", "HEAD"], capture_output=True, text=True,
                            cwd=os.path.dirname(os.path.abspath(__file__))).stdout.strip()
    data = build(ro(ref), ro(win_ref), ro(main_db), json.load(open(hist_path)), commit)
    text = json.dumps(data, ensure_ascii=True, separators=(",", ":"))
    check_public(text)
    with open(out_path, "w") as fh:
        fh.write(text + "\n")
    o = data["overview"]
    print(f"wrote {out_path}: {len(text) // 1024} KB; functions {o['functions']}, pairs {len(data['matching']['pairs'])}, "
          f"classes {len(data['classes']['records'])}, findings {len(data['architecture']['findings'])}")


def selftest():
    check_public('{"a": "0x2d65b0 match::ExecListener"}')
    for bad in ('"/Users/x"', '"*(_DWORD *)(a1 + 8)"', '"private-reference/x"', '"sub_2D65B0(v1)"'):
        try:
            check_public(bad)
        except SystemExit:
            continue
        raise AssertionError(bad)
    assert namespace("match::registry::X") == "match::registry" and namespace("X") == "(global)"
    assert families("graph-callees+string") == ["graph-callees", "string"] and families(None) == []
    print("ok")


if __name__ == "__main__":
    a = sys.argv[1:]
    if a[:1] == ["selftest"]:
        selftest()
    elif len(a) == 5:
        run(*a)
    else:
        raise SystemExit(__doc__)
