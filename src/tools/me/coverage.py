#!/usr/bin/env python3
"""How much of the match engine's code can be read in the pinned Windows exe (docs/me/README.md, step 1).

usage: coverage.py <exe> <functions.sqlite> <private-reference> <out_dir> [--depth N]

Seeds are the virtual functions of the RTTI-named match classes, grouped by namespace, plus the per-frame execution
slots of the registered targets. From them the tool follows direct calls, tail jumps, leaf jump thunks and the listed
calls of eligible relocated bodies. Each reached function gets one class:

  ordinary    code in .trace
  eligible    a relocation stub whose .impdata body classify_relocated.py lists as eligible (db/relocated_ordinary.tsv)
  ineligible  a relocation stub whose body is not listed; `reason` is the classifier's own
  protected   any other target at or above 0x143D14000

Ineligible and protected targets are counted and never read or followed. Static only. Indirect calls are not followed:
they are counted per function (indirect.tsv) as the stated limit. Output goes to <out_dir> (private-reference only).
"""
import collections
import csv
import re
import sqlite3
import struct
import sys
from pathlib import Path

import capstone

PROTECTED = 0x143D14000
BASE = 0x140000000
# Slots the exec listener calls each frame (Windows vtable index): 2 = running, 3 = not running (docs/me/findings.md).
EXEC_SLOTS = (2, 3)
FRAME_TARGETS = {
    "match::Player": "player", "match::BallControl": "ball", "match::MatchControl": "control", "match::Main": "main",
    "match::Sub": "sub", "match::referee::Referee": "referee", "match::referee::RefereeChief": "referee",
    "match::referee::RefereeLinesman": "referee",
}
GROUPS = [  # first match wins; the text is the RTTI class name
    ("ai.ballplayer", r"^match::ai::bp::"), ("ai", r"^match::ai(_selector)?::"),
    ("anime.keeper", r"^match::anime::action::goal_keeper::"), ("anime", r"^match::anime::"),
    ("player", r"^match::(player::|Player$)"), ("pad", r"^match::pad::"), ("referee", r"^match::referee::"),
    ("ball", r"^match::Ball"), ("registry", r"^match::registry::"), ("replay", r"^match::(record::|Replay|UnitReplay)"),
    ("camera", r"^match::(camera::|.*Camera)"), ("tutorial", r"^match::.*Tutorial"),
    ("core", r"^match::(Match$|Main$|Sub$|MatchControl$|UnitBase$|Command|.*Listener$)"), ("other", r"^match::"),
]


class Image:
    def __init__(self, path):
        self.data = Path(path).read_bytes()
        pe = struct.unpack_from("<I", self.data, 0x3C)[0]
        n, opt = struct.unpack_from("<H", self.data, pe + 6)[0], struct.unpack_from("<H", self.data, pe + 20)[0]
        self.exc = struct.unpack_from("<II", self.data, pe + 24 + 112 + 3 * 8)
        self.sections = []
        for i in range(n):
            o = pe + 24 + opt + 40 * i
            vs, va, rs, ro = struct.unpack_from("<IIII", self.data, o + 8)
            self.sections.append((BASE + va, BASE + va + min(vs, rs) if vs else BASE + va + rs, ro))

    def read(self, va, n):
        for lo, hi, off in self.sections:
            if lo <= va < hi:
                return self.data[off + va - lo:off + va - lo + min(n, hi - va)]
        return b""

    def chained_parents(self):
        """{fragment start: parent start} for .pdata entries with chained unwind information."""
        raw, out = self.read(BASE + self.exc[0], self.exc[1]), {}
        for o in range(0, len(raw) - 11, 12):
            begin, _end, info = struct.unpack_from("<III", raw, o)
            head = self.read(BASE + info, 4)
            if len(head) == 4 and (head[0] >> 3) & 4:
                at = BASE + info + 4 + 2 * ((head[2] + 1) & ~1)
                parent = self.read(at, 4)
                if len(parent) == 4:
                    out[BASE + begin] = BASE + struct.unpack("<I", parent)[0]
        return out


