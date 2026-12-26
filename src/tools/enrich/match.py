#!/usr/bin/env python3
"""Cross-platform matcher: Windows inventory <-> PS4 inventory (Stages E and F).

usage: ~/Applications/enrich-venv/bin/python src/tools/enrich/match.py <ps4_ref.sqlite> <win_ref.sqlite>
           [--bench] [--no-graph] [--no-strings-for-holdout] [--rounds N] [--write]

Signals (each function becomes a set of tokens; weights are inverse document frequency over both sides):
  s:  referenced string text                       (family "string")
  r:  value of a referenced read-only data item     (family "const"; pointer-like values dropped: layouts differ)
  i:  immediate operand >= 0x100                    (family "const"; image addresses dropped)
  n:  call to a named callee whose name exists on both sides (CRT/libc)            (family "callname")
Structure: size ratio plausibility and the call graph. Graph propagation: a candidate (w, p) scores for every
accepted anchor pair (aw, ap) with aw a callee of w and ap a callee of p (or caller-caller), weighted by
1/log(2 + degree) so hubs (allocators, asserts) count little.

Round 0 anchors: function pairs sharing a string that occurs in exactly one function on each side (len >= 6).
Each round: score candidates from rare tokens and from anchor neighbourhoods; accept a pair as `auto-strong` only
when it is mutual best, beats the runner-up on both sides by MARGIN, and has >= 2 signal families (graph counts as
one); a mutual best with one family stays `candidate` and is NOT used as an anchor (error containment).
Every accepted pair records the round and the anchors that supported it.

--bench   withhold the project's PS4<->Windows pairs (enrichment `known` table, equivalence probable/confirmed)
          from everything, run, and report top-1 / top-5 / false positive / unmatched for them; also a 5-fold
          cross-validation over round-0 string anchors with their strings hidden.
--write   store results in <ps4_ref> tables xmatch (accepted) and xcand (top-5 alternatives per Windows function).
Never writes db/ or the seeds; output is derived material and stays in private-reference/.
"""
import json
import math
import sqlite3
import sys
import time
from collections import defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from paths import MAIN  # noqa: E402

MAIN_DB = Path(MAIN, "db/functions.sqlite")
MARGIN = 1.3
SIZES = {}  # Windows function sizes, set in main() for the benchmark breakdown
REVIEWED = set()  # Windows addresses of anchor_reviewed pairs judged `same` (seed class reviewed-anchor)
WHY = {}  # last round's reason why a Windows function's top candidate was not accepted (diagnostics)
SIGNALS = set("srintjd")  # token families: s strings, r rodata values, i immediates, n shared callee names, t value-table
# contents (tables.py); g = graph (separate switch)
DF_MAX = 40          # tokens present in more functions than this (on either side) are not used for candidate generation
NEIGH_MAX = 40       # neighbourhood cross-products are bounded
PS4_IMAGE = (0x1000, 0x5C30000)
WIN_IMAGE = (0x140000000, 0x146000000)


def u64(v):
    return v & 0xFFFFFFFFFFFFFFFF if v is not None else None


def pointer_like(v):
    return PS4_IMAGE[0] <= v < PS4_IMAGE[1] or WIN_IMAGE[0] <= v < WIN_IMAGE[1]


