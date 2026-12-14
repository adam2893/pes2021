"""Benchmark REL v1: Windows functions whose bodies are relocated into .impdata (Denuvo-era relocation; the 5-byte
stub stays in .text). Supplements B4 v1 (frozen, unchanged), which has almost no such pairs.

usage: python3 -I src/tools/enrich/rel_bench.py build <db/relocated_ordinary.tsv> <bench/b4_v1/b4_pairs.tsv> \
           <ps4_ref.sqlite> <win_ref.sqlite> <out_dir>
       python3 -I src/tools/enrich/rel_bench.py score <bench/rel_v1> <ps4_ref.sqlite>
       python3 -I src/tools/enrich/rel_bench.py selftest

Universe: only the relocated bodies the classifier lists as ordinary (db/relocated_ordinary.tsv, CLAUDE.md rule);
other .impdata material is not touched. A Windows function is identified by its stub; answers on stub or body count.
Truth (no matcher output used):
  `slot`   : B4 v1 pairs whose Windows slot function is such a stub (virtual-slot correspondence of string-identified
             classes, b4_bench.py);
  `string` : one-to-one unique-string pairs: a string of >= 6 characters referenced by exactly one Windows function
             (stub and body counted as one) that is a relocated stub/body, and by exactly one PS4 function; pairs
             kept only when both functions occur in exactly one such pair. The matcher's string-anchor family uses
             the same kind of evidence, so for these pairs only the `no-string` view is independent.
Split: sha1(stub hex) even = tune, odd = heldout; fixed here. Output: rel_pairs.tsv, rel.sha256 (freeze record),
rel_summary.txt. No negatives (a relocated function without a PS4 counterpart cannot be established statically).
Scoring rules: those of bench_score.py b4 (accepted classes, candidate apart, top-5, no-string view).
"""
import collections, hashlib, os, sqlite3, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from bench_score import ACCEPTED, check_freeze, pct, rows  # noqa: E402

MIN_LEN = 6


def split_of(stub):
    return "tune" if int(hashlib.sha1(hex(stub).encode()).hexdigest(), 16) % 2 == 0 else "heldout"


def band(size):
    return "small" if size < 64 else "medium" if size < 512 else "large"


def string_pairs(win_refs, ps4_refs, stub_of_body, stubs):
    """win_refs / ps4_refs: [(func, text)]. Returns {(stub, ps4_fn): [strings]} one-to-one (see module doc)."""
    ws, ps = collections.defaultdict(set), collections.defaultdict(set)
    for f, t in win_refs:
        ws[t].add(stub_of_body.get(f, f))
    for f, t in ps4_refs:
        ps[t].add(f)
    pairs = collections.defaultdict(list)
    for t, fs in ws.items():
        if len(t) >= MIN_LEN and len(fs) == 1 and len(ps.get(t, ())) == 1:
            (w,) = fs
            if w in stubs:
                pairs[(w, next(iter(ps[t])))].append(t)
    wn = collections.Counter(w for w, _ in pairs)
    pn = collections.Counter(p for _, p in pairs)
    return {k: sorted(v) for k, v in pairs.items() if wn[k[0]] == 1 and pn[k[1]] == 1}


