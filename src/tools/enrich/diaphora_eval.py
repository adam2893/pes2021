#!/usr/bin/env python3
"""Score a Diaphora range diff against the project truth pairs and the custom matcher (requirement 2).

usage: python3 src/tools/enrich/diaphora_eval.py <diff_results.sqlite> <ps4_ref.sqlite> <win_lo> <win_hi> <ps4_lo> <ps4_hi>

Diff direction: db1 = Windows export, db2 = PS4 export (diaphora.py win_range.sqlite ps4_range.sqlite -o out).
Truth = known (equivalence probable/confirmed) + known_notes (not tentative) inside both ranges. Reports per
Diaphora class (best / partial / unreliable / multimatch): pairs, truth found correct, truth paired wrongly; then
agreement with xmatch accepted pairs (project-pair excluded) inside the ranges and the pairs only Diaphora finds.
"""
import sqlite3
import sys
from collections import Counter


def main():
    if len(sys.argv) < 7:
        raise SystemExit(__doc__)
    res, ref = sys.argv[1], sys.argv[2]
    wlo, whi, plo, phi = (int(x, 16) for x in sys.argv[3:7])
    d = sqlite3.connect("file:%s?mode=ro" % res, uri=True)
    pairs = {}
    for typ, a1, a2, ratio in d.execute("select type, address, address2, ratio from results"):
        w, p = int(str(a1), 16) if isinstance(a1, str) else a1, int(str(a2), 16) if isinstance(a2, str) else a2
        if w is None or p is None:
            continue
        pairs.setdefault(w, (p, typ, float(ratio or 0)))
    c = sqlite3.connect("file:%s?mode=ro" % ref, uri=True)
    truth = {}
    for p, w, eq in c.execute("select ea, win_ea, equivalence_conf from known where win_ea is not null"):
        if eq in ("probable", "confirmed"):
            truth[w] = p
    for p, w in c.execute("select ps4_ea, win_ea from known_notes where tentative=0"):
        truth.setdefault(w, p)
    truth = {w: p for w, p in truth.items() if wlo <= w < whi and plo <= p < phi}
    by = Counter(t for _, t, _ in pairs.values())
    ok, wrong = Counter(), Counter()
    for w, p in truth.items():
        if w in pairs:
            (ok if pairs[w][0] == p else wrong)[pairs[w][1]] += 1
    print("Diaphora pairs by class: %s" % dict(by))
    print("truth in range %d: correct %s (total %d), wrong %s (total %d), unpaired %d" % (
        len(truth), dict(ok), sum(ok.values()), dict(wrong), sum(wrong.values()),
        len(truth) - sum(ok.values()) - sum(wrong.values())))
    ours = {w: p for w, p, st in c.execute("select win_ea, ps4_ea, status from xmatch")
            if st in ("auto-strong", "string-anchor") and wlo <= w < whi and plo <= p < phi}
    agree = sum(1 for w, p in ours.items() if w in pairs and pairs[w][0] == p)
    disagree = sum(1 for w, p in ours.items() if w in pairs and pairs[w][0] != p)
    only_d = [w for w, (p, t, r) in pairs.items() if w not in ours and t in ("best", "partial")]
    print("custom accepted in range %d: Diaphora agrees %d, disagrees %d, no Diaphora pair %d" % (
        len(ours), agree, disagree, len(ours) - agree - disagree))
    print("Diaphora best/partial pairs the custom matcher has not accepted: %d" % len(only_d))
    ours_truth = sum(1 for w, p in truth.items() if ours.get(w) == p)
    print("custom matcher (accepted, non-project classes) on the same truth: %d correct" % ours_truth)


if __name__ == "__main__":
    main()
