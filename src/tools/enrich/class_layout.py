"""Stage 3b: class layouts for rtti_map classes -> tables class_method, class_field, class_layout (+ validation).

usage: python3 -I src/tools/enrich/class_layout.py <ps4_work.sqlite> [<win_ref.sqlite> <b4_pairs.tsv>]
       python3 -I src/tools/enrich/class_layout.py selftest

Builds on class_info (class_struct.py). Everything here is derived from PS4 pseudocode plus the Windows RTTI facts
already in class_info; nothing is named beyond f_<offset>.

class_method(ea, win_vtable, role): which mapped class a PS4 function belongs to.
  role `slot`      : in the class's PS4 vtable and in no mapped base's vtable (own or overriding method);
  role `inherited` : in the class's vtable and also in a mapped base's vtable (the base owns it);
  role `ctor`      : class_info constructor (last vtable store at *a1 is the class);
  role `D1` / `D0` : class_info.dtor_pair (class_struct.dtor_pair: Itanium D0 in slot k+1 calls D1 in slot k or
                     its one-jump thunk target).
class_field(win_vtable, offset, width, types, readers, writers, nfuncs, conflict, origin): accesses on a1 in the
  class's own functions (slot, ctor, D1, D0; origin `own`) and in inherited slots (origin `base`); width conflict =
  several widths at one offset.
class_layout(win_vtable, class, ps4_vtable, size, size_kind, base_size, extent, own_fields, base_fields, conflicts,
  embedded, checks): size_kind `one` (one allocation size), `several`, `none`; base_size = largest single size among
  mapped bases; extent = end of the furthest field; embedded = polymorphic sub-objects [offset, base|member, class]: constructors store a vtable at a1+N
  or pass a1+N to a mapped class's constructor (N > 0); `base` when N is a polymorphic Windows base's displacement;
  checks = {extent_le_size, base_le_size, base_vs_win} (null when not decidable).
Validation (printed, `--validate` style output always): internal checks summed over classes, and a cross-platform
field check on frozen B4 v1 pairs: share of the PS4 function's a1 field (offset, width) that the paired Windows
function also accesses as [reg + offset] with the same width (win_ref.disp), against a control of shifted pairs.
"""
import collections, json, os, re, sqlite3, sys, zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from class_struct import demangle_td  # noqa: E402
from structs import accesses  # noqa: E402

SEC_STORE = re.compile(r"\*\(_QWORD \*\)\(a1 \+ (\d+)\) = &?off_([0-9A-F]+);")
BASE_CTOR = re.compile(r"sub_([0-9A-F]+)\(a1 \+ (\d+)[,)]")


def method_roles(slots, ctors, dpair, base_fns):
    """{ea: role} for one class (see module docstring); dpair = (D1, D0) from class_info.dtor_pair or None."""
    roles = {}
    for f in slots:
        roles.setdefault(f, "inherited" if f in base_fns else "slot")
    for c in ctors:
        roles[c] = "ctor"
    if dpair:
        roles[dpair[0]], roles[dpair[1]] = "D1", "D0"
    return roles


def fields_of(codes):
    """codes: [(ea, origin, code)] -> {offset: dict(w, t, r, wr, origins)}."""
    out = collections.defaultdict(lambda: {"w": set(), "t": collections.Counter(), "r": set(), "wr": set(),
                                           "o": set()})
    for ea, origin, code in codes:
        for off, w, t, wr in accesses(code):
            f = out[off]
            f["w"].add(w)
            f["t"][t] += 1
            (f["wr"] if wr else f["r"]).add(ea)
            f["o"].add(origin)
    return out


def embedded(ctor_codes, vt_class, ctor_class, win_off):
    """[[offset, kind, label]] for polymorphic sub-objects at a1+N (N > 0) seen in constructors: a vtable stored there
    (label = its mapped class or the vtable) or a mapped class's constructor called on a1+N. kind = `base` when N is
    the member displacement of a polymorphic Windows base, else `member` (an embedded object)."""
    out = {}
    for code in ctor_codes:
        for m in SEC_STORE.finditer(code):
            v = int(m.group(2), 16)
            out.setdefault(int(m.group(1)), vt_class.get(v, hex(v)))
        for m in BASE_CTOR.finditer(code):
            c = int(m.group(1), 16)
            if c in ctor_class:
                out[int(m.group(2))] = ctor_class[c]
    return [[o, "base" if o in win_off else "member", lab] for o, lab in sorted(out.items())]


def checks(size, base_size, extent, emb, win_off):
    """Internal and cross-platform layout checks (None = not decidable). base_vs_win: every polymorphic Windows base
    at displacement > 0 has a PS4 sub-object at the same offset (`agree`) or not (`missing`)."""
    got = {o for o, _, _ in emb}
    return {"extent_le_size": None if size is None or extent is None else extent <= size,
            "base_le_size": None if size is None or base_size is None else base_size <= size,
            "base_vs_win": None if not win_off else "agree" if win_off <= got else "missing"}


