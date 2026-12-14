"""Map Windows RTTI vtables (class names) to PS4 vtables; writes table rtti_map into the work reference.

usage: python3 -I src/tools/enrich/rtti_map.py <ps4_work.sqlite> <win_ref.sqlite> <PES2021.exe> <rtti_vtables.tsv>
           [--no-string-anchors] [--exclude-truth <bench/rtti_v1/bench_rtti_pos.tsv>] [--dry-run]
       python3 -I src/tools/enrich/rtti_map.py selftest

Evidence: a Windows slot function with an accepted cross-platform match (xmatch classes project-pair,
reviewed-anchor, string-anchor, auto-strong) votes for every PS4 vtable holding the matched PS4 function at the same
slot index or one later (Itanium D1/D0 destructor pair vs one MSVC deleting destructor). Functions present in more
than MAX_SHARE vtables on either side do not vote (shared bases, stubs, folded code). A PS4 vtable is a candidate
for a Windows vtable with its vote count; slot-count agreement (ps4 == win + 1) is recorded, not required.
Second family `name-string`: the PS4 vtable whose constructor or name getter carries the class's exact, unique
RTTI name form (rtti_bench.name_evidence; the truth of benchmark BR, so BR cannot score it; its Windows-side
corroboration is BR's `win-string` stratum). Agreement of both families gives `auto-strong`; a name-string answer
alone is `candidate`; disagreement is `ambiguous` with both kept. Third family `reviewed`: identities established by
reading (table rtti_reviewed, loaded by findings.py); they set the answer (status `reviewed`, or `reviewed-conflict`
when an automatic family disagrees; the other answer stays in candidates).
Classes (README section 6): `auto-strong` = mutual best, >= 2 votes, best >= 2 x runner-up, slot counts agree;
`candidate` = best but not all of these; `ambiguous` = tie; `unresolved` = no vote. Every Windows RTTI vtable gets
a row; unresolved and ambiguous rows keep their candidates. Nothing here is `probable` or `confirmed`.
--exclude-truth bars the PS4 functions that define benchmark BR's truth from voting; use it for every BR score.
"""
import collections, json, os, sqlite3, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from rtti_bench import WinImage, name_evidence  # noqa: E402

ACCEPTED = ("project-pair", "reviewed-anchor", "string-anchor", "auto-strong")
MAX_SHARE = 3

SCHEMA = """create table rtti_map(win_vtable integer primary key, class text, col_offset integer, win_slots integer,
  ps4_vtable integer, ps4_slots integer, status text, votes integer, runner_up integer, slot_agree integer,
  families text, evidence text, candidates text)"""


def vote(win_slots, ps4_index, xm, win_use, ps4_use):
    """Votes {ps4_vtable: [(win_slot, win_fn, ps4_fn)]} for one Windows vtable.
    ps4_index: ps4_fn -> [(ps4_vtable, slot)]."""
    out = collections.defaultdict(list)
    for i, wf in enumerate(win_slots):
        pf = xm.get(wf)
        if pf is None or win_use[wf] > MAX_SHARE or ps4_use[pf] > MAX_SHARE:
            continue
        for pv, j in ps4_index.get(pf, ()):
            if j in (i, i + 1):
                out[pv].append((i, wf, pf))
    return out


def classify(best, runner, nbest, agree, mutual):
    if nbest == 0:
        return "unresolved"
    if runner == nbest:
        return "ambiguous"
    if mutual and nbest >= 2 and nbest >= 2 * runner and agree:
        return "auto-strong"
    return "candidate"