class Side:
    def __init__(self, path, platform):
        self.platform = platform
        con = sqlite3.connect("file:%s?mode=ro" % path, uri=True)
        self.size = dict(con.execute("select ea, size from func"))
        self.name = dict(con.execute("select ea, name from func"))
        self.kind = dict(con.execute("select ea, name_kind from func"))
        self.nbb = dict(con.execute("select ea, nbb from func"))
        self.ncall = dict(con.execute("select ea, ncall from func"))
        self.callees, self.callers = defaultdict(set), defaultdict(set)
        for s, d in con.execute("select distinct src, dst from call"):
            d = u64(d)
            if d in self.size and d != s:
                self.callees[s].add(d)
                self.callers[d].add(s)
        self.tok = defaultdict(set)
        for f, t in con.execute("select func, text from sref"):
            if t and len(t.strip()) >= 4:
                self.tok[f].add("s:" + t.strip())
        for f, v in con.execute("select func, value from dref where kind='ro' and value is not null"):
            v = u64(v)
            if v > 0xFF and not pointer_like(v):
                self.tok[f].add("r:%x" % v)
        for f, v in con.execute("select func, value from imm"):
            v = u64(v)
            if not pointer_like(v):
                self.tok[f].add("i:%x" % v)
        if con.execute("select 1 from sqlite_master where name='iref'").fetchone():  # strings via pointer tables
            for f, t in con.execute("select func, text from iref where kind='string' and text is not null"):
                if len(t.strip()) >= 4:
                    self.tok[f].add("j:" + t.strip())
        if con.execute("select 1 from sqlite_master where name='rotab'").fetchone():
            for f, h in con.execute("select func, h from rotab"):  # tables.py: first 32 bytes of value tables
                self.tok[f].add("t:" + h)
        self.rw = defaultdict(set)  # read-write globals referenced (data-reference signal)
        for f, t in con.execute("select func, target from dref where kind='rw'"):
            self.rw[f].add(u64(t))
        self.callname = {}
        for s, d in con.execute("select distinct src, dst from call"):
            n = self.name.get(u64(d))
            if n and not n.startswith(("sub_", "j_sub_", "nullsub_", "loc_")):
                self.callname.setdefault(s, set()).add(n.lstrip("_.").split("@")[0])
        con.close()


def family(t):
    return {"s": "string", "r": "const", "i": "const", "n": "callname", "t": "table", "j": "istring", "d": "global"}[t[0]]


def build_index(w, p, shared_names, hide):
    for side in (w, p):
        for f, ns in side.callname.items():
            side.tok[f] |= {"n:" + n for n in ns if n in shared_names}
    for side in (w, p):
        for f in list(side.tok):
            side.tok[f] = {t for t in side.tok[f] if t[0] in SIGNALS}
    for f in hide.get("w", ()):
        w.tok[f] = {t for t in w.tok[f] if not t.startswith("s:")}
    for f in hide.get("p", ()):
        p.tok[f] = {t for t in p.tok[f] if not t.startswith("s:")}
    inv_w, inv_p = defaultdict(list), defaultdict(list)
    for f, ts in w.tok.items():
        for t in ts:
            inv_w[t].append(f)
    for f, ts in p.tok.items():
        for t in ts:
            inv_p[t].append(f)
    n = len(w.size) + len(p.size)
    idf = {}
    for t in set(inv_w) & set(inv_p):
        idf[t] = math.log(n / (len(inv_w[t]) + len(inv_p[t])))
    return inv_w, inv_p, idf


def feature_scores(w, p, inv_w, inv_p, idf):
    sc = defaultdict(float)
    fam = defaultdict(set)
    for t, wt in idf.items():
        lw, lp = inv_w[t], inv_p[t]
        if len(lw) > DF_MAX or len(lp) > DF_MAX:
            continue
        for a in lw:
            for b in lp:
                sc[(a, b)] += wt
                fam[(a, b)].add(family(t))
    return sc, fam


def size_ok(w, p, a, b):
    sw, sp = max(w.size.get(a, 1), 1), max(p.size.get(b, 1), 1)
    return 0.15 <= sp / sw <= 8  # clang inlines more: PS4 bodies may be much larger


def graph_scores(w, p, anchors):
    sc = defaultdict(float)
    sup = defaultdict(list)
    taken_w, taken_p = set(anchors), set(anchors.values())
    for aw, ap in anchors.items():
        for rel in ("callees", "callers"):
            nw = [x for x in getattr(w, rel)[aw] if x not in taken_w]
            np_ = [x for x in getattr(p, rel)[ap] if x not in taken_p]
            if not nw or not np_ or len(nw) > NEIGH_MAX or len(np_) > NEIGH_MAX:
                continue
            wt = 1.0 / math.log(2 + len(nw) + len(np_))
            for a in nw:
                for b in np_:
                    sc[(a, b)] += wt * (0.4 + 0.6 * struct_sim(w, p, a, b))  # shape breaks ties among neighbours
                    sup[(a, b)].append((aw, ap, rel))
    return sc, sup


