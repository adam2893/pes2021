"""Stage 3: class structure facts for rtti_map classes -> table class_info (and Windows hierarchy rtti_hier).

usage: python3 -I src/tools/enrich/class_struct.py <ps4_work.sqlite> <PES2021.exe> <rtti_vtables.tsv> [--alloc-report]
       python3 -I src/tools/enrich/class_struct.py selftest

rtti_hier (Windows, from the MSVC RTTI chain of every RTTI vtable: complete object locator -> class hierarchy
descriptor -> base class array): class, type descriptor name, base classes with member displacement (mdisp), number
of bases. A fact of the Windows binary; the PS4 class is assumed to share it only through rtti_map.
class_info (one row per rtti_map row with a PS4 vtable): PS4 constructors (functions whose last vtable store at *a1 is
this class's vtable; other functions referencing the vtable, such as base initialisers in derived constructors and
destructors, are listed as also_stores; a function whose first store is this class's vtable and later ones its bases' is a
destructor; dtor_pair = (D1, D0) located in the PS4 vtable by dtor_pair(), which also removes a D1 body from the
constructors), object sizes (allocate-then-construct sites: a call
`vN = alloc(..)` followed within ALLOC_WINDOW lines by `ctor(vN`; size = the allocator's size argument, positions
learned per allocator, recorded with the allocator and the site), sfamily id, Windows bases and their PS4 vtables
where mapped. Sizes are observations, not proofs: a site may allocate a derived object; conflicting sizes are kept.
"""
import collections, json, os, re, sqlite3, sys, zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from rtti_bench import WinImage  # noqa: E402
from b4_bench import dtor_index, THUNK  # noqa: E402

ALLOC_WINDOW = 4
STORE = re.compile(r"\*\(_QWORD \*\)(?:a1|\(a1 \+ (\d+)\)|v\d+) = &?off_([0-9A-F]+);")
ALLOC = re.compile(r"(v\d+) = (?:\([^)]*\))?sub_([0-9A-F]+)\(([^;]*)\);")
INT = re.compile(r"^(?:\(unsigned int\))?(0x[0-9A-F]+|\d+)(?:u|LL|uLL)?$")


def demangle_td(name):
    """'.?AVExecListener@match@@' -> 'match::ExecListener'; templates and odd forms stay raw."""
    if not name or not name.startswith((".?AV", ".?AU")) or "?$" in name or "?A0x" in name:
        return name
    parts = [p for p in name[4:].split("@") if p]
    return "::".join(reversed(parts))


def hierarchy(img, va):
    """(type name, [(base type name, mdisp)], attributes) from the COL before vtable va, or None."""
    col = img.q(va - 8)
    if not col or img.u32(col) != 1:
        return None
    b = img.base
    td, chd = img.u32(col + 12), img.u32(col + 16)
    name = img.cstr(b + td + 16)
    attrs, nb, bca = img.u32(b + chd + 4), img.u32(b + chd + 8), img.u32(b + chd + 12)
    bases = []
    for k in range(1, min(nb, 64)):
        bcd = b + img.u32(b + bca + 4 * k)
        bases.append((img.cstr(b + img.u32(bcd) + 16), struct_i32(img.u32(bcd + 8))))
    return name, bases, attrs


def stores(code):
    """Vtables stored at *a1, in text order."""
    return [int(m.group(2), 16) for m in STORE.finditer(code) if m.group(1) is None and "a1" in m.group(0)]


def role(seq, pv, bases):
    """'ctor' when the last store is pv and every earlier one a base of pv; 'dtor' when the first store is pv and
    every later one a base; else None (base initialiser inside a derived class's function, or unclear)."""
    if not seq or pv not in seq:
        return None
    if seq[-1] == pv and all(x in bases for x in seq[:-1] if x != pv):
        return "ctor"
    if seq[0] == pv and len(set(seq)) > 1 and all(x in bases for x in seq[1:] if x != pv):
        return "dtor"
    return None


def dtor_pair(w, slots, code):
    """(D1, D0) from the PS4 vtable alone (b4_bench.dtor_index: slot k+1 calls slot k or its one-jump thunk target;
    D1 = that target when slot k is a thunk), or None when absent or ambiguous."""
    if not slots:
        return None
    thunk = {}
    for f in set(slots):
        c = code(f)
        m = "attributes: thunk" in c and THUNK.search(c)
        if m:
            thunk[f] = int(m.group(1), 16)
    tgt = set(slots) | set(thunk.values())
    calls = {(s, d) for s, d in w.execute("select src, dst from call where src in (%s)" % ",".join(map(str, set(slots))))
             if d in tgt}
    k = dtor_index(slots, calls, thunk)
    return None if k is None else (thunk.get(slots[k], slots[k]), slots[k + 1])


def namespace(cls):
    """First two namespace levels of a demangled class name ('mode::offline::X' -> 'mode::offline'); '(global)' for
    unqualified names, '(template)' for raw template names."""
    if cls.startswith("?$"):
        return "(template)"
    parts = cls.split("::")[:-1] if "::" in cls else []
    return "::".join(parts[:2]) if parts else "(global)"


