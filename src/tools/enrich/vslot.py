"""Signal `vslot`: Windows<->PS4 function pairs from the virtual slots of classes mapped in rtti_map.

usage: python3 -I src/tools/enrich/vslot.py <ps4_work.sqlite> <win_ref.sqlite> <PES2021.exe> <rtti_vtables.tsv>
           [--families slot-votes,reviewed] [--dry-run]
       python3 -I src/tools/enrich/vslot.py selftest

For every rtti_map row with a PS4 vtable (optionally only rows whose evidence families include one of --families;
benchmark runs exclude `name-string`, which is the truth of BR and, through slot alignment, of B4), the destructor
position is found structurally (b4_bench.align_classes, the same rule B4 uses) and the remaining slots are paired.
Destructor slots are skipped. Functions occurring in more than one vtable (inherited methods) are paired only when
all aligned classes holding them agree in both directions (consolidate).
Table xvslot keeps every pair with its class evidence and any conflict. Pairs merge into xmatch only where the
Windows function has no xmatch row and the PS4 function is not already the answer for another Windows function, and
only for classes none of whose pairs contradicts an accepted match (else `class-layout`: slot order differs):
status `vslot-strong` when the class row is `auto-strong` or `reviewed`, else `vslot-candidate`; conflicts stay in
xvslot only. Re-running replaces earlier vslot rows. Run after match.py (refresh order).
"""
import collections, json, os, sqlite3, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from rtti_bench import WinImage  # noqa: E402
from b4_bench import align, align_classes  # noqa: E402

STRONG_CLASS = ("auto-strong", "reviewed")
ACCEPTED = ("project-pair", "reviewed-anchor", "string-anchor", "auto-strong")


def merge_status(class_status):
    return "vslot-strong" if class_status in STRONG_CLASS else "vslot-candidate"


def consolidate(obs):
    """Shared (inherited) functions: pair wf with pf only when every aligned class holding wf gives the same pf and
    every aligned class holding pf gives the same wf. Strong only when all supporting classes are strong.
    Returns (pairs, number of inconsistent Windows functions)."""
    by_w, by_p = collections.defaultdict(list), collections.defaultdict(set)
    for o in obs:
        by_w[o[0]].append(o)
        by_p[o[1]].add(o[0])
    out, bad = [], 0
    for wf, os_ in by_w.items():
        pfs = {o[1] for o in os_}
        if len(pfs) != 1 or by_p[next(iter(pfs))] != {wf}:
            bad += 1
            continue
        o = min(os_, key=lambda x: x[2])
        strong = all(x[6] in STRONG_CLASS for x in os_)
        out.append((wf, o[1], o[2], o[3], o[4], "shared:%d classes" % len(os_), o[6],
                    "vslot-strong" if strong else "vslot-candidate"))
    return out, bad


def plan(pairs, xm_win, xm_ps4):
    """pairs: [(wf, pf, ...)] -> [(row..., conflict)] where conflict is None for mergeable pairs."""
    out = []
    for p in pairs:
        wf, pf = p[0], p[1]
        if wf in xm_win and xm_win[wf][0] != pf:
            conflict = "win-matched:%s:%s" % (hex(xm_win[wf][0]), xm_win[wf][1])
        elif wf in xm_win:
            conflict = "agrees:%s" % xm_win[wf][1]
        elif pf in xm_ps4 and xm_ps4[pf] != wf:
            conflict = "ps4-matched:%s" % hex(xm_ps4[pf])
        else:
            conflict = None
        out.append(p + (conflict,))
    # a class whose slot alignment contradicts an accepted match has a different slot order on the two platforms
    # (e.g. reordered overloads): none of its pairs merge
    bad = {p[2] for p in out if p[8] and p[8].startswith("win-matched") and p[8].split(":")[2] in ACCEPTED}
    return [p[:8] + ("class-layout",) if p[2] in bad and p[8] is None else p for p in out]