def map_globals(w, p, anchors):
    """Pair read-write globals across builds: an anchor pair (aw, ap) votes for every (gw, gp) among the globals
    both read (only when each reads <= 8, weight 1/(|gw|*|gp|)); a pair is kept when >= 2 distinct anchors vote
    for it and it is the mutual best. Uses only the anchors given (seeds + string anchors), never suggestions."""
    votes = defaultdict(float)
    voters = defaultdict(set)
    for aw, ap in anchors.items():
        gw, gp = w.rw.get(aw, set()), p.rw.get(ap, set())
        if not gw or not gp or len(gw) > 8 or len(gp) > 8:
            continue
        wt = 1.0 / (len(gw) * len(gp))
        for x in gw:
            for y in gp:
                votes[(x, y)] += wt
                voters[(x, y)].add(aw)
    best_w, best_p = {}, {}
    for (x, y), v in votes.items():
        if len(voters[(x, y)]) < 2:
            continue
        if v > best_w.get(x, (0, None))[0]:
            best_w[x] = (v, y)
        if v > best_p.get(y, (0, None))[0]:
            best_p[y] = (v, x)
    return {x: y for x, (v, y) in best_w.items() if best_p.get(y, (0, None))[1] == x}


def struct_sim(w, p, a, b):
    """1.0 for equal basic-block count, direct-call count and size; decays with the log ratio of each (clang inlines
    more, so this only orders neighbours of the same anchors, it is not an identity signal on its own)."""
    r = 0.0
    for dw, dp in ((w.nbb, p.nbb), (w.ncall, p.ncall), (w.size, p.size)):
        x, y = max(dw.get(a) or 0, 0) + 1, max(dp.get(b) or 0, 0) + 1
        r += math.exp(-abs(math.log(y / x)))
    return r / 3


def graph_families(support):
    """Graph evidence counts as separate families (callee side, caller side) only when at least two distinct anchor
    pairs support it; a single anchor gives the weaker family `graph`."""
    if len({(x, y) for x, y, _ in support}) < 2:
        return {"graph"} if support else set()
    return {"graph-" + rel for _, _, rel in support}


def best_tables(total, w, p):
    bw, bp = defaultdict(list), defaultdict(list)
    for (a, b), s in total.items():
        if not size_ok(w, p, a, b):
            continue
        bw[a].append((s, b))
        bp[b].append((s, a))
    for d in (bw, bp):
        for k in d:
            d[k].sort(reverse=True)
    return bw, bp


def string_anchors(w, p, inv_w, inv_p, idf):
    pairs = defaultdict(int)
    for t in idf:
        if t.startswith("s:") and len(t) >= 8 and len(inv_w[t]) == 1 and len(inv_p[t]) == 1:
            pairs[(inv_w[t][0], inv_p[t][0])] += 1
    by_w, by_p = defaultdict(set), defaultdict(set)
    for a, b in pairs:
        by_w[a].add(b)
        by_p[b].add(a)
    return {a: b for (a, b) in pairs if len(by_w[a]) == 1 and len(by_p[b]) == 1 and size_ok(w, p, a, b)}