def run(work, win_ref=None, pairs=None):
    w = sqlite3.connect(work)
    dec = lambda ea: (lambda r: zlib.decompress(r[0]).decode() if r and r[0] else "")(
        w.execute("select code from dec where ea=?", (ea,)).fetchone())
    info = list(w.execute("select win_vtable, class, ps4_vtable, ctors, dtor_pair, sizes, bases from class_info"))
    ctor_class = {int(x, 16): r[1] for r in info for x in json.loads(r[3])}
    vt_class = {v: c for v, c in w.execute("select ps4_vtable, class from rtti_map where ps4_vtable is not null")}
    poly = {demangle_td(t) for (t,) in w.execute("select type_name from rtti_hier")}
    vslots = {a: [int(x, 16) for x in json.loads(s)] for a, s in w.execute("select addr, slots from vtable")}
    single = {pv: json.loads(sz)[0] for _, _, pv, _, _, sz, _ in info if len(json.loads(sz)) == 1}
    roles_rows, field_rows, layout_rows = [], [], []
    stat = collections.Counter()
    for wv, cls, pv, ctors, dpair, sizes, bases in info:
        slots = vslots.get(pv, [])
        bases = json.loads(bases)
        base_pvs = [int(b[2], 16) for b in bases if b[2]]
        base_fns = {f for b in base_pvs for f in vslots.get(b, [])}
        ctor_l = [int(x, 16) for x in json.loads(ctors)]
        dp = [int(x, 16) for x in json.loads(dpair)] if dpair else None
        roles = method_roles(slots, ctor_l, dp, base_fns)
        stat["dtor-pair"] += dp is not None
        for ea, ro in roles.items():
            roles_rows.append((ea, wv, ro))
        codes = [(ea, "base" if ro == "inherited" else "own", dec(ea)) for ea, ro in roles.items()]
        fl = fields_of(codes)
        own = base = conf = 0
        for off, f in sorted(fl.items()):
            origin = "own" if "own" in f["o"] else "base"
            own += origin == "own"
            base += origin == "base"
            conf += len(f["w"]) > 1
            field_rows.append((wv, off, max(f["w"]), json.dumps([t for t, _ in f["t"].most_common()]),
                               json.dumps(sorted(hex(x) for x in f["r"])), json.dumps(sorted(hex(x) for x in f["wr"])),
                               len(f["r"] | f["wr"]), int(len(f["w"]) > 1), origin))
        win_off = {b[1] for b in bases if b[0] in poly and b[1] > 0}
        emb = embedded([dec(c) for c in ctor_l], vt_class, ctor_class, win_off)
        stat["embedded-member"] += sum(1 for e in emb if e[1] == "member")
        stat["embedded-member-named"] += sum(1 for e in emb if e[1] == "member" and not e[2].startswith("0x"))
        sz = json.loads(sizes)
        size = sz[0] if len(sz) == 1 else None
        bsz = max((single[b] for b in base_pvs if b in single), default=None)
        extent = max((o + max(f["w"]) for o, f in fl.items()), default=None)
        ck = checks(size, bsz, extent, emb, win_off if ctor_l else set())  # no constructor: not decidable
        for key, v in ck.items():
            stat["%s=%s" % (key, v)] += 1
        layout_rows.append((wv, cls, pv, size, "one" if len(sz) == 1 else "several" if sz else "none", bsz, extent,
                            own, base, conf, json.dumps(emb), json.dumps(ck)))
    w.executescript("""drop table if exists class_method; drop table if exists class_field;
      drop table if exists class_layout;
      create table class_method(ea integer, win_vtable integer, role text);
      create index class_method_ea on class_method(ea);
      create table class_field(win_vtable integer, offset integer, width integer, types text, readers text,
        writers text, nfuncs integer, conflict integer, origin text);
      create index class_field_wv on class_field(win_vtable);
      create table class_layout(win_vtable integer primary key, class text, ps4_vtable integer, size integer,
        size_kind text, base_size integer, extent integer, own_fields integer, base_fields integer,
        conflicts integer, embedded text, checks text);""")
    w.executemany("insert into class_method values(?,?,?)", roles_rows)
    w.executemany("insert into class_field values(?,?,?,?,?,?,?,?,?)", field_rows)
    w.executemany("insert into class_layout values(?,?,?,?,?,?,?,?,?,?,?,?)", layout_rows)
    w.commit()
    rc = collections.Counter(r[2] for r in roles_rows)
    print("classes %d; methods %s; fields %d (own %d, base %d, conflicting %d); classes with fields %d" % (
        len(layout_rows), dict(rc), len(field_rows), sum(r[7] for r in layout_rows), sum(r[8] for r in layout_rows),
        sum(r[9] for r in layout_rows), sum(1 for r in layout_rows if r[7] or r[8])))
    print("dtor pairs %d; embedded polymorphic members %d (class known %d)" % (
        stat["dtor-pair"], stat["embedded-member"], stat["embedded-member-named"]))
    print("checks: " + ", ".join("%s %d" % kv for kv in sorted(stat.items()) if "=" in kv[0]))
    metrics = {"classes": len(layout_rows), "methods": dict(rc), "fields": len(field_rows),
               "own_fields": sum(r[7] for r in layout_rows), "base_fields": sum(r[8] for r in layout_rows),
               "width_conflicts": sum(r[9] for r in layout_rows),
               "classes_with_fields": sum(1 for r in layout_rows if r[7] or r[8]), "dtor_pairs": stat["dtor-pair"],
               "embedded_members": stat["embedded-member"], "embedded_members_named": stat["embedded-member-named"],
               "checks": {k: v for k, v in stat.items() if "=" in k},
               "annotation": annotation(w, dec)}
    if win_ref and pairs:
        metrics["cross_platform_fields"] = cross_check(w, sqlite3.connect("file:%s?mode=ro" % win_ref, uri=True),
                                                       pairs, dec)
    w.execute("insert or replace into meta values('class_layout', ?)", (json.dumps(metrics),))
    w.commit()
    a = metrics["annotation"]
    print("annotation: %d single-class functions, %d rewritten, a1 field expressions %d, rewritten %d" % (
        a["functions"], a["rewritten_functions"], a["expressions"], a["rewritten_expressions"]))