def run(work, win_ref, exe, tsv, families=None, dry=False):
    w = sqlite3.connect(work)
    wr = sqlite3.connect(f"file:{win_ref}?mode=ro", uri=True)
    img = WinImage(exe)
    nv = {int(l.split("\t")[0], 16): int(l.split("\t")[3]) for l in open(tsv) if l[0] != "#"}
    ps4_slots = {a: [int(x, 16) for x in json.loads(s)] for a, s in w.execute("select addr, slots from vtable")}
    ps4_use = collections.Counter(f for s in ps4_slots.values() for f in set(s))
    win_slots = {va: [img.q(va + 8 * i) for i in range(n)] for va, n in nv.items()}
    win_use = collections.Counter(f for s in win_slots.values() for f in set(s) if f)
    name = dict(w.execute("select ea, name from func"))
    rows = []
    for wv, pv, cls, st, fam in w.execute(
            "select win_vtable, ps4_vtable, class, status, families from rtti_map where ps4_vtable is not null"):
        if families and not set((fam or "").split(",")) & set(families):
            continue
        rows.append((pv, wv, cls, st, fam))
    result, dealloc, skip = align_classes(w, wr, ps4_slots, win_slots, name, [(pv, wv, cls) for pv, wv, cls, *_ in rows])
    meta = {(pv, wv): (cls, st, fam) for pv, wv, cls, st, fam in rows}
    pairs, shared = [], []
    for (pv, wv), (d, ps, ws) in result.items():
        cls, st, fam = meta[(pv, wv)]
        for wf, pf, i in align(ws, ps, d):
            if not wf:
                continue
            if win_use[wf] > 1 or ps4_use[pf] > 1:
                shared.append((wf, pf, wv, pv, i, cls, st))
                continue
            pairs.append((wf, pf, wv, pv, i, cls, st, merge_status(st)))
    sp, skip["shared-inconsistent"] = consolidate(shared)
    skip["shared-pairs"] = len(sp)
    pairs += sp
    xm_win, xm_ps4 = {}, {}
    for a, b, s in w.execute("select win_ea, ps4_ea, status from xmatch where status not like 'vslot-%'"):
        xm_win[a] = (b, s)
        xm_ps4[b] = a
    planned = plan(pairs, xm_win, xm_ps4)
    cnt = collections.Counter((p[7], (p[8] or "merge").split(":")[0]) for p in planned)
    print(f"classes {len(rows)} aligned {len(result)} pairs {len(pairs)} skipped {dict(skip)}")
    for k, v in sorted(cnt.items()):
        print(f"  {k[0]:16s} {k[1]:12s} {v}")
    if dry:
        return
    w.execute("drop table if exists xvslot")
    w.execute("create table xvslot(win_ea integer, ps4_ea integer, win_vtable integer, ps4_vtable integer, "
              "win_slot integer, class text, class_status text, status text, conflict text)")
    w.executemany("insert into xvslot values(?,?,?,?,?,?,?,?,?)", planned)
    w.execute("delete from xmatch where status like 'vslot-%'")
    w.executemany("insert into xmatch(win_ea, ps4_ea, status, round, signals, support, score) values(?,?,?,?,?,?,?)",
                  [(p[0], p[1], p[7], -1, "vslot", "%s slot %d (%s)" % (p[5], p[4], p[6]), None)
                   for p in planned if p[8] is None])
    w.execute("insert or replace into meta values('vslot', ?)", (json.dumps(
        {"families": families, "pairs": len(pairs), "merged": sum(p[8] is None for p in planned)}),))
    w.commit()


def selftest():
    pairs = [(1, 10, 0, 0, 0, "c", "auto-strong", "vslot-strong"), (2, 20, 0, 0, 1, "c", "candidate", "vslot-candidate"),
             (3, 30, 0, 0, 2, "c", "candidate", "vslot-candidate"), (4, 40, 0, 0, 3, "c", "candidate", "vslot-candidate")]
    p = plan(pairs, {2: (21, "candidate"), 3: (30, "auto-strong")}, {40: 9})
    assert [x[8] for x in p] == [None, "win-matched:0x15:candidate", "agrees:auto-strong", "ps4-matched:0x9"]
    p = plan(pairs, {2: (21, "string-anchor")}, {})
    assert [x[8] for x in p] == ["class-layout", "win-matched:0x15:string-anchor", "class-layout", "class-layout"]
    assert merge_status("reviewed") == "vslot-strong" and merge_status("candidate") == "vslot-candidate"
    obs = [(1, 10, 5, 6, 2, "a", "auto-strong"), (1, 10, 7, 8, 2, "b", "candidate"),
           (2, 20, 5, 6, 3, "a", "auto-strong"), (2, 21, 7, 8, 3, "b", "auto-strong"), (3, 30, 5, 6, 4, "a", "reviewed")]
    sp, bad = consolidate(obs)
    assert bad == 1 and sorted((x[0], x[1], x[7]) for x in sp) == [(1, 10, "vslot-candidate"), (3, 30, "vslot-strong")]
    print("ok")


if __name__ == "__main__":
    a = sys.argv[1:]
    if a[:1] == ["selftest"]:
        selftest()
    elif len(a) >= 4:
        fam = a[a.index("--families") + 1].split(",") if "--families" in a else None
        run(*a[:4], families=fam, dry="--dry-run" in a)
    else:
        raise SystemExit(__doc__)