def run(w, p, hide, rounds, use_graph, exclude_w=(), exclude_p=(), seed=None, use_strings=True):
    """seed: reviewed project pairs (win -> ps4) used as anchors. Suggested names (table suggest) are never read here:
    the only name signal is callee names present in both IDA databases (imports, CRT), so speculative semantic
    names cannot feed matching."""
    if not use_strings:
        hide = {"w": set(w.tok), "p": set(p.tok)}
    shared = {n for ns in w.callname.values() for n in ns} & {n for ns in p.callname.values() for n in ns}
    inv_w, inv_p, idf = build_index(w, p, shared, hide)
    anchors, prov = {}, {}
    for a, b in (seed or {}).items():
        if a in w.size and b in p.size and a not in exclude_w and b not in exclude_p:
            anchors[a] = b
            prov[a] = (0, "reviewed-anchor" if a in REVIEWED else "project-pair", [])
    if use_strings:
        taken = set(anchors.values())
        for a, b in string_anchors(w, p, inv_w, inv_p, idf).items():
            if a not in anchors and b not in taken and a not in exclude_w and b not in exclude_p:
                anchors[a] = b
                prov[a] = (0, "unique-string", [])
    if "d" in SIGNALS:
        gmap = map_globals(w, p, anchors)
        for f, gs in w.rw.items():
            w.tok[f] |= {"d:%x" % g for g in gs if g in gmap}
        rev = {gp: gw for gw, gp in gmap.items()}
        for f, gs in p.rw.items():
            p.tok[f] |= {"d:%x" % rev[g] for g in gs if g in rev}
        inv_w, inv_p, idf = build_index(w, p, shared, hide)
        print("global map: %d read-write globals paired through round-0 anchors" % len(gmap), flush=True)
    feat, fam = feature_scores(w, p, inv_w, inv_p, idf)
    cand_only = {}
    for r in range(1, rounds + 1):
        g, sup = graph_scores(w, p, anchors) if use_graph else ({}, {})
        total = defaultdict(float)
        for k, s in feat.items():
            total[k] += s
        for k, s in g.items():
            total[k] += 3.0 * s
        bw, bp = best_tables(total, w, p)
        new = 0
        taken_p = set(anchors.values())
        for a, lst in bw.items():
            if a in anchors or not lst:
                continue
            s, b = lst[0]
            fams = set(fam.get((a, b), ())) | graph_families(sup.get((a, b), []))
            if b in taken_p:
                WHY[a] = ("taken", b, fams)
                continue
            if not bp[b] or bp[b][0][1] != a:
                WHY[a] = ("not-mutual", b, fams)
                continue
            r2w = lst[1][0] if len(lst) > 1 else 0
            r2p = bp[b][1][0] if len(bp[b]) > 1 else 0
            if s < MARGIN * r2w or s < MARGIN * r2p:
                WHY[a] = ("margin %.2f/%.2f" % (s / max(r2w, 1e-9), s / max(r2p, 1e-9)), b, fams)
                continue
            if len(fams) < 2:
                WHY[a] = ("one-family", b, fams)
            if len(fams) >= 2:  # exclusions only keep withheld pairs out of the seeds; the matcher may still find them
                anchors[a] = b
                taken_p.add(b)
                prov[a] = (r, "+".join(sorted(fams)), sup.get((a, b), [])[:5])
                new += 1
            else:
                cand_only[a] = (b, r, "+".join(sorted(fams)), s)
        print("round %d: +%d auto-strong (total %d), %d single-family candidates" % (r, new, len(anchors), len(cand_only)),
              flush=True)
        if new == 0:
            break
    return anchors, prov, cand_only, bw, total


def evaluate(label, truth, anchors, bw):
    top1 = top5 = fp = un = 0
    rows = []
    for a, b in truth.items():
        got = anchors.get(a)
        ranked = [x for _, x in bw.get(a, [])[:5]]
        if got == b:
            top1 += 1
        elif got is not None:
            fp += 1
        if b in ranked or got == b:
            top5 += 1
        if got is None and not ranked:
            un += 1
        rows.append((a, b, got, ranked.index(b) + 1 if b in ranked else None))
    n = max(len(truth), 1)
    r1 = sum(1 for _a, _b, _g, rk in rows if rk == 1)
    reasons = {}
    for a, b, g, rk in rows:
        if g is None and rk == 1 and a in WHY:
            k = WHY[a][0].split()[0]
            reasons[k] = reasons.get(k, 0) + 1
    print("%s: n=%d accepted-correct %d (%.0f%%), rank-1 %d (%.0f%%), top-5 %d (%.0f%%), accepted-wrong %d (%.0f%%), "
          "no candidate %d" % (label, len(truth), top1, 100 * top1 / n, r1, 100 * r1 / n, top5, 100 * top5 / n, fp,
                               100 * fp / n, un))
    if reasons:
        print("   rank-1 correct but not accepted, by reason: %s" % reasons)
    if SIZES:  # performance by Windows function size band
        bands = defaultdict(lambda: [0, 0, 0, 0])
        for a, b, g, rk in rows:
            sz = SIZES.get(a, 0)
            k = "<128" if sz < 128 else "128-1K" if sz < 1024 else "1K-4K" if sz < 4096 else ">=4K"
            v = bands[k]
            v[0] += 1
            v[1] += g == b
            v[2] += rk is not None or g == b
            v[3] += g is not None and g != b
        print("   by size: " + "; ".join("%s n=%d acc %d top5 %d wrong %d" % ((k,) + tuple(v))
                                         for k, v in sorted(bands.items())))
    if "--verbose" in sys.argv:
        for a, b, g, rk in rows:
            print("   win 0x%x truth 0x%x accepted %s rank %s top %s" % (a, b, hex(g) if g else None, rk,
                  [(round(s, 2), hex(x)) for s, x in bw.get(a, [])[:3]]))
    return rows