def ns_rows(w):
    """Namespace index over rtti_map: classes, mapped (any PS4 answer), auto-strong, reviewed, up to 5 mapped
    sample classes (secondary vtables, col_offset > 0, are not counted)."""
    agg = collections.defaultdict(lambda: [0, 0, 0, 0, []])
    for cls, pv, st in w.execute("select class, ps4_vtable, status from rtti_map where col_offset = 0"):
        a = agg[namespace(cls)]
        a[0] += 1
        if pv is not None:
            a[1] += 1
            a[2] += st == "auto-strong"
            a[3] += st.startswith("reviewed")
            if len(a[4]) < 5:
                a[4].append(cls)
    return [(ns, *v[:4], json.dumps(v[4])) for ns, v in agg.items()]


def struct_i32(v):
    return v - (1 << 32) if v is not None and v >= 1 << 31 else v


def int_args(args):
    out = []
    for i, a in enumerate(x.strip() for x in args.split(",")):
        m = INT.match(a)
        if m:
            out.append((i, int(m.group(1), 0)))
    return out


def alloc_sites(code, ctor_names):
    """[(ctor, allocator, [(arg index, int)], line)] where an allocation result is passed to a constructor."""
    lines = code.splitlines()
    out = []
    for n, line in enumerate(lines):
        m = ALLOC.search(line)
        if not m:
            continue
        var, alloc, args = m.group(1), int(m.group(2), 16), m.group(3)
        for k in range(n + 1, min(n + 1 + ALLOC_WINDOW, len(lines))):
            c = re.search(r"sub_([0-9A-F]+)\(\(?[^,()]*\)?" + var + r"\b", lines[k])
            if c and int(c.group(1), 16) in ctor_names:
                out.append((int(c.group(1), 16), alloc, int_args(args), n + 1))
                break
    return out


