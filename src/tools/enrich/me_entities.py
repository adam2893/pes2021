#!/usr/bin/env python3
"""Match-entity class hierarchy from shared vtable base slots (requirement 1/4 of the fifth message).

usage: ~/Applications/enrich-venv/bin/python src/tools/enrich/me_entities.py <ps4_work.sqlite> <out_dir>
       [--signature 2:0xad30,4:0x2e1d10,8:0x2e1d20]

Starting point (static evidence): the ball forwarders of the match object (0x2d9650 / 0x2d9690 read match+0x7C0 and
call 0x2e0530 / 0x2e05d0) lead to a family of vtables (from vtables.py, ELF relocations) that share identical targets
at fixed slots with many classes elsewhere in the binary: a common base class. A vtable belongs to the family when
it carries at least two of the signature (slot:target) pairs. Per member: slots overridden relative to the most common
target per slot (base implementation = majority target), sizes of overriding functions, and evidence on its methods
(gravity readers, me_area membership, strings). Table me_entity(vtable, nslots, signature_hits, overrides, evidence);
report <out_dir>/me_entities.md. Class names are not invented (vtable addresses only).
"""
import json
import sqlite3
import struct
import sys
from collections import Counter, defaultdict
from pathlib import Path


def main():
    a = sys.argv[1:]
    if len(a) < 2:
        raise SystemExit(__doc__)
    ref, out = a[0], Path(a[1])
    out.mkdir(parents=True, exist_ok=True)
    sig = a[a.index("--signature") + 1] if "--signature" in a else "2:0xad30,4:0x2e1d10,8:0x2e1d20,11:0x2e1d30"
    sig = {int(k): int(v, 16) for k, v in (x.split(":") for x in sig.split(","))}
    con = sqlite3.connect(ref, timeout=300)
    size = dict(con.execute("select ea, size from func"))
    g = [struct.unpack("<I", struct.pack("<f", x))[0] for x in (9.8, 9.80665)]
    grav = {f for (f,) in con.execute("select distinct func from dref where value in (?,?)", g)}
    area = dict(con.execute("select ea, area from me_area"))
    members = []
    for addr, n, slots in con.execute("select addr, nslots, slots from vtable"):
        s = [int(x, 16) for x in json.loads(slots)]
        hits = sum(1 for k, t in sig.items() if k < len(s) and s[k] == t)
        if hits >= 2 and n < 200:
            members.append((addr, s, hits))
    base = {}
    for k in range(max((len(s) for _, s, _ in members), default=0)):
        c = Counter(s[k] for _, s, _ in members if k < len(s))
        if c:
            t, cnt = c.most_common(1)[0]
            if cnt >= 3:
                base[k] = t
    con.execute("drop table if exists me_entity")
    con.execute("create table me_entity(vtable integer primary key, nslots integer, signature_hits integer, "
                "overrides text, evidence text)")
    md = ["# Match-entity class family (vtables sharing base slots %s)\n\n" % {k: hex(v) for k, v in sig.items()},
          "Base implementation per slot = majority target among %d member vtables: %s\n\n" % (
              len(members), {k: hex(v) for k, v in sorted(base.items())}),
          "| vtable | slots | sig hits | overridden slots (function:size) | evidence |\n|---|---|---|---|---|\n"]
    for addr, s, hits in sorted(members):
        ov = [(k, t) for k, t in enumerate(s) if base.get(k) != t]
        ev = []
        for _, t in ov:
            if t in grav:
                ev.append("0x%x reads gravity" % t)
            if t in area:
                ev.append("0x%x in %s" % (t, area[t]))
            strs = [x for (x,) in con.execute("select text from sref where func=? limit 2", (t,))]
            if strs:
                ev.append("0x%x strings %s" % (t, [x[:24] for x in strs]))
        ovs = ", ".join("%d:0x%x(%s)" % (k, t, size.get(t)) for k, t in ov)
        con.execute("insert into me_entity values(?,?,?,?,?)", (addr, len(s), hits, json.dumps(
            [[k, hex(t), size.get(t)] for k, t in ov]), json.dumps(ev)))
        md.append("| 0x%x | %d | %d | %s | %s |\n" % (addr, len(s), hits, ovs[:400], "; ".join(ev)[:300]))
    con.commit()
    (out / "me_entities.md").write_text("".join(md))
    print("family members %d; base slots %d; members with gravity-reading overrides %d" % (
        len(members), len(base), sum(1 for addr, s, h in members if any(t in grav for t in s))))


if __name__ == "__main__":
    main()