def load_edges(private, parents):
    def root(va):
        for _ in range(8):
            if va not in parents:
                return va
            va = parents[va]
        return va
    edges, has_row, indirect = collections.defaultdict(set), collections.defaultdict(list), collections.Counter()
    with open(private / "callgraph/functions.tsv") as f:
        for r in csv.DictReader(f, delimiter="\t"):
            if r["kind"] in ("pdata", "fragment"):
                has_row[root(int(r["va"], 16))].append((int(r["va"], 16), int(r["end"], 16)))
    with open(private / "callgraph/edges.tsv") as f:
        for r in csv.DictReader(f, delimiter="\t"):
            a, b = root(int(r["caller_va"], 16)), root(int(r["callee_va"], 16))
            if a != b:
                edges[a].add(b)
    with open(private / "callgraph/indirect.tsv") as f:
        for r in csv.DictReader(f, delimiter="\t"):
            indirect[root(int(r["caller_va"], 16)), r["form"]] += 1
    return edges, has_row, indirect, root


class Graph:
    def __init__(self, image, db, private):
        self.image = image
        self.edges, self.has_row, self.indirect, self.root = load_edges(private, image.chained_parents())
        self.stub, self.body = {}, {}
        for stub, body, eligible, reason, calls, tails in db.execute(
                "select stub, body, eligible, reason, calls, tails from relocated_body"):
            targets = {int(t, 16) for t in re.findall(r"0x[0-9a-fA-F]+", f"{calls or ''} {tails or ''}")}
            self.stub[stub] = (body, eligible, reason, targets)
            self.body[body] = stub
        self.md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
        self.md.skipdata = True  # resynchronise after inline jump tables
        self.leaf_cache = {}

    def canonical(self, va):
        return self.body.get(va, self.root(va))  # a direct call to a relocated body counts as its stub

    def classify(self, va):
        if va in self.stub:
            return "eligible" if self.stub[va][1] else "ineligible"
        return "protected" if va >= PROTECTED else "ordinary"

    def leaf_jumps(self, va):
        """Direct jump and call targets of a function without unwind data (leaf code and one-jump thunks)."""
        if va in self.leaf_cache:
            return self.leaf_cache[va]
        out, last = set(), 0
        for ins in self.md.disasm(self.image.read(va, 512), va):
            if ins.mnemonic in ("int3", ".byte"):
                break
            if ins.mnemonic[0] == "j" or ins.mnemonic == "call":
                m = re.fullmatch(r"0x([0-9a-f]+)", ins.op_str)
                t = int(m.group(1), 16) if m else None
                if t and va <= t < va + 512 and ins.mnemonic != "call":
                    last = max(last, t)  # local branch
                elif t:
                    out.add(t)
            if ins.mnemonic in ("ret", "jmp") and ins.address >= last:
                break
        self.leaf_cache[va] = out
        return out

    def targets(self, va):
        kind = self.classify(va)
        if kind == "eligible":
            raw = self.stub[va][3]
        elif kind != "ordinary":
            return set()
        elif va in self.has_row:
            raw = self.edges.get(va, set())
        else:
            raw = self.leaf_jumps(va)
        return {self.canonical(t) for t in raw}

    def escapes(self, va):
        """Branches from an ordinary function's own bytes to protected space (the call graph drops jumps whose target is
        not a function start, so a zero there proves nothing). Returns the sites and the count of undecodable ranges."""
        sites, undecoded = [], 0
        for lo, hi in self.has_row.get(va, ()):
            end = lo
            for addr, size, mnemonic, op in self.md.disasm_lite(self.image.read(lo, hi - lo), lo):
                end = addr + size
                if (mnemonic[0] == "j" or mnemonic == "call") and op.startswith("0x") and int(op, 16) >= PROTECTED:
                    sites.append((addr, mnemonic, int(op, 16)))
            undecoded += end < hi
        return sites, undecoded

    def reach(self, seeds, depth):
        level = {self.canonical(s): 0 for s in seeds}
        frontier = set(level)
        for d in range(1, depth + 1):
            frontier = {t for f in frontier for t in self.targets(f)} - level.keys()
            level.update(dict.fromkeys(frontier, d))
        return level


def vtables(private, image):
    for line in open(private / "rtti/vtables.tsv"):
        if line.startswith("#"):
            continue
        va, name, col, n, *_ = line.rstrip("\n").split("\t")
        if name.startswith("match::"):
            raw = image.read(int(va, 16), 8 * int(n))
            yield int(va, 16), name, int(col), [v for (v,) in struct.iter_unpack("<Q", raw)]


def summarise(graph, level):
    kinds = collections.Counter(graph.classify(f) for f in level)
    reasons = collections.Counter(graph.stub[f][2].split(":0x")[0] for f in level if graph.classify(f) == "ineligible")
    return kinds, reasons


