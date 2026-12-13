"""Leak-free benchmark evaluation of the current reference -> meta row `bench_eval` in the work database.

usage: python3 -I src/tools/enrich/bench_eval.py <ps4_work.sqlite> <win_ref.sqlite> <PES2021.exe> <rtti_vtables.tsv> <bench_dir>
       python3 -I src/tools/enrich/bench_eval.py selftest

The published reference cannot be scored directly: BR truth strings feed rtti_map, and vslot pairs (from rtti_map
classes) have the form of B4 truth, so a direct B4 score is inflated (README 21: heldout 67 % vs 43.6 %). This script
copies the work database (sqlite backup, next to it; deleted afterwards), re-runs rtti_map with --exclude-truth and
vslot with --families slot-votes,reviewed on the copy (README 16-17 evaluation mode), then scores BR v1, B4 v1 and
REL v1 per split (frozen hashes are checked by the scorers) and stores counters plus benchmark composition in
meta('bench_eval'). The work database itself is only written by that one meta row.
"""
import collections, contextlib, datetime, io, json, os, sqlite3, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from bench_score import rows, score_b4, score_br  # noqa: E402
from rel_bench import score as score_rel  # noqa: E402


def quiet(fn, *a):
    with contextlib.redirect_stdout(io.StringIO()):
        return fn(*a)


def composition(bench):
    """Counts read from the frozen benchmark files."""
    j = lambda *p: os.path.join(bench, *p)
    br_pos = rows(j("rtti_v1", "bench_rtti_pos_verified.tsv"))
    b4 = rows(j("b4_v1", "b4_pairs.tsv"))
    rel = rows(j("rel_v1", "rel_pairs.tsv"))
    return {"br": {"positives": len(br_pos), "strata": dict(collections.Counter(r[3] for r in br_pos)),
                   "negatives": len(rows(j("rtti_v1", "bench_rtti_neg.tsv")))},
            "b4": {"pairs": len(b4), "strata": dict(collections.Counter(r[4] for r in b4)),
                   "splits": dict(collections.Counter(r[7] for r in b4)),
                   "negatives": dict(collections.Counter(r[3] for r in rows(j("b4_v1", "b4_neg.tsv"))))},
            "rel": {"pairs": len(rel), "truth": dict(collections.Counter(r[3] for r in rel)),
                    "splits": dict(collections.Counter(r[5] for r in rel))}}


def run(work, win, exe, tsv, bench):
    copy = os.path.join(os.path.dirname(work), "bench_eval_copy.sqlite")
    if os.path.exists(copy):
        os.remove(copy)
    src = sqlite3.connect(work)
    dst = sqlite3.connect(copy)
    src.backup(dst)
    dst.close()
    try:
        py = [sys.executable, "-I"]
        subprocess.run(py + [os.path.join(HERE, "rtti_map.py"), copy, win, exe, tsv, "--exclude-truth",
                             os.path.join(bench, "rtti_v1", "bench_rtti_pos.tsv")], check=True, stdout=subprocess.DEVNULL)
        subprocess.run(py + [os.path.join(HERE, "vslot.py"), copy, win, exe, tsv, "--families", "slot-votes,reviewed"],
                       check=True, stdout=subprocess.DEVNULL)
        out = {"ts": datetime.datetime.now().isoformat(timespec="seconds"),
               "mode": "rtti_map --exclude-truth; vslot --families slot-votes,reviewed (copy)",
               "composition": composition(bench), "b4": {}, "br": {}, "br_votes": {}}
        for sp in ("tune", "heldout", "all"):
            st, neg = quiet(score_b4, os.path.join(bench, "b4_v1"), copy, sp)
            out["b4"][sp] = {"all": st.get("all", {}), "negatives": neg}
            st, neg = quiet(score_br, os.path.join(bench, "rtti_v1"), copy, sp)
            out["br"][sp] = {"strata": st, "negatives": neg}
            st, neg = quiet(score_br, os.path.join(bench, "rtti_v1"), copy, sp, "slot-votes")
            out["br_votes"][sp] = {"strata": st, "negatives": neg}  # independent view: name-string family is BR truth
        out["rel"] = quiet(score_rel, os.path.join(bench, "rel_v1"), copy)
    finally:
        os.remove(copy)
    src.execute("insert or replace into meta values('bench_eval', ?)", (json.dumps(out),))
    src.commit()
    b = out["b4"]["heldout"]["all"]
    print(f"bench_eval: B4 heldout accepted {b.get('acc', 0)}/{b.get('n', 0)}, string-free {b.get('ns', 0)}; "
          f"stored in meta('bench_eval')")


def selftest():
    import tempfile
    d = tempfile.mkdtemp()
    for sub, name, text in (("rtti_v1", "bench_rtti_pos_verified.tsv", "#h\na\tb\tc\twin-string\n"),
                            ("rtti_v1", "bench_rtti_neg.tsv", "#h\nx\n"),
                            ("b4_v1", "b4_pairs.tsv", "#h\n1\t2\t3\tc\twin-string\tp\ts\ttune\n"),
                            ("b4_v1", "b4_neg.tsv", "#h\n1\t2\t3\tstrict\n"),
                            ("rel_v1", "rel_pairs.tsv", "#h\n1\t2\t3\tslot\tsmall\theldout\t\n")):
        os.makedirs(os.path.join(d, sub), exist_ok=True)
        open(os.path.join(d, sub, name), "w").write(text)
    c = composition(d)
    assert c["br"]["positives"] == 1 and c["b4"]["negatives"] == {"strict": 1} and c["rel"]["truth"] == {"slot": 1}, c
    print("ok")


if __name__ == "__main__":
    a = sys.argv[1:]
    if a[:1] == ["selftest"]:
        selftest()
    elif len(a) == 5:
        run(*a)
    else:
        raise SystemExit(__doc__)