def annotation(w, dec):
    """What ref.py fn --code shows: functions owned by exactly one class (non-inherited role) and how many of their
    a1 field expressions it writes as this->f_<offset> (same rule as ref.rewrite_fields)."""
    from ref import _ACC, rewrite_fields
    owner = collections.defaultdict(set)
    for ea, wv in w.execute("select ea, win_vtable from class_method where role != 'inherited'"):
        owner[ea].add(wv)
    widths = collections.defaultdict(dict)
    for wv, off, wd in w.execute("select win_vtable, offset, width from class_field"):
        widths[wv][off] = wd
    n = changed = before = after = 0
    for ea, cls in owner.items():
        if len(cls) != 1:
            continue
        code = dec(ea)
        if not code:
            continue
        n += 1
        b = sum(len(rx.findall(code)) for rx, _ in _ACC)
        a = sum(len(rx.findall(rewrite_fields(code, widths[next(iter(cls))]))) for rx, _ in _ACC)
        before += b
        after += a
        changed += a < b
    return {"functions": n, "rewritten_functions": changed, "expressions": before, "rewritten_expressions": before - after}


def cross_check(w, wr, pairs_tsv, dec):
    """Share of PS4 a1 field accesses (offset >= 8, width) present in the paired Windows function's disp set; control
    = the Windows function of the next pair in file order (a different class's method of a similar slot)."""
    pairs = [l.split("\t")[:2] for l in open(pairs_tsv) if l[0] != "#"]
    pairs = [(int(a, 16), int(b, 16)) for a, b in pairs]
    wset = lambda f: {(v, wd) for v, wd in wr.execute("select value, width from disp where func=?", (f,))}
    hit = ctl = tot = npair = 0
    for i, (wf, pf) in enumerate(pairs):
        acc = {(o, wd) for o, wd, _, _ in accesses(dec(pf)) if o >= 8}
        if not acc:
            continue
        npair += 1
        tot += len(acc)
        hit += len(acc & wset(wf))
        ctl += len(acc & wset(pairs[(i + 1) % len(pairs)][0]))
    out = {"pairs": npair, "accesses": tot, "paired_hits": hit, "control_hits": ctl}
    if tot:
        print("cross-platform field check (B4 v1 pairs with a1 fields: %d): PS4 field accesses %d, found in paired "
              "Windows function %d (%.1f %%), control shifted pairs %d (%.1f %%)" % (
                  npair, tot, hit, 100 * hit / tot, ctl, 100 * ctl / tot))
    return out


def selftest():
    r = method_roles([10, 11, 12, 13], [20], (30, 12), {13})
    assert r == {10: "slot", 11: "slot", 12: "D0", 13: "inherited", 20: "ctor", 30: "D1"}, r
    fl = fields_of([(1, "own", "*(_DWORD *)(a1 + 8) = 1;"), (2, "base", "x = *(_QWORD *)(a1 + 8);")])
    assert fl[8]["w"] == {4, 8} and fl[8]["o"] == {"own", "base"} and fl[8]["wr"] == {1}
    emb = embedded(["*(_QWORD *)(a1 + 8) = &off_10;\n  sub_20(a1 + 40);\n  sub_30(a1 + 80, 1);"], {16: "B"},
                   {32: "M"}, {8})
    assert emb == [[8, "base", "B"], [40, "member", "M"]], emb
    assert checks(16, 8, 12, emb, {8}) == {"extent_le_size": True, "base_le_size": True, "base_vs_win": "agree"}
    assert checks(None, None, None, [], set())["base_vs_win"] is None and checks(8, 0, 0, [], {8})["base_vs_win"] == "missing"
    assert SEC_STORE.findall("*(_QWORD *)(a1 + 16) = &off_4813C78;") == [("16", "4813C78")]
    print("ok")


if __name__ == "__main__":
    a = sys.argv[1:]
    if a[:1] == ["selftest"]:
        selftest()
    elif len(a) in (1, 3):
        run(*a)
    else:
        raise SystemExit(__doc__)
