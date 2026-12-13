#!/usr/bin/env python3
"""Compare the single-pass export (ps4_ref.sqlite) with the two-pass settled export (ps4_settled.sqlite).

usage: python3 src/tools/enrich/settled_compare.py <ps4_ref.sqlite> <ps4_settled.sqlite> [--swap]

Per function present in both with code: identical text or not; arguments passed at `sub_XXXX(...)` call sites
(Hex-Rays drops or adds arguments depending on what it knew about the callee). Reports how many functions gain or
lose call arguments and the totals. --swap replaces dec.code/sig/lines in ps4_ref.sqlite with the settled text for
every function where the settled export succeeded (the old text is kept in table dec_pass1), records the switch in
meta, and the FTS index must then be rebuilt (build_index.py after dropping code_fts and norm).
"""
import json
import re
import sqlite3
import sys
import time
import zlib

CALL = re.compile(r"\bsub_[0-9A-F]+\(")


def call_args(code):
    n = 0
    for m in CALL.finditer(code):
        i, depth, args, any_tok = m.end(), 1, 0, False
        while i < len(code) and depth:
            ch = code[i]
            if ch in "([{":
                depth += 1
            elif ch in ")]}":
                depth -= 1
            elif ch == "," and depth == 1:
                args += 1
            elif not ch.isspace() and depth == 1:
                any_tok = True
            i += 1
        n += args + (1 if any_tok else 0)
    return n


def main():
    a = sys.argv[1:]
    if len(a) < 2:
        raise SystemExit(__doc__)
    old = sqlite3.connect(a[0], timeout=300)
    new = sqlite3.connect("file:%s?mode=ro" % a[1], uri=True)
    newc = {e: c for e, c in new.execute("select ea, code from dec where code is not null")}
    same = more = fewer = eq = 0
    dold = dnew = 0
    for ea, c in old.execute("select ea, code from dec where code is not null and ea in (select ea from func)"):
        if ea not in newc:
            continue
        o, n = zlib.decompress(c).decode(), zlib.decompress(newc[ea]).decode()
        if o == n:
            same += 1
            continue
        x, y = call_args(o), call_args(n)
        dold += x
        dnew += y
        more += y > x
        fewer += y < x
        eq += y == x
    print("both exported %d: identical %d; differing %d of which call args up %d, down %d, equal %d; "
          "call args in differing functions %d -> %d" % (same + more + fewer + eq, same, more + fewer + eq, more,
                                                         fewer, eq, dold, dnew))
    # prototypes, return types and status transitions over all functions
    o_rows = {e: (st, sig) for e, st, sig in old.execute("select ea, status, sig from dec where ea in (select ea from func)")}
    n_rows = {e: (st, sig) for e, st, sig in new.execute("select ea, status, sig from dec")}
    sig_ch = ret_ch = arity_ch = 0
    trans = {}
    for e, (st, sig) in o_rows.items():
        if e not in n_rows:
            continue
        st2, sig2 = n_rows[e]
        trans[(st, st2)] = trans.get((st, st2), 0) + 1
        if sig and sig2 and sig != sig2:
            sig_ch += 1
            r1, r2 = sig.split("__fastcall")[0].strip(), sig2.split("__fastcall")[0].strip()
            ret_ch += r1 != r2
            c1 = sig[sig.find("(") + 1:sig.rfind(")")].count(",") if "(" in sig else -1
            c2 = sig2[sig2.find("(") + 1:sig2.rfind(")")].count(",") if "(" in sig2 else -1
            arity_ch += c1 != c2
    print("prototypes changed %d (return type %d, parameter count %d) of %d compared" % (sig_ch, ret_ch, arity_ch,
                                                                                        len(o_rows)))
    print("status transitions (pass1 -> settled, changed only): %s" % {"%s->%s" % k: v for k, v in trans.items()
                                                                       if k[0] != k[1]})
    if "--swap" in a:
        old.execute("create table if not exists dec_pass1 as select * from dec where 0")
        old.execute("insert into dec_pass1 select * from dec where ea not in (select ea from dec_pass1)")
        n = 0
        for ea, st, err, w, sig, lines, ms, code, att, ts in new.execute("select * from dec where code is not null"):
            old.execute("update dec set status=?, err=?, warnings=?, sig=?, lines=?, code=?, ts=? where ea=?",
                        (st, err, w, sig, lines, code, ts, ea))
            n += 1
        old.execute("insert or replace into meta values('dec_source', ?)", (json.dumps(
            {"ts": time.strftime("%Y-%m-%dT%H:%M:%S"), "source": "two-pass settled export (two_pass.sh)",
             "replaced": n, "pass1_kept_in": "dec_pass1"}),))
        old.commit()
        print("swapped %d functions to the settled text; rebuild the FTS index next" % n)


if __name__ == "__main__":
    main()