def main():
    a = sys.argv[1:]
    if len(a) < 2:
        raise SystemExit(__doc__)
    ps4_path, win_path = a[0], a[1]
    rounds = int(a[a.index("--rounds") + 1]) if "--rounds" in a else 8
    use_graph = "--no-graph" not in a and ("--signals" not in a or "g" in a[a.index("--signals") + 1])
    if "--signals" in a:
        SIGNALS.clear()
        SIGNALS.update(a[a.index("--signals") + 1].replace("g", ""))
    t0 = time.time()
    p, w = Side(ps4_path, "ps4"), Side(win_path, "win")
    SIZES.update(w.size)
    print("loaded ps4 %d / win %d functions in %.0fs" % (len(p.size), len(w.size), time.time() - t0), flush=True)
    con = sqlite3.connect(ps4_path)
    known = {wa: pa for pa, wa, eq in con.execute(
        "select ea, win_ea, equivalence_conf from known where win_ea is not null") if eq in ("probable", "confirmed")}
    if "--ablate" in a:
        # B1 5-fold CV once per signal set (s strings, r rodata, i immediates, n shared callee names, g graph)
        truth = dict(known)
        if con.execute("select 1 from sqlite_master where name='known_notes'").fetchone():
            for pa, wa in con.execute("select ps4_ea, win_ea from known_notes where tentative=0"):
                truth.setdefault(wa, pa)
        if "--b3" in a:  # B3: reviewed `same` pairs outside the project seeds; selection-biased (matcher proposed them)
            truth = {}
            for t in ("xreview", "anchor_reviewed"):
                if con.execute("select 1 from sqlite_master where name=?", (t,)).fetchone():
                    for wa, pa in con.execute("select win_ea, ps4_ea from %s where verdict='same'" % t):
                        truth.setdefault(wa, pa)
            print("B3 truth: %d reviewed pairs (selection-biased)" % len(truth))
        keys_t = sorted(truth)
        for sig in a[a.index("--ablate") + 1].split(","):
            SIGNALS.clear()
            SIGNALS.update(sig.replace("g", ""))
            pooled_a, pooled_bw, why = {}, {}, {}
            for k in range(5):
                fold = {x: truth[x] for x in keys_t[k::5]}
                rest = {x: truth[x] for x in truth if x not in fold}
                w2, p2 = Side(win_path, "win"), Side(ps4_path, "ps4")
                WHY.clear()
                anchors, prov, cand, bw, _ = run(w2, p2, {}, rounds, "g" in sig, set(fold), set(fold.values()),
                                                 seed=rest, use_strings="s" in sig)
                pooled_a.update({x: anchors[x] for x in fold if x in anchors})
                pooled_bw.update({x: bw[x] for x in fold if x in bw})
                why.update({x: WHY[x] for x in fold if x in WHY})
            WHY.clear()
            WHY.update(why)
            evaluate("ablation [%s]" % sig, truth, pooled_a, pooled_bw)
        return
    if "--bench" in a:
        # Truth 1: reviewed project pairs (seeds, equivalence probable/confirmed) plus pairs written in notes as read
        # (known_notes, not tentative). All withheld from anchors. Independent of the string signal by construction.
        truth = dict(known)
        if con.execute("select 1 from sqlite_master where name='known_notes'").fetchone():
            for pa, wa in con.execute("select ps4_ea, win_ea from known_notes where tentative=0"):
                truth.setdefault(wa, pa)
        # 5-fold cross-validation: each fold withheld while the other project pairs serve as anchors (how the
        # matcher is used); results pooled over the folds.
        keys_t = sorted(truth)
        for use_s in (True, False):
            for g_on in (True, False):
                pooled_a, pooled_bw = {}, {}
                for k in range(5):
                    fold = {x: truth[x] for x in keys_t[k::5]}
                    rest = {x: truth[x] for x in truth if x not in fold}
                    w2, p2 = Side(win_path, "win"), Side(ps4_path, "ps4")
                    anchors, prov, cand, bw, _ = run(w2, p2, {}, rounds, g_on, set(fold), set(fold.values()),
                                                     seed=rest, use_strings=use_s)
                    pooled_a.update({x: anchors[x] for x in fold if x in anchors})
                    pooled_bw.update({x: bw[x] for x in fold if x in bw})
                evaluate("B1 project pairs, 5-fold CV [strings %s, graph %s]" % ("on" if use_s else "off",
                                                                                "on" if g_on else "off"),
                         truth, pooled_a, pooled_bw)
        # Benchmark 2 is NOT independent verification: its truth is defined by unique shared strings and is itself
        # unreviewed. It measures whether non-string signals (constants, graph from the other anchors) rediscover
        # string-defined pairs when those functions' strings are hidden.
        base = string_anchors(w, p, *build_index(w, p, set(), {}))
        keys = sorted(base)
        for k in range(5 if "--all-folds" in a else 1):
            fold = {x: base[x] for x in keys[k::5]}
            w2, p2 = Side(win_path, "win"), Side(ps4_path, "ps4")
            anchors, prov, cand, bw, _ = run(w2, p2, {"w": set(fold), "p": set(fold.values())}, rounds, use_graph,
                                             seed=known)
            evaluate("B2 string-defined fold %d [fold strings hidden; NOT independent]" % k, fold, anchors, bw)
        return
    seed = dict(known)
    if con.execute("select 1 from sqlite_master where name='anchor_reviewed'").fetchone():
        for wa, pa in con.execute("select win_ea, ps4_ea from anchor_reviewed where verdict='same'"):
            if wa not in seed:
                seed[wa] = pa
                REVIEWED.add(wa)
    anchors, prov, cand, bw, total = run(w, p, {}, rounds, use_graph, seed=seed,
                                         use_strings="--no-strings" not in a)
    for wa, pa in known.items():
        got = anchors.get(wa)
        if got is not None and got != pa:
            print("CONFLICT project pair win 0x%x -> ps4 0x%x, matcher says 0x%x" % (wa, pa, got))
    if "--write" in a:
        con.execute("drop table if exists xmatch")
        con.execute("create table xmatch(win_ea integer, ps4_ea integer, status text, round integer, signals text, support text, score real)")
        con.execute("drop table if exists xcand")
        con.execute("create table xcand(win_ea integer, rank integer, ps4_ea integer, score real)")
        for wa, pa in anchors.items():
            r, sig, sup = prov[wa]
            con.execute("insert into xmatch values(?,?,?,?,?,?,?)", (wa, pa, {"project-pair": "project-pair",
                        "reviewed-anchor": "reviewed-anchor", "unique-string": "string-anchor"}.get(sig, "auto-strong"), r, sig,
                        json.dumps([[hex(x), hex(y), z] for x, y, z in sup]), total.get((wa, pa))))
        for wa, (pa, r, sig, s) in cand.items():
            if wa not in anchors:
                con.execute("insert into xmatch values(?,?,?,?,?,?,?)", (wa, pa, "candidate", r, sig, None, s))
        for wa, lst in bw.items():
            for i, (s, pa) in enumerate(lst[:5]):
                con.execute("insert into xcand values(?,?,?,?)", (wa, i + 1, pa, s))
        con.execute("insert or replace into meta values('match', ?)", (json.dumps(
            {"ts": time.strftime("%Y-%m-%dT%H:%M:%S"), "auto_strong": len(anchors), "candidates": len(cand),
             "graph": use_graph, "rounds": rounds}),))
        con.commit()
    print("done in %.0fs" % (time.time() - t0))


if __name__ == "__main__":
    main()
