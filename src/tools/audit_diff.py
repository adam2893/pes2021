#!/usr/bin/env python3
"""Compare two metrics files written by the five-season audit (PES_AUDIT_METRICS, `key<TAB>value` lines).

usage: audit_diff.py BASELINE CURRENT [-a] [--fail-on-regress]

Per metric prints baseline, current and a verdict:
  resolved   an invariant count went to 0 / a competition family went to status ok
  remaining  still broken (invariant count above 0, family not ok); the arrow shows the direction
  regressed  worse than the baseline (invariant count up, family went from ok to not ok, run aborted)
  better / worse   a directional realism metric moved (see HIGHER / LOWER)
  changed    other realism metrics that moved by more than 2 percent (or any string change)
Unchanged metrics are hidden unless -a is given. The seed and the start dump must match for the runs to be comparable;
a changed draw use shifts the generator, so read the realism numbers as aggregates, not as record-level diffs.
"""
import sys

HIGHER = ("rostered", "records_in_use", "squad_med", "squad_min", "matches_played")
LOWER = ("squads_under_18", "squads_under_11", "free_pool", "unplayed", "unfilled", "stale_unplayed", "regs_incomplete")


def load(path):
    out = {}
    with open(path, encoding="utf-8") as f:
        for line in f:
            line = line.rstrip("\n")
            if line and "\t" in line:
                k, v = line.split("\t", 1)
                out[k] = v
    return out


def num(v):
    try:
        return float(v)
    except (TypeError, ValueError):
        return None


def verdict(key, b, c):
    """b, c are strings or None (missing = 0 for counts, 'ok' never)."""
    leaf = key.rsplit(".", 1)[-1]
    if ".inv." in key or key.endswith("fam.failures") or key.endswith("run.family_failures"):
        bn, cn = num(b) or 0.0, num(c) or 0.0
        if bn == cn:
            return None if cn == 0 else "remaining ="
        if cn == 0:
            return "resolved"
        return "regressed" if cn > bn else "remaining (down)"
    if ".fam." in key and leaf == "status":
        if b == c:
            return None if c in (None, "ok", "n/a") else "remaining ="
        if c == "ok":
            return "resolved"
        if b in (None, "ok", "n/a"):
            return "regressed" if c not in ("n/a",) else None
        return "remaining (changed)"
    if key == "run.aborted":
        return None if b == c else ("regressed" if num(c) else "resolved")
    bn, cn = num(b), num(c)
    if bn is None or cn is None:
        return None if b == c else "changed"
    if bn == cn:
        return None
    rel = abs(cn - bn) / max(abs(bn), 1.0)
    if rel < 0.02:
        return None
    if leaf in HIGHER or any(leaf == h or leaf.endswith(h) for h in HIGHER):
        return "better" if cn > bn else "worse"
    if leaf in LOWER or any(leaf == h or leaf.endswith(h) for h in LOWER):
        return "better" if cn < bn else "worse"
    return "changed"


def main(argv):
    args = [a for a in argv[1:] if not a.startswith("-")]
    if len(args) != 2:
        print(__doc__)
        return 64
    show_all = "-a" in argv
    base, cur = load(args[0]), load(args[1])
    counts = {}
    for key in sorted(set(base) | set(cur)):
        b, c = base.get(key), cur.get(key)
        v = verdict(key, b, c)
        if v is None and not show_all:
            continue
        v = v or "same"
        counts[v.split(" ")[0]] = counts.get(v.split(" ")[0], 0) + 1
        print(f"{key}\t{b if b is not None else '-'}\t{c if c is not None else '-'}\t{v}")
    print("summary: " + ", ".join(f"{k} {n}" for k, n in sorted(counts.items())), file=sys.stderr)
    return 1 if "--fail-on-regress" in argv and counts.get("regressed") else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