def build(reloc_tsv, b4_pairs, ref, win_ref, out):
    rel = [l.rstrip("\n").split("\t") for l in open(reloc_tsv) if l[0] != "#"]
    body_of = {int(r[1], 16): int(r[0], 16) for r in rel}
    stub_of_body = {b: s for s, b in body_of.items()}
    c = sqlite3.connect(f"file:{ref}?mode=ro", uri=True)
    wr = sqlite3.connect(f"file:{win_ref}?mode=ro", uri=True)
    size = dict(c.execute("select ea, size from func"))
    truth = {}
    for r in rows(b4_pairs):
        w = int(r[0], 16)
        if w in body_of:
            truth[w] = (int(r[1], 16), "slot", "")
    sp = string_pairs(wr.execute("select func, text from sref"), c.execute("select func, text from sref"),
                      stub_of_body, set(body_of))
    for (w, p), ts in sorted(sp.items()):
        if w not in truth:
            truth[w] = (p, "string", " | ".join(" ".join(t.split()) for t in ts)[:200])  # no tabs / newlines
    os.makedirs(out, exist_ok=True)
    path = os.path.join(out, "rel_pairs.tsv")
    if os.path.exists(path):
        raise SystemExit(f"{path} exists: a frozen benchmark is not rebuilt in place")
    with open(path, "w") as f:
        f.write("# win_stub\twin_body\tps4_fn\ttruth\tps4_band\tsplit\tstrings\n")
        for w, (p, kind, ts) in sorted(truth.items()):
            f.write(f"{hex(w)}\t{hex(body_of[w])}\t{hex(p)}\t{kind}\t{band(size.get(p, 0))}\t{split_of(w)}\t{ts}\n")
    os.chmod(path, 0o444)
    h = hashlib.sha256(open(path, "rb").read()).hexdigest()
    with open(os.path.join(out, "rel.sha256"), "w") as f:
        f.write(f"{h}  rel_pairs.tsv\n")
    k = collections.Counter((v[1], split_of(w)) for w, v in truth.items())
    summary = f"REL v1: {len(truth)} pairs of {len(body_of)} ordinary relocated functions; {dict(k)}"
    open(os.path.join(out, "rel_summary.txt"), "w").write(summary + "\n")
    print(summary)


def score(d, ref):
    check_freeze(d, "rel.sha256")
    c = sqlite3.connect(f"file:{ref}?mode=ro", uri=True)
    xm = {w: (p, st) for w, p, st in c.execute("select win_ea, ps4_ea, status from xmatch")}
    top5 = collections.defaultdict(set)
    for w, p in c.execute("select win_ea, ps4_ea from xcand where rank <= 5"):
        top5[w].add(p)
    st = collections.defaultdict(collections.Counter)
    for r in rows(os.path.join(d, "rel_pairs.tsv")):
        stub, body, p = int(r[0], 16), int(r[1], 16), int(r[2], 16)
        a = xm.get(stub) or xm.get(body)
        t5 = top5.get(stub, set()) | top5.get(body, set())
        for key in ("all", r[3], f"{r[3]}/{r[5]}"):
            s = st[key]
            s["n"] += 1
            if a and a[1] in ACCEPTED:
                s["acc"] += 1
                s["acc_ok"] += a[0] == p
                if a[1] != "string-anchor":
                    s["ns"] += 1
                    s["ns_ok"] += a[0] == p
            elif a:
                s["cand"] += 1
                s["cand_ok"] += a[0] == p
            s["top5"] += p in t5
    for k, s in sorted(st.items()):
        print(f"  {k:16s} n={s['n']:3d}  accepted cov {pct(s['acc'], s['n'])} prec {pct(s['acc_ok'], s['acc'])}"
              f" | no-string cov {pct(s['ns'], s['n'])} prec {pct(s['ns_ok'], s['ns'])}"
              f" | candidate cov {pct(s['cand'], s['n'])} prec {pct(s['cand_ok'], s['cand'])}"
              f" | top5 {pct(s['top5'], s['n'])}")
    return {k: dict(v) for k, v in st.items()}


def selftest():
    sp = string_pairs([(100, "alpha_str"), (200, "beta_str"), (300, "beta_str"), (100, "abc")],
                      [(1, "alpha_str"), (2, "beta_str"), (3, "abc")], {100: 10}, {10})
    assert sp == {(10, 1): ["alpha_str"]}, sp
    assert split_of(10) in ("tune", "heldout") and band(10) == "small"
    print("ok")


if __name__ == "__main__":
    a = sys.argv[1:]
    if a[:1] == ["selftest"]:
        selftest()
    elif a[:1] == ["build"] and len(a) == 6:
        build(*a[1:])
    elif a[:1] == ["score"] and len(a) == 3:
        score(*a[1:])
    else:
        raise SystemExit(__doc__)