def run(work, win_ref, exe, tsv, no_string=False, dry=False, exclude=None):
    w = sqlite3.connect(work)
    img = WinImage(exe)
    rt = []
    for line in open(tsv):
        if line[0] != "#":
            c = line.rstrip("\n").split("\t")
            rt.append((int(c[0], 16), c[1], int(c[2]), int(c[3])))
    classes = ACCEPTED if not no_string else tuple(x for x in ACCEPTED if x != "string-anchor")
    xm = {a: b for a, b, s in w.execute("select win_ea, ps4_ea, status from xmatch") if s in classes}
    if exclude:  # benchmark evaluation: functions that define BR truth (name getters, constructors) may not vote
        barred = {int(x, 16) for l in open(exclude) if l[0] != "#" for x in l.rstrip("\n").split("\t")[5].split(",")}
        xm = {a: b for a, b in xm.items() if b not in barred}
    ps4_slots = {a: [int(x, 16) for x in json.loads(s)] for a, s in w.execute("select addr, slots from vtable")}
    ps4_index = collections.defaultdict(list)
    for pv, s in ps4_slots.items():
        for j, f in enumerate(s):
            ps4_index[f].append((pv, j))
    ps4_use = collections.Counter(f for s in ps4_slots.values() for f in set(s))
    win_slots = {va: [img.q(va + 8 * i) for i in range(n)] for va, _, _, n in rt}
    win_use = collections.Counter(f for s in win_slots.values() for f in set(s) if f)
    votes = {va: vote(win_slots[va], ps4_index, xm, win_use, ps4_use) for va, *_ in rt}
    best_for_ps4 = {}
    for va, v in votes.items():
        for pv, ev in v.items():
            if len(ev) > best_for_ps4.get(pv, (0, None))[0]:
                best_for_ps4[pv] = (len(ev), va)
    _, named, _ = name_evidence(work, work, tsv)
    name_vt = {va: (pv, strs, fns) for pv, _, va, _, strs, fns in named}
    reviewed = {}
    if w.execute("select 1 from sqlite_master where name='rtti_reviewed'").fetchone():
        reviewed = {wv: (pv, conf, ev) for pv, wv, conf, ev in
                    w.execute("select ps4_vtable, win_vtable, confidence, evidence from rtti_reviewed")}
    rows, cnt = [], collections.Counter()
    for va, cls, off, n in rt:
        v = votes[va]
        ranked = sorted(v.items(), key=lambda kv: (-len(kv[1]), kv[0]))
        nbest = len(ranked[0][1]) if ranked else 0
        runner = len(ranked[1][1]) if len(ranked) > 1 else 0
        pv = ranked[0][0] if ranked else None
        agree = int(pv is not None and len(ps4_slots[pv]) == n + 1)
        mutual = pv is not None and best_for_ps4[pv][1] == va
        st = classify(pv, runner, nbest, agree, mutual)
        fam = ["slot-votes"] if nbest else []
        keep = pv if st in ("auto-strong", "candidate") else None
        cands = [[hex(p), len(e)] for p, e in ranked[:3]]
        ns = name_vt.get(va)
        if ns:
            fam.append("name-string")
            if keep == ns[0]:
                st = "auto-strong"  # two independent families agree
            elif keep is None and st != "ambiguous":
                keep, st = ns[0], "candidate"
                agree = int(len(ps4_slots[keep]) == n + 1)
            else:
                keep, st = None, "ambiguous"  # families disagree: keep both, decide nothing
            cands.append([hex(ns[0]), "name-string:" + ns[1]])
        rv = reviewed.get(va)
        if rv:
            fam.append("reviewed")
            auto = keep
            keep, st = rv[0], "reviewed" if auto in (None, rv[0]) else "reviewed-conflict"
            agree = int(len(ps4_slots.get(keep, [])) == n + 1)
            cands.append([hex(rv[0]), "reviewed:" + rv[1]])
        cnt[st] += 1
        ev = json.dumps({"slots": [[i, hex(a), hex(b)] for i, a, b in (v[pv] if pv else [])],
                         "name_string": [ns[1], ns[2]] if ns else None})
        rows.append((va, cls, off, n, keep, len(ps4_slots.get(keep, [])) if keep else None, st, nbest, runner, agree,
                     ",".join(fam), ev, json.dumps(cands)))
    print(f"rtti vtables {len(rt)}; anchors used {len(xm)} ({'without' if no_string else 'with'} string anchors);"
          f" {dict(cnt)}")
    if not dry:
        w.execute("drop table if exists rtti_map")
        w.execute(SCHEMA)
        w.executemany("insert into rtti_map values(?,?,?,?,?,?,?,?,?,?,?,?,?)", rows)
        w.execute("insert or replace into meta values('rtti_map', ?)", (json.dumps(
            {"no_string_anchors": no_string, "counts": cnt, "max_share": MAX_SHARE}),))
        w.commit()


def selftest():
    xm = {100: 200, 101: 201}
    idx = {200: [(9, 0)], 201: [(9, 2), (8, 1)]}
    use = collections.Counter()
    v = vote([100, 101], idx, xm, use, use)
    assert dict(v) == {9: [(0, 100, 200), (1, 101, 201)], 8: [(1, 101, 201)]}
    assert classify(9, 1, 2, 1, True) == "auto-strong"
    assert classify(9, 2, 2, 1, True) == "ambiguous"
    assert classify(9, 0, 1, 1, True) == "candidate"
    assert classify(None, 0, 0, 0, False) == "unresolved"
    print("ok")


if __name__ == "__main__":
    a = sys.argv[1:]
    if a[:1] == ["selftest"]:
        selftest()
    elif len(a) >= 4:
        ex = a[a.index("--exclude-truth") + 1] if "--exclude-truth" in a else None
        run(*a[:4], no_string="--no-string-anchors" in a, dry="--dry-run" in a, exclude=ex)
    else:
        raise SystemExit(__doc__)
