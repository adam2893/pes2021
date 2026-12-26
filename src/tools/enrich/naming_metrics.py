"""Identity coverage by provenance: which PS4 functions carry an identity, from which source, reviewed or automatic.

usage: python3 -I src/tools/enrich/naming_metrics.py <ps4_ref.sqlite> [<db/functions.sqlite>]
       python3 -I src/tools/enrich/naming_metrics.py selftest

Sources (each PS4 function counted once per source; `reviewed` sources were judged by a reader, `automatic` ones
were not):
  reviewed : project   (table known: db/seeds/ps4, the primary project's identities)
             anchor    (anchor_reviewed verdict same)
             review    (xreview verdict same on a matcher pair)
  automatic: twin-named (accepted matcher pair whose Windows function has a name in db/functions.sqlite; status
                         auto-strong / string-anchor / vslot-strong; project-pair and reviewed-anchor rows are
                         already counted above)
             class-role (class_method, non-inherited role in exactly one mapped class; split by the class's
                         rtti_map status: strong = auto-strong or reviewed)
             suggested (table suggest: agent proposals, never used for matching)
`only automatic` = functions with an automatic source and no reviewed one: what a reader must still confirm.
Windows side: anonymous Windows functions (no name in db/functions.sqlite) with an accepted PS4 twin, and those whose
twin has a class role (a class identity the Windows function does not carry in the project database).
"""
import collections, sqlite3, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from paths import MAIN  # noqa: E402

ACCEPTED_AUTO = ("auto-strong", "string-anchor", "vslot-strong")
STRONG = ("auto-strong", "reviewed")


def tally(src):
    """src: {source: set(ea)} -> rows (source, n) plus union / only-automatic counts."""
    reviewed = src["project"] | src["anchor"] | src["review"]
    auto = src["twin-named"] | src["class-role strong"] | src["class-role candidate"] | src["suggested"]
    out = [(k, len(v)) for k, v in src.items()]
    out += [("any reviewed", len(reviewed)), ("any automatic", len(auto)), ("only automatic", len(auto - reviewed)),
            ("any", len(reviewed | auto))]
    return out


def run(ref, main_db):
    r = collect(sqlite3.connect(f"file:{ref}?mode=ro", uri=True), sqlite3.connect(f"file:{main_db}?mode=ro", uri=True))
    total = r["functions"]
    print(f"PS4 functions {total}")
    for k, n in r["sources"].items():
        print(f"  {k:22s} {n:7d} ({100 * n / total:.2f} %)")
    w = r["windows"]
    print(f"Windows: anonymous functions with an accepted PS4 twin {w['anonymous_with_twin']}; twin has a single class "
          f"role {w['twin_single_class_role']}")


def collect(c, m):
    """{functions, sources: {source: n}, windows: {...}} from a reference connection c and the names db m."""
    has = {r[0] for r in c.execute("select name from sqlite_master")}
    named = {a for (a,) in m.execute("select pc_addr from functions where name is not null and name != ''")}
    src = collections.defaultdict(set)
    src["project"] = {e for (e,) in c.execute("select ea from known")} if "known" in has else set()
    if "anchor_reviewed" in has:
        src["anchor"] = {p for (p,) in c.execute("select ps4_ea from anchor_reviewed where verdict='same'")}
    if "xreview" in has:
        src["review"] = {p for (p,) in c.execute("select ps4_ea from xreview where verdict='same'")}
    win_twin = {}
    for w, p, st in c.execute("select win_ea, ps4_ea, status from xmatch"):
        if st in ACCEPTED_AUTO + ("project-pair", "reviewed-anchor"):
            win_twin[w] = p
            if st in ACCEPTED_AUTO and w in named:
                src["twin-named"].add(p)
    role_cls = collections.defaultdict(set)
    if "class_method" in has:
        for ea, wv in c.execute("select ea, win_vtable from class_method where role != 'inherited'"):
            role_cls[ea].add(wv)
        status = dict(c.execute("select win_vtable, status from rtti_map"))
        for ea, cls in role_cls.items():
            if len(cls) == 1:
                src["class-role strong" if status.get(next(iter(cls))) in STRONG else "class-role candidate"].add(ea)
    if "suggest" in has:
        src["suggested"] = {e for (e,) in c.execute("select ea from suggest")}
    for k in ("project", "anchor", "review", "twin-named", "class-role strong", "class-role candidate", "suggested"):
        src.setdefault(k, set())
    anon = {w: p for w, p in win_twin.items() if w not in named}
    return {"functions": c.execute("select count(*) from func").fetchone()[0], "sources": dict(tally(src)),
            "windows": {"anonymous_with_twin": len(anon),
                        "twin_single_class_role": sum(1 for p in anon.values() if len(role_cls.get(p, ())) == 1)}}


def selftest():
    src = collections.defaultdict(set, {"project": {1}, "anchor": {2}, "review": set(), "twin-named": {1, 3},
                                        "class-role strong": {4}, "class-role candidate": set(), "suggested": {3}})
    t = dict(tally(src))
    assert t["any reviewed"] == 2 and t["any automatic"] == 3 and t["only automatic"] == 2 and t["any"] == 4, t
    print("ok")


if __name__ == "__main__":
    a = sys.argv[1:]
    if a[:1] == ["selftest"]:
        selftest()
    elif a:
        run(a[0], a[1] if len(a) > 1 else f"{MAIN}/db/functions.sqlite")
    else:
        raise SystemExit(__doc__)
