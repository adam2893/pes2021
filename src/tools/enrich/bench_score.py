"""Score the matcher on frozen B4, and the RTTI mapper on frozen BR. Coverage and precision are reported apart.

usage: python3 -I src/tools/enrich/bench_score.py b4 <bench/b4_v1> <ps4_ref.sqlite> [--split tune|heldout|all]
       python3 -I src/tools/enrich/bench_score.py br <bench/rtti_v1> <ps4_ref.sqlite> [--split ...] [--family F]
       python3 -I src/tools/enrich/bench_score.py selftest

Rules (fixed with the benchmarks, 2026-12-13):
- The sha256 files of the benchmark are checked first; a changed truth file stops the run.
- B4: accepted classes = project-pair, reviewed-anchor, string-anchor, auto-strong, vslot-strong; `candidate` and
  `vslot-candidate` scored apart.
  coverage = truth pairs with an answer / truth pairs; precision = correct answers / answers; top-5 = truth PS4
  function among xcand ranks 1-5. Negatives: an answer on a `strict` negative is a false positive; on an `analogue`
  negative it is counted as analogue. Strata: class stratum x region x split; `no-string` repeats the accepted
  scores without string-anchor answers (the class truth is string-derived).
- BR: table rtti_map (win_vtable -> ps4_vtable, status auto-strong | candidate scored apart). coverage = truth rows answered; precision = correct /
  answered; abstention on negatives is correct, an answer on a negative is a false positive (`analogue` reported
  for Dx11-type classes). Unresolved candidates are not answers.
- score_b4 / score_br print and return (strata counters, negative counters) for bench_eval.py.
- Tuning uses `tune` only; `heldout` numbers are reported, never used to choose weights or thresholds.
"""
import collections, hashlib, os, sqlite3, sys

ACCEPTED = ("project-pair", "reviewed-anchor", "string-anchor", "auto-strong", "vslot-strong")
ANALOGUE = ("Dx11", "DX11", "D3D", "Direct3D", "Dxgi", "DXGI")


def check_freeze(d, sha_name):
    for line in open(os.path.join(d, sha_name)):
        h, name = line.split()
        if hashlib.sha256(open(os.path.join(d, name), "rb").read()).hexdigest() != h:
            raise SystemExit(f"benchmark changed: {name} (frozen hash {h[:12]})")


def rows(path):
    return [l.rstrip("\n").split("\t") for l in open(path) if l[0] != "#"]


def pct(a, b):
    return f"{a}/{b} ({100 * a / b:.1f} %)" if b else f"{a}/0"


def score_b4(d, ref, split):
    check_freeze(d, "b4.sha256")
    c = sqlite3.connect(f"file:{ref}?mode=ro", uri=True)
    xm = {w: (p, st) for w, p, st in c.execute("select win_ea, ps4_ea, status from xmatch")}
    top5 = collections.defaultdict(set)
    for w, p in c.execute("select win_ea, ps4_ea from xcand where rank <= 5"):
        top5[w].add(p)
    st = collections.defaultdict(collections.Counter)
    for r in rows(os.path.join(d, "b4_pairs.tsv")):
        if split != "all" and r[7] != split:
            continue
        w, p = int(r[0], 16), int(r[1], 16)
        for key in ("all", f"{r[4]}/{r[5]}/{r[7]}"):
            s = st[key]
            s["n"] += 1
            a = xm.get(w)
            if a and a[1] in ACCEPTED:
                s["acc"] += 1
                s["acc_ok"] += a[0] == p
                if a[1] != "string-anchor":
                    s["ns"] += 1
                    s["ns_ok"] += a[0] == p
            elif a:
                s["cand"] += 1
                s["cand_ok"] += a[0] == p
            s["top5"] += p in top5.get(w, ())
    print(f"B4 ({split})")
    for k, s in sorted(st.items()):
        print(f"  {k:32s} n={s['n']:4d}  accepted cov {pct(s['acc'], s['n'])} prec {pct(s['acc_ok'], s['acc'])}"
              f" | no-string cov {pct(s['ns'], s['n'])} prec {pct(s['ns_ok'], s['ns'])}"
              f" | candidate cov {pct(s['cand'], s['n'])} prec {pct(s['cand_ok'], s['cand'])}"
              f" | top5 {pct(s['top5'], s['n'])}")
    neg = collections.Counter()
    for r in rows(os.path.join(d, "b4_neg.tsv")):
        a = xm.get(int(r[0], 16))
        neg[(r[3], "n")] += 1
        if a:
            neg[(r[3], "accepted" if a[1] in ACCEPTED else "candidate")] += 1
    print(f"  negatives strict: {neg[('strict', 'n')]}, false positives accepted {neg[('strict', 'accepted')]},"
          f" candidate {neg[('strict', 'candidate')]}; analogue: {neg[('analogue', 'n')]}, answered accepted"
          f" {neg[('analogue', 'accepted')]}, candidate {neg[('analogue', 'candidate')]}")
    return {k: dict(v) for k, v in st.items()}, {"%s/%s" % k: v for k, v in neg.items()}


