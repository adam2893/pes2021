"""Constructor leads for anonymous Windows functions, checked on Windows -> TSV for the primary project.

usage: python3 -I src/tools/enrich/win_ctor_leads.py <ps4_ref.sqlite> <win_ref.sqlite> <db/functions.sqlite> <out.tsv>
       python3 -I src/tools/enrich/win_ctor_leads.py selftest

Lead: a Windows function with no name in db/functions.sqlite whose accepted PS4 twin (xmatch status project-pair,
reviewed-anchor, string-anchor, auto-strong or vslot-strong) is the constructor of exactly one RTTI-mapped class
(class_method role ctor). Windows check (independent of the pair and of the class map): the Windows function, or its
relocated body when it is a stub (db/functions.sqlite impl_addr), references that class's Windows vtable (win_ref dref).
`win-vtable` = corroborated; `no-ref` = not corroborated (inlined base, wrong pair or wrong class).
Columns: win_fn, ps4_fn, class, rtti_status, pair_status, check.
"""
import sqlite3, sys

ACCEPTED = ("project-pair", "reviewed-anchor", "string-anchor", "auto-strong", "vslot-strong")


def check(win_fn, body, win_vtable, refs):
    """refs: {func: set(targets)}."""
    return "win-vtable" if win_vtable in refs.get(win_fn, set()) | refs.get(body, set()) else "no-ref"


def run(ref, win_ref, main_db, out):
    rows = leads(sqlite3.connect(f"file:{ref}?mode=ro", uri=True), sqlite3.connect(f"file:{win_ref}?mode=ro", uri=True),
                 sqlite3.connect(f"file:{main_db}?mode=ro", uri=True))
    with open(out, "w") as fh:
        fh.write("# win_fn\tps4_fn\tclass\trtti_status\tpair_status\tcheck\n")
        for w, p, cls, cst, pst, k in rows:
            fh.write(f"{hex(w)}\t{hex(p)}\t{cls}\t{cst}\t{pst}\t{k}\n")
    print(f"constructor leads {len(rows)}; Windows function references the class's Windows vtable: "
          f"{sum(1 for r in rows if r[5] == 'win-vtable')}")


def leads(c, wr, m):
    """[(win_fn, ps4_fn, class, rtti_status, pair_status, check)] sorted by Windows address."""
    named = {a for (a,) in m.execute("select pc_addr from functions where name is not null and name != ''")}
    body = dict(m.execute("select pc_addr, impl_addr from functions where impl_addr is not null"))
    ctor = {}
    for ea, wv, cls, st in c.execute(
            "select m.ea, m.win_vtable, l.class, t.status from class_method m join class_layout l using(win_vtable) "
            "join rtti_map t using(win_vtable) where m.role = 'ctor'"):
        ctor.setdefault(ea, []).append((wv, cls, st))
    leads = [(w, p, *ctor[p][0], st) for w, p, st in c.execute("select win_ea, ps4_ea, status from xmatch")
             if st in ACCEPTED and w not in named and len(ctor.get(p, ())) == 1]
    need = {x for w, *_ in leads for x in (w, body.get(w)) if x}
    refs = {}
    for f, t in wr.execute("select func, target from dref where func in (%s)" % (",".join(map(str, need)) or "0")):
        refs.setdefault(f, set()).add(t)
    return [(w, p, cls, cst, pst, check(w, body.get(w), wv, refs)) for w, p, wv, cls, cst, pst in sorted(leads)]


def selftest():
    assert check(1, None, 9, {1: {9}}) == "win-vtable" and check(1, 2, 9, {2: {9}}) == "win-vtable"
    assert check(1, None, 9, {1: {8}}) == "no-ref"
    print("ok")


if __name__ == "__main__":
    a = sys.argv[1:]
    if a[:1] == ["selftest"]:
        selftest()
    elif len(a) == 4:
        run(*a)
    else:
        raise SystemExit(__doc__)