def main():
    args = sys.argv[1:]
    depth = int(args.pop(args.index("--depth") + 1)) if "--depth" in args else 4
    args = [a for a in args if a != "--depth"]
    if len(args) != 4:
        raise SystemExit(__doc__)
    exe, dbpath, private, out = args[0], args[1], Path(args[2]), Path(args[3])
    image = Image(exe)
    graph = Graph(image, sqlite3.connect(f"file:{dbpath}?mode=ro", uri=True), private)

    groups, frame, slot_rows = collections.defaultdict(set), collections.defaultdict(set), []
    for va, name, col, slots in vtables(private, image):
        group = next(g for g, rx in GROUPS if re.search(rx, name))
        for i, f in enumerate(slots):
            f = graph.canonical(f)
            groups[group].add(f)
            slot_rows.append((hex(va), name, col, i, hex(f), graph.classify(f)))
            if name in FRAME_TARGETS and col == 0 and i in EXEC_SLOTS:
                frame[FRAME_TARGETS[name]].add(f)
    control = {int(l.split("\t")[0], 16) for l in open(Path(dbpath).parent / "seeds/referee1.tsv") if l.startswith("0x")}

    sets = [("control:referee1", control)] + [(f"frame:{k}", v) for k, v in sorted(frame.items())]
    sets += [("frame:ALL", set().union(*frame.values()))]
    sets += [(f"class:{k}", v) for k, v in sorted(groups.items())] + [("class:ALL", set().union(*groups.values()))]

    out.mkdir(parents=True, exist_ok=True)
    with open(out / "slots.tsv", "w") as f:
        f.write("vtable\tclass\tcol_offset\tslot\tfunction\tkind\n")
        f.writelines("\t".join(map(str, r)) + "\n" for r in slot_rows)
    lines, blocked = [], collections.defaultdict(set)
    for name, seeds in sets:
        full = graph.reach(seeds, depth)
        for d in sorted({0, 1, 2, depth}):
            level = {f: l for f, l in full.items() if l <= d}
            kinds, reasons = summarise(graph, level)
            bad = kinds["ineligible"] + kinds["protected"]
            virt = sum(graph.indirect[f, form] for f in level for form in ("mem", "reg"))
            lines.append((name, d, len(level), kinds["ordinary"], kinds["eligible"], kinds["ineligible"], kinds["protected"],
                          f"{100 * bad / max(1, len(level)):.2f}", virt, dict(reasons.most_common(4))))
        for f, l in full.items():
            if graph.classify(f) in ("ineligible", "protected"):
                blocked[f].add(f"{name}@{l}")
    everything = graph.reach(set().union(*(v for _, v in sets)), depth)
    escapes, undecoded, checked = [], 0, 0
    for f in sorted(everything):
        if graph.classify(f) == "ordinary" and f in graph.has_row:
            sites, bad = graph.escapes(f)
            checked, undecoded = checked + 1, undecoded + bad
            escapes += [(f, *s) for s in sites if graph.body.get(s[2]) is None]
    with open(out / "escapes.tsv", "w") as f:
        f.write("function\tsite\tmnemonic\ttarget\n")
        f.writelines(f"{a:#x}\t{b:#x}\t{m}\t{t:#x}\n" for a, b, m, t in escapes)
    head = ("set", "depth", "functions", "ordinary", "eligible", "ineligible", "protected", "blocked_pct", "indirect_sites", "reasons")
    with open(out / "coverage.tsv", "w") as f:
        f.write("\t".join(head) + "\n")
        f.writelines("\t".join(map(str, r)) + "\n" for r in lines)
    with open(out / "blocked.tsv", "w") as f:
        f.write("function\tkind\treason\treached_from\n")
        for fn, where in sorted(blocked.items()):
            reason = graph.stub[fn][2] if fn in graph.stub else "outside .trace"
            f.write(f"{fn:#x}\t{graph.classify(fn)}\t{reason}\t{' '.join(sorted(where))}\n")
    for r in lines:
        if r[1] in (0, 2, depth) and (r[0].startswith(("control", "frame")) or r[1] != 2):
            print(*r[:9], sep="\t")
    print(f"byte check: {checked} ordinary functions, {len(escapes)} branches to protected code, {undecoded} undecoded ranges")
    print(f"blocked functions reached: {len(blocked)}; written to {out}")


if __name__ == "__main__":
    main()