def score_br(d, ref, split, family=None):
    check_freeze(d, "bench_rtti.sha256")
    import hashlib as _h
    c = sqlite3.connect(f"file:{ref}?mode=ro", uri=True)
    if not c.execute("select 1 from sqlite_master where name='rtti_map'").fetchone():
        raise SystemExit("no rtti_map table in this reference")
    ans = {}
    for wv, pv, conf, fam in c.execute(
            "select win_vtable, ps4_vtable, status, families from rtti_map where ps4_vtable is not null"):
        if family is None or family in (fam or '').split(','):
            ans[wv] = (pv, conf)
    strat = {r[0]: r[3] for r in rows(os.path.join(d, "bench_rtti_pos_verified.tsv"))}
    st = collections.defaultdict(collections.Counter)
    for r in rows(os.path.join(d, "bench_rtti_pos.tsv")):
        sp = "tune" if int(_h.sha1(r[3].encode()).hexdigest(), 16) % 2 == 0 else "heldout"
        if split != "all" and sp != split:
            continue
        wv, pv = int(r[2], 16), int(r[0], 16)
        for key in ("all", f"{strat[r[0]]}/{sp}"):
            s = st[key]
            s["n"] += 1
            if wv in ans:
                k = "s" if ans[wv][1] == "auto-strong" else "c"
                s["ans" + k] += 1
                s["ok" + k] += ans[wv][0] == pv
    print(f"BR ({split}{', family ' + family if family else ''})")
    for k, s in sorted(st.items()):
        print(f"  {k:24s} n={s['n']:4d}  auto-strong cov {pct(s['anss'], s['n'])} prec {pct(s['oks'], s['anss'])}"
              f" | candidate cov {pct(s['ansc'], s['n'])} prec {pct(s['okc'], s['ansc'])}")
    neg = collections.Counter()
    for r in rows(os.path.join(d, "bench_rtti_neg.tsv")):
        kind = "analogue" if any(k in r[1] for k in ANALOGUE) else "strict"
        neg[(kind, "n")] += 1
        a = ans.get(int(r[0], 16))
        neg[(kind, "ans")] += a is not None and a[1] == "auto-strong"
        neg[(kind, "cand")] += a is not None and a[1] != "auto-strong"
    print(f"  negatives strict {neg[('strict', 'n')]}: auto-strong (false positives) {neg[('strict', 'ans')]},"
          f" candidate {neg[('strict', 'cand')]}; analogue {neg[('analogue', 'n')]}: auto-strong"
          f" {neg[('analogue', 'ans')]}, candidate {neg[('analogue', 'cand')]}")
    return {k: dict(v) for k, v in st.items()}, {"%s/%s" % k: v for k, v in neg.items()}


def selftest():
    assert pct(1, 4) == "1/4 (25.0 %)" and pct(0, 0) == "0/0"
    print("ok")


if __name__ == "__main__":
    a = sys.argv[1:]
    split = a[a.index("--split") + 1] if "--split" in a else "all"
    if a[:1] == ["selftest"]:
        selftest()
    elif a[:1] == ["b4"] and len(a) >= 3:
        score_b4(a[1], a[2], split)
    elif a[:1] == ["br"] and len(a) >= 3:
        score_br(a[1], a[2], split, a[a.index('--family') + 1] if '--family' in a else None)
    else:
        raise SystemExit(__doc__)