def run(work, exe, tsv, report=False):
    w = sqlite3.connect(work)
    img = WinImage(exe)
    vt = [(int(l.split("\t")[0], 16), l.split("\t")[1]) for l in open(tsv) if l[0] != "#"]
    hier = []
    for va, cls in vt:
        h = hierarchy(img, va)
        if h:
            hier.append((va, cls, h[0], json.dumps([[demangle_td(n), d] for n, d in h[1]]), len(h[1]), h[2]))
    td_of = {r[0]: r[2] for r in hier}
    code = lambda ea: (lambda r: zlib.decompress(r[0]).decode() if r and r[0] else "")(
        w.execute("select code from dec where ea=?", (ea,)).fetchone())
    mapped = list(w.execute("select win_vtable, class, ps4_vtable, status from rtti_map where ps4_vtable is not null"))
    fam = {}
    for f, v, cc in w.execute("select fam, vtable, ctor_candidates from sfamily"):
        fam[v] = (f, [int(x, 16) for x in json.loads(cc or "[]")])
    drefs = collections.defaultdict(set)
    pv_set = {m[2] for m in mapped}
    for f, t in w.execute("select func, target from dref"):
        if t in pv_set:
            drefs[t].add(f)
    win_map = {wv: pv for wv, _, pv, _ in mapped}
    td_to_vt = {}
    for va, cls, td, *_ in hier:
        td_to_vt.setdefault(demangle_td(td), va)
    hier_of = {r[0]: json.loads(r[3]) for r in hier}
    base_vts = {pv: {win_map[td_to_vt[b]] for b, _ in hier_of.get(wv, []) if td_to_vt.get(b) in win_map}
                for wv, _, pv, _ in mapped}
    vslots = {a: [int(x, 16) for x in json.loads(s)] for a, s in w.execute("select addr, slots from vtable")}
    ctors, dtors, also, pair = {}, {}, {}, {}
    for wv, cls, pv, st in mapped:
        got = {"ctor": set(), "dtor": set(), None: set()}
        for f in set(fam.get(pv, (None, []))[1]) | drefs[pv]:
            got[role(stores(code(f)), pv, base_vts[pv])].add(f)
        pair[pv] = dtor_pair(w, vslots.get(pv, []), code)
        if pair[pv]:  # a D1 body whose only vtable store is the class's own looks like a constructor: it is not
            got["ctor"].discard(pair[pv][0])
            got["dtor"].update(pair[pv])
        ctors[pv], dtors[pv], also[pv] = sorted(got["ctor"]), sorted(got["dtor"]), sorted(got[None] - got["dtor"])
    all_ctors = {c for cs in ctors.values() for c in cs}
    callers = collections.defaultdict(set)
    for s, d in w.execute("select src, dst from call"):
        if d in all_ctors:
            callers[s].add(d)
    sites = []
    for caller in callers:
        for ctor, alloc, args, line in alloc_sites(code(caller), callers[caller]):
            sites.append((caller, ctor, alloc, args, line))
    # allocator size position: the integer argument position holding >= 80 % of an allocator's integer arguments
    # (>= 10 sites); allocators without such a position give no sizes
    pos = collections.defaultdict(collections.Counter)
    for _, _, alloc, args, _ in sites:
        for i, v in args:
            if v >= 8:
                pos[alloc][i] += 1
    size_pos = {a: c.most_common(1)[0][0] for a, c in pos.items()
                if sum(c.values()) >= 10 and c.most_common(1)[0][1] >= 0.8 * sum(c.values())}
    if report:
        for a, c in sorted(pos.items(), key=lambda kv: -sum(kv[1].values()))[:10]:
            print(hex(a), dict(c), "size arg", size_pos.get(a))
    by_ctor = collections.defaultdict(list)
    for caller, ctor, alloc, args, line in sites:
        if alloc in size_pos:
            v = dict(args).get(size_pos[alloc])
            if v is not None:
                by_ctor[ctor].append((v, hex(alloc), hex(caller)))
    rows = []
    for wv, cls, pv, st in mapped:
        sz = [s for c in ctors[pv] for s in by_ctor.get(c, [])]
        sizes = sorted({s[0] for s in sz})
        bases = json.loads(next((r[3] for r in hier if r[0] == wv), "[]"))
        bmap = [[b, d, hex(win_map[td_to_vt[b]]) if td_to_vt.get(b) in win_map else None] for b, d in bases]
        rows.append((wv, cls, pv, st, json.dumps([hex(c) for c in ctors[pv]]), json.dumps([hex(c) for c in dtors[pv]]),
                     json.dumps([hex(c) for c in also[pv]]),
                     json.dumps(sizes), json.dumps(sz[:20]), fam.get(pv, (None,))[0], json.dumps(bmap),
                     json.dumps([hex(x) for x in pair[pv]]) if pair[pv] else None))
    w.execute("drop table if exists rtti_hier")
    w.execute("create table rtti_hier(win_vtable integer primary key, class text, type_name text, bases text, "
              "nbases integer, attributes integer)")
    w.executemany("insert into rtti_hier values(?,?,?,?,?,?)", hier)
    w.execute("drop table if exists ns_index")
    w.execute("create table ns_index(namespace text primary key, classes integer, mapped integer, "
              "auto_strong integer, reviewed integer, sample text)")
    w.executemany("insert into ns_index values(?,?,?,?,?,?)", ns_rows(w))
    w.execute("drop table if exists class_info")
    w.execute("create table class_info(win_vtable integer primary key, class text, ps4_vtable integer, status text, "
              "ctors text, dtors text, also_stores text, sizes text, size_sites text, sfamily integer, bases text, "
              "dtor_pair text)")
    w.executemany("insert into class_info values(?,?,?,?,?,?,?,?,?,?,?,?)", rows)
    w.commit()
    n = len(rows)
    print(f"rtti_hier {len(hier)}/{len(vt)}; class_info {n}: with ctor {sum(1 for r in rows if r[4] != '[]')}, "
          f"with size {sum(1 for r in rows if r[7] != '[]')}, one size {sum(1 for r in rows if len(json.loads(r[7])) == 1)},"
          f" sfamily {sum(1 for r in rows if r[9] is not None)}, with dtor {sum(1 for r in rows if r[5] != '[]')} (pair "
          f"{sum(1 for r in rows if r[11])}), with mapped base "
          f"{sum(1 for r in rows if any(b[2] for b in json.loads(r[10])))}; alloc sites {len(sites)}")


def selftest():
    assert demangle_td(".?AVExecListener@match@@") == "match::ExecListener"
    assert demangle_td(".?AV?$Copy@H@x@@") == ".?AV?$Copy@H@x@@"
    assert int_args("&v96, 0x80u, 0") == [(1, 128), (2, 0)]
    code = "  LODWORD(v96) = 24;\n  v13 = sub_2C2070(&v96, 0x80u, 0);\n  sub_3528D0(v13);\n"
    assert alloc_sites(code, {0x3528D0}) == [(0x3528D0, 0x2C2070, [(1, 128), (2, 0)], 2)]
    assert alloc_sites(code, {0x111}) == []
    ctor = "  sub_1(a1);\n  *(_QWORD *)a1 = off_4813C78;\n  *(_QWORD *)a1 = &off_4813CB8;\n"
    assert stores(ctor) == [0x4813C78, 0x4813CB8]
    assert namespace("mode::offline::X") == "mode::offline" and namespace("A") == "(global)"
    assert namespace("a::b::c::D") == "a::b" and namespace("?$T@H") == "(template)"
    assert role([1, 2], 2, {1}) == "ctor" and role([2, 1], 2, {1}) == "dtor" and role([2, 1], 1, set()) is None
    print("ok")


if __name__ == "__main__":
    a = sys.argv[1:]
    if a[:1] == ["selftest"]:
        selftest()
    elif len(a) >= 3:
        run(*a[:3], report="--alloc-report" in a)
    else:
        raise SystemExit(__doc__)
